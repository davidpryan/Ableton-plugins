#pragma once
#include <juce_dsp/juce_dsp.h>
#include "UI.h"
#include "PluginProcessor.h"

namespace cmp::ui
{
inline float levelToY (float db, juce::Rectangle<float> r, float lo = -60.f) { return r.getBottom() - r.getHeight() * juce::jlimit (0.f, 1.f, (db - lo) / (0.f - lo)); }

/** Effective compressor settings for display (mirrors the engine's per-style mapping). */
struct EffectiveComp { float thr, ratio, knee; };
inline EffectiveComp effectiveComp (juce::AudioProcessorValueTreeState& a)
{
    auto v = [&] (int i) { return a.getRawParameterValue (kParamDefs[i].id)->load(); };
    float vals[kNumParams];
    for (int i = 0; i < kNumParams; ++i) vals[i] = v (i);
    EffectiveComp e { vals[cpThresh], vals[cpRatio], vals[cpKnee] };
    switch ((int) (vals[cpStyle] + 0.5f))
    {
        case S_Opto: e.thr = -3.f - 0.5f * vals[opPeak]; e.ratio = vals[opLimit] > 0.5f ? 12.f : 3.f; e.knee = 14.f; break;
        case S_Bus:  { float at, rel; bool au; Engine::busValues (vals, e.ratio, at, rel, au); e.knee = std::max (3.f, std::min (e.knee, 8.f)); } break;
        case S_Vocal: e.ratio *= 0.9f; e.knee = std::max (e.knee, 8.f); break;
        case S_Mastering: e.knee = std::max (e.knee, 12.f); break;
        case S_Classic: e.knee = std::max (e.knee, 4.f); break;
        case S_Punch: e.knee = std::max (e.knee, 2.f); break;
        case S_Pumping: e.ratio *= 1.4f; break;
        default: break;
    }
    return e;
}

/** Scrolling history: input level, output level, and a gain-change trace. */
class HistoryDisplay : public juce::Component
{
public:
    enum Mode { Comp, Trans, Clip };
    HistoryDisplay (CompressorProcessor& p, Mode m, Colour accent) : proc (p), mode (m), col (accent) { std::fill (std::begin (inDb), std::end (inDb), -90.f); std::fill (std::begin (outDb), std::end (outDb), -90.f); }
    void push (float inPk, float outPk, float gain)
    {
        inDb[(size_t) w] = juce::Decibels::gainToDecibels (inPk, -90.f);
        outDb[(size_t) w] = juce::Decibels::gainToDecibels (outPk, -90.f);
        gn[(size_t) w] = gain; w = (w + 1) % N; repaint();
    }
    void mouseDown (const juce::MouseEvent& e) override { dragging = hitsHandle (e.position.y); if (dragging) grab(); drag (e); }
    void mouseDrag (const juce::MouseEvent& e) override { drag (e); }
    void mouseUp (const juce::MouseEvent&) override { if (dragging) { release(); } dragging = false; }
    void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (hitsHandle (e.position.y) ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor); }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (auto* p = handleParam()) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 6.f);
        plot = r.reduced (34.f, 10.f).withTrimmedBottom (4.f);
        g.setColour (bg); g.fillRect (plot);
        g.setFont (10.f);
        for (int db = 0; db >= -60; db -= 12)
        {
            const float y = levelToY ((float) db, plot);
            g.setColour (edge); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
            g.setColour (dim); g.drawText (juce::String (db), 2, (int) y - 6, 30, 12, juce::Justification::centredRight);
        }
        // paths
        juce::Path fillIn, lineOut, grPath;
        const float dx = plot.getWidth() / (float) (N - 1);
        fillIn.startNewSubPath (plot.getX(), plot.getBottom());
        for (int i = 0; i < N; ++i)
        {
            const int k = (w + i) % N;
            const float x = plot.getX() + dx * (float) i;
            fillIn.lineTo (x, levelToY (inDb[(size_t) k], plot));
            if (i == 0) lineOut.startNewSubPath (x, levelToY (outDb[(size_t) k], plot)); else lineOut.lineTo (x, levelToY (outDb[(size_t) k], plot));
        }
        fillIn.lineTo (plot.getRight(), plot.getBottom()); fillIn.closeSubPath();
        g.setColour (col.withAlpha (0.28f)); g.fillPath (fillIn);
        if (mode == Comp)
        {
            grPath.startNewSubPath (plot.getX(), plot.getY());
            for (int i = 0; i < N; ++i) { const int k = (w + i) % N; grPath.lineTo (plot.getX() + dx * (float) i, plot.getY() + plot.getHeight() * juce::jlimit (0.f, 1.f, gn[(size_t) k] / 60.f)); }
            grPath.lineTo (plot.getRight(), plot.getY()); grPath.closeSubPath();
            g.setColour (grCol.withAlpha (0.55f)); g.fillPath (grPath);
        }
        else if (mode == Trans)
        {
            juce::Path tr; const float y0 = plot.getCentreY();
            for (int i = 0; i < N; ++i) { const int k = (w + i) % N; const float y = y0 - plot.getHeight() * 0.5f * juce::jlimit (-1.f, 1.f, gn[(size_t) k] / 20.f); if (i == 0) tr.startNewSubPath (plot.getX(), y); else tr.lineTo (plot.getX() + dx * (float) i, y); }
            g.setColour (dim.withAlpha (0.5f)); g.drawHorizontalLine ((int) y0, plot.getX(), plot.getRight());
            g.setColour (juce::Colours::white); g.strokePath (tr, juce::PathStrokeType (1.6f));
            g.setColour (dim); g.setFont (10.f); g.drawText ("+20 dB", (int) plot.getRight() - 54, (int) plot.getY() + 2, 52, 12, juce::Justification::right);
            g.drawText ("-20 dB", (int) plot.getRight() - 54, (int) plot.getBottom() - 14, 52, 12, juce::Justification::right);
        }
        else
        {
            grPath.startNewSubPath (plot.getX(), plot.getY());
            for (int i = 0; i < N; ++i) { const int k = (w + i) % N; grPath.lineTo (plot.getX() + dx * (float) i, plot.getY() + plot.getHeight() * juce::jlimit (0.f, 1.f, gn[(size_t) k] / 24.f)); }
            grPath.lineTo (plot.getRight(), plot.getY()); grPath.closeSubPath();
            g.setColour (col.withAlpha (0.55f)); g.fillPath (grPath);
        }
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.strokePath (lineOut, juce::PathStrokeType (1.4f));
        // threshold / ceiling handle
        if (auto* hp = handleParam())
        {
            const float val = hp->convertFrom0to1 (hp->getValue());
            const float y = levelToY (handleDb (val), plot);
            g.setColour (col); const float dash[] = { 5.f, 4.f };
            g.drawDashedLine (juce::Line<float> (plot.getX(), y, plot.getRight(), y), dash, 2, 1.4f);
            g.fillRoundedRectangle (plot.getRight() - 46.f, y - 8.f, 46.f, 16.f, 4.f);
            g.setColour (juce::Colours::black); g.setFont (juce::FontOptions (11.f, juce::Font::bold));
            g.drawText (modeLabel(), juce::Rectangle<float> (plot.getRight() - 46.f, y - 8.f, 46.f, 16.f), juce::Justification::centred);
        }
        g.setColour (dim); g.setFont (11.f);
        g.drawText (mode == Comp ? "Input (fill), output (line), gain reduction (red)" : mode == Trans ? "Input (fill), output (line), gain change (white)" : "Input (fill), output (line), clipping (fill from top)",
                    plot.reduced (6.f, 3.f).withHeight (14.f), juce::Justification::topLeft);
    }
    CompressorProcessor& proc;
