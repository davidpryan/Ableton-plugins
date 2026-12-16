#include "OtherPages.h"
#include "../dsp/Filter.h"

namespace tessera::ui
{

static const char* fxGroupName (FxType t)
{
    switch ((int) t)
    {
        case (int) FxType::Hyper: return "Hyper";
        case (int) FxType::Distortion: return "Distortion";
        case (int) FxType::Flanger: return "Flanger";
        case (int) FxType::Phaser: return "Phaser";
        case (int) FxType::Chorus: return "Chorus";
        case (int) FxType::Delay: return "Delay";
        case (int) FxType::Compressor: return "Compressor";
        case (int) FxType::Reverb: return "Reverb";
        case (int) FxType::EQ: return "EQ";
        case (int) FxType::Filter: return "FX Filter";
        case (int) FxType::LoFi: return "Lo-Fi";
        default: return "";
    }
}

//==============================================================================
class FxPage::RackList : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RackList (FxPage& p, UiContext& c) : page (p), ctx (c)
    {
        setTooltip (help::forTopic ("fxlist"));
        setWantsKeyboardFocus (true);
    }

    int rowH() const { return (getHeight() - 34) / kNumFx; }
    juce::Rectangle<int> rowRect (int displayIndex) const { return { 8, 30 + displayIndex * rowH(), getWidth() - 16, rowH() - 3 }; }

    std::array<int, kNumFx> displayOrder() const
    {
        auto o = ctx.proc.getFxRack().getOrder();
        std::array<int, kNumFx> d {};
        if (dragFrom < 0) { for (int i = 0; i < kNumFx; ++i) d[(size_t) i] = o[(size_t) i]; return d; }
        std::vector<int> v (o.begin(), o.end());
        const int t = v[(size_t) dragFrom];
        v.erase (v.begin() + dragFrom);
        v.insert (v.begin() + dragTarget, t);
        for (int i = 0; i < kNumFx; ++i) d[(size_t) i] = v[(size_t) i];
        return d;
    }

    uint32_t signature() const
    {
        uint32_t s = (uint32_t) ctx.proc.getFxRack().version.load() * 131u + (uint32_t) (int) page.selected;
        for (int i = 0; i < kNumFx; ++i) s = s * 31u + (ctx.getBool (fxEnableParam ((FxType) i)) ? 1u : 0u);
        for (int i = 0; i < kNumFx; ++i) { const auto t = (FxType) i; if (t != FxType::EQ) s = s * 17u + (uint32_t) (ctx.getNorm (fxMixParam (t)) * 100.0f); }
        return s ^ (uint32_t) dragTarget * 977u ^ (uint32_t) (dragY);
    }

    void paint (juce::Graphics& g) override
    {
        drawPanel (g, getLocalBounds().toFloat(), "EFFECTS CHAIN");
        g.setColour (col::textFaint); g.setFont (uiFont (10.0f));
        g.drawText ("IN", juce::Rectangle<int> (getWidth() - 60, 5, 50, 14), juce::Justification::centredRight);
        const auto d = displayOrder();
        for (int i = 0; i < kNumFx; ++i)
        {
            const auto t = (FxType) d[(size_t) i];
            if (dragFrom >= 0 && i == dragTarget) continue;
            paintRow (g, t, rowRect (i).toFloat(), false);
        }
        if (dragFrom >= 0)
        {
            auto rr = rowRect (dragTarget).toFloat();
            rr.setY ((float) juce::jlimit (28, getHeight() - rowH() - 6, dragY - rowH() / 2));
            paintRow (g, (FxType) d[(size_t) dragTarget], rr, true);
        }
    }

