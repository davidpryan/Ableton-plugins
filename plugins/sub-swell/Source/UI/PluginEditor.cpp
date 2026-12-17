#include "PluginEditor.h"
#include <map>

using namespace juce;
using namespace ssui;

namespace
{
String noteText (float n)
{
    if (n < 0.f) return "--";
    const int v = jlimit (0, 127, roundToInt (n));
    return MidiMessage::getMidiNoteName (v, true, true, 3) + "  " + String (MidiMessage::getMidiNoteInHertz (v), 1) + " Hz";
}

class Caption : public Component
{
public:
    explicit Caption (const String& t) : text (t) { setInterceptsMouseClicks (false, false); }
    void paint (Graphics& g) override
    {
        g.setColour (pal::dim);
        g.setFont (uiFont (10.f, true));
        if (wrap) g.drawFittedText (text, getLocalBounds(), Justification::topLeft, 5, 1.f);
        else g.drawText (text.toUpperCase(), getLocalBounds(), Justification::centredLeft, true);
    }
    String text;
    bool wrap = false;
};

//==============================================================================
// Pitch-envelope and amp-envelope pictures, drawn from the live parameter values.
class EnvView : public Component
{
public:
    enum Kind { Pitch, Amp };
    EnvView (AudioProcessorValueTreeState& a, Kind k) : apvts (a), kind (k) {}
    float v (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (pal::panelHi);
        g.fillRoundedRectangle (r, 5.f);
        auto a = r.reduced (6.f, 8.f);
        g.setColour (pal::line);
        for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) i / 4.f), a.getX(), a.getRight());
        Path p;
        if (kind == Pitch)
        {
            const float amt = v (ids::pitchAmt), time = v (ids::pitchTime), curve = v (ids::pitchCurve);
            const float k = 2.f + curve * 10.f, norm = 1.f / (1.f - std::exp (-k)), end = std::exp (-k);
            const float tMax = 500.f;
            const int N = 120;
            for (int i = 0; i <= N; ++i)
            {
                const float ms = tMax * (float) i / (float) N;
                const float t = ms / jmax (2.f, time);
                const float s = amt * (t >= 1.f ? 0.f : (std::exp (-k * t) - end) * norm);
                const float x = a.getX() + a.getWidth() * (float) i / (float) N;
                const float y = a.getBottom() - a.getHeight() * (0.1f + 0.85f * (s / 48.f));
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (pal::amber);
        }
        else
        {
            const float at = v (ids::attack), dc = v (ids::decay), su = v (ids::sustain), re = v (ids::release);
            const float holdMs = 300.f;
            const float total = holdMs + re * 1.2f + 60.f;
            const int N = 160;
            const float dCoef = std::exp (-4.6f / jmax (1.f, dc)), rCoef = std::exp (-4.6f / jmax (1.f, re));
            float env = 0.f;
            bool released = false;
            int ms = 0;
            for (int i = 0; i <= N; ++i)
            {
                const int target = (int) (total * (float) i / (float) N);
                for (; ms < target; ++ms)
                {
                    if (! released && (float) ms >= holdMs) released = true;
                    if (released) env *= rCoef;
                    else if ((float) ms < at) env = jmin (1.f, env + 1.f / jmax (1.f, at));
                    else env = su + (env - su) * dCoef;
                }
                const float x = a.getX() + a.getWidth() * (float) i / (float) N;
                const float y = a.getBottom() - a.getHeight() * (0.05f + 0.9f * env);
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (pal::violet);
        }
        g.strokePath (p, PathStrokeType (2.f, PathStrokeType::curved));
        Path fill (p);
        fill.lineTo (a.getRight(), a.getBottom());
        fill.lineTo (a.getX(), a.getBottom());
        fill.closeSubPath();
        g.setOpacity (0.15f);
        g.fillPath (fill);
        g.setColour (pal::dim);
        g.setFont (uiFont (9.5f, true));
        g.drawText (kind == Pitch ? "PITCH (0 - 500 ms)" : "LEVEL (note held 300 ms)", r.reduced (8.f, 3.f), Justification::topLeft);
    }
private:
    AudioProcessorValueTreeState& apvts;
    Kind kind;
};

//==============================================================================
class ScopeView : public Component
{
public:
    explicit ScopeView (ss::SubEngine& e) : engine (e) {}
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (pal::panelHi);
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (pal::line);
        g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + 4.f, r.getRight() - 4.f);
        Path p;
        const int w = engine.scopeWrite.load();
        const auto a = r.reduced (6.f, 6.f);
        for (int i = 0; i < ss::kScope; ++i)
        {
            const float s = engine.scope[(size_t) ((w + i) % ss::kScope)].load();
            const float x = a.getX() + a.getWidth() * (float) i / (float) (ss::kScope - 1);
            const float y = a.getCentreY() - s * a.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (pal::violet);
        g.strokePath (p, PathStrokeType (1.5f));
    }
private:
    ss::SubEngine& engine;
};

//==============================================================================
// Duck curve editor: shows how the volume dips and recovers; drag the handles to draw your own shape.
class DuckView : public Component, public SettableTooltipClient
{
public:
    explicit DuckView (SubSwellProcessor& p) : proc (p) { setMouseCursor (MouseCursor::UpDownResizeCursor); }
    float depth() const { return jlimit (0.f, 1.f, proc.apvts.getRawParameterValue (ids::duckDepth)->load()); }
    bool active() const { return roundToInt (proc.apvts.getRawParameterValue (ids::duckTrig)->load()) != 0; }
    Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (10.f, 10.f); }
    float xOf (int i) const { auto a = area(); return a.getX() + a.getWidth() * (float) i / (float) (ss::kCurvePoints - 1); }
    float yOfGain (float duckAmount) const { auto a = area(); return a.getY() + a.getHeight() * (duckAmount * depth()); }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (pal::panelHi);
        g.fillRoundedRectangle (r, 5.f);
        auto a = area();
        g.setColour (pal::line);
        for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (a.getY() + a.getHeight() * (float) i / 4.f), a.getX(), a.getRight());
        for (int i = 1; i < 4; ++i) g.drawVerticalLine ((int) (a.getX() + a.getWidth() * (float) i / 4.f), a.getY(), a.getBottom());

        float pts[ss::kCurvePoints], table[ss::kDuckTable];
        proc.getCurvePoints (pts);
        ss::buildDuckTable (pts, table);
        Path p;
        const float alpha = active() ? 1.f : 0.4f;
        for (int i = 0; i < ss::kDuckTable; ++i)
        {
            const float x = a.getX() + a.getWidth() * (float) i / (float) (ss::kDuckTable - 1);
            const float y = yOfGain (table[i]);   // top = full volume, bottom = fully ducked
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        Path fill (p);
        fill.lineTo (a.getRight(), a.getY());
        fill.lineTo (a.getX(), a.getY());
        fill.closeSubPath();
        g.setColour (pal::violet.withAlpha (0.2f * alpha));
        g.fillPath (fill);
        g.setColour (pal::violet.withAlpha (alpha));
        g.strokePath (p, PathStrokeType (2.f, PathStrokeType::curved));
        for (int i = 0; i < ss::kCurvePoints - 1; ++i)
        {
            g.setColour ((i == dragged ? pal::amber : pal::text).withAlpha (alpha));
            g.fillEllipse (xOf (i) - 4.f, yOfGain (pts[i]) - 4.f, 8.f, 8.f);
        }
        const float pos = proc.engine.duckPos.load();
        if (active() && pos < 1.f)
        {
            const float x = a.getX() + a.getWidth() * pos;
            g.setColour (pal::amber);
            g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
            const float gain = proc.engine.duckGainOut.load();
            g.fillEllipse (x - 3.f, a.getY() + a.getHeight() * (1.f - gain) - 3.f, 6.f, 6.f);
        }
        g.setColour (pal::dim);
        g.setFont (uiFont (9.5f, true));
        g.drawText ("VOLUME AFTER EACH TRIGGER  (drag the dots to draw a custom shape)", r.reduced (8.f, 2.f), Justification::bottomLeft);
        g.drawText ("100%", r.reduced (8.f, 2.f), Justification::topRight);
    }

    void mouseDown (const MouseEvent& e) override
    {
        dragged = nearest (e.position);
        if (dragged >= 0) { proc.undo.beginNewTransaction ("Draw duck curve"); applyDrag (e.position); }
    }
    void mouseDrag (const MouseEvent& e) override { if (dragged >= 0) applyDrag (e.position); }
    void mouseUp (const MouseEvent&) override { dragged = -1; repaint(); }
    void mouseDoubleClick (const MouseEvent&) override { proc.setShape (ss::Pump); }
