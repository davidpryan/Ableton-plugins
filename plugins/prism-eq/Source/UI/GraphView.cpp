#include "GraphView.h"
#include "../Presets.h"

using namespace prism;
using namespace ui;

GraphView::GraphView (PrismEqProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    startTimerHz (30);
    for (int i = 0; i < kSlots; ++i) slots[i] = SlotEval();
}

void GraphView::resized() {}

juce::Rectangle<float> GraphView::plotArea() const
{
    auto r = getLocalBounds().toFloat();
    r.removeFromRight (44.f); r.removeFromLeft (34.f); r.removeFromTop (6.f);
    r.removeFromBottom (proc.pianoOn ? 36.f : 20.f);
    return r;
}
double GraphView::xOf (double f) const { auto p = plotArea(); return p.getX() + std::log (juce::jlimit (10.0, 30000.0, f) / 10.0) / std::log (3000.0) * p.getWidth(); }
double GraphView::fOf (double x) const { auto p = plotArea(); return 10.0 * std::pow (3000.0, juce::jlimit (0.0, 1.0, (x - p.getX()) / p.getWidth())); }
double GraphView::dbRangeHalf() const { static const double r[] = { 3.0, 6.0, 12.0, 30.0 }; return r[juce::jlimit (0, 3, proc.dbRange)]; }
double GraphView::yOfDb (double db) const { auto p = plotArea(); return p.getCentreY() - db / dbRangeHalf() * p.getHeight() * 0.5; }
double GraphView::dbOfY (double y) const { auto p = plotArea(); return (p.getCentreY() - y) / (p.getHeight() * 0.5) * dbRangeHalf(); }
double GraphView::anaTiltDb (double f) const { static const double t[] = { 0.0, 3.0, 4.5, 6.0 }; return t[juce::jlimit (0, 3, proc.anaTilt)] * std::log2 (f / 1000.0); }
double GraphView::yOfAna (double db) const
{
    static const double rg[] = { 60.0, 90.0, 120.0 };
    const double range = rg[juce::jlimit (0, 2, proc.anaRange)];
    auto p = plotArea();
    return p.getBottom() - juce::jlimit (-0.2, 1.2, (db + range) / range) * p.getHeight();
}

double GraphView::bandNodeDb (int i) const
{
    const auto& b = evParams.bands[i];
    return typeHasGain (b.type) ? juce::jlimit (-60.f, 60.f, gains[i]) : 0.0;
}

void GraphView::evalSetup (const EngineParams& p)
{
    for (int s = 0; s < kSlots; ++s)
    {
        SlotEval& e = slots[s];
        e.bp = s < kBands ? p.bands[s] : curveSlot (s - kBands);
        e.gain = gains[s];
        e.active = e.bp.on && (! typeHasGain (e.bp.type) || std::fabs (gains[s]) > 0.004f);
        if (! e.active) continue;
        e.list = designBand (e.bp, gains[s]);
        const double fcore = (phaseMode == PhaseNatural && fsNow < 90000.0) ? fsNow * 2.0 : fsNow;
        for (int k = 0; k < e.list.count; ++k) e.bq[k] = toDigital (e.list.s[k], fcore);
    }
}

double GraphView::evalDb (const SlotEval& e, double f) const
{
    if (! e.active) return 0.0;
    if (phaseMode >= PhaseLinLow && e.list.brickwall)
    {
        const double x = std::log2 (f / std::max (1.0, (double) e.bp.freq)), w = 1.0 / 14.0;
        double a;
        if (e.bp.type == BandType::LowCut) a = x >= 0 ? 1.0 : (x <= -w ? 0.0 : 0.5 * (1.0 + std::cos (kPi * (-x) / w)));
        else                               a = x <= 0 ? 1.0 : (x >= w ? 0.0 : 0.5 * (1.0 + std::cos (kPi * x / w)));
        return 20.0 * std::log10 (std::max (1e-6, a));
    }
    double acc = 1.0;
    const bool analog = phaseMode != PhaseZero;
    const double fcore = (phaseMode == PhaseNatural && fsNow < 90000.0) ? fsNow * 2.0 : fsNow;
    for (int k = 0; k < e.list.count; ++k)
        acc *= analog && phaseMode != PhaseNatural ? analogMagSq (e.list.s[k], f) : digitalMagSq (e.bq[k], 2.0 * kPi * std::min (f, 0.4999 * fcore) / fcore);
    return 10.0 * std::log10 (std::max (1e-30, acc));
}