private:
    static constexpr int N = 240;
    int w = 0; float inDb[N] {}, outDb[N] {}, gn[N] {};
    Mode mode; Colour col; juce::Rectangle<float> plot; bool dragging = false;

    int model() const { return juce::jlimit (0, 4, (int) (proc.apvts.getRawParameterValue (kParamDefs[cpModel].id)->load() + 0.5f)); }
    bool isOpto() const { return model() == M_Style && (int) (proc.apvts.getRawParameterValue (kParamDefs[cpStyle].id)->load() + 0.5f) == S_Opto; }
    juce::RangedAudioParameter* handleParam() const
    {
        if (mode == Comp)
        {
            switch (model())
            {
                case M_Fet:    return proc.apvts.getParameter (kParamDefs[fetInput].id);
                case M_VariMu: return proc.apvts.getParameter (kParamDefs[vmThresh].id);
                case M_Ott:    return nullptr;
                default: break;
            }
            return proc.apvts.getParameter (kParamDefs[isOpto() ? opPeak : cpThresh].id);
        }
        if (mode == Clip) return proc.apvts.getParameter (kParamDefs[ckCeiling].id);
        return nullptr;
    }
    float handleDb (float v) const
    {
        if (mode == Comp && model() == M_Fet) return Engine::kFetThreshold - v;
        if (mode == Comp && isOpto()) return -3.f - 0.5f * v;
        return v;
    }
    float dbToParam (float db) const
    {
        if (mode == Comp && model() == M_Fet) return Engine::kFetThreshold - db;
        if (mode == Comp && isOpto()) return (-3.f - db) * 2.f;
        return db;
    }
    juce::String modeLabel() const { return mode == Clip ? "Ceiling" : "Thresh"; }
    bool hitsHandle (float y) const
    {
        if (auto* p = handleParam()) return std::abs (y - levelToY (handleDb (p->convertFrom0to1 (p->getValue())), plot)) < 9.f;
        return false;
    }
    void grab() { if (auto* p = handleParam()) p->beginChangeGesture(); }
    void release() { if (auto* p = handleParam()) p->endChangeGesture(); }
    void drag (const juce::MouseEvent& e)
    {
        if (! dragging) return;
        if (auto* p = handleParam())
        {
            const float db = -60.f * juce::jlimit (0.f, 1.f, (e.position.y - plot.getY()) / plot.getHeight());
            p->setValueNotifyingHost (p->convertTo0to1 (dbToParam (db)));
        }
    }
};