private:
    int nearest (Point<float> pt) const
    {
        float pts[ss::kCurvePoints];
        proc.getCurvePoints (pts);
        int best = -1;
        float bestD = 28.f;
        for (int i = 0; i < ss::kCurvePoints - 1; ++i)
        {
            const float d = std::hypot (xOf (i) - pt.x, yOfGain (pts[i]) - pt.y) ;
            const float dx = std::fabs (xOf (i) - pt.x);
            if (d < bestD || dx < 14.f) { if (best < 0 || dx < std::fabs (xOf (best) - pt.x)) best = i; bestD = jmin (bestD, d); }
        }
        return best;
    }
    void applyDrag (Point<float> pt)
    {
        auto a = area();
        const float d = jmax (0.05f, depth());
        const float v = jlimit (0.f, 1.f, (pt.y - a.getY()) / (a.getHeight() * d));
        proc.setCustomPoint (dragged, v);
        repaint();
    }
    SubSwellProcessor& proc;
    int dragged = -1;
};

// 16 on/off cells for the ducking pattern
class StepRow : public Component, public SettableTooltipClient
{
public:
    explicit StepRow (SubSwellProcessor& p) : proc (p) {}
    int count() const { return roundToInt (proc.apvts.getRawParameterValue (ids::duckSteps)->load()); }
    bool isOn (int i) const { return proc.apvts.getRawParameterValue (SubSwellProcessor::stepId (i))->load() > 0.5f; }
    Rectangle<float> cell (int i) const
    {
        const float w = (float) getWidth() / 16.f;
        return Rectangle<float> ((float) i * w, 0.f, w, (float) getHeight()).reduced (2.f, 1.f);
    }
    void paint (Graphics& g) override
    {
        const int n = count();
        const bool run = proc.hostPlaying.load();
        for (int i = 0; i < 16; ++i)
        {
            auto c = cell (i);
            const bool in = i < n, on = isOn (i);
            g.setColour (on && in ? pal::violet : pal::panelHi);
            g.fillRoundedRectangle (c, 3.f);
            g.setColour (in ? (on ? pal::violet : pal::line) : pal::line.withAlpha (0.4f));
            g.drawRoundedRectangle (c, 3.f, 1.f);
            if (in && i % 4 == 0)
            {
                g.setColour (on ? pal::bg : pal::dim);
                g.fillRect (c.getX() + 3.f, c.getBottom() - 4.f, 3.f, 2.f);
            }
        }
        juce::ignoreUnused (run);
    }
    void mouseDown (const MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        if (i < 0) return;
        paintValue = ! isOn (i);
        proc.undo.beginNewTransaction ("Duck steps");
        set (i, paintValue);
    }
    void mouseDrag (const MouseEvent& e) override { const int i = indexAt (e.position); if (i >= 0) set (i, paintValue); }
private:
    int indexAt (Point<float> p) const { const int i = (int) (p.x / ((float) getWidth() / 16.f)); return (i >= 0 && i < 16 && p.y >= 0 && p.y <= (float) getHeight()) ? i : -1; }
    void set (int i, bool on)
    {
        if (auto* prm = proc.apvts.getParameter (SubSwellProcessor::stepId (i)))
        {
            if (isOn (i) == on) return;
            prm->beginChangeGesture(); prm->setValueNotifyingHost (on ? 1.f : 0.f); prm->endChangeGesture();
            repaint();
        }
    }
    SubSwellProcessor& proc;
    bool paintValue = true;
};