float GraphView::analyzerAt (int stream, double f, double fPrev, double fNext) const
{
    const int N = proc.analyzer.getFftSize();
    const double binHz = proc.sampleRate() / N;
    double b0 = fPrev / binHz, b1 = fNext / binHz;
    if (b1 - b0 < 1.0)
    {
        const double c = f / binHz; const int i = (int) c; const double t = c - i;
        const float a = proc.analyzer.getSpec (stream, juce::jlimit (0, N / 2, i)), b = proc.analyzer.getSpec (stream, juce::jlimit (0, N / 2, i + 1));
        return a + (b - a) * (float) t;
    }
    float m = -200.f;
    const int i0 = juce::jlimit (0, N / 2, (int) std::floor (b0)), i1 = juce::jlimit (0, N / 2, (int) std::ceil (b1));
    for (int i = i0; i <= i1; ++i) m = std::max (m, proc.analyzer.getSpec (stream, i));
    return m;
}

float GraphView::ownOffset() const { return 0.f; }

void GraphView::drawAnalyzer (juce::Graphics& g, int stream, juce::Colour c, bool fill, float alpha)
{
    auto p = plotArea();
    const int W = (int) p.getWidth();
    pathScratch.clear();
    juce::Path& path = pathScratch;
    std::vector<float> ys ((size_t) W / 2 + 2);
    for (int i = 0; i < (int) ys.size(); ++i)
    {
        const double x = p.getX() + i * 2.0;
        const double f = fOf (x), f0 = fOf (x - 1.0), f1 = fOf (x + 1.0);
        float db = analyzerAt (stream, f, f0, f1) + (float) anaTiltDb (f);
        ys[(size_t) i] = (float) yOfAna (db);
    }
    path.startNewSubPath (p.getX(), p.getBottom());
    for (int i = 0; i < (int) ys.size(); ++i) path.lineTo ((float) (p.getX() + i * 2.0), ys[(size_t) i]);
    path.lineTo (p.getRight(), p.getBottom());
    path.closeSubPath();
    g.saveState(); g.reduceClipRegion (p.toNearestInt());
    if (fill)
    {
        g.setGradientFill (juce::ColourGradient (c.withAlpha (alpha * 0.6f), 0, p.getY(), c.withAlpha (alpha * 0.05f), 0, p.getBottom(), false));
        g.fillPath (path);
    }
    g.setColour (c.withAlpha (juce::jmin (1.f, alpha * 1.6f)));
    juce::Path line;
    for (int i = 0; i < (int) ys.size(); ++i) { if (i == 0) line.startNewSubPath ((float) p.getX(), ys[0]); else line.lineTo ((float) (p.getX() + i * 2.0), ys[(size_t) i]); }
    g.strokePath (line, juce::PathStrokeType (1.2f));
    g.restoreState();
}

