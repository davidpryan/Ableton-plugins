#include "StepGrid.h"

using namespace juce;

namespace glui {

StepGridView::StepGridView (GrooveLabProcessor& p) : proc (p), bank (p.getBank())
{
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void StepGridView::setSelectedLane (int l)
{
    selectedLane = jlimit (0, gl::kLanes - 1, l);
    if (onLaneSelected) onLaneSelected (selectedLane);
    repaint();
}

void StepGridView::refresh()
{
    bool changed = false;
    if (bankSeen != proc.bankVersion.load()) { bank = proc.getBank(); bankSeen = proc.bankVersion.load(); changed = true; }
    int maxLen = jmax (4, roundToInt (proc.apvts.getRawParameterValue (ids::steps)->load()));
    for (int l = 0; l < gl::kLanes; ++l)
    {
        auto& i = info[(size_t) l];
        auto val = [&] (const char* s) { return proc.apvts.getRawParameterValue (GrooveLabProcessor::laneId (l, s))->load(); };
        LaneInfo n;
        n.mute = val (ids::sMute) > 0.5f; n.solo = val (ids::sSolo) > 0.5f; n.lock = val (ids::sLock) > 0.5f;
        n.len = roundToInt (val (ids::sLen)); n.rot = roundToInt (val (ids::sRot));
        maxLen = jmax (maxLen, n.len);
        const float h = proc.laneHit[(size_t) l].load();
        if (n.mute != i.mute || n.solo != i.solo || n.lock != i.lock || n.len != i.len || n.rot != i.rot) changed = true;
        if (std::abs (h - hits[(size_t) l]) > 0.02f) changed = true;
        hits[(size_t) l] = h;
        i = n;
    }
    maxLen = jlimit (4, gl::kMaxSteps, maxLen);
    if (maxLen != shown) { shown = maxLen; changed = true; }
    const auto ps = proc.gridStep.load();
    if (ps != playStep) { playStep = ps; changed = true; }
    if (changed) repaint();
}

Rectangle<float> StepGridView::cellRect (int lane, int i) const
{
    const float cw = cellW(), rh = rowH();
    return Rectangle<float> ((float) headerW + (float) i * cw, (float) rulerH + (float) lane * rh, cw, rh).reduced (1.5f);
}

bool StepGridView::hit (Point<int> p, int& lane, int& step) const
{
    if (p.x < headerW || p.y < rulerH) return false;
    step = (int) ((float) (p.x - headerW) / cellW());
    lane = (int) ((float) (p.y - rulerH) / rowH());
    return step >= 0 && step < shown && lane >= 0 && lane < gl::kLanes;
}

float StepGridView::layerValue (const gl::Step& s) const
{
    return layer == Velocity ? (float) s.vel : (layer == Probability ? (float) s.prob : (float) s.ratchet);
}

void StepGridView::setLayerValue (gl::Step& s, float v) const
{
    if (layer == Velocity) s.vel = (uint8_t) jlimit (1, 127, roundToInt (v));
    else if (layer == Probability) s.prob = (uint8_t) jlimit (5, 100, roundToInt (v));
    else s.ratchet = (uint8_t) jlimit (1, 4, roundToInt (v));
}

void StepGridView::turnOn (gl::Step& s) const { s.vel = 100; s.prob = 100; s.ratchet = 1; }

void StepGridView::toggleParam (int lane, const char* suffix)
{
    if (auto* p = proc.apvts.getParameter (GrooveLabProcessor::laneId (lane, suffix)))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.f : 1.f);
        p->endChangeGesture();
    }
}