// The glide sequencer: per step an on cell, a note bar (semitones from the root), a slide cell and an accent cell.
class SeqGrid : public Component, public SettableTooltipClient
{
public:
    explicit SeqGrid (SubSwellProcessor& p) : proc (p) {}
    float val (const String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    int count() const { return roundToInt (val (ids::seqSteps)); }
    bool flag (const char* prefix, int i) const { return val (SubSwellProcessor::seqId (prefix, i)) > 0.5f; }
    int note (int i) const { return roundToInt (val (SubSwellProcessor::seqId (ids::seqNotePrefix, i))); }

    static constexpr int gutter = 54, rowH = 20, minNote = -24, maxNote = 24;
    float colW() const { return (float) (getWidth() - gutter) / 16.f; }
    Rectangle<float> col (int i) const { return { (float) gutter + (float) i * colW(), 0.f, colW(), (float) getHeight() }; }
    Rectangle<float> onRow (int i) const { return col (i).withHeight ((float) rowH).reduced (2.f, 1.f); }
    Rectangle<float> slideRow (int i) const { return col (i).withTop ((float) (getHeight() - 2 * rowH)).withHeight ((float) rowH).reduced (2.f, 1.f); }
    Rectangle<float> accRow (int i) const { return col (i).withTop ((float) (getHeight() - rowH)).withHeight ((float) rowH).reduced (2.f, 1.f); }
    Rectangle<float> noteArea() const { return Rectangle<float> ((float) gutter, (float) (rowH + 4), (float) getWidth() - (float) gutter, (float) (getHeight() - 3 * rowH - 10)); }
    float noteY (int n) const
    {
        auto a = noteArea();
        return a.getBottom() - a.getHeight() * ((float) (n - minNote) + 0.5f) / (float) (maxNote - minNote + 1);
    }

    void paint (Graphics& g) override
    {
        const int n = count();
        const int playing = proc.engine.seqPlayStep.load();
        auto area = noteArea();
        g.setColour (pal::panelHi);
        g.fillRoundedRectangle (area.expanded (0.f, 2.f), 4.f);
        // octave guides
        g.setFont (uiFont (9.f, true));
        for (int o = minNote; o <= maxNote; o += 12)
        {
            const float y = noteY (o);
            g.setColour (o == 0 ? pal::line.brighter (0.4f) : pal::line);
            g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
            g.setColour (pal::dim);
            g.drawText (o == 0 ? "root" : (o > 0 ? "+" : "") + String (o), 4, (int) y - 6, gutter - 8, 12, Justification::centredRight);
        }
        g.setColour (pal::dim);
        g.setFont (uiFont (9.f, true));
        g.drawText ("ON", 4, 2, gutter - 8, rowH - 2, Justification::centredRight);
        g.drawText ("SLIDE", 4, getHeight() - 2 * rowH, gutter - 8, rowH, Justification::centredRight);
        g.drawText ("ACCENT", 4, getHeight() - rowH, gutter - 8, rowH, Justification::centredRight);

        int prev = -1;                      // last played step (slides glide in from it, across rests, wrapping round the loop)
        for (int i = jmin (n, 16) - 1; i >= 0 && n > 1; --i)
            if (flag (ids::seqOnPrefix, i)) { prev = i; break; }
        for (int i = 0; i < 16; ++i)
        {
            const bool in = i < n, on = flag (ids::seqOnPrefix, i);
            const float a = in ? 1.f : 0.3f;
            if (i == playing && in)
            {
                g.setColour (pal::amber.withAlpha (0.14f));
                g.fillRect (col (i).withTop (0.f));
            }
            // on / slide / accent cells
            auto cell = [&] (Rectangle<float> r, bool lit, Colour c)
            {
                g.setColour (lit && in ? c : pal::panelHi);
                g.fillRoundedRectangle (r, 3.f);
                g.setColour ((lit && in ? c : pal::line).withMultipliedAlpha (a));
                g.drawRoundedRectangle (r, 3.f, 1.f);
            };
            cell (onRow (i), on, pal::violet);
            cell (slideRow (i), flag (ids::seqSlidePrefix, i), pal::amber);
            cell (accRow (i), flag (ids::seqAccPrefix, i), Colour (0xffff5c7a));

            if (on)
            {
                const float y = noteY (note (i));
                auto c = col (i);
                const bool slide = flag (ids::seqSlidePrefix, i) && prev >= 0 && prev != i;
                if (slide)
                {
                    g.setColour (pal::amber.withMultipliedAlpha (a));
                    g.drawLine (col (prev).getCentreX(), noteY (note (prev)), c.getCentreX(), y, 2.4f);
                }
                const bool acc = flag (ids::seqAccPrefix, i);
                g.setColour ((acc ? Colour (0xffff5c7a) : pal::violet).withMultipliedAlpha (a));
                g.fillRoundedRectangle (Rectangle<float> (c.getX() + 4.f, y - 3.f, c.getWidth() - 8.f, 6.f), 2.f);
                g.setColour (pal::text.withMultipliedAlpha (a));
                g.setFont (uiFont (9.f, true));
                const int nn = note (i);
                g.drawText ((nn > 0 ? "+" : "") + String (nn), c.toNearestInt().withY ((int) y - 17).withHeight (12), Justification::centred);
                prev = i;
            }
        }
    }

    void mouseDown (const MouseEvent& e) override
    {
        proc.undo.beginNewTransaction ("Glide sequencer");
        dragKind = None;
        const int i = indexAt (e.position);
        if (i < 0) return;
        if (e.y < rowH + 2) { dragKind = OnRow;    paintValue = ! flag (ids::seqOnPrefix, i); }
        else if (e.y >= getHeight() - rowH) { dragKind = AccRow;   paintValue = ! flag (ids::seqAccPrefix, i); }
        else if (e.y >= getHeight() - 2 * rowH) { dragKind = SlideRow; paintValue = ! flag (ids::seqSlidePrefix, i); }
        else dragKind = Notes;
        apply (e.position);
    }
    void mouseDrag (const MouseEvent& e) override { if (dragKind != None) apply (e.position); }
    void mouseDoubleClick (const MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        if (i >= 0 && dragKind == Notes) setInt (SubSwellProcessor::seqId (ids::seqNotePrefix, i), 0);
    }

private:
    enum Kind { None, OnRow, SlideRow, AccRow, Notes };
    int indexAt (Point<float> p) const
    {
        const int i = (int) ((p.x - (float) gutter) / colW());
        return (p.x >= (float) gutter && i >= 0 && i < 16) ? i : -1;
    }
    void apply (Point<float> p)
    {
        const int i = indexAt (p);
        if (i < 0) return;
        switch (dragKind)
        {
            case OnRow:    setBool (SubSwellProcessor::seqId (ids::seqOnPrefix, i), paintValue); break;
            case SlideRow: setBool (SubSwellProcessor::seqId (ids::seqSlidePrefix, i), paintValue); break;
            case AccRow:   setBool (SubSwellProcessor::seqId (ids::seqAccPrefix, i), paintValue); break;
            case Notes:
            {
                auto a = noteArea();
                const float f = jlimit (0.f, 1.f, (a.getBottom() - p.y) / a.getHeight());
                const int nn = jlimit (minNote, maxNote, minNote + (int) std::floor (f * (float) (maxNote - minNote + 1)));
                setInt (SubSwellProcessor::seqId (ids::seqNotePrefix, i), nn);
                setBool (SubSwellProcessor::seqId (ids::seqOnPrefix, i), true);
                break;
            }
            case None: break;
        }
        repaint();
    }
    void setBool (const String& id, bool v) { setRaw (id, v ? 1.f : 0.f); }
    void setInt (const String& id, int v) { setRaw (id, (float) v); }
    void setRaw (const String& id, float v)
    {
        if (auto* prm = proc.apvts.getParameter (id))
        {
            if (std::abs (val (id) - v) < 0.01f) return;
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture();
        }
    }
    SubSwellProcessor& proc;
    Kind dragKind = None;
    bool paintValue = true;
};

PropertiesFile::Options hintOptions()
{
    PropertiesFile::Options o;
    o.applicationName = "SubSwell";
    o.filenameSuffix = ".settings";
    o.folderName = "SubSwell";
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat = PropertiesFile::storeAsXML;
    return o;
}
} // namespace