void GraphView::drawOverlays (juce::Graphics& g)
{
    if (overlayInstances.empty() && ! showCollisions) return;
    auto p = plotArea();
    float own[kLearnBands]; proc.analyzer.getShortTerm (own);
    float ownMax = -200.f; for (float v : own) ownMax = std::max (ownMax, v);
    // calibrate the band levels to the analyzer's dB scale using the pre-stream at 1 kHz
    const double fRef = 1000.0;
    const float anaRef = analyzerAt (AnalyzerCore::Pre, fRef, fRef * 0.9, fRef * 1.1);
    const int bRef = (int) std::floor (std::log (fRef / 20.0) / std::log (1000.0) * kLearnBands);
    const float off = anaRef - own[juce::jlimit (0, kLearnBands - 1, bRef)];
    for (auto& inst : Registry::get().snapshot())
    {
        if (inst == proc.instance) continue;
        if (std::find (overlayInstances.begin(), overlayInstances.end(), inst->id) == overlayInstances.end() && ! showCollisions) continue;
        const bool draw = std::find (overlayInstances.begin(), overlayInstances.end(), inst->id) != overlayInstances.end();
        float omax = -200.f; for (auto& v : inst->level) omax = std::max (omax, v.load());
        juce::Path line;
        for (int b = 0; b < kLearnBands; ++b)
        {
            const double f = learnCenter (b);
            const float v = inst->level[b].load() + off + (float) anaTiltDb (f);
            const float x = (float) xOf (f), y = (float) yOfAna (v);
            if (b == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
            if (showCollisions && own[b] > ownMax - 16.f && inst->level[b].load() > omax - 16.f && omax > -90.f && ownMax > -90.f)
            {
                const float x0 = (float) xOf (learnEdge (b)), x1 = (float) xOf (learnEdge (b + 1));
                g.setColour (col::warn.withAlpha (0.16f)); g.fillRect (x0, p.getY(), x1 - x0, p.getHeight());
            }
        }
        if (draw)
        {
            g.setColour (bandColour (inst->colour.load() + 3).withAlpha (0.8f));
            g.strokePath (line, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved));
            g.setFont (juce::Font (juce::FontOptions (10.5f)));
            g.drawText (juce::String (Registry::get().getName (inst)), (int) p.getX() + 6, (int) p.getY() + 4 + 12 * (inst->id % 6), 160, 12, juce::Justification::left);
        }
    }
}

