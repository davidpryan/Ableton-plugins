#include "Displays.h"
#include "../dsp/Filter.h"
#include "../dsp/Envelope.h"
#include "../dsp/Oscillator.h"

namespace tessera::ui
{

//==============================================================================
// WavetableView
//==============================================================================
WavetableView::WavetableView (UiContext& c, int o)
    : Animated (c.hub, *this), ctx (c), osc (o), posPid (oscParam (o, PID::oscAPos))
{
    setTooltip (help::forTopic ("wavetable"));
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

juce::Path WavetableView::framePath (const std::vector<float>& a, const std::vector<float>* b, float t, bool closed) const
{
    constexpr int N = 160;
    juce::Path p;
    const int len = (int) a.size();
    if (len < 2) return p;
    for (int i = 0; i < N; ++i)
    {
        const float fx = (float) i / (float) (N - 1);
        const float fi = fx * (float) (len - 1);
        const int i0 = (int) fi;
        const int i1 = juce::jmin (len - 1, i0 + 1);
        const float fr = fi - (float) i0;
        float v = a[(size_t) i0] + (a[(size_t) i1] - a[(size_t) i0]) * fr;
        if (b != nullptr && (int) b->size() == len)
        {
            const float w = (*b)[(size_t) i0] + ((*b)[(size_t) i1] - (*b)[(size_t) i0]) * fr;
            v += (w - v) * t;
        }
        v = juce::jlimit (-1.2f, 1.2f, v);
        if (i == 0) p.startNewSubPath (fx, -v); else p.lineTo (fx, -v);
    }
    if (closed) { p.lineTo (1.0f, 1.0f); p.lineTo (0.0f, 1.0f); p.closeSubPath(); }
    return p;
}

void WavetableView::rebuildStack()
{
    stack.clear(); stackFill.clear();
    auto* t = ctx.proc.getWavetableSlot (osc).get();
    numFrames = 0;
    if (t == nullptr) return;
    tableName = t->getName();
    const auto& fr = t->getSourceFrames();
    const int n = (int) fr.size();
    numFrames = n;
    const int m = juce::jmin (24, n);
    for (int k = 0; k < m; ++k)
    {
        const int fi = m == 1 ? 0 : juce::roundToInt ((float) k * (float) (n - 1) / (float) (m - 1));
        stack.push_back (framePath (fr[(size_t) fi], nullptr, 0.0f, false));
        stackFill.push_back (framePath (fr[(size_t) fi], nullptr, 0.0f, true));
    }
}

void WavetableView::rebuildSample()
{
    samplePath.clear();
    sampleName = {};
    auto* s = ctx.proc.getSampleSlot (osc).get();
    if (s == nullptr || s->buffer.getNumSamples() < 2) return;
    sampleName = s->name;
    const int cols = 300;
    const int n = s->buffer.getNumSamples();
    const float* d = s->buffer.getReadPointer (0);
    std::vector<float> top ((size_t) cols), bot ((size_t) cols);
    for (int c = 0; c < cols; ++c)
    {
        const int a = (int) ((int64_t) n * c / cols), b = juce::jmax (a + 1, (int) ((int64_t) n * (c + 1) / cols));
        float mn = 0, mx = 0;
        const int step = juce::jmax (1, (b - a) / 64);
        for (int i = a; i < b; i += step) { mn = juce::jmin (mn, d[i]); mx = juce::jmax (mx, d[i]); }
        top[(size_t) c] = mx; bot[(size_t) c] = mn;
    }
    samplePath.startNewSubPath (0.0f, -top[0]);
    for (int c = 1; c < cols; ++c) samplePath.lineTo ((float) c / (float) (cols - 1), -top[(size_t) c]);
    for (int c = cols - 1; c >= 0; --c) samplePath.lineTo ((float) c / (float) (cols - 1), -bot[(size_t) c]);
    samplePath.closeSubPath();
}

void WavetableView::tick()
{
    const int engine = ctx.getInt (oscParam (osc, PID::oscAEngine));
    const int wv = ctx.proc.getWavetableSlot (osc).version.load();
    const int sv = ctx.proc.getSampleSlot (osc).version.load();
    bool need = false;
    if (wv != builtWtVersion || stackDirty) { builtWtVersion = wv; stackDirty = false; rebuildStack(); need = true; }
    if (sv != builtSampleVersion) { builtSampleVersion = sv; rebuildSample(); need = true; }
    if (engine != builtEngine) { builtEngine = engine; need = true; }
    const float pos = ctx.modNorm (posPid), base = ctx.getNorm (posPid);
    if (std::abs (pos - lastPos) > 0.0008f || std::abs (base - lastBase) > 0.0008f) { lastPos = pos; lastBase = base; need = true; }
    if (need) repaint();
}

void WavetableView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::field);
    g.fillRoundedRectangle (b, 4.0f);
    g.saveState();
    g.reduceClipRegion (getLocalBounds());
    // tile grid
    g.setColour (col::edge.withAlpha (0.35f));
    for (float x = 20.0f; x < b.getWidth(); x += 20.0f) g.drawVerticalLine ((int) x, 0.0f, b.getHeight());
    for (float y = 20.0f; y < b.getHeight(); y += 20.0f) g.drawHorizontalLine ((int) y, 0.0f, b.getWidth());