//==============================================================================
class SubSwellEditor::Content : public Component, private Timer
{
public:
    explicit Content (SubSwellProcessor& p)
        : proc (p), apvts (p.apvts),
          waveBtns (apvts, ids::wave, { "Sine", "Triangle", "Saw", "Square", "Warm" }, 5, {}, pal::violet),
          transpose (apvts, ids::transpose, "Transpose"), fine (apvts, ids::fine, "Fine"),
          glide (apvts, ids::glide, "Glide time"), bend (apvts, ids::bendRange, "Bend range"),
          glideModeBtns (apvts, ids::glideMode, { "Glide off", "Legato", "Always" }, 3, {}, pal::amber),
          legatoTgl (apvts, ids::legatoEnv, "Legato envelope", pal::amber), phaseTgl (apvts, ids::phaseReset, "Phase reset", pal::amber),
          pitchView (apvts, EnvView::Pitch), ampView (apvts, EnvView::Amp),
          punch (apvts, ids::pitchAmt, "Punch", {}, pal::amber), punchTime (apvts, ids::pitchTime, "Time", {}, pal::amber),
          punchCurve (apvts, ids::pitchCurve, "Curve", {}, pal::amber),
          attack (apvts, ids::attack, "Attack"), decay (apvts, ids::decay, "Decay"), sustain (apvts, ids::sustain, "Sustain"),
          release (apvts, ids::release, "Release"),
          level (apvts, ids::level, "Level", {}, pal::amber), velLevel (apvts, ids::velLevel, "Vel>Level"),
          velPunch (apvts, ids::velPunch, "Vel>Punch"),
          driveTypeBtns (apvts, ids::driveType, { "Soft", "Tube", "Fold", "Hard" }, 4, {}, pal::amber),
          click (apvts, ids::click, "Click"), clickTone (apvts, ids::clickTone, "Click tone"), harm (apvts, ids::harm, "Harmonics"),
          drive (apvts, ids::drive, "Drive", {}, pal::amber), driveMix (apvts, ids::driveMix, "Drive mix", {}, pal::amber),
          tone (apvts, ids::tone, "Tone"), subCut (apvts, ids::hpf, "Sub cut"),
          scope (p.engine),
          trigBtns (apvts, ids::duckTrig, { "Off", "Host beat", "MIDI" }, 3, {}, pal::violet),
          gridBtns (apvts, ids::duckGrid, { "1/16", "1/8", "1/4", "1/2", "1 bar" }, 5, {}, pal::violet),
          duckDepth (apvts, ids::duckDepth, "Depth", {}, pal::violet), duckSteps (apvts, ids::duckSteps, "Steps", {}, pal::violet),
          duckLen (apvts, ids::duckLen, "Length", {}, pal::violet), duckAttack (apvts, ids::duckAttack, "Attack", {}, pal::violet),
          midiCh (apvts, ids::duckMidiCh, "Channel", {}, pal::amber), midiNote (apvts, ids::duckMidiNote, "Note", {}, pal::amber),
          previewTgl (apvts, ids::duckPreview, "Run while stopped", pal::violet),
          shapeBtns (apvts, ids::duckShape, { "Pump", "Linear", "Pluck", "Swell", "Gate", "S-Curve", "Custom" }, 7, {}, pal::violet),
          duckView (p), stepRow (p),
          secOsc ("Oscillator", pal::violet), secPunch ("Punch (pitch envelope)", pal::amber), secAmp ("Amp envelope", pal::violet),
          secOut ("Output", pal::amber), secChar ("Character", pal::amber), secDuck ("Ducker", pal::violet),
          capDuckInfo (""),
          seqOnTgl (apvts, ids::seqOn, "Glide sequencer on", pal::amber), seqPreviewTgl (apvts, ids::seqPreview, "Run while stopped", pal::amber),
          seqGridBtns (apvts, ids::seqGrid, { "1/32", "1/16", "1/8", "1/16T", "1/8T" }, 5, {}, pal::amber),
          seqSteps (apvts, ids::seqSteps, "Steps", {}, pal::amber), seqGate (apvts, ids::seqGate, "Gate", {}, pal::amber),
          seqSlide (apvts, ids::seqSlide, "Slide time", {}, pal::amber), seqAccent (apvts, ids::seqAccent, "Accent", {}, pal::amber),
          seqGrid (p), secSeq ("808 glide sequencer", pal::amber), capSeqInfo ("")
    {
        setWantsKeyboardFocus (false);
        addMouseListener (this, true);
        for (auto* c : std::initializer_list<Component*> { &secOsc, &secPunch, &secAmp, &secOut, &secChar, &secDuck, &helpBar })
            addAndMakeVisible (c);
        addChildComponent (secSeq);
        capSeqInfo.wrap = true;
        buildSections();
        buildSeqSection();
        buildTopBar();
        applyHelpTexts();
        capDuckInfo.wrap = true;

        propsFile = std::make_unique<PropertiesFile> (hintOptions().getDefaultFile(), hintOptions());
        hintVisible = ! propsFile->getBoolValue ("hintDismissed", false);
        hintClose.setButtonText ("Got it");
        hintClose.onClick = [this]
        {
            hintVisible = false;
            propsFile->setValue ("hintDismissed", true);
            propsFile->saveIfNeeded();
            resized();
        };
        addChildComponent (hintClose);
        helpBar.setHelp ({}, defaultHelp());
        refresh();
        startTimerHz (30);
    }

    ~Content() override { stopTimer(); }

    void setSeqPage (bool show)
    {
        seqPage = show;
        seqPageBtn.setButtonText (seqPage ? "< SYNTH" : "GLIDE SEQ");
        resized();
    }