/** Static transfer curve with live dot. */
class CurveDisplay : public juce::Component
{
public:
    enum Kind { CompCurve, ClipCurve };
    CurveDisplay (CompressorProcessor& p, Kind k, Colour c) : proc (p), kind (k), col (c) {}
    void setLive (float inDbV, float outDbV) { liveIn = inDbV; liveOut = outDbV; repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 6.f);
        auto sq = r.reduced (10.f); const float d = std::min (sq.getWidth(), sq.getHeight());
        sq = juce::Rectangle<float> (d, d).withCentre (sq.getCentre());
        g.setColour (bg); g.fillRect (sq);
        g.setColour (edge);
        for (int i = 1; i < 5; ++i) { const float t = (float) i / 5.f; g.drawHorizontalLine ((int) (sq.getY() + sq.getHeight() * t), sq.getX(), sq.getRight()); g.drawVerticalLine ((int) (sq.getX() + sq.getWidth() * t), sq.getY(), sq.getBottom()); }
        auto X = [&] (float db) { return sq.getX() + sq.getWidth() * (db + 60.f) / 60.f; };
        auto Y = [&] (float db) { return sq.getBottom() - sq.getHeight() * (db + 60.f) / 60.f; };
        g.setColour (dim.withAlpha (0.5f)); g.drawLine (X (-60.f), Y (-60.f), X (0.f), Y (0.f), 1.f);
        juce::Path p;
        const int mdl = juce::jlimit (0, 4, (int) (proc.apvts.getRawParameterValue (kParamDefs[cpModel].id)->load() + 0.5f));
        if (kind == CompCurve && mdl != M_Style)
        {
            float vals[kNumParams];
            for (int i = 0; i < kNumParams; ++i) vals[i] = proc.apvts.getRawParameterValue (kParamDefs[i].id)->load();
            for (int i = 0; i <= 120; ++i)
            {
                const float in = -60.f + 60.f * (float) i / 120.f;
                const float out = juce::jlimit (-60.f, 0.f, in + Engine::modelStaticGain (vals, in));
                if (i == 0) p.startNewSubPath (X (in), Y (out)); else p.lineTo (X (in), Y (out));
            }
            g.setColour (col.withAlpha (0.4f));
            if (mdl == M_Ott) { g.drawHorizontalLine ((int) Y (-30.f - vals[ottIn]), sq.getX(), sq.getRight()); g.drawHorizontalLine ((int) Y (-40.f - vals[ottIn]), sq.getX(), sq.getRight()); }
            else g.drawHorizontalLine ((int) Y (mdl == M_Fet ? Engine::kFetThreshold - vals[fetInput] : (mdl == M_VariMu ? vals[vmThresh] : vals[cpThresh])), sq.getX(), sq.getRight());
        }
        else if (kind == CompCurve)
        {
            const auto e = effectiveComp (proc.apvts);
            for (int i = 0; i <= 120; ++i)
            {
                const float in = -60.f + 60.f * (float) i / 120.f;
                const float out = juce::jlimit (-60.f, 0.f, in + Engine::gainComputer (in, e.thr, e.ratio, e.knee));
                if (i == 0) p.startNewSubPath (X (in), Y (out)); else p.lineTo (X (in), Y (out));
            }
            g.setColour (col.withAlpha (0.4f)); g.drawHorizontalLine ((int) Y (e.thr), sq.getX(), sq.getRight());
        }
        else
        {
            const float drive = proc.apvts.getRawParameterValue (kParamDefs[ckDrive].id)->load();
            const float ceil = proc.apvts.getRawParameterValue (kParamDefs[ckCeiling].id)->load();
            const int shape = (int) (proc.apvts.getRawParameterValue (kParamDefs[ckShape].id)->load() + 0.5f);
            const float knee = proc.apvts.getRawParameterValue (kParamDefs[ckKnee].id)->load() * 0.01f;
            for (int i = 0; i <= 120; ++i)
            {
                const float in = -60.f + 60.f * (float) i / 120.f;
                const float v = juce::Decibels::decibelsToGain (in + drive - ceil);
                const float out = juce::Decibels::gainToDecibels (std::fabs (Engine::clipCurve (shape, knee, v)), -90.f) + ceil;
                if (i == 0) p.startNewSubPath (X (in), Y (juce::jlimit (-60.f, 0.f, out))); else p.lineTo (X (in), Y (juce::jlimit (-60.f, 0.f, out)));
            }
            g.setColour (col.withAlpha (0.4f)); g.drawHorizontalLine ((int) Y (ceil), sq.getX(), sq.getRight());
        }
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (2.f));
        if (liveIn > -60.f) { g.setColour (juce::Colours::white); g.fillEllipse (X (liveIn) - 4.f, Y (juce::jlimit (-60.f, 0.f, liveOut)) - 4.f, 8.f, 8.f); }
        g.setColour (dim); g.setFont (10.f);
        g.drawText ("in", sq.toNearestInt().removeFromBottom (12), juce::Justification::centredRight);
        g.drawText ("out", sq.toNearestInt().removeFromTop (12), juce::Justification::centredLeft);
    }