//==============================================================================
void StepGridView::paint (Graphics& g)
{
    const float cw = cellW(), rh = rowH();
    g.setFont (uiFont (10.f, true));
    for (int i = 0; i < shown; ++i)       // ruler
    {
        g.setColour (i % 4 == 0 ? pal::text : pal::dim);
        if (i % 4 == 0) g.drawText (String (i / 4 + 1), (int) ((float) headerW + (float) i * cw), 0, (int) cw * 2, rulerH - 2, Justification::centredLeft);
        else g.fillEllipse ((float) headerW + ((float) i + 0.5f) * cw - 1.5f, (float) rulerH * 0.5f - 1.5f, 3.f, 3.f);
    }

    const int sl = slot();
    for (int lane = 0; lane < gl::kLanes; ++lane)
    {
        const auto col = laneColours[lane];
        const auto& li = info[(size_t) lane];
        const bool audible = ! li.mute;
        const float rowY = (float) rulerH + (float) lane * rh;

        // header
        auto hdr = Rectangle<float> (0.f, rowY, (float) headerW - 4.f, rh).reduced (1.5f);
        g.setColour (lane == selectedLane ? pal::panelHi : pal::panel);
        g.fillRoundedRectangle (hdr, 5.f);
        if (lane == selectedLane) { g.setColour (col.withAlpha (0.7f)); g.drawRoundedRectangle (hdr.reduced (0.5f), 5.f, 1.f); }
        const float flash = hits[(size_t) lane];
        g.setColour (col.withAlpha (0.25f + 0.75f * flash));
        g.fillEllipse (hdr.getX() + 7.f, hdr.getCentreY() - 4.f, 8.f, 8.f);
        g.setColour (audible ? pal::text : pal::dim);
        g.setFont (uiFont (12.f, true));
        g.drawText (gl::laneName (lane), (int) hdr.getX() + 20, (int) hdr.getY(), 50, (int) hdr.getHeight(), Justification::centredLeft);
        const char* labels[3] = { "M", "S", "L" };
        const bool states[3] = { li.mute, li.solo, li.lock };
        const Colour onCols[3] = { pal::pink, pal::teal, Colour (0xffffb454) };
        for (int b = 0; b < 3; ++b)
        {
            auto br = Rectangle<float> (hdr.getX() + 70.f + (float) b * 19.f, hdr.getCentreY() - 8.f, 17.f, 16.f);
            g.setColour (states[b] ? onCols[b] : pal::bg);
            g.fillRoundedRectangle (br, 3.f);
            g.setColour (states[b] ? pal::bg : pal::dim);
            g.setFont (uiFont (10.f, true));
            g.drawText (labels[b], br, Justification::centred);
        }
        auto dr = Rectangle<float> (hdr.getRight() - 22.f, hdr.getCentreY() - 8.f, 17.f, 16.f);   // dice
        g.setColour (pal::bg); g.fillRoundedRectangle (dr, 3.f);
        g.setColour (pal::dim);
        g.drawRoundedRectangle (dr.reduced (1.f), 3.f, 1.f);
        for (auto pt : { Point<float> (0.3f, 0.3f), Point<float> (0.7f, 0.7f), Point<float> (0.5f, 0.5f) })
            g.fillEllipse (dr.getX() + pt.x * dr.getWidth() - 1.3f, dr.getY() + pt.y * dr.getHeight() - 1.3f, 2.6f, 2.6f);

        // cells
        for (int i = 0; i < shown; ++i)
        {
            auto r = cellRect (lane, i);
            const bool inLane = i < li.len;
            g.setColour ((i / 4) % 2 == 0 ? pal::panel : pal::panel.brighter (0.05f));
            if (! inLane) g.setColour (pal::bg.brighter (0.02f));
            g.fillRoundedRectangle (r, 3.f);
            const auto& st = bank.p[(size_t) sl].s[(size_t) lane][(size_t) i];
            if (st.vel > 0 && inLane)
            {
                const float alpha = (audible ? 1.f : 0.35f) * (0.4f + 0.6f * (float) st.prob / 100.f);
                g.setColour (col.withAlpha (0.18f * alpha));
                g.fillRoundedRectangle (r, 3.f);
                float frac = layer == Velocity ? (float) st.vel / 127.f : (layer == Probability ? (float) st.prob / 100.f : (float) st.ratchet / 4.f);
                auto bar = r.withTrimmedTop (r.getHeight() * (1.f - jlimit (0.08f, 1.f, frac)));
                g.setColour (col.withAlpha (alpha));
                g.fillRoundedRectangle (bar, 3.f);
                if (layer != Ratchet && st.ratchet > 1)
                {
                    g.setColour (pal::bg.withAlpha (0.75f));
                    const float sw = r.getWidth() / (float) st.ratchet;
                    for (int k = 1; k < st.ratchet; ++k) g.fillRect (r.getX() + sw * (float) k - 0.5f, r.getY(), 1.f, r.getHeight());
                }
                if (layer == Ratchet)
                {
                    g.setColour (pal::bg.withAlpha (0.8f));
                    for (int k = 1; k < 4; ++k) g.fillRect (r.getX(), r.getBottom() - r.getHeight() * (float) k / 4.f, r.getWidth(), 1.f);
                }
                if (layer != Probability && st.prob < 100)
                {
                    g.setColour (pal::text.withAlpha (0.8f));
                    g.fillRect (r.getX() + 2.f, r.getY() + 1.5f, r.getWidth() * (float) st.prob / 100.f - 4.f, 2.f);
                }
            }
            if (playStep >= 0 && inLane)
            {
                const int len = li.len;
                const int idx = (int) ((((playStep + li.rot) % len) + len) % len);
                if (idx == i) { g.setColour (Colours::white.withAlpha (0.85f)); g.drawRoundedRectangle (r.reduced (0.5f), 3.f, 1.4f); }
            }
            if (lane == hoverLane && i == hoverStep) { g.setColour (Colours::white.withAlpha (0.12f)); g.fillRoundedRectangle (r, 3.f); }
        }
    }
}