    bool handleKey (const KeyPress& k)
    {
        const auto m = k.getModifiers();
        const juce_wchar c = k.getTextCharacter();
        if (c == '[') { proc.presets.prev(); refresh(); return true; }
        if (c == ']') { proc.presets.next(); refresh(); return true; }
        if (m.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z'))
        {
            if (m.isShiftDown()) proc.undo.redo(); else proc.undo.undo();
            return true;
        }
        if (m.isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { proc.undo.redo(); return true; }
        return false;
    }

    void paint (Graphics& g) override
    {
        g.fillAll (pal::bg);
        ColourGradient glow (pal::violet.withAlpha (0.10f), 0.f, 0.f, Colours::transparentBlack, 420.f, 200.f, true);
        g.setGradientFill (glow);
        g.fillRect (0, 0, getWidth(), 120);
        ColourGradient glow2 (pal::amber.withAlpha (0.07f), (float) getWidth(), 0.f, Colours::transparentBlack, (float) getWidth() - 400.f, 200.f, true);
        g.setGradientFill (glow2);
        g.fillRect (0, 0, getWidth(), 120);

        g.setColour (pal::text);
        g.setFont (uiFont (21.f, true));
        g.drawText ("SUB", 14, 6, 50, 32, Justification::centredLeft);
        g.setColour (pal::amber);
        g.drawText ("SWELL", 56, 6, 100, 32, Justification::centredLeft);
        // little swell glyph: a sine that grows
        Path w;
        for (int i = 0; i <= 24; ++i)
        {
            const float x = 130.f + (float) i * 1.1f, amp = 2.f + (float) i * 0.28f;
            const float y = 22.f - amp * std::sin ((float) i * 0.5f);
            if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
        }
        g.setColour (pal::violet);
        g.strokePath (w, PathStrokeType (1.6f));

        // played note + level meter
        g.setColour (pal::dim);
        g.setFont (uiFont (10.f, true));
        g.drawText ("NOTE", 754, 5, 90, 12, Justification::centredLeft);
        g.setColour (pal::text);
        g.setFont (uiFont (13.f, true));
        g.drawText (noteText (proc.engine.currentNote.load()), 754, 17, 130, 20, Justification::centredLeft);
        const float lv = jlimit (0.f, 1.f, proc.engine.level.load());
        auto m = Rectangle<float> (880.f, 14.f, 108.f, 10.f);
        g.setColour (pal::panelHi);
        g.fillRoundedRectangle (m, 3.f);
        g.setColour (lv > 0.9f ? pal::amber : pal::violet);
        g.fillRoundedRectangle (m.withWidth (m.getWidth() * lv), 3.f);
        g.setColour (pal::dim);
        g.setFont (uiFont (9.f, true));
        g.drawText ("OUT", 880, 26, 40, 11, Justification::centredLeft);

        if (hintVisible)
        {
            auto r = hintArea().toFloat();
            g.setColour (pal::amber.withAlpha (0.14f));
            g.fillRoundedRectangle (r, 6.f);
            g.setColour (pal::amber.withAlpha (0.6f));
            g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
            g.setColour (pal::text);
            g.setFont (uiFont (11.f));
            g.drawFittedText ("Ableton Live: load Sub Swell on a MIDI track and play it like any instrument. Ducking: Host beat follows the transport (no routing needed). "
                              "MIDI trigger: send your kick's MIDI to this track (Monitor: In) on the trigger channel and the sub dips on every kick.",
                              hintArea().reduced (10, 1).withTrimmedRight (70), Justification::centredLeft, 2, 0.9f);
        }
    }

    Rectangle<int> hintArea() const { return { 12, 560, 976, 26 }; }

    void resized() override
    {
        prevBtn.setBounds (176, 8, 28, 28);
        presetBtn.setBounds (208, 8, 190, 28);
        nextBtn.setBounds (402, 8, 28, 28);
        saveBtn.setBounds (438, 8, 50, 28);
        slotA.setBounds (498, 8, 28, 28);
        slotB.setBounds (528, 8, 28, 28);
        undoBtn.setBounds (566, 8, 40, 28);
        redoBtn.setBounds (608, 8, 40, 28);

        secOsc.setBounds (12, 48, 320, 206);
        secPunch.setBounds (340, 48, 250, 206);
        secAmp.setBounds (598, 48, 242, 206);
        secOut.setBounds (848, 48, 140, 206);
        secChar.setBounds (12, 260, 976, 104);
        secDuck.setBounds (12, 370, 976, 186);
        seqPageBtn.setBounds (660, 8, 84, 28);
        for (auto* c : std::initializer_list<Component*> { &secOsc, &secPunch, &secAmp, &secOut, &secChar, &secDuck }) c->setVisible (! seqPage);
        secSeq.setVisible (seqPage);
        secSeq.setBounds (12, 48, 976, 508);
        if (hintVisible)
        {
            hintClose.setVisible (true);
            hintClose.setBounds (hintArea().removeFromRight (64).reduced (2, 3));
            helpBar.setBounds (12, 590, 976, 44);
        }
        else
        {
            hintClose.setVisible (false);
            helpBar.setBounds (12, 566, 976, 68);
        }
        repaint();
    }

    void mouseEnter (const MouseEvent& e) override { updateHelp (e); }
    void mouseMove (const MouseEvent& e) override { updateHelp (e); }
    void mouseExit (const MouseEvent& e) override { if (e.eventComponent == this) helpBar.setHelp ({}, defaultHelp()); }

private:
    static String defaultHelp()
    {
        return "Hover any control to see what it does. Sub Swell is a mono sub / 808 instrument: Punch bends the pitch down on every note, Glide slides between overlapping notes, "
               "and the Ducker dips the volume in time with your beat so the sub gets out of the kick's way.";
    }

    void describe (Component& c, const String& name, const String& text)
    {
        help[&c] = { name, text };
        if (auto* t = dynamic_cast<SettableTooltipClient*> (&c)) t->setTooltip (name + ": " + text);
    }
    void describe (Knob& k, const String& name, const String& text)
    {
        help[&k] = { name, text };
        k.setHelp (name, text);
    }

    void updateHelp (const MouseEvent& e)
    {
        for (Component* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        {
            auto it = help.find (c);
            if (it != help.end()) { helpBar.setHelp (it->second.first, it->second.second); return; }
        }
        helpBar.setHelp ({}, defaultHelp());
    }

    void applyHelpTexts()
    {
        describe (secOsc, "Oscillator", "The tone generator. Sine is the cleanest sub; Triangle and Warm add a little upper content; Saw and Square are brighter and meant to be filtered with Tone.");
        describe (waveBtns, "Wave", "Sine: pure sub. Triangle: sub with soft odd harmonics. Saw / Square: bright, band-limited. Warm: a rounded, slightly saturated sine.");
        describe (transpose, "Transpose", "Shifts every note by whole semitones (-24 to +24). Handy for playing 808s an octave up.");
        describe (fine, "Fine tune", "Detune in cents (100 cents = 1 semitone). Use it to tune the 808 to the key of your track.");
        describe (glide, "Glide time", "How long a pitch slide takes. Overlap two notes (legato) to slide from one to the next, the classic 808 slide.");
        describe (bend, "Bend range", "How many semitones the pitch wheel moves the sound.");
        describe (glideModeBtns, "Glide mode", "Off: never slide. Legato: slide only when a new key is pressed while another is still held. Always: every note slides from the previous pitch.");
        describe (legatoTgl, "Legato envelope", "On: overlapping notes do not restart the volume or punch envelope, so a slide stays smooth. Off: every note re-triggers.");
        describe (phaseTgl, "Phase reset", "On: the wave restarts at zero on each new note, so every hit is identical and punchy. Off: the wave runs freely.");
        describe (secPunch, "Punch", "A fast pitch drop at the start of each note. It is what makes an 808 thump instead of just hum.");
        describe (punch, "Punch amount", "How many semitones the pitch starts above the note (0 to 48).");
        describe (punchTime, "Punch time", "How long the pitch drop lasts (5 to 500 ms). Short = click, long = laser.");
        describe (punchCurve, "Punch curve", "Shape of the drop. Low = even glide, high = a fast drop that lingers near the note.");
        describe (pitchView, "Punch picture", "What the pitch does in the first half second of every note.");
        describe (secAmp, "Amp envelope", "The volume shape of each note. Sustain at 0 gives the self-decaying 808 boom; turn it up for a held sub.");
        describe (attack, "Attack", "Fade-in time. Short for punch, long for a slow swell.");
        describe (decay, "Decay", "How long the sound takes to fall to the Sustain level (or to silence when Sustain is 0). This is the 808 length.");
        describe (sustain, "Sustain", "The level the note holds at while the key is down. 0 = the note dies away by itself.");
        describe (release, "Release", "How quickly the sound stops after you let go of the key.");
        describe (ampView, "Envelope picture", "The volume curve for a note held for 300 ms and then released.");
        describe (secOut, "Output", "Volume and how much key velocity affects the sound.");
        describe (level, "Level", "Output volume in dB. A soft limiter above -2 dB keeps the output from ever clipping.");
        describe (velLevel, "Velocity to level", "How much louder hard hits are. 0 = every note the same volume.");
        describe (velPunch, "Velocity to punch", "How much harder hits bend the pitch more.");
        describe (secChar, "Character", "Click, harmonics and saturation: make a pure sub heard on small speakers.");
        describe (driveTypeBtns, "Drive type", "Soft: smooth tanh. Tube: warm, even harmonics. Fold: metallic wave folding. Hard: aggressive clipping.");
        describe (click, "Click", "A very short noise burst at the start of each note for definition.");
        describe (clickTone, "Click tone", "Dark thud (low) to bright tick (high).");
        describe (harm, "Harmonics", "Adds the 2nd and 3rd harmonics of the note so the bass is audible on laptop and phone speakers that cannot reproduce deep sub.");
        describe (drive, "Drive", "Saturation amount. It is anti-aliased, so it stays clean on low notes.");
        describe (driveMix, "Drive mix", "Blend between the clean and the saturated sound.");
        describe (tone, "Tone", "Low-pass filter after the drive. Lower it to tame saw and square waves or fizzy distortion.");
        describe (subCut, "Sub cut", "High-pass filter that removes inaudible rumble below this frequency and keeps the low end tight.");
        describe (scope, "Scope", "A short history of the output waveform.");
        describe (secDuck, "Ducker", "Dips the volume on a rhythm so the sub makes room for the kick. Host beat follows the transport; MIDI trigger dips whenever a trigger note arrives.");
        describe (trigBtns, "Trigger", "Off: no ducking. Host beat: dip on the steps below, in time with the project tempo. MIDI: dip when a MIDI note arrives on the trigger channel (the notes are not played).");
        describe (gridBtns, "Step size", "How long one step of the pattern is. 1/4 = one step per beat.");
        describe (duckDepth, "Depth", "How far the volume dips. 100% goes all the way to silence.");
        describe (duckSteps, "Steps", "Pattern length in steps (1 to 16). With 1/4 steps and 4 steps the pattern is one bar.");
        describe (duckLen, "Length", "How long the volume takes to recover, in steps. Under 1 recovers quickly, 4 is a long swell back in.");
        describe (duckAttack, "Attack", "How fast the volume drops at the trigger. Very short is punchy but can click on a held note.");
        describe (midiCh, "Trigger channel", "MIDI trigger mode: notes on this channel dip the sub and are never played. Live's drum tracks use channel 10 when routed with that channel.");
        describe (midiNote, "Trigger note", "MIDI trigger mode: only this note dips the sub. Any = every note on the trigger channel.");
        describe (previewTgl, "Run while stopped", "Run the beat pattern even when the host is stopped (at the last tempo), so you can hear and edit the ducking while the transport is off.");
        describe (shapeBtns, "Curve shape", "The recovery curve. Pump: classic sidechain. Linear. Pluck: quick recovery. Swell: slow rise. Gate: stays ducked, then pops back. S-Curve. Drag the dots to make Custom.");
        describe (duckView, "Duck curve", "Top = full volume, bottom = fully ducked at the Depth setting. Drag the dots to draw your own recovery. Double-click to reset to Pump.");
        describe (stepRow, "Steps", "Click or drag to switch steps on and off. Each lit step starts a duck. Steps beyond the Steps length are inactive.");
        describe (presetBtn, "Preset", "Click to choose a preset.");
        describe (prevBtn, "Previous preset", "Shortcut: [");
        describe (nextBtn, "Next preset", "Shortcut: ]");
        describe (saveBtn, "Save preset", "Save the current sound, including a drawn duck curve, as your own preset.");
        describe (slotA, "Compare A", "Switch to snapshot A to A/B two complete settings.");
        describe (slotB, "Compare B", "Switch to snapshot B.");
        describe (undoBtn, "Undo", "Undo the last change. Shortcut: Ctrl/Cmd+Z");
        describe (redoBtn, "Redo", "Redo. Shortcut: Ctrl/Cmd+Shift+Z");
        describe (seqPageBtn, "Glide sequencer page", "Switch between the synth controls and the drill-style 808 glide sequencer.");
        describe (seqOnTgl, "Glide sequencer", "On: the pattern plays the 808 for you. Hold a key and it becomes the root; every step plays the root plus its semitone offset. Off: Sub Swell plays like a normal mono synth.");
        describe (seqGridBtns, "Step length", "How long one step lasts: 1/32, 1/16, 1/8 or the triplet versions 1/16T and 1/8T. Drill usually runs on 1/16.");
        describe (seqPreviewTgl, "Run while stopped", "Plays the pattern from the sequencer's own clock while the host is stopped, so you can audition it.");
        describe (seqSteps, "Steps", "Pattern length, 1 to 16 steps. Shorter patterns loop sooner.");
        describe (seqGate, "Gate", "How much of each step the note rings before it is released. Tied slides stay open into the next step.");
        describe (seqSlide, "Slide time", "How long the pitch takes to glide into a slide step. Long values give the signature drill 808 swoops.");
        describe (seqAccent, "Accent", "Velocity of accented steps. Other steps play at a fixed softer velocity, so accents hit harder and punchier.");
        describe (seqGrid, "Pattern", "ON row: click to switch a step on or off. Note area: click or drag up and down to set the semitone offset from the root (double-click resets it to the root). SLIDE: the step glides in from the previous note without retriggering. ACCENT: a harder hit.");
        describe (hintClose, "Dismiss", "Hide the setup tip.");
    }

    void buildSections()
    {
        auto addAll = [] (Component& parent, std::initializer_list<Component*> cs) { for (auto* c : cs) parent.addAndMakeVisible (c); };

        addAll (secOsc, { &waveBtns, &transpose, &fine, &glide, &bend, &glideModeBtns, &legatoTgl, &phaseTgl });
        secOsc.layout = [this] (Rectangle<int> r)
        {
            waveBtns.setBounds (r.removeFromTop (28).reduced (1, 1));
            r.removeFromTop (4);
            auto row = r.removeFromTop (70);
            const int w = row.getWidth() / 4;
            for (auto* k : { &transpose, &fine, &glide, &bend }) k->setBounds (row.removeFromLeft (w));
            r.removeFromTop (6);
            glideModeBtns.setBounds (r.removeFromTop (26).reduced (1, 1));
            r.removeFromTop (6);
            auto t = r.removeFromTop (24);
            legatoTgl.setBounds (t.removeFromLeft (t.getWidth() / 2));
            phaseTgl.setBounds (t);
        };

        addAll (secPunch, { &pitchView, &punch, &punchTime, &punchCurve });
        secPunch.layout = [this] (Rectangle<int> r)
        {
            pitchView.setBounds (r.removeFromTop (96));
            r.removeFromTop (6);
            const int w = r.getWidth() / 3;
            for (auto* k : { &punch, &punchTime, &punchCurve }) k->setBounds (r.removeFromLeft (w).withHeight (70));
        };

        addAll (secAmp, { &ampView, &attack, &decay, &sustain, &release });
        secAmp.layout = [this] (Rectangle<int> r)
        {
            ampView.setBounds (r.removeFromTop (96));
            r.removeFromTop (6);
            const int w = r.getWidth() / 4;
            for (auto* k : { &attack, &decay, &sustain, &release }) k->setBounds (r.removeFromLeft (w).withHeight (70));
        };

        addAll (secOut, { &level, &velLevel, &velPunch });
        secOut.layout = [this] (Rectangle<int> r)
        {
            level.setBounds (r.removeFromTop (80).reduced (16, 0));
            r.removeFromTop (6);
            auto row = r.removeFromTop (70);
            velLevel.setBounds (row.removeFromLeft (row.getWidth() / 2));
            velPunch.setBounds (row);
        };

        addAll (secChar, { &driveTypeBtns, &click, &clickTone, &harm, &drive, &driveMix, &tone, &subCut, &scope });
        secChar.layout = [this] (Rectangle<int> r)
        {
            auto left = r.removeFromLeft (164);
            driveTypeBtns.setBounds (left.removeFromTop (30).reduced (1, 2));
            left.removeFromTop (4);
            scope.setBounds (r.removeFromRight (190).reduced (0, 2));
            r.removeFromRight (6);
            // drive type buttons sit above a caption-free area; knobs take the rest
            const int w = r.getWidth() / 7;
            for (auto* k : { &click, &clickTone, &harm, &drive, &driveMix, &tone, &subCut }) k->setBounds (r.removeFromLeft (w).withHeight (72));
        };

        addAll (secDuck, { &trigBtns, &gridBtns, &duckDepth, &duckSteps, &duckLen, &duckAttack, &midiCh, &midiNote, &previewTgl,
                           &shapeBtns, &duckView, &stepRow, &capDuckInfo });
        secDuck.layout = [this] (Rectangle<int> r)
        {
            auto left = r.removeFromLeft (212);
            trigBtns.setBounds (left.removeFromTop (26).reduced (1, 1));
            left.removeFromTop (4);
            gridBtns.setBounds (left.removeFromTop (26).reduced (1, 1));
            left.removeFromTop (6);
            auto krow = left.removeFromTop (70);
            const int kw = krow.getWidth() / 3;
            for (auto* k : { &duckDepth, &duckSteps, &duckLen }) k->setBounds (krow.removeFromLeft (kw));
            left.removeFromTop (6);
            previewTgl.setBounds (left.removeFromTop (22));

            auto right = r.removeFromRight (200);
            auto rrow = right.removeFromTop (70);
            const int rw = rrow.getWidth() / 3;
            for (auto* k : { &duckAttack, &midiCh, &midiNote }) k->setBounds (rrow.removeFromLeft (rw));
            right.removeFromTop (6);
            capDuckInfo.setBounds (right);

            r.reduce (10, 0);
            duckView.setBounds (r.removeFromTop (100));
            r.removeFromTop (4);
            stepRow.setBounds (r.removeFromTop (22));
            r.removeFromTop (4);
            shapeBtns.setBounds (r.removeFromTop (26).reduced (1, 1));
        };
    }

    void buildSeqSection()
    {
        for (auto* c : std::initializer_list<Component*> { &seqOnTgl, &seqPreviewTgl, &seqGridBtns, &seqSteps, &seqGate, &seqSlide, &seqAccent, &seqGrid, &capSeqInfo })
            secSeq.addAndMakeVisible (c);
        secSeq.layout = [this] (Rectangle<int> r)
        {
            auto top = r.removeFromTop (78);
            auto left = top.removeFromLeft (250);
            seqOnTgl.setBounds (left.removeFromTop (24));
            left.removeFromTop (2);
            seqGridBtns.setBounds (left.removeFromTop (26).reduced (1, 1));
            left.removeFromTop (2);
            seqPreviewTgl.setBounds (left.removeFromTop (22));
            top.removeFromLeft (6);
            auto knobs = top.removeFromLeft (4 * 78);
            for (auto* k : { &seqSteps, &seqGate, &seqSlide, &seqAccent }) k->setBounds (knobs.removeFromLeft (78).withHeight (72));
            top.removeFromLeft (10);
            capSeqInfo.setBounds (top);
            r.removeFromTop (6);
            seqGrid.setBounds (r);
        };
    }

    void buildTopBar()
    {
        addAndMakeVisible (seqPageBtn);
        seqPageBtn.setButtonText ("GLIDE SEQ");
        seqPageBtn.setColour (TextButton::textColourOffId, pal::amber);
        seqPageBtn.onClick = [this] { seqPage = ! seqPage; seqPageBtn.setButtonText (seqPage ? "< SYNTH" : "GLIDE SEQ"); resized(); };
        for (auto* b : { &prevBtn, &presetBtn, &nextBtn, &saveBtn, &slotA, &slotB, &undoBtn, &redoBtn })
            addAndMakeVisible (b);
        prevBtn.setButtonText ("<");  nextBtn.setButtonText (">");
        saveBtn.setButtonText ("Save");
        slotA.setButtonText ("A");  slotB.setButtonText ("B");
        undoBtn.setButtonText ("Undo");  redoBtn.setButtonText ("Redo");
        slotA.setClickingTogglesState (false);  slotB.setClickingTogglesState (false);
        slotA.setColour (TextButton::buttonOnColourId, pal::violet);
        slotB.setColour (TextButton::buttonOnColourId, pal::amber);
        for (auto* b : { &slotA, &slotB }) b->setColour (TextButton::textColourOnId, pal::bg);
        presetBtn.setColour (TextButton::textColourOffId, pal::amber);
        prevBtn.onClick = [this] { proc.presets.prev(); refresh(); };
        nextBtn.onClick = [this] { proc.presets.next(); refresh(); };
        presetBtn.onClick = [this] { showPresetMenu(); };
        saveBtn.onClick = [this] { showSaveDialog(); };
        slotA.onClick = [this] { switchSlot (0); };
        slotB.onClick = [this] { switchSlot (1); };
        undoBtn.onClick = [this] { proc.undo.undo(); };
        redoBtn.onClick = [this] { proc.undo.redo(); };
    }

    void showPresetMenu()
    {
        PopupMenu m;
        const auto names = proc.presets.getNames();
        const auto cur = proc.presets.getCurrentName();
        std::map<String, PopupMenu> subs;
        StringArray order;
        for (int i = 0; i < names.size(); ++i)
        {
            const auto cat = proc.presets.getCategory (i);
            if (! order.contains (cat)) order.add (cat);
            subs[cat].addItem (i + 1, names[i], true, names[i] == cur);
        }
        for (auto& c : order) m.addSubMenu (c, subs[c]);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetBtn).withMinimumWidth (presetBtn.getWidth()),
                         [safe = SafePointer<Content> (this)] (int r)
                         {
                             if (safe != nullptr && r > 0) { safe->proc.presets.loadIndex (r - 1); safe->refresh(); }
                         });
    }

    void showSaveDialog()
    {
        auto* w = new AlertWindow ("Save preset", "Name your preset:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.presets.getCurrentName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<Content> (this), w] (int r)
        {
            if (safe == nullptr || r != 1) return;
            auto name = w->getTextEditorContents ("name").trim();
            if (name.isNotEmpty()) { safe->proc.presets.saveUser (name); safe->refresh(); }
        }), true);
    }