void GraphView::paint (juce::Graphics& g)
{
    // ---- gather state
    fsNow = proc.sampleRate();
    EngineParams P; params::fillEngineParams (proc.pc, P);
    P.phase = (int) proc.pc.phase->load();
    evParams = P;
    phaseMode = P.phase;
    for (int s = 0; s < kSlots; ++s) gains[s] = proc.engine.getSlotGainDb (s);
    for (int s = 0; s < kBands; ++s) if (! P.bands[s].on) gains[s] = 0.f;
    const float smAmt = proc.pc.smOn->load() > 0.5f ? proc.pc.smAmount->load() * 0.01f : 0.f;
    (void) smAmt;
    evalSetup (P);

    auto full = getLocalBounds().toFloat();
    auto p = plotArea();
    g.setColour (col::bg); g.fillRoundedRectangle (full, 8.f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff171a23), 0, p.getY(), juce::Colour (0xff0e1016), 0, p.getBottom(), false));
    g.fillRoundedRectangle (p, 4.f);

    g.saveState(); g.reduceClipRegion (p.toNearestInt());
    // frequency grid
    g.setFont (juce::Font (juce::FontOptions (10.5f)));
    static const double fmaj[] = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    for (double decade = 10; decade <= 10000; decade *= 10)
        for (int k = 1; k < 10; ++k)
        {
            const double f = decade * k; if (f < 10 || f > 30000) continue;
            bool major = false; for (double m : fmaj) if (std::fabs (m - f) < 0.5) major = true;
            g.setColour (juce::Colours::white.withAlpha (major ? 0.10f : 0.04f));
            g.drawVerticalLine ((int) xOf (f), p.getY(), p.getBottom());
        }
    // dB grid
    const double half = dbRangeHalf();
    const double step = half <= 3.0 ? 1.0 : half <= 6.0 ? 2.0 : half <= 12.0 ? 3.0 : 10.0;
    for (double d = -std::floor (half / step) * step; d <= half + 1e-6; d += step)
    {
        g.setColour (juce::Colours::white.withAlpha (std::fabs (d) < 1e-6 ? 0.22f : 0.07f));
        g.drawHorizontalLine ((int) yOfDb (d), p.getX(), p.getRight());
    }
    g.restoreState();

    // axis labels
    g.setFont (juce::Font (juce::FontOptions (10.5f)));
    g.setColour (col::dim);
    for (double f : fmaj)
    {
        const juce::String t = f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f);
        g.drawText (t, (int) xOf (f) - 18, (int) p.getBottom() + 2, 36, 12, juce::Justification::centred);
    }
    for (double d = -std::floor (half / step) * step; d <= half + 1e-6; d += step)
        g.drawText ((d > 0.01 ? "+" : "") + juce::String ((int) std::round (d)), 0, (int) yOfDb (d) - 6, 30, 12, juce::Justification::right);
    {
        static const double rg[] = { 60.0, 90.0, 120.0 };
        const double range = rg[juce::jlimit (0, 2, proc.anaRange)];
        for (double d = -10.0; d > -range; d -= 20.0)
            g.drawText (juce::String ((int) d), (int) p.getRight() + 4, (int) yOfAna (d) - 6, 38, 12, juce::Justification::left);
    }

    // piano strip
    if (proc.pianoOn)
    {
        auto strip = juce::Rectangle<float> (p.getX(), p.getBottom() + 14.f, p.getWidth(), 20.f);
        g.setColour (juce::Colour (0xff0b0c10)); g.fillRect (strip);
        for (int midi = 12; midi <= 140; ++midi)
        {
            const double f0 = 440.0 * std::pow (2.0, (midi - 0.5 - 69) / 12.0), f1 = 440.0 * std::pow (2.0, (midi + 0.5 - 69) / 12.0);
            if (f1 < 10.0 || f0 > 30000.0) continue;
            const int n = midi % 12; const bool black = n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
            const float x0 = (float) xOf (f0), x1 = (float) xOf (f1);
            if (x1 - x0 < 1.5f) continue;
            g.setColour (black ? juce::Colour (0xff1c1f29) : juce::Colour (0xffd6d9e2));
            g.fillRect (x0, strip.getY() + (black ? 0.f : 0.f), x1 - x0 - 0.6f, black ? strip.getHeight() * 0.6f : strip.getHeight());
            if (n == 0 && x1 - x0 > 5.f) { g.setColour (juce::Colour (0xff3a3f52)); g.setFont (juce::Font (juce::FontOptions (8.5f))); g.drawText ("C" + juce::String (midi / 12 - 1), (int) x0, (int) strip.getBottom() - 10, 24, 10, juce::Justification::left, false); }
        }
    }

    // analyzer
    g.saveState(); g.reduceClipRegion (p.toNearestInt());
    if (proc.anaMode == 1 || proc.anaMode == 3) drawAnalyzer (g, AnalyzerCore::Pre, col::blue, true, proc.anaMode == 3 ? 0.18f : 0.28f);
    if (proc.anaMode == 2 || proc.anaMode == 3) drawAnalyzer (g, AnalyzerCore::Post, col::accent, true, 0.30f);
    if (proc.anaMode == 4) drawAnalyzer (g, AnalyzerCore::Sc, col::accent2, true, 0.3f);
    drawOverlays (g);

    // curves
    const int W = (int) p.getWidth();
    const int pts = juce::jmax (8, W / 2);
    std::vector<double> total ((size_t) pts + 1, 0.0);
    std::vector<double> fq ((size_t) pts + 1);
    for (int i = 0; i <= pts; ++i) fq[(size_t) i] = fOf (p.getX() + p.getWidth() * i / pts);
    for (int s = 0; s < kBands; ++s)
    {
        if (! slots[s].active) continue;
        juce::Path path;
        const bool sel = (s == selected);
        for (int i = 0; i <= pts; ++i)
        {
            const double db = evalDb (slots[s], fq[(size_t) i]);
            total[(size_t) i] += db;
            const float x = (float) (p.getX() + p.getWidth() * i / pts), y = (float) yOfDb (db);
            if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        juce::Path fillP (path);
        fillP.lineTo (p.getRight(), (float) yOfDb (0)); fillP.lineTo (p.getX(), (float) yOfDb (0)); fillP.closeSubPath();
        g.setColour (bandColour (s).withAlpha (sel ? 0.22f : 0.08f)); g.fillPath (fillP);
        if (sel) { g.setColour (bandColour (s).withAlpha (0.9f)); g.strokePath (path, juce::PathStrokeType (1.4f)); }
    }
    for (int s = kBands; s < kSlots; ++s)
    {
        if (! slots[s].active) continue;
        for (int i = 0; i <= pts; ++i) total[(size_t) i] += evalDb (slots[s], fq[(size_t) i]);
    }
    // smart / match preview (unfitted curve)
    if (showSmartCurve || showMatchCurve)
    {
        double c[kLearnBands];
        if (showSmartCurve) proc.getSmartCurve (c); else proc.getMatchCurve (c);
        juce::Path cp; bool first = true;
        for (int b = 0; b < kLearnBands; ++b)
        {
            const float x = (float) xOf (learnCenter (b)), y = (float) yOfDb (c[b]);
            if (first) { cp.startNewSubPath (x, y); first = false; } else cp.lineTo (x, y);
        }
        const float dash[] = { 5.f, 4.f };
        juce::Path dashed; juce::PathStrokeType (1.4f).createDashedStroke (dashed, cp, dash, 2);
        g.setColour (col::accent2.withAlpha (0.9f)); g.fillPath (dashed);
    }
    // total curve
    {
        juce::Path tp;
        for (int i = 0; i <= pts; ++i)
        {
            const float x = (float) (p.getX() + p.getWidth() * i / pts), y = (float) yOfDb (total[(size_t) i]);
            if (i == 0) tp.startNewSubPath (x, y); else tp.lineTo (x, y);
        }
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.strokePath (tp, juce::PathStrokeType (3.4f, juce::PathStrokeType::curved));
        g.setColour (juce::Colours::white.withAlpha (0.95f)); g.strokePath (tp, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
    }
    g.restoreState();

    // nodes
    for (int s = 0; s < kBands; ++s)
    {
        const auto& b = P.bands[s];
        if (! b.on) continue;
        const float x = (float) xOf (b.freq);
        const float y = (float) yOfDb (bandNodeDb (s));
        const bool sel = s == selected, hov = s == hover;
        const juce::Colour c = bandColour (s);
        if (b.dyn == DynKind::Dynamic)
        {
            // static target as a ghost ring + live position
            const float ys = (float) yOfDb (typeHasGain (b.type) ? b.gainDb * (proc.pc.scale->load() * 0.01f) : 0.0);
            g.setColour (c.withAlpha (0.35f)); g.drawEllipse (x - 6.f, ys - 6.f, 12.f, 12.f, 1.f);
            g.drawLine (x, ys, x, y, 1.f);
        }
        const float r = sel ? 9.f : hov ? 8.5f : 7.5f;
        if (sel || hov) { g.setColour (c.withAlpha (0.25f)); g.fillEllipse (x - r - 4, y - r - 4, (r + 4) * 2, (r + 4) * 2); }
        g.setColour (c); g.fillEllipse (x - r, y - r, r * 2, r * 2);
        if (b.dyn == DynKind::Spectral) { g.setColour (col::bg); g.drawEllipse (x - r + 2.5f, y - r + 2.5f, r * 2 - 5.f, r * 2 - 5.f, 1.2f); }
        g.setColour (col::bg); g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), 10.5f, juce::Font::bold)));
        g.drawText (juce::String (s + 1), (int) (x - r), (int) (y - r), (int) (r * 2), (int) (r * 2), juce::Justification::centred);
        if (P.solo == s) { g.setColour (juce::Colours::white); g.drawEllipse (x - r - 3, y - r - 3, (r + 3) * 2, (r + 3) * 2, 1.6f); }
        if (b.place != Place::Stereo)
        {
            g.setColour (col::text); g.setFont (juce::Font (juce::FontOptions (9.5f)));
            static const char* t[] = { "", "L", "R", "M", "S" };
            g.drawText (t[(int) b.place], (int) (x + r), (int) (y - r - 8), 12, 10, juce::Justification::left);
        }
    }

    // header info
    g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (11.f)));
    const int lat = proc.engine.getLatency();
    juce::String info = juce::String (proc.pc.phase->load() < 0.5f ? "Zero latency" : proc.pc.phase->load() < 1.5f ? "Natural phase" : "Linear phase")
                        + "  |  latency " + juce::String (lat) + " smp (" + juce::String (lat * 1000.0 / juce::jmax (1.0, fsNow), 1) + " ms)";
    if (proc.engine.getAutoGainDb() != 0.f && proc.pc.autogain->load() > 0.5f) info << "  |  auto gain " << juce::String (proc.engine.getAutoGainDb(), 1) << " dB";
    g.drawText (info, p.toNearestInt().reduced (8, 4), juce::Justification::topRight);

    if (tip.isNotEmpty())
    {
        const auto f = juce::Font (juce::FontOptions (12.f));
        const int w = (int) juce::GlyphArrangement::getStringWidth (f, tip) + 14;
        auto r = juce::Rectangle<float> (juce::jlimit (p.getX(), p.getRight() - w, tipPos.x + 14), juce::jlimit (p.getY(), p.getBottom() - 22.f, tipPos.y - 28), (float) w, 20.f);
        g.setColour (col::panel2.withAlpha (0.95f)); g.fillRoundedRectangle (r, 4.f);
        g.setColour (col::text); g.setFont (f); g.drawText (tip, r, juce::Justification::centred);
    }
}