    const int engine = ctx.getInt (oscParam (osc, PID::oscAEngine));
    const bool on = ctx.getBool (oscParam (osc, PID::oscAOn));
    const float dim = on ? 1.0f : 0.45f;
    const float pos = lastPos < 0 ? ctx.modNorm (posPid) : lastPos;
    const float base = ctx.getNorm (posPid);

    if (engine == 0)
    {
        if (numFrames > 0)
        {
            const float wW = b.getWidth() * 0.78f, wH = b.getHeight() * 0.16f;
            const float dx = b.getWidth() * 0.17f, dy = b.getHeight() * 0.50f;
            const float ox = b.getX() + 8.0f, oy = b.getBottom() - 8.0f - wH;
            const int m = (int) stack.size();
            for (int k = m - 1; k >= 0; --k)
            {
                const float t = m > 1 ? (float) k / (float) (m - 1) : 0.0f;
                const auto tr = juce::AffineTransform::scale (wW, wH).translated (ox + dx * t, oy - dy * t);
                g.setColour (col::field.withAlpha (0.92f));
                g.fillPath (stackFill[(size_t) k], tr);
                g.setColour (col::accent.withAlpha ((0.80f - 0.55f * t) * dim));
                g.strokePath (stack[(size_t) k], juce::PathStrokeType (1.1f), tr);
            }
            // current frame (modulated)
            if (auto* wt = ctx.proc.getWavetableSlot (osc).get())
            {
                // use the live table's own frame count: the cached stack may be from a table that was just replaced
                const auto& fr = wt->getSourceFrames();
                const int nF = (int) fr.size();
                const float ff = juce::jlimit (0.0f, 1.0f, pos) * (float) (nF - 1);
                const int f0 = juce::jlimit (0, nF - 1, (int) ff), f1 = juce::jmin (nF - 1, f0 + 1);
                const auto p = framePath (fr[(size_t) f0], &fr[(size_t) f1], ff - (float) f0, false);
                const auto tr = juce::AffineTransform::scale (wW, wH).translated (ox + dx * pos, oy - dy * pos);
                g.setColour (juce::Colours::white.withAlpha (0.18f * dim));
                g.strokePath (p, juce::PathStrokeType (5.0f), tr);
                g.setColour (juce::Colour (0xffd8fffa).withAlpha (dim));
                g.strokePath (p, juce::PathStrokeType (1.8f), tr);
                if (std::abs (pos - base) > 0.004f)
                {
                    const auto pb = framePath (fr[(size_t) juce::jlimit (0, nF - 1, juce::roundToInt (juce::jlimit (0.0f, 1.0f, base) * (float) (nF - 1)))], nullptr, 0.0f, false);
                    g.setColour (col::warn.withAlpha (0.5f * dim));
                    g.strokePath (pb, juce::PathStrokeType (1.0f), juce::AffineTransform::scale (wW, wH).translated (ox + dx * base, oy - dy * base));
                }
            }
            g.setColour (col::textDim);
            g.setFont (uiFont (10.5f));
            g.drawText (tableName, juce::Rectangle<float> (b.getX() + 8.0f, b.getY() + 4.0f, b.getWidth() * 0.6f, 14.0f), juce::Justification::centredLeft, true);
            g.drawText ("Frame " + juce::String (juce::roundToInt (pos * (float) (numFrames - 1)) + 1) + " / " + juce::String (numFrames),
                        juce::Rectangle<float> (b.getRight() - 110.0f, b.getY() + 4.0f, 102.0f, 14.0f), juce::Justification::centredRight, true);
        }
        else
        {
            g.setColour (col::textFaint); g.setFont (uiFont (12.0f));
            g.drawText ("No wavetable", getLocalBounds(), juce::Justification::centred);
        }
    }
    else
    {
        const auto area = b.reduced (8.0f, 22.0f);
        if (! samplePath.isEmpty())
        {
            const auto tr = juce::AffineTransform::scale (area.getWidth(), area.getHeight() * 0.5f).translated (area.getX(), area.getCentreY());
            g.setColour (col::accent.withAlpha (0.35f * dim));
            g.fillPath (samplePath, tr);
            g.setColour (col::accent.withAlpha (0.9f * dim));
            g.strokePath (samplePath, juce::PathStrokeType (1.0f), tr);
        }
        else { g.setColour (col::textFaint); g.setFont (uiFont (12.0f)); g.drawText ("No sample loaded", getLocalBounds(), juce::Justification::centred); }
        if (engine == 2)
        {
            const float spray = ctx.modNorm (oscParam (osc, PID::oscAGrainSpray));
            const float cx = area.getX() + pos * area.getWidth();
            g.setColour (col::warn.withAlpha (0.12f));
            g.fillRect (juce::Rectangle<float> (cx - spray * 0.5f * area.getWidth(), area.getY(), spray * area.getWidth(), area.getHeight()).getIntersection (area));
        }
        const float mx = area.getX() + pos * area.getWidth();
        g.setColour (juce::Colour (0xffd8fffa).withAlpha (dim));
        g.drawLine (mx, area.getY() - 4.0f, mx, area.getBottom() + 4.0f, 1.8f);
        if (std::abs (pos - base) > 0.004f)
        {
            g.setColour (col::warn.withAlpha (0.5f * dim));
            const float bx = area.getX() + base * area.getWidth();
            g.drawLine (bx, area.getY(), bx, area.getBottom(), 1.0f);
        }
        g.setColour (col::textDim); g.setFont (uiFont (10.5f));
        g.drawText ((engine == 2 ? "Granular: " : "Sample: ") + sampleName, juce::Rectangle<float> (b.getX() + 8.0f, b.getY() + 4.0f, b.getWidth() - 16.0f, 14.0f), juce::Justification::centredLeft, true);
    }
    g.restoreState();
    g.setColour (dragging ? col::accent : col::edge);
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
}