    void switchSlot (int target)
    {
        if (proc.presets.currentSlot == target) return;
        proc.presets.storeSlot (proc.presets.currentSlot);
        proc.presets.recallSlot (target);
        refresh();
    }

    void refresh()
    {
        const auto name = proc.presets.getCurrentName();
        if (name != presetBtn.getButtonText()) presetBtn.setButtonText (name);
        const int slot = proc.presets.currentSlot;
        slotA.setToggleState (slot == 0, dontSendNotification);
        slotB.setToggleState (slot == 1, dontSendNotification);
        undoBtn.setEnabled (proc.undo.canUndo());
        redoBtn.setEnabled (proc.undo.canRedo());
        const int trig = roundToInt (apvts.getRawParameterValue (ids::duckTrig)->load());
        const bool midi = trig == 2;
        midiCh.setAlpha (midi ? 1.f : 0.4f);
        midiNote.setAlpha (midi ? 1.f : 0.4f);
        const String info = trig == 0 ? "Ducking is off. Pick Host beat or MIDI."
                          : trig == 1 ? "Host beat: lit steps dip the volume in time with the project tempo."
                                      : "MIDI: kick notes sent on the trigger channel dip the sub (and are not played).";
        if (capDuckInfo.text != info) { capDuckInfo.text = info; capDuckInfo.repaint(); }
        {
            const bool on = apvts.getRawParameterValue (ids::seqOn)->load() > 0.5f;
            const int root = proc.lastMidiNote.load();
            const String si = String (on ? "Hold a key to set the root note" : "Switch the sequencer on to play the pattern")
                              + (on && root >= 0 ? " (root " + MidiMessage::getMidiNoteName (root, true, true, 3) + ")" : String())
                              + ". Click the ON row to place notes, drag in the grid to set pitch, add SLIDE for long drill glides and ACCENT for harder hits.";
            if (capSeqInfo.text != si) { capSeqInfo.text = si; capSeqInfo.repaint(); }
        }
    }