// ---------------------------------------------------------------- interaction
int GraphView::hitTest (juce::Point<float> pt) const
{
    int best = -1; float bd = 15.f;
    for (int s = 0; s < kBands; ++s)
    {
        if (! evParams.bands[s].on) continue;
        const float x = (float) xOf (evParams.bands[s].freq), y = (float) yOfDb (bandNodeDb (s));
        const float d = pt.getDistanceFrom ({ x, y });
        if (d < bd || (s == selected && d < bd + 3.f)) { bd = d; best = s; }
    }
    return best;
}

void GraphView::setParam (const juce::String& id, float v, bool)
{
    if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}
void GraphView::beginGesture (const juce::String& id) { if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture(); }
void GraphView::endGesture (const juce::String& id) { if (auto* p = proc.apvts.getParameter (id)) p->endChangeGesture(); }

int GraphView::firstFreeBand() const
{
    for (int i = 0; i < kBands; ++i) if (proc.pc.band[i].on->load() < 0.5f) return i;
    return -1;
}

int GraphView::createBand (double freq, double gainDb, BandType t)
{
    const int i = firstFreeBand();
    if (i < 0) return -1;
    proc.undo.beginNewTransaction ("Add band");
    for (const char* sfx : { "type", "slope", "place", "dyn", "thr", "range", "atk", "rel", "below", "auto", "sc", "q", "gain" })
        if (auto* p = proc.apvts.getParameter (params::bid (i, sfx))) p->setValueNotifyingHost (p->getDefaultValue());
    setParam (params::bid (i, "type"), (float) (int) t);
    setParam (params::bid (i, "freq"), (float) freq);
    setParam (params::bid (i, "gain"), (float) gainDb);
    if (t == BandType::LowCut || t == BandType::HighCut) setParam (params::bid (i, "q"), 0.71f);
    if (t == BandType::LowShelf || t == BandType::HighShelf || t == BandType::TiltShelf) setParam (params::bid (i, "q"), 0.71f);
    setParam (params::bid (i, "on"), 1.f);
    return i;
}

