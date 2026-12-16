#include "Visualizer.h"

namespace hrui {

using namespace juce;

//==============================================================================
void Visualizer::paint (Graphics& g)
{
    auto full = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0d1219));
    g.fillRoundedRectangle (full, 8.f);
    g.setColour (pal::line);
    g.drawRoundedRectangle (full.reduced (0.5f), 8.f, 1.f);

    auto area = full.reduced (12.f, 10.f);
    area.removeFromBottom (14.f);               // beat labels
    const int beats = jmax (1, data.settings.cycleBeats);

    // pitch lane (top) and velocity lane (bottom)
    int minP = 0, maxP = 0;
    for (auto& e : data.events) { minP = jmin (minP, e.pitchOffset); maxP = jmax (maxP, e.pitchOffset); }
    const bool hasPitch = maxP != minP;
    auto pitchLane = hasPitch ? area.removeFromTop (area.getHeight() * 0.22f) : Rectangle<float>();
    if (hasPitch) area.removeFromTop (6.f);
    auto bars = area;

    // grid
    for (int b = 0; b <= beats; ++b)
    {
        const float x = bars.getX() + bars.getWidth() * (float) b / (float) beats;
        g.setColour (pal::line.withAlpha (b % 4 == 0 ? 0.9f : 0.5f));
        g.drawVerticalLine ((int) x, full.getY() + 8.f, bars.getBottom());
        if (b < beats)
        {
            g.setColour (pal::dim);
            g.setFont (uiFont (10.f));
            g.drawText (String (b + 1), Rectangle<float> (x + 3.f, bars.getBottom() + 1.f, 24.f, 12.f), Justification::centredLeft);
        }
    }
    g.setColour (pal::line.withAlpha (0.35f));
    for (float f : { 0.25f, 0.5f, 0.75f })
        g.drawHorizontalLine ((int) (bars.getBottom() - bars.getHeight() * f), bars.getX(), bars.getRight());

    // playhead position -> index of the active event
    int activeIdx = -1;
    if (live)
        for (size_t i = 0; i < data.events.size(); ++i)
            if (data.events[i].startBeats / beats <= playhead) activeIdx = (int) i;

    const float pxPerBeat = bars.getWidth() / (float) beats;
    Path pitchPath;
    for (size_t i = 0; i < data.events.size(); ++i)
    {
        auto& e = data.events[i];
        const float x = bars.getX() + (float) e.startBeats * pxPerBeat;
        const float w = jmax (2.f, (float) e.lengthBeats * pxPerBeat * 0.9f);
        const float h = bars.getHeight() * (float) e.velocity / 127.f;
        Rectangle<float> r (x, bars.getBottom() - h, jmin (w, 14.f), h);
        const float vv = (float) e.velocity / 127.f;
        const bool isActive = (int) i == activeIdx;
        auto col = pal::teal.interpolatedWith (pal::pink, jlimit (0.f, 1.f, (float) std::abs (e.pitchOffset) / 12.f));
        ColourGradient grad (col.withAlpha (0.95f), r.getX(), r.getY(), col.withAlpha (0.3f), r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, 1.5f);
        if (isActive)
        {
            g.setColour (Colours::white.withAlpha (0.35f + 0.6f * flash));
            g.drawRoundedRectangle (r.expanded (1.f), 2.f, 1.2f + 1.5f * flash);
        }
        if (vv > 0.9f) { g.setColour (Colours::white.withAlpha (0.6f)); g.fillRect (r.withHeight (2.f)); }

        if (hasPitch)
        {
            const float py = pitchLane.getBottom() - pitchLane.getHeight() * (float) (e.pitchOffset - minP) / (float) (maxP - minP);
            g.setColour (col);
            g.fillEllipse (x - 2.5f, py - 2.5f, 5.f, 5.f);
            if (pitchPath.isEmpty()) pitchPath.startNewSubPath (x, py); else pitchPath.lineTo (x, py);
        }
    }
    if (hasPitch)
    {
        g.setColour (pal::pink.withAlpha (0.35f));
        g.strokePath (pitchPath, PathStrokeType (1.f));
        g.setColour (pal::dim);
        g.setFont (uiFont (9.5f));
        g.drawText ("PITCH " + String (minP) + ".." + String (maxP) + " st", pitchLane.removeFromTop (11.f), Justification::topRight);
    }

    if (data.events.empty())
    {
        g.setColour (pal::dim);
        g.setFont (uiFont (14.f));
        g.drawText ("No hits - raise Probability or Density", full, Justification::centred);
    }

    // playhead
    if (live)
    {
        const float x = bars.getX() + bars.getWidth() * jlimit (0.f, 1.f, playhead);
        g.setColour (pal::pink.withAlpha (0.25f + 0.4f * flash));
        g.fillRect (x - 3.f, full.getY() + 6.f, 6.f, bars.getBottom() - full.getY() - 6.f);
        g.setColour (pal::pink);
        g.drawVerticalLine ((int) x, full.getY() + 6.f, bars.getBottom());
    }
    g.setColour (pal::dim);
    g.setFont (uiFont (10.5f, true));
    g.drawText (String (data.events.size()) + " hits / " + String (beats) + (beats == 1 ? " beat" : " beats"),
                full.reduced (10.f, 4.f), Justification::bottomRight);
}