void WavetableView::setPosFromMouse (const juce::MouseEvent& e)
{
    ctx.setNorm (posPid, (float) (e.x - 8) / juce::jmax (1.0f, (float) getWidth() - 16.0f));
    repaint();
}

void WavetableView::mouseDown (const juce::MouseEvent& e)
{
    dragging = true;
    ctx.beginEdit (posPid);
    setPosFromMouse (e);
}
void WavetableView::mouseDrag (const juce::MouseEvent& e) { if (dragging) setPosFromMouse (e); }
void WavetableView::mouseUp (const juce::MouseEvent&) { if (dragging) { dragging = false; ctx.endEdit (posPid); repaint(); } }

//==============================================================================
// FilterView
//==============================================================================
FilterView::FilterView (UiContext& c, int fi) : Animated (c.hub, *this), ctx (c), f (fi)
{
    setTooltip ("Live frequency response of this filter. The bright line is the modulated cutoff.");
}

void FilterView::recompute (float cutoff)
{
    MultiFilter::computeResponse ((FilterType) ctx.getInt (filterParam (f, PID::flt1Type)), cutoff,
                                  ctx.modNorm (filterParam (f, PID::flt1Res)), ctx.modNorm (filterParam (f, PID::flt1Drive)),
                                  ctx.modNorm (filterParam (f, PID::flt1Var)), ctx.sampleRate(), mags.data(), kPoints);
}

void FilterView::tick()
{
    const auto cp = filterParam (f, PID::flt1Cutoff);
    const float cut = ctx.proc.getParams().fromNormalised (cp, ctx.modNorm (cp));
    const float baseCut = ctx.getPlain (cp);
    const float res = ctx.modNorm (filterParam (f, PID::flt1Res)), drv = ctx.modNorm (filterParam (f, PID::flt1Drive)), mor = ctx.modNorm (filterParam (f, PID::flt1Var));
    const int type = ctx.getInt (filterParam (f, PID::flt1Type));
    on = ctx.getBool (filterParam (f, PID::flt1On));
    if (type != lastType || std::abs (cut - lastCut) > cut * 0.002f || std::abs (res - lastRes) > 0.002f
        || std::abs (drv - lastDrive) > 0.002f || std::abs (mor - lastMorph) > 0.002f || ! juce::exactlyEqual (baseCut, lastBaseCut) || on != lastOn)
    {
        lastType = type; lastCut = cut; lastRes = res; lastDrive = drv; lastMorph = mor; lastBaseCut = baseCut; lastOn = on;
        recompute (cut);
        repaint();
    }
}

