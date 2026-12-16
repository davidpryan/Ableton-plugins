#include "StackGrid.h"

using namespace stackroll;

StackGrid::StackGrid (StackRollProcessor& p) : processor (p), pattern (p.getPatternCopy())
{
    lastLen = gridTicks();
    startTimerHz (30);
}

int StackGrid::numTracks() const { return *processor.apvts.getRawParameterValue ("tracks") > 0.5f ? 4 : 3; }
int StackGrid::gridTicks() const { return StackRollProcessor::gridTicksFromChoice ((int) *processor.apvts.getRawParameterValue ("grid")); }

juce::Colour StackGrid::laneColour (int t)
{
    static const juce::uint32 c[] = { 0xff4cc9f0, 0xfff7b267, 0xff90be6d, 0xfff25f5c };
    return juce::Colour (c[juce::jlimit (0, 3, t)]);
}
const char* StackGrid::laneName (int t)
{
    static const char* const n[] = { "LEAD", "CHORDS", "BASS", "DRUMS" };
    return n[juce::jlimit (0, 3, t)];
}

int StackGrid::rowAt (int lane, float y) const
{
    const float top = (float) kRulerH + laneH() * (float) lane;
    return juce::jlimit (0, kRows - 1, (int) ((y - top) / (laneH() / (float) kRows)));
}

juce::Rectangle<float> StackGrid::noteRect (const Note& n) const
{
    const float rh = laneH() / (float) kRows;
    const int row = kRows - 1 - (n.pitch - processor.getLaneBase (n.track));
    const float y = (float) kRulerH + laneH() * (float) n.track + (float) row * rh;
    return { (float) n.start * pxPerTick(), y, (float) n.len * pxPerTick(), rh };
}

bool StackGrid::laneAudible (int t) const
{
    bool anySolo = false;
    for (int i = 0; i < numTracks(); ++i) anySolo |= *processor.apvts.getRawParameterValue ("solo" + juce::String (i + 1)) > 0.5f;
    const bool solo = *processor.apvts.getRawParameterValue ("solo" + juce::String (t + 1)) > 0.5f;
    const bool mute = *processor.apvts.getRawParameterValue ("mute" + juce::String (t + 1)) > 0.5f;
    return anySolo ? solo : ! mute;
}

void StackGrid::timerCallback()
{
    pattern = processor.getPatternCopy();
    const double ph = processor.playheadPpq.load();
    playhead = ph < 0 ? -1.0 : std::fmod (ph, pattern.bars * 4.0);
    repaint();
}

static bool isBlackKey (int pitch) { const int pc = pitch % 12; return pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; }