    void paintRow (juce::Graphics& g, FxType t, juce::Rectangle<float> r, bool lifted)
    {
        const bool on = ctx.getBool (fxEnableParam (t));
        const bool sel = t == page.selected;
        g.setColour (lifted ? col::panelHi.brighter (0.1f) : (sel ? col::panelHi : col::panel.brighter (0.05f)));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (lifted ? col::accent : (sel ? col::accent.withAlpha (0.8f) : col::edge));
        g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, lifted ? 1.6f : 1.0f);
        const float a = on ? 1.0f : 0.5f;
        // power
        auto pr = juce::Rectangle<float> (22.0f, 22.0f).withCentre ({ r.getX() + 20.0f, r.getCentreY() });
        g.setColour ((on ? col::accent.withAlpha (0.22f) : col::field));
        g.fillEllipse (pr);
        g.setColour (on ? col::accent : col::edgeHi);
        g.drawEllipse (pr, 1.3f);
        juce::Path p;
        const auto c = pr.getCentre();
        p.addCentredArc (c.x, c.y, 5.0f, 5.0f, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
        p.startNewSubPath (c.x, c.y - 6.0f); p.lineTo (c.x, c.y - 1.0f);
        g.setColour (on ? col::accent : col::textDim);
        g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // name
        g.setColour (col::text.withAlpha (a));
        g.setFont (uiFont (13.5f, sel));
        g.drawText (fxName (t), r.withTrimmedLeft (42.0f).withTrimmedRight (90.0f), juce::Justification::centredLeft);
        // mix bar
        if (t != FxType::EQ)
        {
            auto mb = juce::Rectangle<float> (46.0f, 4.0f).withCentre ({ r.getRight() - 62.0f, r.getCentreY() });
            g.setColour (col::field); g.fillRoundedRectangle (mb, 2.0f);
            g.setColour (col::accent.withAlpha (a * 0.8f));
            g.fillRoundedRectangle (mb.withWidth (mb.getWidth() * ctx.getNorm (fxMixParam (t))), 2.0f);
        }
        // handle
        g.setColour (col::textDim.withAlpha (a));
        for (int i = 0; i < 3; ++i) g.fillRoundedRectangle (r.getRight() - 28.0f, r.getCentreY() - 6.0f + (float) i * 5.0f, 14.0f, 2.0f, 1.0f);
    }

    int rowAt (juce::Point<int> p) const
    {
        for (int i = 0; i < kNumFx; ++i) if (rowRect (i).contains (p)) return i;
        return -1;
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int row = rowAt (e.getPosition());
        if (row < 0) return;
        const auto t = (FxType) ctx.proc.getFxRack().getOrder()[(size_t) row];
        const auto rr = rowRect (row);
        if (e.x < rr.getX() + 36) { ctx.setPlainGesture (fxEnableParam (t), ctx.getBool (fxEnableParam (t)) ? 0.0f : 1.0f); return; }
        page.select (t);
        if (e.x > rr.getRight() - 40) { dragFrom = row; dragTarget = row; dragY = e.y; }
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragFrom < 0) return;
        dragY = e.y;
        dragTarget = juce::jlimit (0, kNumFx - 1, (e.y - 30) / juce::jmax (1, rowH()));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragFrom >= 0)
        {
            const auto t = (FxType) ctx.proc.getFxRack().getOrder()[(size_t) dragFrom];
            const int target = dragTarget;
            const int from = dragFrom;
            dragFrom = -1;
            if (target != from) ctx.proc.getFxRack().moveEffect (t, target);
            repaint();
        }
    }

    FxPage& page;
    UiContext& ctx;
    int dragFrom = -1, dragTarget = -1, dragY = 0;
};