//==============================================================================
void CurvePreview::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0d1219));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (pal::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
    auto a = r.reduced (6.f);
    if (data.events.size() < 1) return;
    const double len = jmax (1, data.settings.cycleBeats);
    float lo = 0.f, hi = 127.f;
    if (mode == Pitch)
    {
        lo = -1.f; hi = 1.f;
        for (auto& e : data.events) { lo = jmin (lo, (float) e.pitchOffset); hi = jmax (hi, (float) e.pitchOffset); }
    }
    Path p;
    bool first = true;
    for (auto& e : data.events)
    {
        const float v = mode == Velocity ? (float) e.velocity : (float) e.pitchOffset;
        const float x = a.getX() + a.getWidth() * (float) (e.startBeats / len);
        const float y = a.getBottom() - a.getHeight() * (v - lo) / (hi - lo);
        if (first) p.startNewSubPath (x, y); else p.lineTo (x, y);
        first = false;
        g.setColour (colour);
        g.fillEllipse (x - 1.5f, y - 1.5f, 3.f, 3.f);
    }
    g.setColour (colour.withAlpha (0.4f));
    g.strokePath (p, PathStrokeType (1.f));
}

//==============================================================================
StepGrid::StepGrid (AudioProcessorValueTreeState& apvts)
{
    for (int i = 0; i < N; ++i)
    {
        pOn[(size_t) i]  = apvts.getParameter ("gOn"  + String (i));
        pVel[(size_t) i] = apvts.getParameter ("gVel" + String (i));
        pRat[(size_t) i] = apvts.getParameter ("gRat" + String (i));
        on[(size_t) i]   = apvts.getRawParameterValue ("gOn"  + String (i));
        vel_[(size_t) i] = apvts.getRawParameterValue ("gVel" + String (i));
        rat_[(size_t) i] = apvts.getRawParameterValue ("gRat" + String (i));
        jassert (pOn[(size_t) i] && pVel[(size_t) i] && pRat[(size_t) i]);
    }
}

StepGrid::~StepGrid() { closeGestures(); }

int StepGrid::colAt (int x) const
{
    return jlimit (0, N - 1, (int) ((float) x / ((float) getWidth() / (float) N)));
}