void StackGrid::paint (juce::Graphics& g)
{
    const int tracks = numTracks();
    const float lh = laneH(), rh = lh / (float) kRows, ppt = pxPerTick();
    const float W = (float) getWidth(), H = (float) getHeight();
    const int L = pattern.lengthTicks(), grid = gridTicks();

    g.fillAll (juce::Colour (0xff12151b));

    // lanes: backgrounds + pitch rows
    for (int t = 0; t < tracks; ++t)
    {
        const float top = (float) kRulerH + lh * (float) t;
        const auto col = laneColour (t);
        g.setColour (col.withAlpha (0.05f));
        g.fillRect (0.f, top, W, lh);
        const int base = processor.getLaneBase (t);
        for (int r = 0; r < kRows; ++r)
        {
            const int pitch = base + (kRows - 1 - r);
            const float y = top + (float) r * rh;
            if (isBlackKey (pitch)) { g.setColour (juce::Colours::black.withAlpha (0.28f)); g.fillRect (0.f, y, W, rh); }
            g.setColour (juce::Colours::white.withAlpha (pitch % 12 == 0 ? 0.20f : 0.06f));
            g.drawHorizontalLine ((int) y, 0.f, W);
            if (pitch % 12 == 0 || r == 0 || r == kRows - 1)
            {
                g.setColour (juce::Colours::white.withAlpha (0.38f)); g.setFont (10.0f);
                g.drawText (juce::MidiMessage::getMidiNoteName (pitch, true, true, 4), 3, (int) y, 34, (int) rh, juce::Justification::centredLeft);
            }
        }
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawHorizontalLine ((int) (top + lh) - 1, 0.f, W);
    }

    // hover column: a band through every lane at the snapped position under the mouse
    if (hoverLane >= 0 && mode == Mode::None)
    {
        const float x = (float) hoverTick * ppt;
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRect (x, (float) kRulerH, (float) grid * ppt, H - kRulerH);
    }

    // vertical grid lines run through all lanes
    for (int tick = 0; tick <= L; tick += (grid < 6 ? grid : 3))
    {
        const float x = (float) tick * ppt;
        const bool bar = tick % kTicksPerBar == 0, beat = tick % kTicksPerQuarter == 0, onGrid = tick % grid == 0;
        if (! onGrid && ! beat) continue;
        g.setColour (juce::Colours::white.withAlpha (bar ? 0.55f : beat ? 0.26f : 0.09f));
        g.drawVerticalLine ((int) x, (float) kRulerH, H);
    }

    // ruler
    g.setColour (juce::Colour (0xff1b2029)); g.fillRect (0.f, 0.f, W, (float) kRulerH);
    g.setFont (11.0f);
    for (int b = 0; b < pattern.bars; ++b)
    {
        const float x = (float) (b * kTicksPerBar) * ppt;
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawText (juce::String (b + 1), (int) x + 4, 0, 40, kRulerH / 2, juce::Justification::centredLeft);
        for (int q = 0; q < 4; ++q)
        {
            const float qx = x + (float) (q * kTicksPerQuarter) * ppt;
            g.setColour (juce::Colours::white.withAlpha (q == 0 ? 0.7f : 0.35f));
            g.drawVerticalLine ((int) qx, (float) kRulerH * (q == 0 ? 0.1f : 0.5f), (float) kRulerH);
        }
    }
    if (hoverLane >= 0)
    {
        const int bar = hoverTick / kTicksPerBar + 1, beat = (hoverTick % kTicksPerBar) / kTicksPerQuarter + 1, sub = hoverTick % kTicksPerQuarter;
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawText (juce::String (bar) + "." + juce::String (beat) + "." + juce::String (sub * 4 / 6 + 1) + "  " + juce::MidiMessage::getMidiNoteName (hoverPitch, true, true, 4),
                    (int) W - 150, 0, 146, kRulerH, juce::Justification::centredRight);
    }

    // notes
    const Note* focus = nullptr;
    if (mode != Mode::None) focus = &active; else if (hoverOnNote) focus = &hoverNote;
    for (const auto& n : pattern.notes)
    {
        if (n.track >= tracks) continue;
        auto r = noteRect (n).reduced (0.5f, 1.0f);
        const bool audible = laneAudible (n.track);
        const bool together = focus != nullptr && ! (n == *focus) && n.track != focus->track
                              && n.start < focus->start + focus->len && focus->start < n.start + n.len;
        g.setColour (laneColour (n.track).withAlpha (audible ? 0.92f : 0.30f));
        g.fillRoundedRectangle (r, 2.f);
        g.setColour (juce::Colours::white.withAlpha (together ? 1.0f : 0.25f));
        g.drawRoundedRectangle (r, 2.f, together ? 2.0f : 1.0f);
    }

    // guides through every lane for the note being touched
    if (focus != nullptr)
    {
        const float x0 = (float) focus->start * ppt, x1 = (float) (focus->start + focus->len) * ppt;
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawVerticalLine ((int) x0, (float) kRulerH, H);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawVerticalLine ((int) x1, (float) kRulerH, H);
        g.setColour (laneColour (focus->track).withAlpha (0.10f));
        g.fillRect (x0, (float) kRulerH, x1 - x0, H - kRulerH);
    }

    if (playhead >= 0.0)
    {
        const float x = (float) (playhead * kTicksPerQuarter) * ppt;
        g.setColour (juce::Colour (0xffffe066)); g.drawVerticalLine ((int) x, 0.f, H);
        g.fillRect (x - 3.f, 0.f, 7.f, 4.f);
    }
}