//==============================================================================
void StepGridView::mouseMove (const MouseEvent& e)
{
    int l, s;
    const bool h = hit (e.getPosition(), l, s);
    const int nl = h ? l : -1, ns = h ? s : -1;
    if (nl != hoverLane || ns != hoverStep) { hoverLane = nl; hoverStep = ns; repaint(); }
}

void StepGridView::mouseDown (const MouseEvent& e)
{
    int lane, step;
    if (e.x < headerW && e.y >= rulerH)
    {
        lane = jlimit (0, gl::kLanes - 1, (int) ((float) (e.y - rulerH) / rowH()));
        setSelectedLane (lane);
        const float x = (float) e.x - 1.5f;
        if (x >= 70.f && x < 70.f + 57.f) { toggleParam (lane, x < 89.f ? ids::sMute : (x < 108.f ? ids::sSolo : ids::sLock)); }
        else if (x >= (float) headerW - 4.f - 24.f) proc.actionRandomizeLane (slot(), lane);
        return;
    }
    if (! hit (e.getPosition(), lane, step)) return;
    setSelectedLane (lane);
    bank = proc.getBank();
    if (e.mods.isPopupMenu()) { showMenu (lane, step); return; }
    proc.undo.beginNewTransaction ("Edit pattern");
    dragLane = lane; dragStep = lastPaintStep = step;
    auto& st = stepAt (lane, step);
    dragWasOn = st.vel > 0;
    dragStartValue = layerValue (st);
    dragMode = DragMode::Undecided;
    if (e.mods.isShiftDown() && dragWasOn)       // shift-click cycles the ratchet count
    {
        st.ratchet = (uint8_t) (st.ratchet % 4 + 1);
        commit(); dragMode = DragMode::None;
    }
}