void FilterView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::field);
    g.fillRoundedRectangle (b, 4.0f);
    const auto a = b.reduced (2.0f);
    constexpr float dbLo = -40.0f, dbHi = 20.0f;
    auto xOf = [&] (float hz) { return a.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * a.getWidth(); };
    auto yOf = [&] (float db) { return a.getBottom() - (juce::jlimit (dbLo, dbHi, db) - dbLo) / (dbHi - dbLo) * a.getHeight(); };
    g.setColour (col::edge.withAlpha (0.5f));
    for (float hz : { 100.0f, 1000.0f, 10000.0f }) g.drawVerticalLine ((int) xOf (hz), a.getY(), a.getBottom());
    for (float db : { -24.0f, -12.0f, 0.0f, 12.0f }) g.drawHorizontalLine ((int) yOf (db), a.getX(), a.getRight());
    g.setColour (col::textFaint); g.setFont (uiFont (9.5f));
    g.drawText ("100", juce::Rectangle<float> (xOf (100.0f) + 2.0f, a.getBottom() - 12.0f, 28.0f, 11.0f), juce::Justification::left);
    g.drawText ("1k", juce::Rectangle<float> (xOf (1000.0f) + 2.0f, a.getBottom() - 12.0f, 28.0f, 11.0f), juce::Justification::left);
    g.drawText ("10k", juce::Rectangle<float> (xOf (10000.0f) + 2.0f, a.getBottom() - 12.0f, 28.0f, 11.0f), juce::Justification::left);

    const float alpha = on ? 1.0f : 0.35f;
    juce::Path line, fill;
    for (int i = 0; i < kPoints; ++i)
    {
        const float x = a.getX() + (float) i / (float) (kPoints - 1) * a.getWidth();
        const float y = yOf (mags[(size_t) i]);
        if (i == 0) { line.startNewSubPath (x, y); fill.startNewSubPath (x, a.getBottom()); fill.lineTo (x, y); }
        else { line.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (a.getRight(), a.getBottom()); fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (col::accent.withAlpha (0.32f * alpha), 0, a.getY(), col::accent.withAlpha (0.02f), 0, a.getBottom(), false));
    g.fillPath (fill);
    g.setColour (col::accent.withAlpha (alpha));
    g.strokePath (line, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
    if (lastBaseCut > 0.0f)
    {
        g.setColour (col::warn.withAlpha (0.35f * alpha));
        g.drawVerticalLine ((int) xOf (juce::jlimit (20.0f, 20000.0f, lastBaseCut)), a.getY(), a.getBottom());
        g.setColour (juce::Colours::white.withAlpha (0.55f * alpha));
        g.drawVerticalLine ((int) xOf (juce::jlimit (20.0f, 20000.0f, lastCut)), a.getY(), a.getBottom());
    }
    g.setColour (col::edge);
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
}

//==============================================================================
// EnvView
//==============================================================================
static constexpr float kEnvExp = 0.35f;
static float envW (float t, float maxT) { return std::pow (juce::jlimit (0.0f, 1.0f, t / maxT), kEnvExp); }
static float envT (float w, float maxT) { return maxT * std::pow (juce::jlimit (0.0f, 1.0f, w), 1.0f / kEnvExp); }

EnvView::EnvView (UiContext& c, int e) : Animated (c.hub, *this), ctx (c), env (e)
{
    pAttack = envParam (e, PID::env1Attack); pHold = envParam (e, PID::env1Hold); pDecay = envParam (e, PID::env1Decay);
    pSustain = envParam (e, PID::env1Sustain); pRelease = envParam (e, PID::env1Release);
    pAC = envParam (e, PID::env1ACurve); pDC = envParam (e, PID::env1DCurve); pRC = envParam (e, PID::env1RCurve);
    setTooltip (help::forTopic ("enveditor"));
}

EnvView::Geo EnvView::geo() const
{
    Geo g;
    const auto a = getLocalBounds().toFloat().reduced (14.0f, 14.0f);
    g.x0 = a.getX(); g.top = a.getY(); g.bottom = a.getBottom();
    g.sustainW = a.getWidth() * 0.10f;
    g.segW = (a.getWidth() - g.sustainW) * 0.25f;
    g.xA = g.x0 + g.segW * envW (ctx.getPlain (pAttack), 20.0f);
    g.xH = g.xA + g.segW * envW (ctx.getPlain (pHold), 10.0f);
    g.xD = g.xH + g.segW * envW (ctx.getPlain (pDecay), 20.0f);
    g.xS = g.xD + g.sustainW;
    g.xR = g.xS + g.segW * envW (ctx.getPlain (pRelease), 20.0f);
    return g;
}

// handle ids: 0 attack end, 1 hold end, 2 decay end (+sustain), 3 release end, 4 attack curve, 5 decay curve, 6 release curve
int EnvView::hit (juce::Point<float> p) const
{
    const auto g = geo();
    const float sus = ctx.getPlain (pSustain);
    const float yS = g.bottom - sus * (g.bottom - g.top);
    const juce::Point<float> pts[4] = { { g.xA, g.top }, { g.xH, g.top }, { g.xD, yS }, { g.xR, g.bottom } };
    int best = -1; float bd = 11.0f;
    for (int i = 0; i < 4; ++i) { const float d = p.getDistanceFrom (pts[i]); if (d < bd) { bd = d; best = i; } }
    if (best >= 0) return best;
    const float H = g.bottom - g.top;
    auto curvePt = [&] (float x0, float x1, float level) { return juce::Point<float> ((x0 + x1) * 0.5f, g.bottom - level * H); };
    const juce::Point<float> cps[3] = {
        curvePt (g.x0, g.xA, Envelope::shape (0.5f, -ctx.getPlain (pAC))),
        curvePt (g.xH, g.xD, 1.0f + (sus - 1.0f) * Envelope::shape (0.5f, ctx.getPlain (pDC))),
        curvePt (g.xS, g.xR, sus * (1.0f - Envelope::shape (0.5f, ctx.getPlain (pRC)))) };
    for (int i = 0; i < 3; ++i) { const float d = p.getDistanceFrom (cps[i]); if (d < bd + 1.0f) return 4 + i; }
    return -1;
}

void EnvView::tick()
{
    const float lv = ctx.proc.getEngine().sourceDisplay[(size_t) ((int) ModSource::Env1 + env)].load (std::memory_order_relaxed);
    if (std::abs (lv - lastLevel) > 0.004f) { lastLevel = lv; repaint(); }
}

void EnvView::paint (juce::Graphics& gr)
{
    auto b = getLocalBounds().toFloat();
    gr.setColour (col::field);
    gr.fillRoundedRectangle (b, 4.0f);
    const auto g = geo();
    const float H = g.bottom - g.top;
    const float sus = ctx.getPlain (pSustain);
    const float ac = ctx.getPlain (pAC), dc = ctx.getPlain (pDC), rc = ctx.getPlain (pRC);
    const auto c = modSourceColour ((ModSource) ((int) ModSource::Env1 + env));

    gr.setColour (col::edge.withAlpha (0.45f));
    for (int i = 0; i <= 4; ++i) gr.drawHorizontalLine ((int) (g.top + H * (float) i / 4.0f), g.x0, b.getRight() - 6.0f);
    for (float x = g.x0; x < b.getRight() - 6.0f; x += 40.0f) gr.drawVerticalLine ((int) x, g.top, g.bottom);

    juce::Path line;
    auto Y = [&] (float level) { return g.bottom - level * H; };
    line.startNewSubPath (g.x0, g.bottom);
    constexpr int N = 28;
    for (int i = 1; i <= N; ++i) { const float t = (float) i / N; line.lineTo (g.x0 + (g.xA - g.x0) * t, Y (Envelope::shape (t, -ac))); }
    line.lineTo (g.xH, g.top);
    for (int i = 1; i <= N; ++i) { const float t = (float) i / N; line.lineTo (g.xH + (g.xD - g.xH) * t, Y (1.0f + (sus - 1.0f) * Envelope::shape (t, dc))); }
    line.lineTo (g.xS, Y (sus));
    for (int i = 1; i <= N; ++i) { const float t = (float) i / N; line.lineTo (g.xS + (g.xR - g.xS) * t, Y (sus * (1.0f - Envelope::shape (t, rc)))); }
    juce::Path fill (line);
    fill.lineTo (g.x0, g.bottom); fill.closeSubPath();
    gr.setGradientFill (juce::ColourGradient (c.withAlpha (0.35f), 0, g.top, c.withAlpha (0.03f), 0, g.bottom, false));
    gr.fillPath (fill);
    gr.setColour (c);
    gr.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));

    // dashed sustain guide
    gr.setColour (c.withAlpha (0.3f));
    const float dash[] = { 3.0f, 3.0f };
    gr.drawDashedLine (juce::Line<float> (g.xD, Y (sus), g.xS, Y (sus)), dash, 2, 1.0f);

    auto dot = [&] (float x, float y, int id)
    {
        const bool lit = hot == id || active == id;
        gr.setColour (c.withAlpha (lit ? 0.35f : 0.0f));
        gr.fillEllipse (x - 9.0f, y - 9.0f, 18.0f, 18.0f);
        gr.setColour (juce::Colour (0xff10151a));
        gr.fillEllipse (x - 5.5f, y - 5.5f, 11.0f, 11.0f);
        gr.setColour (lit ? juce::Colours::white : c);
        gr.drawEllipse (x - 5.5f, y - 5.5f, 11.0f, 11.0f, 2.0f);
    };
    dot (g.xA, g.top, 0); dot (g.xH, g.top, 1); dot (g.xD, Y (sus), 2); dot (g.xR, g.bottom, 3);

    auto diamond = [&] (float x, float y, int id)
    {
        const bool lit = hot == id || active == id;
        juce::Path d;
        d.addQuadrilateral (x, y - 5.0f, x + 5.0f, y, x, y + 5.0f, x - 5.0f, y);
        gr.setColour (lit ? juce::Colours::white : c.withAlpha (0.8f));
        gr.fillPath (d);
    };
    diamond ((g.x0 + g.xA) * 0.5f, Y (Envelope::shape (0.5f, -ac)), 4);
    diamond ((g.xH + g.xD) * 0.5f, Y (1.0f + (sus - 1.0f) * Envelope::shape (0.5f, dc)), 5);
    diamond ((g.xS + g.xR) * 0.5f, Y (sus * (1.0f - Envelope::shape (0.5f, rc))), 6);

    // live level
    if (lastLevel > 0.001f)
    {
        const float x = b.getRight() - 8.0f;
        gr.setColour (c.withAlpha (0.25f));
        gr.fillRoundedRectangle (x - 2.0f, g.top, 4.0f, H, 2.0f);
        gr.setColour (c);
        gr.fillRoundedRectangle (x - 2.0f, Y (lastLevel), 4.0f, lastLevel * H, 2.0f);
    }
    gr.setColour (col::textDim);
    gr.setFont (uiFont (10.5f, true));
    gr.drawText (env == 0 ? "ENV 1  (AMP)" : "ENV " + juce::String (env + 1), juce::Rectangle<float> (b.getRight() - 124.0f, b.getY() + 3.0f, 100.0f, 13.0f), juce::Justification::centredRight);
    gr.setColour (col::edge);
    gr.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
}