void StackGrid::replaceNote (const Note& from, const Note& to)
{
    processor.editPattern ([&] (Pattern& p)
    {
        auto it = std::find (p.notes.begin(), p.notes.end(), from);
        if (it != p.notes.end()) p.notes.erase (it);
        p.addNote (to);
    });
    pattern = processor.getPatternCopy();
}

void StackGrid::mouseMove (const juce::MouseEvent& e)
{
    if ((float) e.y < (float) kRulerH) { hoverLane = -1; repaint(); return; }
    hoverLane = laneAt ((float) e.y);
    const int grid = gridTicks();
    const int raw = tickAt ((float) e.x);
    hoverTick = raw / grid * grid;
    hoverPitch = pitchAt (hoverLane, (float) e.y);
    const int idx = pattern.findNote (hoverLane, hoverPitch, raw);
    hoverOnNote = idx >= 0;
    if (hoverOnNote) hoverNote = pattern.notes[(size_t) idx];
    repaint();
}

void StackGrid::mouseDown (const juce::MouseEvent& e)
{
    if ((float) e.y < (float) kRulerH) return;
    pattern = processor.getPatternCopy();
    const int lane = laneAt ((float) e.y), pitch = pitchAt (lane, (float) e.y), raw = tickAt ((float) e.x), grid = gridTicks();
    const int idx = pattern.findNote (lane, pitch, raw);

    if (e.mods.isPopupMenu() || e.mods.isAltDown())      // right-click / alt-click deletes
    {
        if (idx >= 0)
        {
            const Note n = pattern.notes[(size_t) idx];
            processor.editPattern ([&] (Pattern& p) { auto it = std::find (p.notes.begin(), p.notes.end(), n); if (it != p.notes.end()) p.notes.erase (it); });
            pattern = processor.getPatternCopy();
            hoverOnNote = false;
        }
        repaint(); return;
    }

    if (idx >= 0)
    {
        active = pattern.notes[(size_t) idx];
        const bool nearEnd = (float) e.x > noteRect (active).getRight() - 7.0f;
        mode = nearEnd ? Mode::Resize : Mode::Move;
        grabTick = raw - active.start;
        processor.auditionNote (active.track, active.pitch);
    }
    else
    {
        Note n { lane, raw / grid * grid, juce::jmax (grid, lastLen / grid * grid), pitch };
        processor.editPattern ([&] (Pattern& p) { p.addNote (n); });
        pattern = processor.getPatternCopy();
        const int i = pattern.findNote (lane, pitch, n.start);
        if (i < 0) return;
        active = pattern.notes[(size_t) i];
        mode = Mode::Resize;
        processor.auditionNote (lane, pitch);
    }
    repaint();
}

void StackGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (mode == Mode::None) return;
    const int grid = gridTicks(), L = pattern.lengthTicks();
    const int raw = tickAt ((float) e.x);
    Note n = active;
    if (mode == Mode::Resize)
    {
        n.len = juce::jlimit (grid, juce::jmax (grid, L - n.start), ((raw - n.start) / grid + 1) * grid);
        if (raw < n.start) n.len = grid;
    }
    else
    {
        n.start = juce::jlimit (0, juce::jmax (0, L - n.len), ((raw - grabTick + grid / 2) / grid) * grid);
        n.pitch = processor.getLaneBase (n.track) + (kRows - 1 - rowAt (n.track, (float) e.y));
    }
    if (n == active) return;
    if (n.pitch != active.pitch) processor.auditionNote (n.track, n.pitch);
    replaceNote (active, n);
    const int i = pattern.findNote (n.track, n.pitch, n.start);
    active = i >= 0 ? pattern.notes[(size_t) i] : n;
    repaint();
}

void StackGrid::mouseUp (const juce::MouseEvent&)
{
    if (mode != Mode::None) lastLen = active.len;
    mode = Mode::None;
    repaint();
}

void StackGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d)
{
    if ((float) e.y < (float) kRulerH) return;
    const int lane = laneAt ((float) e.y);
    const int step = d.deltaY > 0 ? 1 : d.deltaY < 0 ? -1 : 0;
    processor.setLaneBase (lane, processor.getLaneBase (lane) + step * (e.mods.isShiftDown() ? 12 : 1));
    repaint();
}