void StepGrid::setReal (RangedAudioParameter* p, float v, bool open)
{
    if (p == nullptr) return;
    if (open && openGestures.insert (p).second) p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void StepGrid::closeGestures()
{
    for (auto* p : openGestures) p->endChangeGesture();
    openGestures.clear();
}

void StepGrid::mouseDown (const MouseEvent& e)
{
    downCol = colAt (e.x);
    downPos = e.getPosition();
    const bool inRatchetRow = e.y >= barsHeight();
    if (inRatchetRow)
    {
        mode = Mode::None;
        auto* p = pRat[(size_t) downCol];
        const int cur = rat (downCol);
        const int next = e.mods.isPopupMenu() ? (cur <= 1 ? 6 : cur - 1) : (cur >= 6 ? 1 : cur + 1);
        if (p) { p->beginChangeGesture(); setReal (p, (float) next, false); p->endChangeGesture(); }
    }
    else if (e.mods.isPopupMenu() || e.mods.isShiftDown())
    {
        mode = Mode::Ratchet;
        mouseDrag (e);
    }
    else
        mode = Mode::Pending;
    repaint();
}

void StepGrid::mouseDrag (const MouseEvent& e)
{
    const int col = colAt (e.x);
    const float h = (float) barsHeight();
    const float t = 1.f - jlimit (0.f, 1.f, (float) e.y / h);
    if (mode == Mode::Pending)
    {
        if (e.getDistanceFromDragStart() < 4 && col == downCol) return;
        mode = Mode::Velocity;
    }
    if (mode == Mode::Velocity)
    {
        if (! isOn (col)) setReal (pOn[(size_t) col], 1.f, true);
        setReal (pVel[(size_t) col], jmax (0.02f, t), true);
    }
    else if (mode == Mode::Ratchet)
    {
        setReal (pRat[(size_t) col], (float) jlimit (1, 6, 1 + (int) std::floor (t * 6.f)), true);
    }
    repaint();
}

void StepGrid::mouseUp (const MouseEvent&)
{
    if (mode == Mode::Pending && downCol >= 0)
    {
        auto* p = pOn[(size_t) downCol];
        if (p) { p->beginChangeGesture(); setReal (p, isOn (downCol) ? 0.f : 1.f, false); p->endChangeGesture(); }
    }
    closeGestures();
    mode = Mode::None;
    repaint();
}

void StepGrid::paint (Graphics& g)
{
    auto full = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0d1219));
    g.fillRoundedRectangle (full, 8.f);
    g.setColour (pal::line);
    g.drawRoundedRectangle (full.reduced (0.5f), 8.f, 1.f);
    const float cw = full.getWidth() / (float) N;
    const float bh = (float) barsHeight();
    for (int i = 0; i < N; ++i)
    {
        auto cell = Rectangle<float> ((float) i * cw, 0.f, cw, bh).reduced (3.f, 5.f);
        auto bar = cell;
        const bool o = isOn (i);
        if (i % 4 == 0) { g.setColour (pal::line.withAlpha (0.35f)); g.fillRoundedRectangle (cell.expanded (2.f, 3.f), 3.f); }
        g.setColour (pal::panelHi);
        g.fillRoundedRectangle (cell, 3.f);
        if (o)
        {
            auto vb = bar.withTrimmedTop (bar.getHeight() * (1.f - vel (i)));
            const int rr = rat (i);
            ColourGradient grad (pal::teal, vb.getX(), vb.getY(), pal::teal.darker (0.6f), vb.getX(), vb.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (vb, 3.f);
            g.setColour (pal::bg.withAlpha (0.7f));
            for (int k = 1; k < rr; ++k)
                g.fillRect (vb.getX(), vb.getY() + vb.getHeight() * (float) k / (float) rr - 0.5f, vb.getWidth(), 1.f);
        }
        else
        {
            g.setColour (pal::line);
            g.drawRoundedRectangle (cell, 3.f, 1.f);
        }
        if (i == playStep) { g.setColour (pal::pink.withAlpha (0.8f)); g.drawRoundedRectangle (cell.expanded (1.f), 3.f, 1.5f); }
        // ratchet row
        auto rr = Rectangle<float> ((float) i * cw, bh, cw, (float) getHeight() - bh).reduced (3.f, 3.f);
        const int rv = rat (i);
        g.setColour (rv > 1 && o ? pal::pink : pal::panelHi);
        g.fillRoundedRectangle (rr, 3.f);
        g.setColour (rv > 1 && o ? pal::bg : pal::dim);
        g.setFont (uiFont (10.5f, true));
        g.drawText (rv > 1 ? "x" + String (rv) : String::fromUTF8 ("\xc2\xb7"), rr.toNearestInt(), Justification::centred);
    }
}

//==============================================================================
void DragPad::mouseDrag (const MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6) return;
    started = true;
    auto f = makeFile();
    if (f.existsAsFile())
        DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

void DragPad::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.f);
    ColourGradient grad (pal::pink.withAlpha (over ? 0.45f : 0.3f), r.getX(), r.getY(),
                         pal::teal.withAlpha (over ? 0.4f : 0.22f), r.getRight(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 9.f);
    g.setColour (pal::pink.withAlpha (0.9f));
    const float dashes[] = { 6.f, 4.f };
    Path outline; outline.addRoundedRectangle (r.reduced (1.f), 9.f);
    Path dashed;
    PathStrokeType (1.5f).createDashedStroke (dashed, outline, dashes, 2);
    g.fillPath (dashed);

    // mini piano-roll glyph from the cached cycle
    auto glyph = r.reduced (14.f, 10.f).removeFromBottom (r.getHeight() * 0.38f);
    const double len = jmax (1, data.settings.cycleBeats);
    g.setColour (pal::text.withAlpha (0.55f));
    for (auto& e : data.events)
    {
        const float x = glyph.getX() + glyph.getWidth() * (float) (e.startBeats / len);
        const float h = glyph.getHeight() * (float) e.velocity / 127.f;
        g.fillRect (x, glyph.getBottom() - h, 1.5f, h);
    }
    g.setColour (pal::text);
    g.setFont (uiFont (17.f, true));
    g.drawText ("DRAG MIDI", r.withTrimmedBottom (r.getHeight() * 0.45f).withTrimmedTop (6.f), Justification::centred);
    g.setColour (pal::text.withAlpha (0.75f));
    g.setFont (uiFont (10.5f));
    g.drawText ("drag onto a MIDI track or clip slot", r.withTrimmedTop (r.getHeight() * 0.32f).withHeight (14.f), Justification::centred);
}

} // namespace hrui