void EnvView::mouseMove (const juce::MouseEvent& e)
{
    const int h = hit (e.position);
    if (h != hot) { hot = h; repaint(); }
}

void EnvView::mouseDown (const juce::MouseEvent& e)
{
    active = hit (e.position);
    if (active < 0) return;
    const PID ps[7] = { pAttack, pHold, pDecay, pRelease, pAC, pDC, pRC };
    ctx.beginEdit (ps[active]);
    if (active == 2) ctx.beginEdit (pSustain);
    if (active >= 4) startCurve = ctx.getPlain (ps[active]);
}

void EnvView::mouseDrag (const juce::MouseEvent& e)
{
    if (active < 0) return;
    const auto g = geo();
    const float H = g.bottom - g.top;
    switch (active)
    {
        case 0: ctx.setPlain (pAttack, envT ((e.position.x - g.x0) / g.segW, 20.0f)); break;
        case 1: ctx.setPlain (pHold, envT ((e.position.x - g.xA) / g.segW, 10.0f)); break;
        case 2:
            ctx.setPlain (pDecay, envT ((e.position.x - g.xH) / g.segW, 20.0f));
            ctx.setPlain (pSustain, juce::jlimit (0.0f, 1.0f, (g.bottom - e.position.y) / H));
            break;
        case 3: ctx.setPlain (pRelease, envT ((e.position.x - g.xS) / g.segW, 20.0f)); break;
        case 4: ctx.setPlain (pAC, juce::jlimit (-1.0f, 1.0f, startCurve + (float) e.getDistanceFromDragStartY() / 70.0f)); break;
        case 5: ctx.setPlain (pDC, juce::jlimit (-1.0f, 1.0f, startCurve + (float) e.getDistanceFromDragStartY() / 70.0f)); break;
        case 6: ctx.setPlain (pRC, juce::jlimit (-1.0f, 1.0f, startCurve + (float) e.getDistanceFromDragStartY() / 70.0f)); break;
        default: break;
    }
    repaint();
}