    void timerCallback() override
    {
        refresh();
        pitchView.repaint(); ampView.repaint(); scope.repaint(); duckView.repaint(); stepRow.repaint();
        repaint (Rectangle<int> (746, 0, 254, 44));
        if (seqPage) seqGrid.repaint();
    }

    SubSwellProcessor& proc;
    AudioProcessorValueTreeState& apvts;
    std::map<Component*, std::pair<String, String>> help;
    bool hintVisible = true;
    std::unique_ptr<PropertiesFile> propsFile;

    ChoiceButtons waveBtns;
    Knob transpose, fine, glide, bend;
    ChoiceButtons glideModeBtns;
    ParamToggle legatoTgl, phaseTgl;
    EnvView pitchView, ampView;
    Knob punch, punchTime, punchCurve, attack, decay, sustain, release;
    Knob level, velLevel, velPunch;
    ChoiceButtons driveTypeBtns;
    Knob click, clickTone, harm, drive, driveMix, tone, subCut;
    ScopeView scope;
    ChoiceButtons trigBtns, gridBtns;
    Knob duckDepth, duckSteps, duckLen, duckAttack, midiCh, midiNote;
    ParamToggle previewTgl;
    ChoiceButtons shapeBtns;
    DuckView duckView;
    StepRow stepRow;
    Section secOsc, secPunch, secAmp, secOut, secChar, secDuck;
    Caption capDuckInfo;
    ParamToggle seqOnTgl, seqPreviewTgl;
    ChoiceButtons seqGridBtns;
    Knob seqSteps, seqGate, seqSlide, seqAccent;
    SeqGrid seqGrid;
    Section secSeq;
    Caption capSeqInfo;
    TextButton seqPageBtn;
    bool seqPage = false;
    TextButton prevBtn, presetBtn, nextBtn, saveBtn, slotA, slotB, undoBtn, redoBtn, hintClose;
    HelpBar helpBar;
};

//==============================================================================
SubSwellEditor::SubSwellEditor (SubSwellProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), tooltip (this, 600)
{
    setLookAndFeel (&lnf);
    content = std::make_unique<Content> (proc);
    addAndMakeVisible (*content);
    setWantsKeyboardFocus (true);
    setResizeLimits (750, 480, (int) (baseWidth * 1.8), (int) (baseHeight * 1.8));
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
}

SubSwellEditor::~SubSwellEditor()
{
    content.reset();
    setLookAndFeel (nullptr);
}

void SubSwellEditor::paint (juce::Graphics& g) { g.fillAll (ssui::pal::bg); }

void SubSwellEditor::resized()
{
    if (content == nullptr) return;
    content->setBounds (0, 0, baseWidth, baseHeight);
    content->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}

void SubSwellEditor::showSeqPage (bool show) { if (content != nullptr) content->setSeqPage (show); }

bool SubSwellEditor::keyPressed (const juce::KeyPress& k)
{
    return content != nullptr && content->handleKey (k);
}
