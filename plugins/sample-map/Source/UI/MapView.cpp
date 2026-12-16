#include "MapView.h"
#include "LookAndFeel.h"

namespace sm::ui
{
MapView::MapView(SampleMapProcessor& p) : proc(p)
{
    setWantsKeyboardFocus(true);
    setTooltip("Each dot is a sound from your library, placed by how it sounds. Hover or click to listen, double-click (or drag onto a pad) "
               "to load it. Shift-drag a circle to build a kit from that area. Scroll to zoom, right-drag to pan.");
    startTimerHz(30);
}

MapView::~MapView() { stopTimer(); }

void MapView::timerCallback()
{
    const int v = proc.library->getVersion();
    if (v != snapVersion)
    {
        snapVersion = v;
        snap = proc.library->snapshot();
        hover = selected = -1;
        similar.clear();
        repaint();
    }
    bool padsChanged = false;
    for (int i = 0; i < kNumPads; ++i)
    {
        const auto s = proc.getPadSource(i);
        const auto path = s.type == PadSource::Type::File ? s.path : juce::String();
        if (path != padPaths[(size_t) i]) { padPaths[(size_t) i] = path; padsChanged = true; }
    }
    if (padsChanged) repaint();
    // Hover audition after a short pause, so sweeping across the map doesn't machine-gun sounds.
    if (pendingHover >= 0 && pendingHover == hover && juce::Time::getMillisecondCounter() - hoverSince > 90)
    {
        if (proc.hoverPreview.load() && snap && pendingHover != lastAuditioned && pendingHover < (int) snap->entries.size())
        {
            proc.previewFile(juce::File(snap->entries[(size_t) pendingHover].path));
            lastAuditioned = pendingHover;
        }
        pendingHover = -1;
    }
}

void MapView::setFilter(const juce::String& text, uint32_t mask)
{
    filterText = text.trim().toLowerCase();
    catMask = mask;
    repaint();
}

bool MapView::visible(const LibEntry& e) const
{
    if (! (catMask & (1u << (int) e.category))) return false;
    if (filterText.isNotEmpty() && ! e.name.toLowerCase().contains(filterText)) return false;
    return true;
}

juce::Point<float> MapView::toScreen(float x, float y) const
{
    auto b = getLocalBounds().toFloat().reduced(10.0f);
    const float s = juce::jmin(b.getWidth(), b.getHeight() * 1.6f);
    const float sx = b.getWidth() * zoom, sy = b.getHeight() * zoom;
    juce::ignoreUnused(s);
    return { b.getCentreX() + (x - centre.x) * sx, b.getCentreY() + (y - centre.y) * sy };
}

juce::Point<float> MapView::toMap(juce::Point<float> p) const
{
    auto b = getLocalBounds().toFloat().reduced(10.0f);
    return { centre.x + (p.x - b.getCentreX()) / (b.getWidth() * zoom), centre.y + (p.y - b.getCentreY()) / (b.getHeight() * zoom) };
}

int MapView::hitTest(juce::Point<float> pos) const
{
    if (! snap) return -1;
    int best = -1;
    float bd = 10.0f * 10.0f;
    for (int i = 0; i < (int) snap->entries.size(); ++i)
    {
        const auto& e = snap->entries[(size_t) i];
        if (! visible(e)) continue;
        const auto s = toScreen(e.x, e.y);
        const float d = s.getDistanceSquaredFrom(pos);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void MapView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r, 6.0f);
    // Faint grid.
    g.setColour(colours::outline.withAlpha(0.35f));
    for (int i = 1; i < 8; ++i)
    {
        const auto a = toScreen(i / 8.0f, 0), b = toScreen(0, i / 8.0f);
        g.drawVerticalLine((int) a.x, r.getY() + 4, r.getBottom() - 4);
        g.drawHorizontalLine((int) b.y, r.getX() + 4, r.getRight() - 4);
    }

    if (! snap || snap->entries.empty())
    {
        g.setColour(colours::dim);
        g.setFont(juce::FontOptions(15.0f));
        g.drawFittedText("Your sound map appears here.\n\nClick \"Add folder\" and pick a folder of drum samples (WAV, AIFF, FLAC, MP3).\n"
                         "Sample Map listens to every sound and places similar sounds near each other.\n\n"
                         "No samples yet? Use the generator on the right: it makes new drum hits.",
                         getLocalBounds().reduced(40), juce::Justification::centred, 8);
        g.setColour(colours::outline);
        g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
        return;
    }

    g.saveState();
    g.reduceClipRegion(getLocalBounds().reduced(2));
    const float baseR = juce::jlimit(1.6f, 4.0f, 3.2f * std::sqrt(zoom) * (snap->entries.size() > 3000 ? 0.7f : 1.0f));
    for (int i = 0; i < (int) snap->entries.size(); ++i)
    {
        const auto& e = snap->entries[(size_t) i];
        const bool vis = visible(e);
        const auto s = toScreen(e.x, e.y);
        if (! r.expanded(5).contains(s)) continue;
        const float rad = baseR * (0.75f + 0.5f * juce::jlimit(0.0f, 1.0f, e.features.rms * 4.0f));
        g.setColour(colours::category(e.category).withAlpha(vis ? 0.85f : 0.08f));
        g.fillEllipse(s.x - rad, s.y - rad, rad * 2, rad * 2);
    }
    // Similar sounds to the selected pad.
    for (int idx : similar)
    {
        if (idx < 0 || idx >= (int) snap->entries.size()) continue;
        const auto s = toScreen(snap->entries[(size_t) idx].x, snap->entries[(size_t) idx].y);
        g.setColour(colours::text.withAlpha(0.6f));
        g.drawEllipse(s.x - 6, s.y - 6, 12, 12, 1.0f);
    }
    // Pads: numbered rings where each pad's sound sits on the map.
    for (int p = 0; p < kNumPads; ++p)
    {
        if (padPaths[(size_t) p].isEmpty()) continue;
        const int idx = snap->indexOf(padPaths[(size_t) p]);
        if (idx < 0) continue;
        const auto s = toScreen(snap->entries[(size_t) idx].x, snap->entries[(size_t) idx].y);
        g.setColour(colours::pad(p));
        g.drawEllipse(s.x - 9, s.y - 9, 18, 18, p == selectedPad ? 2.5f : 1.5f);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(juce::String(p + 1), juce::Rectangle<float>(s.x + 8, s.y - 18, 16, 14), juce::Justification::centredLeft);
    }
    for (int idx : { selected, hover })
    {
        if (idx < 0 || idx >= (int) snap->entries.size()) continue;
        const auto& e = snap->entries[(size_t) idx];
        const auto s = toScreen(e.x, e.y);
        g.setColour(colours::text);
        g.drawEllipse(s.x - 7, s.y - 7, 14, 14, idx == selected ? 2.0f : 1.0f);
    }
    if (hover >= 0 && hover < (int) snap->entries.size())
    {
        const auto& e = snap->entries[(size_t) hover];
        const auto s = toScreen(e.x, e.y);
        const juce::String label = e.name + "  ·  " + categoryName(e.category);
        juce::Font f(juce::FontOptions(12.0f));
        const float w = juce::GlyphArrangement::getStringWidth(f, label) + 14;
        juce::Rectangle<float> box(s.x + 10, s.y - 26, w, 20);
        if (box.getRight() > r.getRight() - 4) box.setX(s.x - 10 - w);
        if (box.getY() < 4) box.setY(s.y + 8);
        g.setColour(colours::bg.withAlpha(0.9f));
        g.fillRoundedRectangle(box, 4.0f);
        g.setColour(colours::text);
        g.setFont(f);
        g.drawText(label, box, juce::Justification::centred);
    }
    if (drag == Drag::Region)
    {
        const float rad = regionStart.getDistanceFrom(regionEnd);
        g.setColour(colours::accent.withAlpha(0.15f));
        g.fillEllipse(regionStart.x - rad, regionStart.y - rad, rad * 2, rad * 2);
        g.setColour(colours::accent);
        g.drawEllipse(regionStart.x - rad, regionStart.y - rad, rad * 2, rad * 2, 1.5f);
    }
    g.restoreState();
    g.setColour(colours::outline);
    g.drawRoundedRectangle(r.reduced(0.5f), 6.0f, 1.0f);
}

void MapView::select(int idx, bool audition)
{
    selected = idx;
    if (idx >= 0 && snap && idx < (int) snap->entries.size())
    {
        const auto& e = snap->entries[(size_t) idx];
        if (audition) { proc.previewFile(juce::File(e.path)); lastAuditioned = idx; }
        if (onInfo) onInfo(e.name + "  (" + categoryName(e.category) + ")  " + e.path);
    }
    repaint();
}

void MapView::mouseMove(const juce::MouseEvent& e)
{
    const int h = hitTest(e.position);
    if (h != hover)
    {
        hover = h;
        if (h >= 0) { pendingHover = h; hoverSince = juce::Time::getMillisecondCounter(); }
        else lastAuditioned = -1;
        repaint();
    }
}

void MapView::mouseExit(const juce::MouseEvent&) { hover = -1; pendingHover = -1; lastAuditioned = -1; repaint(); }

void MapView::mouseDown(const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    dragStart = e.position;
    centreAtDragStart = centre;
    if (e.mods.isPopupMenu() || e.mods.isMiddleButtonDown() || e.mods.isAltDown()) { drag = Drag::Pan; return; }
    if (e.mods.isShiftDown()) { drag = Drag::Region; regionStart = regionEnd = e.position; return; }
    const int h = hitTest(e.position);
    drag = h >= 0 ? Drag::Item : Drag::Pan;
    if (h >= 0) select(h, true);
}

void MapView::mouseDrag(const juce::MouseEvent& e)
{
    if (drag == Drag::Pan)
    {
        auto b = getLocalBounds().toFloat().reduced(10.0f);
        centre = { centreAtDragStart.x - (e.position.x - dragStart.x) / (b.getWidth() * zoom),
                   centreAtDragStart.y - (e.position.y - dragStart.y) / (b.getHeight() * zoom) };
        repaint();
    }
    else if (drag == Drag::Region) { regionEnd = e.position; repaint(); }
    else if (drag == Drag::Item && e.getDistanceFromDragStart() > 6 && selected >= 0)
    {
        if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor(this))
        {
            if (! c->isDragAndDropActive())
            {
                juce::Image img(juce::Image::ARGB, 18, 18, true);
                juce::Graphics ig(img);
                ig.setColour(colours::category(snap->entries[(size_t) selected].category));
                ig.fillEllipse(2, 2, 14, 14);
                c->startDragging("lib:" + snap->entries[(size_t) selected].path, this, juce::ScaledImage(img), true);
            }
        }
        drag = Drag::None;
    }
}