void EnvView::mouseUp (const juce::MouseEvent&)
{
    if (active < 0) return;
    const PID ps[7] = { pAttack, pHold, pDecay, pRelease, pAC, pDC, pRC };
    ctx.endEdit (ps[active]);
    if (active == 2) ctx.endEdit (pSustain);
    active = -1;
    repaint();
}

void EnvView::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int h = hit (e.position);
    if (h >= 4) { const PID ps[3] = { pAC, pDC, pRC }; ctx.setPlainGesture (ps[h - 4], spec (ps[h - 4]).defaultValue); }
}

//==============================================================================
// LfoView
//==============================================================================
LfoView::LfoView (UiContext& c, int i) : Animated (c.hub, *this), ctx (c), lfo (i)
{
    setTooltip (help::forTopic ("lfoeditor"));
    reloadFromBank();
}

void LfoView::reloadFromBank()
{
    seenVersion = ctx.proc.getLfoShapes().version.load();
    shape = ctx.proc.getLfoShapes().getShape (lfo);
    repaint();
}

void LfoView::applyPreset (int index)
{
    shape = LfoShape::preset (index);
    commit();
}

void LfoView::commit()
{
    ctx.proc.getLfoShapes().setShape (lfo, shape);
    seenVersion = ctx.proc.getLfoShapes().version.load();
    repaint();
}

float LfoView::snap (float v, bool force) const
{
    if (grid <= 0) return juce::jlimit (0.0f, 1.0f, v);
    if (! force && juce::ModifierKeys::currentModifiers.isAltDown()) return juce::jlimit (0.0f, 1.0f, v);
    return juce::jlimit (0.0f, 1.0f, std::round (v * (float) grid) / (float) grid);
}

void LfoView::tick()
{
    if (ctx.proc.getLfoShapes().version.load() != seenVersion && dragPoint < 0 && dragSeg < 0) reloadFromBank();
    const float ph = ctx.proc.getEngine().lfoPhaseDisplay[(size_t) lfo].load (std::memory_order_relaxed);
    if (std::abs (ph - lastPhase) > 0.0005f) { lastPhase = ph; repaint(); }
}