//==============================================================================
class FxVisual : public juce::Component, public Animated
{
public:
    explicit FxVisual (UiContext& c) : Animated (c.hub, *this), ctx (c) {}
    void setType (FxType t) { type = t; repaint(); }
    void tick() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const float dt = (float) juce::jlimit (0.0, 0.1, now - lastTime);
        lastTime = now;
        const bool animated = type == FxType::Chorus || type == FxType::Flanger || type == FxType::Phaser || type == FxType::Hyper || type == FxType::Compressor || type == FxType::Reverb;
        float rate = 0.5f;
        if (type == FxType::Chorus) rate = ctx.getPlain (PID::fxChorusRate);
        else if (type == FxType::Flanger) rate = ctx.getPlain (PID::fxFlangerRate);
        else if (type == FxType::Phaser) rate = ctx.getPlain (PID::fxPhaserRate);
        else if (type == FxType::Hyper) rate = 0.2f + ctx.getPlain (PID::fxHyperRate) * 3.0f;
        phase += rate * dt; phase -= std::floor (phase);
        if (type == FxType::Compressor)
        {
            const float gr = ctx.proc.getFxRack().compressorGainReductionDb.load (std::memory_order_relaxed);
            grSmooth = juce::jmax (gr, grSmooth * 0.9f);
        }
        // everything else repaints only when parameters change
        uint32_t s = 0;
        for (const auto& sp : paramSpecs())
            if (juce::String (sp.group) == fxGroupName (type)) s = s * 31u + (uint32_t) (ctx.getNorm (sp.pid) * 4000.0f);
        if (animated || s != lastSig) { lastSig = s; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (col::field); g.fillRoundedRectangle (b, 5.0f);
        g.setColour (col::edge.withAlpha (0.4f));
        for (float x = 24.0f; x < b.getWidth(); x += 24.0f) g.drawVerticalLine ((int) x, 0.0f, b.getHeight());
        for (float y = 24.0f; y < b.getHeight(); y += 24.0f) g.drawHorizontalLine ((int) y, 0.0f, b.getWidth());
        const bool on = ctx.getBool (fxEnableParam (type));
        g.setOpacity (1.0f);
        const auto a = b.reduced (14.0f, 12.0f);
        switch ((int) type)
        {
            case (int) FxType::EQ: drawEq (g, a, on); break;
            case (int) FxType::Compressor: drawComp (g, a, on); break;
            case (int) FxType::Distortion: drawDist (g, a, on); break;
            case (int) FxType::Delay: drawDelay (g, a, on); break;
            case (int) FxType::Reverb: drawReverb (g, a, on); break;
            case (int) FxType::Filter: drawFilter (g, a, on); break;
            case (int) FxType::LoFi: drawLofi (g, a, on); break;
            default: drawMod (g, a, on); break;
        }
        g.setColour (col::edge); g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);
        if (! on)
        {
            g.setColour (col::bg.withAlpha (0.45f)); g.fillRoundedRectangle (b, 5.0f);
            g.setColour (col::textDim); g.setFont (uiFont (12.0f, true));
            g.drawText ("BYPASSED", b.removeFromTop (22).reduced (10, 0), juce::Justification::centredRight);
        }
    }