void GraphView::deleteBand (int i)
{
    proc.undo.beginNewTransaction ("Delete band");
    setParam (params::bid (i, "on"), 0.f);
    if ((int) proc.pc.solo->load() == i + 1) setParam ("solo", 0.f);
    if (selected == i) { selected = -1; if (onSelect) onSelect (-1); }
}

void GraphView::mouseMove (const juce::MouseEvent& e)
{
    hover = hitTest (e.position);
    const double f = fOf (e.position.x);
    juce::String t;
    if (hover >= 0)
    {
        const auto& b = evParams.bands[hover];
        t = "Band " + juce::String (hover + 1) + "  " + freqText (b.freq) + "  " + typeName ((int) b.type);
        if (typeHasGain (b.type)) t << "  " << (b.gainDb > 0 ? "+" : "") << juce::String (b.gainDb, 1) << " dB";
        t << "  Q " << juce::String (b.q, 2);
    }
    else t = freqText (f) + "  " + noteName (f) + "  " + juce::String (dbOfY (e.position.y), 1) + " dB";
    tip = t; tipPos = e.position;
    setMouseCursor (hover >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
    repaint();
}

void GraphView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (e.mods.isPopupMenu())
    {
        const int h = hitTest (e.position);
        showMenu (h, e.position);
        return;
    }
    int h = hitTest (e.position);
    if (h < 0 && e.mods.isCommandDown())          // spectrum grab: snap to the nearest analyzer peak
    {
        const double f0 = fOf (e.position.x);
        double bestF = f0; float bestV = -300.f;
        for (double f = f0 / 1.4; f <= f0 * 1.4; f *= 1.01)
        {
            const float v = analyzerAt (proc.anaMode == 1 ? AnalyzerCore::Pre : AnalyzerCore::Post, f, f * 0.995, f * 1.005);
            if (v > bestV) { bestV = v; bestF = f; }
        }
        h = createBand (bestF, 0.0, BandType::Bell);
    }
    if (h >= 0)
    {
        selected = h; if (onSelect) onSelect (h);
        dragBand = h; dragStart = e.position;
        const auto& b = evParams.bands[h];
        dragFreq0 = b.freq; dragGain0 = b.gainDb; dragQ0 = b.q;
        qDrag = e.mods.isAltDown();
        proc.undo.beginNewTransaction ("Edit band");
        for (const char* sfx : { "freq", "gain", "q" }) beginGesture (params::bid (h, sfx));
    }
    else { selected = -1; if (onSelect) onSelect (-1); }
    repaint();
}

