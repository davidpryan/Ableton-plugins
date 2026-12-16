#include "Widgets.h"
#include "LookAndFeel.h"

namespace sm::ui
{
PadView::PadView(SampleMapProcessor& p, int i) : proc(p), index(i)
{
    setTooltip("Pad " + juce::String(i + 1) + " (MIDI note " + juce::String(36 + i) + "). Click to play. Drop a sound from the map or your file browser here. "
               "Drag the pad out onto a Live track to drop its sound as a WAV.");
    for (auto* b : { &prevBtn, &nextBtn, &lockBtn }) addAndMakeVisible(b);
    prevBtn.setTooltip("Previous similar sound from your library");
    nextBtn.setTooltip("Next similar sound from your library (swap without leaving the kit's character)");
    lockBtn.setTooltip("Lock this pad: random kits, map regions and pattern generation leave it alone");
    lockBtn.setClickingTogglesState(true);
    prevBtn.onClick = [this] { if (! proc.swapSimilar(index, -1) && onMessage) onMessage(index, "No similar sounds: add a library folder first."); refresh(); };
    nextBtn.onClick = [this] { if (! proc.swapSimilar(index, +1) && onMessage) onMessage(index, "No similar sounds: add a library folder first."); else proc.triggerPad(index); refresh(); };
    lockBtn.onClick = [this] { proc.locked[(size_t) index].store(lockBtn.getToggleState()); };
    refresh();
}

void PadView::resized()
{
    auto r = getLocalBounds().reduced(4);
    auto row = r.removeFromBottom(18);
    lockBtn.setBounds(row.removeFromRight(20));
    row.removeFromRight(3);
    nextBtn.setBounds(row.removeFromRight(20));
    row.removeFromRight(2);
    prevBtn.setBounds(row.removeFromRight(20));
    refresh();
}

void PadView::refresh()
{
    lockBtn.setToggleState(proc.locked[(size_t) index].load(), juce::dontSendNotification);
    wave.clear();
    auto s = proc.getPadSample(index);
    auto r = getLocalBounds().reduced(6).withTrimmedTop(30).withTrimmedBottom(24).toFloat();
    if (s && s->frames() > 0 && r.getWidth() > 4)
    {
        const int cols = (int) r.getWidth();
        const int frames = s->frames();
        const int show = juce::jmin(frames, (int) (s->sampleRate * 1.5)); // first 1.5 s
        wave.startNewSubPath(r.getX(), r.getCentreY());
        std::vector<float> peaks((size_t) cols);
        for (int c = 0; c < cols; ++c)
        {
            const int a = (int) ((juce::int64) c * show / cols), b = juce::jmax(a + 1, (int) ((juce::int64) (c + 1) * show / cols));
            float pk = 0;
            for (int k = a; k < b && k < frames; ++k) pk = juce::jmax(pk, std::fabs(s->left[(size_t) k]));
            peaks[(size_t) c] = pk;
        }
        for (int c = 0; c < cols; ++c) wave.lineTo(r.getX() + c, r.getCentreY() - peaks[(size_t) c] * r.getHeight() * 0.5f);
        for (int c = cols - 1; c >= 0; --c) wave.lineTo(r.getX() + c, r.getCentreY() + peaks[(size_t) c] * r.getHeight() * 0.5f);
        wave.closeSubPath();
    }
    repaint();
}

void PadView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    const auto col = colours::pad(index);
    const auto src = proc.getPadSource(index);
    g.setColour(colours::panelHi.interpolatedWith(col, 0.08f + activity * 0.35f));
    g.fillRoundedRectangle(r, 6.0f);
    g.setColour(dropHover ? colours::text : (selected ? col : colours::outline));
    g.drawRoundedRectangle(r, 6.0f, selected || dropHover ? 2.0f : 1.0f);