int LfoView::hitPoint (juce::Point<float> p) const
{
    int best = -1; float bd = 10.0f;
    for (int i = 0; i < (int) shape.points.size(); ++i)
    {
        const auto& q = shape.points[(size_t) i];
        const float d = p.getDistanceFrom (toScreen (q.x, q.y));
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

int LfoView::hitSegment (juce::Point<float> p) const
{
    const auto a = area();
    const float x = (p.x - a.getX()) / a.getWidth();
    for (int i = 0; i + 1 < (int) shape.points.size(); ++i)
    {
        const auto& s0 = shape.points[(size_t) i]; const auto& s1 = shape.points[(size_t) i + 1];
        if (x >= s0.x && x <= s1.x && s1.x - s0.x > 1.0e-4f)
        {
            const float y = shape.evaluate (x);
            if (std::abs (toScreen (x, y).y - p.y) < 9.0f && std::abs (s1.y - s0.y) > 0.002f) return i;
        }
    }
    return -1;
}

void LfoView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::field);
    g.fillRoundedRectangle (b, 4.0f);
    const auto a = area();
    const auto c = modSourceColour ((ModSource) ((int) ModSource::Lfo1 + lfo));

    // grid
    const int gdiv = grid > 0 ? grid : 4;
    for (int i = 0; i <= gdiv; ++i)
    {
        const float x = a.getX() + a.getWidth() * (float) i / (float) gdiv;
        const float y = a.getY() + a.getHeight() * (float) i / (float) gdiv;
        g.setColour (col::edge.withAlpha (i % juce::jmax (1, gdiv / 4) == 0 ? 0.6f : 0.28f));
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
    }

    juce::Path line, fill;
    constexpr int N = 220;
    for (int i = 0; i <= N; ++i)
    {
        const float x = (float) i / N;
        const auto p = toScreen (x, shape.evaluate (x));
        if (i == 0) { line.startNewSubPath (p); fill.startNewSubPath (p.x, a.getBottom()); fill.lineTo (p); }
        else { line.lineTo (p); fill.lineTo (p); }
    }
    fill.lineTo (a.getRight(), a.getBottom()); fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.32f), 0, a.getY(), c.withAlpha (0.02f), 0, a.getBottom(), false));
    g.fillPath (fill);
    g.setColour (c);
    g.strokePath (line, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));

    if (shape.kind != LfoShape::Kind::Drawn)
    {
        g.setColour (col::bg.withAlpha (0.7f));
        g.fillRoundedRectangle (juce::Rectangle<float> (170.0f, 22.0f).withCentre (b.getCentre()), 4.0f);
        g.setColour (col::text); g.setFont (uiFont (11.5f, true));
        g.drawText (shape.kind == LfoShape::Kind::SampleAndHold ? "Sample & Hold (random steps)" : "Smooth random",
                    juce::Rectangle<float> (220.0f, 22.0f).withCentre (b.getCentre()), juce::Justification::centred);
    }

    for (int i = 0; i < (int) shape.points.size(); ++i)
    {
        const auto& q = shape.points[(size_t) i];
        const auto p = toScreen (q.x, q.y);
        const bool lit = i == hotPoint || i == dragPoint;
        g.setColour (juce::Colour (0xff10151a));
        g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
        g.setColour (lit ? juce::Colours::white : c);
        g.drawEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f, lit ? 2.4f : 1.8f);
    }

    if (lastPhase >= 0.0f)
    {
        const float ph = lastPhase;
        const auto p = toScreen (ph, shape.evaluate (ph));
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawVerticalLine ((int) p.x, a.getY(), a.getBottom());
        g.setColour (c.withAlpha (0.4f));
        g.fillEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f);
    }
    g.setColour (col::textDim); g.setFont (uiFont (10.5f, true));
    g.drawText ("LFO " + juce::String (lfo + 1) + "  -  " + shape.name, juce::Rectangle<float> (b.getX() + 10.0f, b.getY() + 3.0f, 220.0f, 13.0f), juce::Justification::centredLeft);
    g.setColour (col::edge);
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
}

void LfoView::mouseMove (const juce::MouseEvent& e)
{
    const int h = hitPoint (e.position);
    if (h != hotPoint) { hotPoint = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : (hitSegment (e.position) >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::NormalCursor));
}

void LfoView::mouseDown (const juce::MouseEvent& e)
{
    dragPoint = dragSeg = -1;
    const int h = hitPoint (e.position);
    if (e.mods.isPopupMenu())
    {
        if (h > 0 && h < (int) shape.points.size() - 1)
        {
            shape.points.erase (shape.points.begin() + h);
            shape.name = "Custom"; shape.kind = LfoShape::Kind::Drawn;
            hotPoint = -1; commit();
        }
        return;
    }
    if (h >= 0) { dragPoint = h; shape.kind = LfoShape::Kind::Drawn; return; }
    const int s = hitSegment (e.position);
    if (s >= 0) { dragSeg = s; segStartCurve = shape.points[(size_t) s].curve; shape.kind = LfoShape::Kind::Drawn; }
}

void LfoView::mouseDrag (const juce::MouseEvent& e)
{
    const auto a = area();
    if (dragPoint >= 0)
    {
        auto& p = shape.points[(size_t) dragPoint];
        const float x = snap ((e.position.x - a.getX()) / a.getWidth());
        const float y = snap ((a.getBottom() - e.position.y) / a.getHeight());
        p.y = y;
        if (dragPoint > 0 && dragPoint < (int) shape.points.size() - 1)
        {
            const float lo = shape.points[(size_t) dragPoint - 1].x, hi = shape.points[(size_t) dragPoint + 1].x;
            p.x = juce::jlimit (lo, hi, x);
        }
        shape.name = "Custom";
        commit();
    }
    else if (dragSeg >= 0)
    {
        auto& s0 = shape.points[(size_t) dragSeg]; const auto& s1 = shape.points[(size_t) dragSeg + 1];
        const float sgn = s1.y > s0.y ? 1.0f : -1.0f;
        s0.curve = juce::jlimit (-1.0f, 1.0f, segStartCurve + sgn * (float) e.getDistanceFromDragStartY() / 70.0f);
        shape.name = "Custom";
        commit();
    }
}

void LfoView::mouseUp (const juce::MouseEvent&) { dragPoint = dragSeg = -1; repaint(); }