void MapView::mouseUp(const juce::MouseEvent&)
{
    if (drag == Drag::Region)
    {
        const auto c = toMap(regionStart), edge = toMap(regionEnd);
        const float rad = std::hypot(edge.x - c.x, edge.y - c.y);
        if (rad > 0.005f)
        {
            proc.kitFromRegion(c.x, c.y, rad);
            if (onInfo) onInfo("Built a kit from that part of the map (locked pads kept).");
        }
    }
    drag = Drag::None;
    repaint();
}

void MapView::mouseDoubleClick(const juce::MouseEvent& e)
{
    const int h = hitTest(e.position);
    if (h >= 0 && onAssign) onAssign(h);
}

void MapView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const auto before = toMap(e.position);
    zoom = juce::jlimit(1.0f, 40.0f, zoom * (w.deltaY > 0 ? 1.15f : 1.0f / 1.15f));
    const auto after = toMap(e.position);
    centre += before - after;
    if (zoom <= 1.0001f) centre = { 0.5f, 0.5f };
    repaint();
}

bool MapView::keyPressed(const juce::KeyPress& k)
{
    if (k == juce::KeyPress::returnKey && selected >= 0 && onAssign) { onAssign(selected); return true; }
    if (k.getTextCharacter() == '0') { resetView(); return true; }
    return false;
}

void MapView::highlightSimilarTo(int pad)
{
    similar.clear();
    if (snap && ! snap->entries.empty())
    {
        const auto f = proc.getPadFeatures(pad);
        const auto src = proc.getPadSource(pad);
        similar = snap->similar(f, 8, src.path);
    }
    repaint();
}
} // namespace sm::ui