    g.setColour(col);
    g.setFont(juce::FontOptions(13.0f, juce::Font::bold));
    g.drawText(juce::String(index + 1), juce::Rectangle<float>(r.getX() + 8, r.getY() + 4, 18, 16), juce::Justification::centredLeft);
    g.setColour(colours::category(src.category));
    g.fillEllipse(r.getRight() - 14, r.getY() + 8, 7, 7);
    g.setColour(src.missing ? juce::Colours::orangered : colours::text);
    g.setFont(juce::FontOptions(11.5f));
    const juce::String nm = src.type == PadSource::Type::Empty ? juce::String("(empty)") : (src.missing ? "Missing: " + src.name : src.name);
    g.drawFittedText(nm, juce::Rectangle<int>((int) r.getX() + 24, (int) r.getY() + 4, (int) r.getWidth() - 42, 16), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour(colours::dim);
    g.setFont(juce::FontOptions(10.5f));
    g.drawText(src.type == PadSource::Type::Gen ? juce::String("generated ") + categoryName(src.category) : juce::String(categoryName(src.category)),
               juce::Rectangle<float>(r.getX() + 8, r.getY() + 18, r.getWidth() - 16, 12), juce::Justification::centredLeft);
    g.setColour(col.withAlpha(0.75f));
    g.fillPath(wave);
    if (proc.locked[(size_t) index].load())
    {
        g.setColour(colours::dim);
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText("LOCKED", juce::Rectangle<float>(r.getX() + 6, r.getBottom() - 21, 50, 16), juce::Justification::centredLeft);
    }
}

void PadView::mouseDown(const juce::MouseEvent& e)
{
    dragOut = false;
    const float vel = juce::jlimit(0.3f, 1.0f, 1.0f - (float) e.y / (float) getHeight() * 0.6f);
    proc.triggerPad(index, vel);
    if (onSelect) onSelect(index);
}

void PadView::mouseDrag(const juce::MouseEvent& e)
{
    if (dragOut || e.getDistanceFromDragStart() < 8 || proc.getPadSample(index) == nullptr) return;
    dragOut = true;
    // Render the pad (with its tune, decay, filter...) to a WAV and hand it to the OS drag, so it can land in Live.
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Sample Map");
    dir.createDirectory();
    const auto src = proc.getPadSource(index);
    auto f = dir.getChildFile(juce::File::createLegalFileName(juce::String(index + 1) + " " + src.name) + ".wav");
    if (proc.renderPadToFile(index, f).existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this);
}

void PadView::mouseUp(const juce::MouseEvent&) { dragOut = false; }

bool PadView::isInterestedInDragSource(const SourceDetails& d) { return d.description.toString().startsWith("lib:"); }

void PadView::itemDropped(const SourceDetails& d)
{
    dropHover = false;
    const auto path = d.description.toString().fromFirstOccurrenceOf("lib:", false, false);
    if (proc.setPadFile(index, juce::File(path))) proc.triggerPad(index);
    if (onSelect) onSelect(index);
    refresh();
}

bool PadView::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (auto& f : files) if (Library::isAudioFile(juce::File(f))) return true;
    return false;
}

void PadView::filesDropped(const juce::StringArray& files, int, int)
{
    dropHover = false;
    for (auto& f : files)
        if (Library::isAudioFile(juce::File(f)))
        {
            if (proc.setPadFile(index, juce::File(f))) proc.triggerPad(index);
            else if (onMessage) onMessage(index, "Couldn't read " + juce::File(f).getFileName());
            break;
        }
    if (onSelect) onSelect(index);
    refresh();
}

// ---------------------------------------------------------------- step grid

StepGrid::StepGrid(SampleMapProcessor& p) : proc(p)
{
    setTooltip("Click a step to add or remove a hit. Drag up or down on a step to change its velocity. Click a lane name to select that pad.");
}

juce::Rectangle<float> StepGrid::cellRect(int lane, int step) const
{
    const int len = juce::jlimit(1, kMaxSteps, proc.pattern.length.load());
    auto r = getLocalBounds().toFloat().withTrimmedLeft((float) labelWidth);
    const float w = r.getWidth() / len, h = r.getHeight() / kNumPads;
    return { r.getX() + step * w, r.getY() + lane * h, w, h };
}

bool StepGrid::cellAt(juce::Point<float> p, int& lane, int& step) const
{
    const int len = juce::jlimit(1, kMaxSteps, proc.pattern.length.load());
    auto r = getLocalBounds().toFloat().withTrimmedLeft((float) labelWidth);
    if (! r.contains(p)) return false;
    step = juce::jlimit(0, len - 1, (int) ((p.x - r.getX()) / (r.getWidth() / len)));
    lane = juce::jlimit(0, kNumPads - 1, (int) ((p.y - r.getY()) / (r.getHeight() / kNumPads)));
    return true;
}