void GraphView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragBand < 0) return;
    const int i = dragBand;
    const auto& b = evParams.bands[i];
    const float fine = e.mods.isShiftDown() ? 0.1f : 1.f;
    const bool gainType = typeHasGain (b.type);
    const double dx = e.position.x - dragStart.x, dy = e.position.y - dragStart.y;
    // frequency
    const double x0 = xOf (dragFreq0) + dx * fine;
    setParam (params::bid (i, "freq"), (float) juce::jlimit (10.0, 30000.0, fOf (x0)));
    if (gainType && ! qDrag)
    {
        const double scale = juce::jmax (0.05, (double) proc.pc.scale->load() * 0.01);
        const double y0 = yOfDb (dragGain0 * scale) + dy * fine;
        setParam (params::bid (i, "gain"), (float) juce::jlimit (-30.0, 30.0, dbOfY (y0) / scale));
    }
    else
    {
        // vertical drag controls Q (resonance) for cuts / filters, or Q with alt
        const double q = dragQ0 * std::pow (2.0, -dy / 60.0 * fine);
        setParam (params::bid (i, "q"), (float) juce::jlimit (0.025, 40.0, q));
    }
    mouseMove (e);
}

void GraphView::mouseUp (const juce::MouseEvent&)
{
    if (dragBand >= 0) for (const char* sfx : { "freq", "gain", "q" }) endGesture (params::bid (dragBand, sfx));
    dragBand = -1; qDrag = false;
}

void GraphView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int h = hitTest (e.position);
    if (h >= 0) { deleteBand (h); return; }
    if (! plotArea().contains (e.position)) return;
    const int i = createBand (fOf (e.position.x), dbOfY (e.position.y) / juce::jmax (0.05, (double) proc.pc.scale->load() * 0.01));
    if (i >= 0) { selected = i; if (onSelect) onSelect (i); }
}

void GraphView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int i = hover >= 0 ? hover : selected;
    if (i < 0 || ! evParams.bands[i].on) return;
    const double q = evParams.bands[i].q * std::pow (1.12, (double) w.deltaY * (w.isReversed ? -4.0 : 4.0));
    proc.undo.beginNewTransaction ("Q");
    beginGesture (params::bid (i, "q"));
    setParam (params::bid (i, "q"), (float) juce::jlimit (0.025, 40.0, q));
    endGesture (params::bid (i, "q"));
}