private:
    CompressorProcessor& proc; Kind kind; Colour col; float liveIn = -90.f, liveOut = -90.f;
};

/** Analog-style needle meter for gain reduction. */
class NeedleMeter : public juce::Component
{
public:
    void set (float grDb) { target = juce::jlimit (0.f, 24.f, grDb); needle += (target - needle) * (target > needle ? 0.5f : 0.15f); repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xfff0e2b8)); g.fillRoundedRectangle (r, 6.f);
        g.saveState(); g.reduceClipRegion (r.toNearestInt());
        g.setColour (juce::Colour (0xff1c1a14));
        const float cx = r.getCentreX(), cy = r.getBottom() + 26.f, rad = r.getHeight() * 1.18f;
        const float a0 = juce::degreesToRadians (-46.f), a1 = juce::degreesToRadians (46.f);
        auto angFor = [&] (float db) { return a0 + (a1 - a0) * juce::jlimit (0.f, 1.f, db / 20.f); };
        juce::Path arc; arc.addCentredArc (cx, cy, rad, rad, 0.f, a0, a1, true); g.strokePath (arc, juce::PathStrokeType (1.4f));
        g.setFont (juce::FontOptions (11.f, juce::Font::bold));
        for (float db : { 0.f, 1.f, 2.f, 3.f, 4.f, 6.f, 8.f, 10.f, 15.f, 20.f })
        {
            const float a = angFor (db);
            const float s = std::sin (a), c = -std::cos (a);
            g.drawLine (cx + s * rad, cy + c * rad, cx + s * (rad - 8.f), cy + c * (rad - 8.f), 1.4f);
            g.drawText (juce::String ((int) db), juce::Rectangle<float> (18.f, 12.f).withCentre ({ cx + s * (rad - 19.f), cy + c * (rad - 19.f) }), juce::Justification::centred);
        }
        g.setColour (juce::Colour (0xffb02020));
        const float a = angFor (needle);
        g.drawLine (cx, cy, cx + std::sin (a) * (rad - 4.f), cy - std::cos (a) * (rad - 4.f), 2.f);
        g.restoreState();
        g.setColour (juce::Colour (0xff1c1a14)); g.setFont (10.f);
        g.drawText ("GAIN REDUCTION dB", r.removeFromBottom (16.f), juce::Justification::centred);
    }