private:
    static float logX (float f, juce::Rectangle<float> a) { return a.getX() + std::log (f / 20.0f) / std::log (1000.0f) * a.getWidth(); }

    void drawEq (juce::Graphics& g, juce::Rectangle<float> a, bool on)
    {
        const double sr = ctx.sampleRate();
        using C = juce::dsp::IIR::Coefficients<float>;
        auto lo = C::makeLowShelf (sr, ctx.getPlain (PID::fxEqLowFreq), 0.7f, juce::Decibels::decibelsToGain (ctx.getPlain (PID::fxEqLowGain)));
        auto mid = C::makePeakFilter (sr, ctx.getPlain (PID::fxEqMidFreq), ctx.getPlain (PID::fxEqMidQ), juce::Decibels::decibelsToGain (ctx.getPlain (PID::fxEqMidGain)));
        auto hi = C::makeHighShelf (sr, ctx.getPlain (PID::fxEqHighFreq), 0.7f, juce::Decibels::decibelsToGain (ctx.getPlain (PID::fxEqHighGain)));
        auto yOf = [&] (float db) { return a.getCentreY() - juce::jlimit (-24.0f, 24.0f, db) / 24.0f * a.getHeight() * 0.5f; };
        g.setColour (col::edge);
        for (float db : { -12.0f, 0.0f, 12.0f }) g.drawHorizontalLine ((int) yOf (db), a.getX(), a.getRight());
        g.setColour (col::textFaint); g.setFont (uiFont (10.0f));
        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            g.drawVerticalLine ((int) logX (hz, a), a.getY(), a.getBottom());
            g.drawText (hz >= 1000 ? juce::String ((int) (hz / 1000)) + "k" : juce::String ((int) hz), juce::Rectangle<float> (logX (hz, a) + 3.0f, a.getBottom() - 13.0f, 30.0f, 12.0f), juce::Justification::left);
        }
        juce::Path p, fill;
        const int N = 200;
        for (int i = 0; i < N; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / (N - 1));
            const double mag = lo->getMagnitudeForFrequency (f, sr) * mid->getMagnitudeForFrequency (f, sr) * hi->getMagnitudeForFrequency (f, sr);
            const float x = a.getX() + (float) i / (N - 1) * a.getWidth(), y = yOf (juce::Decibels::gainToDecibels ((float) mag));
            if (i == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, yOf (0)); fill.lineTo (x, y); } else { p.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (a.getRight(), yOf (0)); fill.closeSubPath();
        g.setColour (col::accent.withAlpha (0.18f)); g.fillPath (fill);
        g.setColour (col::accent); g.strokePath (p, juce::PathStrokeType (2.0f));
        const struct { PID f, gn; } nodes[3] = { { PID::fxEqLowFreq, PID::fxEqLowGain }, { PID::fxEqMidFreq, PID::fxEqMidGain }, { PID::fxEqHighFreq, PID::fxEqHighGain } };
        for (auto& n : nodes)
        {
            const float x = logX (ctx.getPlain (n.f), a), y = yOf (ctx.getPlain (n.gn));
            g.setColour (juce::Colours::white); g.fillEllipse (x - 4.5f, y - 4.5f, 9.0f, 9.0f);
            g.setColour (col::accent); g.drawEllipse (x - 4.5f, y - 4.5f, 9.0f, 9.0f, 1.5f);
        }
        juce::ignoreUnused (on);
    }

    void drawComp (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        const float thr = ctx.getPlain (PID::fxCompThresh), ratio = ctx.getPlain (PID::fxCompRatio), mk = ctx.getPlain (PID::fxCompGain);
        auto sq = juce::Rectangle<float> (a.getHeight(), a.getHeight()).withX (a.getX() + 30.0f).withY (a.getY());
        auto X = [&] (float db) { return sq.getX() + (db + 60.0f) / 60.0f * sq.getWidth(); };
        auto Y = [&] (float db) { return sq.getBottom() - (juce::jlimit (-60.0f, 0.0f, db) + 60.0f) / 60.0f * sq.getHeight(); };
        g.setColour (col::edge);
        for (int i = 0; i <= 4; ++i) { const float db = -60.0f + 15.0f * (float) i; g.drawVerticalLine ((int) X (db), sq.getY(), sq.getBottom()); g.drawHorizontalLine ((int) Y (db), sq.getX(), sq.getRight()); }
        g.setColour (col::textFaint); g.drawLine (X (-60), Y (-60), X (0), Y (0), 1.0f);
        juce::Path p;
        for (int i = 0; i <= 60; ++i)
        {
            const float in = -60.0f + (float) i;
            float out = in <= thr ? in : thr + (in - thr) / juce::jmax (1.0f, ratio);
            out += mk;
            const float x = X (in), y = Y (out);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (col::accent); g.strokePath (p, juce::PathStrokeType (2.2f));
        g.setColour (col::warn.withAlpha (0.8f)); g.drawVerticalLine ((int) X (thr), sq.getY(), sq.getBottom());
        g.setColour (col::textDim); g.setFont (uiFont (10.5f));
        g.drawText ("INPUT dB", sq.withTop (sq.getBottom() - 14.0f).toNearestInt(), juce::Justification::centredRight);
        g.drawText ("OUT", juce::Rectangle<float> (sq.getX() + 4.0f, sq.getY() + 2.0f, 40.0f, 12.0f), juce::Justification::left);
        // gain reduction meter
        auto m = juce::Rectangle<float> (26.0f, a.getHeight()).withX (sq.getRight() + 40.0f).withY (a.getY());
        g.setColour (col::bg); g.fillRoundedRectangle (m, 4.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, grSmooth / 24.0f);
        g.setColour (col::warn); g.fillRoundedRectangle (m.withHeight (m.getHeight() * frac).reduced (3.0f, 0.0f).withTrimmedBottom (frac > 0 ? 0.0f : 0.0f), 3.0f);
        g.setColour (col::edge); g.drawRoundedRectangle (m, 4.0f, 1.0f);
        g.setColour (col::text); g.setFont (uiFont (12.0f, true));
        g.drawText (juce::String (grSmooth, 1) + " dB", juce::Rectangle<float> (m.getRight() + 10.0f, m.getY(), 90.0f, 18.0f), juce::Justification::left);
        g.setColour (col::textDim); g.setFont (uiFont (10.5f));
        g.drawText ("GAIN REDUCTION", juce::Rectangle<float> (m.getRight() + 10.0f, m.getY() + 18.0f, 120.0f, 14.0f), juce::Justification::left);
    }

    static float distFn (int mode, float x)
    {
        switch (mode)
        {
            case 0: return std::tanh (x);
            case 1: return x / (1.0f + std::abs (x));
            case 2: return juce::jlimit (-1.0f, 1.0f, x);
            case 3: return x >= 0 ? 1.0f - std::exp (-x) : -0.5f * (1.0f - std::exp (x));
            case 4: { float y = std::fmod (x + 1.0f, 4.0f); if (y < 0) y += 4.0f; return y < 2.0f ? y - 1.0f : 3.0f - y; }
            case 5: return std::sin (x * 1.5707963f);
            case 6: return x >= 0 ? std::tanh (x) : std::tanh (x * 0.5f) * 0.8f;
            case 7: return std::abs (std::tanh (x));
            case 8: return std::round (x * 5.0f) / 5.0f;
            default: return std::round (juce::jlimit (-1.0f, 1.0f, x) * 4.0f) / 4.0f;
        }
    }

    void drawDist (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        const int mode = ctx.getInt (PID::fxDistMode);
        const float drive = 1.0f + ctx.getPlain (PID::fxDistDrive) * 14.0f, bias = ctx.getPlain (PID::fxDistBias) * 0.5f;
        auto sq = juce::Rectangle<float> (a.getHeight(), a.getHeight()).withCentre (a.getCentre());
        g.setColour (col::edge);
        g.drawVerticalLine ((int) sq.getCentreX(), sq.getY(), sq.getBottom()); g.drawHorizontalLine ((int) sq.getCentreY(), sq.getX(), sq.getRight());
        g.setColour (col::textFaint); g.drawLine (sq.getX(), sq.getBottom(), sq.getRight(), sq.getY(), 1.0f);
        juce::Path p;
        for (int i = 0; i <= 160; ++i)
        {
            const float x = -1.0f + 2.0f * (float) i / 160.0f;
            const float y = juce::jlimit (-1.2f, 1.2f, distFn (mode, x * drive + bias));
            const float px = sq.getX() + (x * 0.5f + 0.5f) * sq.getWidth(), py = sq.getCentreY() - y * sq.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        g.setColour (col::accent); g.strokePath (p, juce::PathStrokeType (2.2f));
        g.setColour (col::textDim); g.setFont (uiFont (10.5f));
        g.drawText ("TRANSFER CURVE", juce::Rectangle<float> (sq.getRight() + 12.0f, sq.getY(), 140.0f, 14.0f), juce::Justification::left);
    }

    void drawDelay (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        const bool sync = ctx.getBool (PID::fxDelaySync);
        auto ms = [&] (PID div, PID time) { return sync ? (float) (syncDivisionInBeats (ctx.getInt (div)) * 60000.0 / 120.0) : ctx.getPlain (time); };
        const float tl = ms (PID::fxDelayDivL, PID::fxDelayTimeL), tr = ms (PID::fxDelayDivR, PID::fxDelayTimeR);
        const float fb = ctx.getPlain (PID::fxDelayFb);
        const bool pp = ctx.getInt (PID::fxDelayMode) == 1;
        const float span = juce::jmax (tl, tr) * 6.0f;
        g.setColour (col::textDim); g.setFont (uiFont (10.5f, true));
        for (int ch = 0; ch < 2; ++ch)
        {
            auto lane = a.withHeight (a.getHeight() * 0.5f - 6.0f).withY (a.getY() + (float) ch * (a.getHeight() * 0.5f + 6.0f));
            g.setColour (col::textFaint); g.drawText (ch == 0 ? "L" : "R", lane.removeFromLeft (14.0f), juce::Justification::centred);
            g.setColour (col::edge); g.drawHorizontalLine ((int) lane.getBottom(), lane.getX(), lane.getRight());
            const float t = ch == 0 ? tl : tr;
            float amp = 1.0f;
            g.setColour (col::accent); g.fillRect (lane.getX(), lane.getY(), 3.0f, lane.getHeight());   // dry
            for (int n = 1; n < 12; ++n)
            {
                amp *= fb;
                float tt = t * (float) n;
                if (pp && ch == 1) tt = t * (float) n + 0.0f;
                const float x = lane.getX() + tt / span * lane.getWidth();
                if (x > lane.getRight()) break;
                const bool show = ! pp || ((n % 2 == 1) == (ch == 1)) || n == 0;
                if (! show) continue;
                g.setColour (col::accent.withAlpha (0.25f + 0.7f * amp));
                g.fillRect (x, lane.getBottom() - lane.getHeight() * amp, 3.0f, lane.getHeight() * amp);
            }
        }
    }

    void drawReverb (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        const float decay = ctx.getPlain (PID::fxReverbDecay), pre = ctx.getPlain (PID::fxReverbPre) / 1000.0f, damp = ctx.getPlain (PID::fxReverbDamp), size = ctx.getPlain (PID::fxReverbSize);
        const float span = juce::jmax (1.0f, decay * 1.3f + pre);
        juce::Path p;
        p.startNewSubPath (a.getX(), a.getBottom());
        const int N = 160;
        juce::Random rnd (7);
        for (int i = 0; i <= N; ++i)
        {
            const float t = (float) i / N * span;
            float env = t < pre ? 0.0f : std::exp (-(t - pre) * 6.9f / decay);
            env *= 0.85f + 0.15f * rnd.nextFloat() * (t < pre + 0.1f + size * 0.3f ? 1.0f : 0.5f);
            p.lineTo (a.getX() + (float) i / N * a.getWidth(), a.getBottom() - env * a.getHeight() * (0.55f + 0.45f * (1.0f - damp * 0.3f)));
        }
        p.lineTo (a.getRight(), a.getBottom()); p.closeSubPath();
        g.setColour (col::accent.withAlpha (0.25f)); g.fillPath (p);
        g.setColour (col::accent); g.strokePath (p, juce::PathStrokeType (1.6f));
        g.setColour (ctx.getBool (PID::fxReverbFreeze) ? col::warn : col::textDim); g.setFont (uiFont (11.0f, true));
        g.drawText (juce::String (decay, 1) + " s" + (ctx.getBool (PID::fxReverbFreeze) ? "  FREEZE" : ""), a.withHeight (16.0f), juce::Justification::topRight);
        g.setColour (col::warn); g.drawVerticalLine ((int) (a.getX() + pre / span * a.getWidth()), a.getY(), a.getBottom());
    }

    void drawFilter (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        float mags[100];
        MultiFilter::computeResponse ((FilterType) ctx.getInt (PID::fxFilterType), ctx.getPlain (PID::fxFilterCutoff), ctx.getPlain (PID::fxFilterRes),
                                      ctx.getPlain (PID::fxFilterDrive), ctx.getPlain (PID::fxFilterVar), ctx.sampleRate(), mags, 100);
        auto yOf = [&] (float db) { return a.getBottom() - (juce::jlimit (-40.0f, 20.0f, db) + 40.0f) / 60.0f * a.getHeight(); };
        juce::Path p, fill;
        for (int i = 0; i < 100; ++i)
        {
            const float x = a.getX() + (float) i / 99.0f * a.getWidth(), y = yOf (mags[i]);
            if (i == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, a.getBottom()); fill.lineTo (x, y); } else { p.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (a.getRight(), a.getBottom()); fill.closeSubPath();
        g.setColour (col::accent.withAlpha (0.22f)); g.fillPath (fill);
        g.setColour (col::accent); g.strokePath (p, juce::PathStrokeType (2.0f));
        g.setColour (col::edge); g.drawHorizontalLine ((int) yOf (0), a.getX(), a.getRight());
    }

    void drawLofi (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        const float bits = ctx.getPlain (PID::fxLofiBits), rate = ctx.getPlain (PID::fxLofiRate);
        const float levels = std::pow (2.0f, juce::jmax (1.0f, bits)) * 0.5f;
        const float hold = juce::jlimit (1.0f, 200.0f, 48000.0f / rate);
        juce::Path orig, q;
        const int N = 400;
        float held = 0;
        for (int i = 0; i < N; ++i)
        {
            const float t = (float) i / N;
            const float v = std::sin (t * juce::MathConstants<float>::twoPi * 2.0f) * 0.9f;
            if (std::fmod ((float) i, hold * 2.0f) < 1.0f) held = std::round (v * levels) / levels;
            const float x = a.getX() + t * a.getWidth();
            const float yo = a.getCentreY() - v * a.getHeight() * 0.5f, yq = a.getCentreY() - held * a.getHeight() * 0.5f;
            if (i == 0) { orig.startNewSubPath (x, yo); q.startNewSubPath (x, yq); } else { orig.lineTo (x, yo); q.lineTo (x, yq); }
        }
        g.setColour (col::textFaint); g.strokePath (orig, juce::PathStrokeType (1.0f));
        g.setColour (col::accent); g.strokePath (q, juce::PathStrokeType (2.0f));
    }

    void drawMod (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        int voices = 1; float depth = 0.5f;
        if (type == FxType::Chorus) { voices = ctx.getInt (PID::fxChorusVoices); depth = ctx.getPlain (PID::fxChorusDepth); }
        else if (type == FxType::Flanger) { depth = ctx.getPlain (PID::fxFlangerDepth); }
        else if (type == FxType::Phaser) { depth = ctx.getPlain (PID::fxPhaserDepth); voices = 1; }
        else { voices = ctx.getInt (PID::fxHyperVoices); depth = ctx.getPlain (PID::fxHyperDetune); }
        for (int v = 0; v < voices; ++v)
        {
            juce::Path p;
            const float off = (float) v / (float) juce::jmax (1, voices);
            for (int i = 0; i <= 200; ++i)
            {
                const float t = (float) i / 200.0f;
                const float y = a.getCentreY() - std::sin ((t * 2.0f - phase - off) * juce::MathConstants<float>::twoPi) * a.getHeight() * 0.42f * (0.25f + 0.75f * depth);
                if (i == 0) p.startNewSubPath (a.getX() + t * a.getWidth(), y); else p.lineTo (a.getX() + t * a.getWidth(), y);
            }
            g.setColour (col::accent.withAlpha (voices == 1 ? 1.0f : 0.9f - 0.5f * off));
            g.strokePath (p, juce::PathStrokeType (2.0f));
        }
        if (type == FxType::Phaser)
        {
            g.setColour (col::warn.withAlpha (0.6f));
            const float cx = a.getX() + a.getWidth() * (0.5f + 0.4f * std::sin (phase * juce::MathConstants<float>::twoPi));
            g.drawVerticalLine ((int) cx, a.getY(), a.getBottom());
        }
    }

    UiContext& ctx;
    FxType type = FxType::Distortion;
    float phase = 0, grSmooth = 0;
    double lastTime = 0;
    uint32_t lastSig = 0;
};

//==============================================================================
class FxPage::Detail : public juce::Component, public Animated
{
public:
    explicit Detail (UiContext& c) : Animated (c.hub, *this), ctx (c), visual (c)
    {
        addAndMakeVisible (visual);
        addAndMakeVisible (power);
        addAndMakeVisible (helpLabel);
        setTooltip();
    }
    void setTooltip() {}

    void show (FxType t)
    {
        type = t;
        controls.clear(); combos.clear(); pills.clear(); captions.clear();
        power.bind (ctx, fxEnableParam (t));
        visual.setType (t);
        const juce::String grp = fxGroupName (t);
        for (const auto& s : paramSpecs())
        {
            if (grp != s.group || s.pid == fxEnableParam (t)) continue;
            if (s.kind == ParamKind::Choice) { auto cb = std::make_unique<ParamCombo> (ctx, s.pid); addAndMakeVisible (*cb);
                auto cap = std::make_unique<Caption> (juce::String (s.name).fromFirstOccurrenceOf (" ", false, false).toUpperCase(), 9.5f, col::textFaint, juce::Justification::centredLeft); addAndMakeVisible (*cap);
                captions.push_back (std::move (cap)); combos.push_back (std::move (cb)); }
            else if (s.kind == ParamKind::Bool) { auto p = std::make_unique<Pill> (juce::String (s.name).fromFirstOccurrenceOf (" ", false, false).toUpperCase(), Pill::Style::Text); p->bind (ctx, s.pid); addAndMakeVisible (*p); pills.push_back (std::move (p)); }
            else
            {
                juce::String label (s.name);
                label = label.fromFirstOccurrenceOf (" ", false, false);
                if (grp == "FX Filter") label = label.fromFirstOccurrenceOf (" ", false, false);
                auto k = std::make_unique<ModKnob> (ctx, s.pid, label);
                addAndMakeVisible (*k);
                controls.push_back (std::move (k));
            }
        }
        helpLabel.setText (help::forFx (t), juce::dontSendNotification);
        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        drawPanel (g, getLocalBounds().toFloat());
        g.setColour (col::text); g.setFont (uiFont (17.0f, true));
        g.drawText (fxName (type), juce::Rectangle<int> (50, 8, 300, 26), juce::Justification::centredLeft);
        g.setColour (col::textFaint); g.setFont (uiFont (10.5f));
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 10);
        auto head = r.removeFromTop (28);
        power.setBounds (head.removeFromLeft (28));
        helpLabel.setBounds (head.withTrimmedLeft (260));
        helpLabel.setFont (uiFont (11.5f));
        helpLabel.setColour (juce::Label::textColourId, col::textDim);
        helpLabel.setJustificationType (juce::Justification::centredRight);
        r.removeFromTop (6);
        visual.setBounds (r.removeFromTop (juce::jmin (290, r.getHeight() - 235)));
        r.removeFromTop (12);
        // choices and toggles
        auto row = r.removeFromTop (26);
        int x = row.getX();
        for (size_t i = 0; i < combos.size(); ++i)
        {
            captions[i]->setBounds (x, row.getY(), 60, row.getHeight());
            const int w = (int) combos[i]->getNumItems() > 12 ? 140 : 110;
            combos[i]->setBounds (x + captions[i]->getTextWidthGuess(), row.getY(), w, row.getHeight());
            x += captions[i]->getTextWidthGuess() + w + 16;
        }
        for (auto& p : pills) { p->setBounds (x, row.getY(), 96, row.getHeight()); x += 104; }
        r.removeFromTop (8);
        // knobs
        const int kw = juce::jmin (104, r.getWidth() / juce::jmax (1, (int) controls.size()));
        const int kh = juce::jmin (124, r.getHeight());
        int kx = r.getX();
        int ky = r.getY();
        for (auto& k : controls)
        {
            if (kx + kw > r.getRight() + 1) { kx = r.getX(); ky += kh + 4; }
            k->setBounds (kx, ky, kw, kh);
            kx += kw;
        }
    }

    void tick() override
    {
        const bool on = ctx.getBool (fxEnableParam (type));
        if (on != lastOn) { lastOn = on; for (auto& k : controls) k->setDimmed (! on); }
    }

private:
    UiContext& ctx;
    FxType type = FxType::Distortion;
    FxVisual visual;
    Pill power { "", Pill::Style::Power };
    juce::Label helpLabel;
    std::vector<std::unique_ptr<ModKnob>> controls;
    std::vector<std::unique_ptr<ParamCombo>> combos;
    std::vector<std::unique_ptr<Pill>> pills;
    std::vector<std::unique_ptr<Caption>> captions;
    bool lastOn = true;
};

//==============================================================================
FxPage::FxPage (UiContext& c) : Animated (c.hub, *this), ctx (c)
{
    list = std::make_unique<RackList> (*this, c);
    detail = std::make_unique<Detail> (c);
    addAndMakeVisible (*list);
    addAndMakeVisible (*detail);
    detail->show (selected);
}

FxPage::~FxPage() = default;

void FxPage::select (FxType t)
{
    selected = t;
    detail->show (t);
    list->repaint();
}

void FxPage::paint (juce::Graphics&) {}

void FxPage::resized()
{
    auto r = getLocalBounds().reduced (8, 4);
    list->setBounds (r.removeFromLeft (290));
    r.removeFromLeft (8);
    detail->setBounds (r);
}

void FxPage::tick()
{
    if (list->signature() != sig) { sig = list->signature(); list->repaint(); }
}

} // namespace tessera::ui