void LfoView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (hitPoint (e.position) >= 0) return;
    const auto a = area();
    const float x = snap ((e.position.x - a.getX()) / a.getWidth());
    const float y = snap ((a.getBottom() - e.position.y) / a.getHeight());
    if (x <= 0.0f || x >= 1.0f) return;
    for (auto& p : shape.points) if (std::abs (p.x - x) < 0.004f) return;
    LfoShape::Point np { x, y, 0.0f };
    auto it = std::upper_bound (shape.points.begin(), shape.points.end(), np, [] (const LfoShape::Point& l, const LfoShape::Point& r) { return l.x < r.x; });
    shape.points.insert (it, np);
    shape.name = "Custom"; shape.kind = LfoShape::Kind::Drawn;
    commit();
}

//==============================================================================
ScopeView::ScopeView (UiContext& c) : Animated (c.hub, *this), ctx (c) { setTooltip (help::forTopic ("scope")); }

void ScopeView::tick()
{
    ctx.proc.getEngine().scope.read (buf.data(), 2048);
    float pk = 0;
    for (int i = 0; i < 2048; i += 8) pk = juce::jmax (pk, std::abs (buf[(size_t) i]));
    if (pk < 1.0e-4f && ! wasActive) return;
    wasActive = pk >= 1.0e-4f;
    // rising zero crossing trigger
    int start = 0;
    for (int i = 100; i < 1400; ++i)
        if (buf[(size_t) i - 1] < 0.0f && buf[(size_t) i] >= 0.0f) { start = i; break; }
    path.clear();
    const auto a = getLocalBounds().toFloat().reduced (3.0f);
    const int n = 512;
    const float gain = pk > 0.02f ? juce::jmin (4.0f, 0.9f / pk) : 1.0f;
    for (int i = 0; i < n; ++i)
    {
        const float x = a.getX() + a.getWidth() * (float) i / (float) (n - 1);
        const float y = a.getCentreY() - juce::jlimit (-1.0f, 1.0f, buf[(size_t) (start + i)] * gain) * a.getHeight() * 0.5f;
        if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
    }
    repaint();
}

void ScopeView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::field);
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (col::edge.withAlpha (0.6f));
    g.drawHorizontalLine ((int) b.getCentreY(), 3.0f, b.getRight() - 3.0f);
    g.setColour (col::accent.withAlpha (0.25f));
    g.strokePath (path, juce::PathStrokeType (3.0f));
    g.setColour (col::accent);
    g.strokePath (path, juce::PathStrokeType (1.2f));
    g.setColour (col::edge);
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
}

//==============================================================================
LevelMeter::LevelMeter (UiContext& c) : Animated (c.hub, *this), ctx (c) { setTooltip (help::forTopic ("meter")); }

void LevelMeter::tick()
{
    auto& e = ctx.proc.getEngine();
    const float nl = e.outputPeakL.load (std::memory_order_relaxed), nr = e.outputPeakR.load (std::memory_order_relaxed);
    const float ol = l, orr = r;
    l = juce::jmax (nl, l * 0.86f);
    r = juce::jmax (nr, r * 0.86f);
    holdL = juce::jmax (l, holdL * 0.985f);
    holdR = juce::jmax (r, holdR * 0.985f);
    if (std::abs (ol - l) > 0.001f || std::abs (orr - r) > 0.001f || holdL > 0.001f) repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (col::field);
    g.fillRoundedRectangle (b, 3.0f);
    const float w = (b.getWidth() - 6.0f) * 0.5f;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float v = ch == 0 ? l : r, hold = ch == 0 ? holdL : holdR;
        auto frac = [] (float lin) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (lin, -60.0f) + 60.0f) / 60.0f); };
        const float h = frac (v) * (b.getHeight() - 4.0f);
        const float x = b.getX() + 2.0f + (float) ch * (w + 2.0f);
        auto bar = juce::Rectangle<float> (x, b.getBottom() - 2.0f - h, w, h);
        g.setGradientFill (juce::ColourGradient (col::bad, 0, b.getY() + 3.0f, col::accent, 0, b.getY() + b.getHeight() * 0.45f, false));
        g.fillRect (bar);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.fillRect (x, b.getBottom() - 2.0f - frac (hold) * (b.getHeight() - 4.0f), w, 1.5f);
    }
    g.setColour (col::edge);
    g.drawRoundedRectangle (b.reduced (0.5f), 3.0f, 1.0f);
}

//==============================================================================
void drawCurvePreview (juce::Graphics& g, juce::Rectangle<float> r, float curve, bool bipolar, juce::Colour c)
{
    g.setColour (col::field);
    g.fillRoundedRectangle (r, 3.0f);
    juce::Path p;
    const auto a = r.reduced (3.0f);
    for (int i = 0; i <= 24; ++i)
    {
        const float x = (float) i / 24.0f;
        const float in = bipolar ? x * 2.0f - 1.0f : x;
        const float y = ModMatrix::shape (in, curve, bipolar);
        const float yy = bipolar ? (y + 1.0f) * 0.5f : y;
        const float px = a.getX() + x * a.getWidth(), py = a.getBottom() - juce::jlimit (0.0f, 1.0f, yy) * a.getHeight();
        if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (1.4f));
    g.setColour (col::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
}

} // namespace tessera::ui