private:
    float target = 0, needle = 0;
};

/** Horizontal gain-reduction bar. */
class GrBar : public juce::Component
{
public:
    void set (float db) { value = db > value ? db : value * 0.92f; repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 4.f);
        auto b = r.reduced (6.f, 6.f).withTrimmedLeft (34.f);
        g.setColour (bg); g.fillRect (b);
        g.setColour (grCol); g.fillRect (b.withWidth (b.getWidth() * juce::jlimit (0.f, 1.f, value / 24.f)));
        g.setColour (dim); g.setFont (11.f);
        g.drawText ("GR", getLocalBounds().withWidth (32), juce::Justification::centred);
        g.setColour (text); g.drawText (juce::String (value, 1) + " dB", b.toNearestInt().reduced (4, 0), juce::Justification::centredRight);
    }
private:
    float value = 0;
};

/** OTT: three centre-zero bars showing each band's upward (up) and downward (down) gain change. */
class OttMeter : public juce::Component
{
public:
    void set (const float* g) { for (int b = 0; b < 3; ++b) v[b] += (g[b] - v[b]) * 0.5f; repaint(); }
    void paint (juce::Graphics& gr) override
    {
        auto r = getLocalBounds().toFloat();
        gr.setColour (panel); gr.fillRoundedRectangle (r, 6.f);
        auto inner = r.reduced (10.f, 8.f);
        auto labels = inner.removeFromBottom (14.f);
        const float w = inner.getWidth() / 3.f, cy = inner.getCentreY();
        static const char* names[3] = { "LOW", "MID", "HIGH" };
        for (int b = 0; b < 3; ++b)
        {
            auto bar = juce::Rectangle<float> (inner.getX() + w * (float) b + 8.f, inner.getY(), w - 16.f, inner.getHeight());
            gr.setColour (bg); gr.fillRect (bar);
            const float h = bar.getHeight() * 0.5f * juce::jlimit (0.f, 1.f, std::fabs (v[b]) / 24.f);
            gr.setColour (v[b] >= 0 ? mbCol : grCol);
            if (v[b] >= 0) gr.fillRect (bar.getX(), cy - h, bar.getWidth(), h); else gr.fillRect (bar.getX(), cy, bar.getWidth(), h);
            gr.setColour (edge); gr.drawHorizontalLine ((int) cy, bar.getX(), bar.getRight());
            gr.setColour (text); gr.setFont (10.f);
            gr.drawText ((v[b] >= 0 ? "+" : "") + juce::String (v[b], 1), bar.toNearestInt().removeFromTop (14), juce::Justification::centred);
            gr.setColour (dim);
            gr.drawText (names[b], juce::Rectangle<float> (bar.getX(), labels.getY(), bar.getWidth(), 14.f), juce::Justification::centred);
        }
    }
private:
    float v[3] {};
};