void StepGridView::mouseDrag (const MouseEvent& e)
{
    if (dragMode == DragMode::None || e.mods.isPopupMenu()) return;
    if (dragMode == DragMode::Undecided)
    {
        const int dx = std::abs (e.getDistanceFromDragStartX()), dy = std::abs (e.getDistanceFromDragStartY());
        if (dy > 4 && dy > dx && dragWasOn) dragMode = DragMode::Value;
        else if (dx > 4) dragMode = DragMode::Paint;
        else return;
    }
    if (dragMode == DragMode::Value)
    {
        const float scale = layer == Velocity ? 1.1f : (layer == Probability ? 0.8f : 1.f / 16.f);
        setLayerValue (stepAt (dragLane, dragStep), dragStartValue - (float) e.getDistanceFromDragStartY() * scale);
        commit();
    }
    else
    {
        int l, s;
        if (hit (e.getPosition().withY (rulerH + (int) (((float) dragLane + 0.5f) * rowH())), l, s) && s != lastPaintStep)
        {
            const int from = jmin (lastPaintStep, s), to = jmax (lastPaintStep, s);
            for (int i = from; i <= to; ++i)
            {
                auto& st = stepAt (dragLane, i);
                if (dragWasOn) st = gl::Step {}; else if (st.vel == 0) turnOn (st);
            }
            // the first cell of a paint stroke also takes the new state
            auto& first = stepAt (dragLane, dragStep);
            if (dragWasOn) first = gl::Step {}; else if (first.vel == 0) turnOn (first);
            lastPaintStep = s;
            commit();
        }
    }
}

void StepGridView::mouseUp (const MouseEvent& e)
{
    if (dragMode == DragMode::Undecided && ! e.mods.isPopupMenu() && dragLane >= 0)
    {
        auto& st = stepAt (dragLane, dragStep);
        if (dragWasOn) st = gl::Step {}; else turnOn (st);
        commit();
    }
    dragMode = DragMode::None;
}

void StepGridView::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    if (hoverLane < 0 || hoverStep < 0) return;
    bank = proc.getBank();
    auto& st = stepAt (hoverLane, hoverStep);
    if (st.vel == 0) return;
    const float step = layer == Velocity ? 5.f : (layer == Probability ? 5.f : 1.f);
    setLayerValue (st, layerValue (st) + (w.deltaY > 0 ? step : -step));
    commit();
}

void StepGridView::showMenu (int lane, int step)
{
    PopupMenu m;
    m.addSectionHeader (String (gl::laneName (lane)) + " - step " + String (step + 1));
    m.addItem (1, "Clear step");
    PopupMenu rat, prob, vel;
    for (int r = 1; r <= 4; ++r) rat.addItem (10 + r, String (r) + (r == 1 ? " hit" : " hits (ratchet)"));
    const int probs[5] = { 100, 75, 50, 25, 10 };
    for (int i = 0; i < 5; ++i) prob.addItem (20 + i, String (probs[i]) + "%");
    vel.addItem (30, "Soft (50)"); vel.addItem (31, "Medium (90)"); vel.addItem (32, "Hard (120)");
    m.addSubMenu ("Ratchet", rat); m.addSubMenu ("Probability", prob); m.addSubMenu ("Velocity", vel);
    m.addSeparator();
    m.addItem (40, "Clear whole lane");
    m.addItem (41, "Fill lane with every 2nd step");
    m.addItem (42, "Fill lane with every 4th step");
    m.showMenuAsync (PopupMenu::Options(), [this, lane, step, safe = SafePointer<StepGridView> (this)] (int r)
    {
        if (safe == nullptr || r == 0) return;
        proc.undo.beginNewTransaction ("Edit pattern");
        bank = proc.getBank();
        auto& st = stepAt (lane, step);
        const int pv[5] = { 100, 75, 50, 25, 10 };
        if (r == 1) st = gl::Step {};
        else if (r >= 11 && r <= 14) { if (st.vel == 0) turnOn (st); st.ratchet = (uint8_t) (r - 10); }
        else if (r >= 20 && r <= 24) { if (st.vel == 0) turnOn (st); st.prob = (uint8_t) pv[r - 20]; }
        else if (r >= 30 && r <= 32) { if (st.vel == 0) turnOn (st); st.vel = (uint8_t) (r == 30 ? 50 : (r == 31 ? 90 : 120)); }
        else if (r == 40) bank.p[(size_t) slot()].s[(size_t) lane].fill (gl::Step {});
        else if (r == 41 || r == 42)
            for (int i = 0; i < gl::kMaxSteps; ++i)
            {
                auto& s2 = stepAt (lane, i);
                s2 = gl::Step {};
                if (i < info[(size_t) lane].len && i % (r == 41 ? 2 : 4) == 0) turnOn (s2);
            }
        commit();
    });
}

} // namespace glui