bool GraphView::keyPressed (const juce::KeyPress& k)
{
    if (selected < 0) return false;
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { deleteBand (selected); return true; }
    const auto& b = evParams.bands[selected];
    const float fine = k.getModifiers().isShiftDown() ? 0.1f : 1.f;
    if (k.getKeyCode() == juce::KeyPress::leftKey || k.getKeyCode() == juce::KeyPress::rightKey)
    {
        const double d = (k.getKeyCode() == juce::KeyPress::leftKey ? -1.0 : 1.0) * 0.01 * fine;
        setParam (params::bid (selected, "freq"), (float) juce::jlimit (10.0, 30000.0, b.freq * std::pow (2.0, d * 12.0)));
        return true;
    }
    if (k.getKeyCode() == juce::KeyPress::upKey || k.getKeyCode() == juce::KeyPress::downKey)
    {
        const float d = (k.getKeyCode() == juce::KeyPress::upKey ? 0.5f : -0.5f) * fine;
        setParam (params::bid (selected, "gain"), juce::jlimit (-30.f, 30.f, b.gainDb + d));
        return true;
    }
    return false;
}

void GraphView::showMenu (int band, juce::Point<float> where)
{
    juce::PopupMenu m;
    if (band < 0)
    {
        m.addSectionHeader ("Add band here");
        juce::PopupMenu t; for (int i = 0; i < kNumTypes; ++i) t.addItem (100 + i, typeName (i));
        m.addSubMenu ("Add band", t);
        m.addSeparator();
        juce::PopupMenu rng; const char* rn[] = { "+/- 3 dB", "+/- 6 dB", "+/- 12 dB", "+/- 30 dB" };
        for (int i = 0; i < 4; ++i) rng.addItem (200 + i, rn[i], true, proc.dbRange == i);
        m.addSubMenu ("EQ display range", rng);
        m.addItem (210, "Piano keyboard", true, proc.pianoOn);
    }
    else
    {
        selected = band; if (onSelect) onSelect (band);
        const auto& b = evParams.bands[band];
        m.addSectionHeader ("Band " + juce::String (band + 1));
        juce::PopupMenu t; for (int i = 0; i < kNumTypes; ++i) t.addItem (100 + i, typeName (i), true, (int) b.type == i);
        m.addSubMenu ("Shape", t);
        if (typeHasSlope (b.type)) { juce::PopupMenu s; for (int i = 0; i < kNumSlopes; ++i) s.addItem (300 + i, slopeName (i), true, b.slope == i); m.addSubMenu ("Slope", s); }
        juce::PopupMenu pl; for (int i = 0; i < 5; ++i) pl.addItem (400 + i, placeName (i), true, (int) b.place == i); m.addSubMenu ("Stereo placement", pl);
        juce::PopupMenu d; d.addItem (500, "Static", true, b.dyn == DynKind::Off); d.addItem (501, "Dynamic", true, b.dyn == DynKind::Dynamic); d.addItem (502, "Spectral", true, b.dyn == DynKind::Spectral);
        m.addSubMenu ("Dynamics", d);
        m.addSeparator();
        m.addItem (600, "Solo (listen to band)", true, (int) proc.pc.solo->load() == band + 1);
        m.addItem (601, "Delete band");
    }
    juce::Component::SafePointer<GraphView> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (juce::Rectangle<int> ((int) where.x, (int) where.y, 1, 1).translated (getScreenX(), getScreenY())),
                     [safe, band, where] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& s = *safe;
        if (band < 0)
        {
            if (r >= 100 && r < 110)
            {
                const int i = s.createBand (s.fOf (where.x), s.dbOfY (where.y), (BandType) (r - 100));
                if (i >= 0) { s.selected = i; if (s.onSelect) s.onSelect (i); }
            }
            else if (r >= 200 && r < 204) s.proc.dbRange = r - 200;
            else if (r == 210) s.proc.pianoOn = ! s.proc.pianoOn;
            return;
        }
        s.proc.undo.beginNewTransaction ("Band menu");
        if (r >= 100 && r < 110) s.setParam (params::bid (band, "type"), (float) (r - 100));
        else if (r >= 300 && r < 309) s.setParam (params::bid (band, "slope"), (float) (r - 300));
        else if (r >= 400 && r < 405) s.setParam (params::bid (band, "place"), (float) (r - 400));
        else if (r >= 500 && r < 503) s.setParam (params::bid (band, "dyn"), (float) (r - 500));
        else if (r == 600) s.setParam ("solo", (int) s.proc.pc.solo->load() == band + 1 ? 0.f : (float) (band + 1));
        else if (r == 601) s.deleteBand (band);
    });
}