/** Multiband display: spectrum, crossover handles, thresholds and per-band meters. */
class BandDisplay : public juce::Component
{
public:
    std::function<void (int)> onSelect;
    BandDisplay (CompressorProcessor& p) : proc (p), fft (11), window (2048, juce::dsp::WindowingFunction<float>::hann)
    {
        std::fill (std::begin (spec), std::end (spec), -100.f);
    }
    int selected = 0;
    void update (const UiMeters& m)
    {
        for (int b = 0; b < 8; ++b) { grNow[b] = m.bandGr[b]; lvNow[b] = m.bandLvl[b]; }
        if (++frame % 2 == 0)
        {
            float buf[4096] {};
            proc.copyScope (buf, 2048);
            window.multiplyWithWindowingTable (buf, 2048);
            fft.performFrequencyOnlyForwardTransform (buf);
            const double sr = proc.getSampleRateHz();
            for (int i = 0; i < 256; ++i)
            {
                const double f = 20.0 * std::pow (1000.0, i / 255.0);
                const double bin = f / sr * 2048.0;
                const int b0 = juce::jlimit (1, 1023, (int) std::floor (bin * 0.94)), b1 = juce::jlimit (b0, 1023, (int) std::ceil (bin * 1.06));
                float mx = 0; for (int k = b0; k <= b1; ++k) mx = std::max (mx, buf[k]);
                const float db = juce::Decibels::gainToDecibels (mx / 512.f, -100.f) + 3.f * std::log2 ((float) f / 1000.f + 1.f);
                spec[i] = db > spec[i] ? db : spec[i] * 0.85f + db * 0.15f;
            }
        }
        repaint();
    }
    int bandCount() const { return (int) (proc.apvts.getRawParameterValue ("mbBands")->load() + 0.5f); }
    float xoFreq (int k) const
    {
        float prev = proc.apvts.getRawParameterValue (kParamDefs[mbX1].id)->load();
        for (int j = 1; j <= k; ++j) prev = std::max (proc.apvts.getRawParameterValue (kParamDefs[mbX1 + j].id)->load(), prev * 1.2f);
        return prev;
    }
    float fToX (float f) const { return plot.getX() + plot.getWidth() * std::log (f / 20.f) / std::log (1000.f); }
    float xToF (float x) const { return 20.f * std::pow (1000.f, juce::jlimit (0.f, 1.f, (x - plot.getX()) / plot.getWidth())); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 6.f);
        plot = r.reduced (34.f, 10.f).withTrimmedBottom (14.f);
        g.setColour (bg); g.fillRect (plot);
        g.setFont (10.f);
        for (int db = 0; db >= -60; db -= 12)
        {
            const float y = levelToY ((float) db, plot);
            g.setColour (edge); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
            g.setColour (dim); g.drawText (juce::String (db), 2, (int) y - 6, 30, 12, juce::Justification::centredRight);
        }
        for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
        {
            const float x = fToX (f);
            g.setColour (edge.withAlpha (0.6f)); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            g.setColour (dim); g.drawText (f >= 1000.f ? juce::String (f / 1000.f, 0) + "k" : juce::String ((int) f), (int) x - 16, (int) plot.getBottom() + 1, 32, 12, juce::Justification::centred);
        }
        const int nb = bandCount();
        float edgesX[9]; edgesX[0] = plot.getX(); edgesX[nb] = plot.getRight();
        for (int k = 0; k < nb - 1; ++k) edgesX[k + 1] = fToX (xoFreq (k));
        // band tints
        for (int b = 0; b < nb; ++b)
        {
            auto br = juce::Rectangle<float> (edgesX[b], plot.getY(), edgesX[b + 1] - edgesX[b], plot.getHeight());
            const bool sel = b == selected;
            g.setColour (mbCol.withAlpha (sel ? 0.16f : 0.05f)); g.fillRect (br);
            if (sel) { g.setColour (mbCol.withAlpha (0.5f)); g.drawRect (br, 1.f); }
        }
        // spectrum
        juce::Path sp; sp.startNewSubPath (plot.getX(), plot.getBottom());
        for (int i = 0; i < 256; ++i) sp.lineTo (plot.getX() + plot.getWidth() * (float) i / 255.f, levelToY (spec[i] - 6.f, plot));
        sp.lineTo (plot.getRight(), plot.getBottom()); sp.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.16f)); g.fillPath (sp);
        g.setColour (juce::Colours::white.withAlpha (0.35f)); g.strokePath (sp, juce::PathStrokeType (1.f));
        // per band: threshold, level, gain meter
        for (int b = 0; b < nb; ++b)
        {
            const float x0 = edgesX[b], x1 = edgesX[b + 1], cx = 0.5f * (x0 + x1);
            const float thr = proc.apvts.getRawParameterValue (kParamDefs[bandParam (b, BF_Thr)].id)->load();
            const int mode = (int) (proc.apvts.getRawParameterValue (kParamDefs[bandParam (b, BF_Mode)].id)->load() + 0.5f);
            const bool byp = proc.apvts.getRawParameterValue (kParamDefs[bandParam (b, BF_Byp)].id)->load() > 0.5f;
            const float y = levelToY (thr, plot);
            g.setColour ((byp ? dim : (mode == 0 ? mbCol : (mode == 1 ? tsCol : compCol))).withAlpha (0.95f));
            const float dash[] = { 4.f, 3.f };
            g.drawDashedLine (juce::Line<float> (x0 + 2.f, y, x1 - 2.f, y), dash, 2, 1.6f);
            g.fillEllipse (cx - 4.f, y - 4.f, 8.f, 8.f);
            const float lv = juce::jlimit (-60.f, 0.f, lvNow[b]);
            g.setColour (juce::Colours::white.withAlpha (0.7f)); g.fillRect (cx - 1.f, levelToY (lv, plot), 2.f, plot.getBottom() - levelToY (lv, plot));
            // gain change bar from the top
            const float gr = grNow[b];
            const float bh = juce::jlimit (-20.f, 20.f, gr) * 5.f;
            g.setColour (gr < 0 ? grCol.withAlpha (0.85f) : mbCol.withAlpha (0.85f));
            g.fillRect (cx - 7.f, plot.getY() + 16.f, 14.f, std::abs (bh) > 0.5f ? -bh : 0.f);
            g.setColour (text); g.setFont (juce::FontOptions (12.f, juce::Font::bold));
            g.drawText (juce::String (b + 1), (int) x0, (int) plot.getY() + 1, (int) (x1 - x0), 14, juce::Justification::centred);
        }
        // crossovers
        for (int k = 0; k < nb - 1; ++k)
        {
            const float x = edgesX[k + 1];
            g.setColour (k == dragXo ? juce::Colours::white : mbCol); g.fillRect (x - 1.f, plot.getY(), 2.f, plot.getHeight());
            g.fillRoundedRectangle (x - 4.f, plot.getBottom() - 16.f, 8.f, 16.f, 3.f);
            g.setColour (text); g.setFont (10.f);
            const float f = xoFreq (k);
            g.drawText (f >= 1000.f ? juce::String (f / 1000.f, 2) + "k" : juce::String ((int) f), (int) x - 24, (int) plot.getBottom() - 30, 48, 12, juce::Justification::centred);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragXo = -1; dragThr = -1;
        const int nb = bandCount();
        for (int k = 0; k < nb - 1; ++k)
            if (std::abs (e.position.x - fToX (xoFreq (k))) < 7.f) { dragXo = k; proc.apvts.getParameter (kParamDefs[mbX1 + k].id)->beginChangeGesture(); return; }
        const int b = bandAt (e.position.x);
        if (b >= 0)
        {
            selected = b; if (onSelect) onSelect (b);
            const float thr = proc.apvts.getRawParameterValue (kParamDefs[bandParam (b, BF_Thr)].id)->load();
            if (std::abs (e.position.y - levelToY (thr, plot)) < 12.f) { dragThr = b; proc.apvts.getParameter (kParamDefs[bandParam (b, BF_Thr)].id)->beginChangeGesture(); }
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragXo >= 0)
        {
            auto* p = proc.apvts.getParameter (kParamDefs[mbX1 + dragXo].id);
            float f = xToF (e.position.x);
            const int nb = bandCount();
            const float lo = dragXo > 0 ? xoFreq (dragXo - 1) * 1.25f : 30.f;
            const float hi = dragXo < nb - 2 ? xoFreq (dragXo + 1) / 1.25f : 18000.f;
            f = juce::jlimit (lo, std::max (lo, hi), f);
            p->setValueNotifyingHost (p->convertTo0to1 (f));
        }
        else if (dragThr >= 0)
        {
            auto* p = proc.apvts.getParameter (kParamDefs[bandParam (dragThr, BF_Thr)].id);
            const float db = -60.f * juce::jlimit (0.f, 1.f, (e.position.y - plot.getY()) / plot.getHeight());
            p->setValueNotifyingHost (p->convertTo0to1 (db));
        }
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragXo >= 0) proc.apvts.getParameter (kParamDefs[mbX1 + dragXo].id)->endChangeGesture();
        if (dragThr >= 0) proc.apvts.getParameter (kParamDefs[bandParam (dragThr, BF_Thr)].id)->endChangeGesture();
        dragXo = dragThr = -1;
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        bool near = false; const int nb = bandCount();
        for (int k = 0; k < nb - 1; ++k) near |= std::abs (e.position.x - fToX (xoFreq (k))) < 7.f;
        setMouseCursor (near ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }
    int bandAt (float x) const
    {
        const int nb = bandCount();
        for (int b = 0; b < nb; ++b)
        {
            const float x0 = b == 0 ? plot.getX() : fToX (xoFreq (b - 1)), x1 = b == nb - 1 ? plot.getRight() : fToX (xoFreq (b));
            if (x >= x0 && x < x1) return b;
        }
        return -1;
    }
private:
    CompressorProcessor& proc;
    juce::dsp::FFT fft; juce::dsp::WindowingFunction<float> window;
    juce::Rectangle<float> plot;
    float spec[256] {}, grNow[8] {}, lvNow[8] {};
    int dragXo = -1, dragThr = -1, frame = 0;
};
} // namespace cmp::ui