void StepGrid::paint(juce::Graphics& g)
{
    const int len = juce::jlimit(1, kMaxSteps, proc.pattern.length.load());
    g.setColour(colours::panel);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.0f);
    for (int lane = 0; lane < kNumPads; ++lane)
    {
        auto label = juce::Rectangle<float>(6, cellRect(lane, 0).getY(), (float) labelWidth - 10, cellRect(lane, 0).getHeight());
        const auto src = proc.getPadSource(lane);
        const bool muted = proc.apvts.getRawParameterValue(SampleMapProcessor::padParamId(lane, "mute"))->load() > 0.5f;
        g.setColour(colours::pad(lane).withAlpha(muted ? 0.35f : 1.0f));
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText(juce::String(lane + 1), label.removeFromLeft(14), juce::Justification::centredLeft);
        g.setColour(muted ? colours::dim : colours::text);
        g.setFont(juce::FontOptions(11.0f));
        g.drawFittedText(src.type == PadSource::Type::Empty ? juce::String("-") : src.name, label.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        for (int s = 0; s < len; ++s)
        {
            auto c = cellRect(lane, s).reduced(1.5f);
            const int v = proc.pattern.vel[lane][s].load();
            const bool beat = (s % 4) == 0;
            g.setColour(beat ? colours::panelHi.brighter(0.06f) : colours::panelHi);
            g.fillRoundedRectangle(c, 2.5f);
            if (v > 0)
            {
                const float a = 0.35f + 0.65f * v / 127.0f;
                g.setColour(colours::pad(lane).withAlpha(muted ? a * 0.35f : a));
                g.fillRoundedRectangle(c, 2.5f);
            }
            if (s == playStep)
            {
                g.setColour(colours::text.withAlpha(0.35f));
                g.drawRoundedRectangle(c, 2.5f, 1.2f);
            }
        }
    }
}

void StepGrid::mouseDown(const juce::MouseEvent& e)
{
    downPos = e.position;
    painted.clear();
    velDrag = false;
    int lane, step;
    if (e.position.x < labelWidth)
    {
        const int l = juce::jlimit(0, kNumPads - 1, (int) (e.position.y / (getHeight() / (float) kNumPads)));
        if (onLaneClicked) onLaneClicked(l);
        proc.triggerPad(l);
        dragLane = -1;
        return;
    }
    if (! cellAt(e.position, lane, step)) { dragLane = -1; return; }
    dragLane = lane; dragStep = step;
    const int v = proc.pattern.vel[lane][step].load();
    dragStartVel = v;
    if (e.mods.isPopupMenu()) { proc.pattern.vel[lane][step].store(0); paintOn = false; }
    else
    {
        paintOn = v == 0;
        if (paintOn) { proc.pattern.vel[lane][step].store(100); proc.triggerPad(lane, 100 / 127.0f); }
    }
    painted.push_back({ lane, step });
    ++proc.stateVersion;
    repaint();
}

void StepGrid::mouseDrag(const juce::MouseEvent& e)
{
    if (dragLane < 0) return;
    const float dy = downPos.y - e.position.y, dx = std::fabs(e.position.x - downPos.x);
    if (! velDrag && std::fabs(dy) > 6 && dx < 6 && ! e.mods.isPopupMenu())
        velDrag = true;
    if (velDrag)
    {
        const int base = dragStartVel > 0 ? dragStartVel : 100;
        const int v = juce::jlimit(1, 127, base + (int) (dy * 1.5f));
        proc.pattern.vel[dragLane][dragStep].store((uint8_t) v);
        repaint();
        return;
    }
    // Paint along a lane.
    int lane, step;
    if (cellAt(e.position, lane, step) && lane == dragLane)
    {
        for (auto& pr : painted) if (pr.second == step) return;
        painted.push_back({ lane, step });
        proc.pattern.vel[lane][step].store(paintOn ? (uint8_t) 100 : (uint8_t) 0);
        repaint();
    }
}

void StepGrid::mouseUp(const juce::MouseEvent&)
{
    // A plain click on a lit step (no drag) turns it off.
    if (dragLane >= 0 && ! velDrag && ! paintOn && painted.size() == 1 && dragStartVel > 0)
        proc.pattern.vel[dragLane][dragStep].store(0);
    dragLane = -1;
    ++proc.stateVersion;
    repaint();
}
} // namespace sm::ui
