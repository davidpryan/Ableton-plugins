#include "PluginEditor.h"

namespace
{
const juce::Colour bg1 (0xff100e17), bg2 (0xff1d1a2b), panel (0xff1a1726), accent (0xffb18cff), accent2 (0xffff7eb6), dim (0xff8a84a0);
const juce::Colour fxColours[motion::NumGlitchFx] = {
    juce::Colour (0xff2a2638), juce::Colour (0xffb18cff), juce::Colour (0xff6fd3ff), juce::Colour (0xffff9a5c), juce::Colour (0xff8fe388),
    juce::Colour (0xfffff07a), juce::Colour (0xffff6b6b), juce::Colour (0xff5ee6c2), juce::Colour (0xffff7eb6) };
const char* fxShort[motion::NumGlitchFx] = { "", "RPT", "REV", "STOP", "SLOW", "OCT", "CRSH", "GATE", "FILT" };

juce::String lid (int lane, const char* s) { return "l" + juce::String (lane + 1) + s; }

juce::String shapeClipboard;

const char* targetHelp (int t)
{
    switch (t)
    {
        case motion::Volume:   return "Volume: top = full level, bottom = silent";
        case motion::LowPass:  return "Low-pass: top = open, bottom = closed";
        case motion::HighPass: return "High-pass: top = open, bottom = thin";
        case motion::BandPass: return "Band-pass: curve sweeps the band from low (bottom) to high (top)";
        case motion::Pan:      return "Pan: top = right, middle = centre, bottom = left";
        case motion::Width:    return "Width: top = extra wide, middle = normal, bottom = mono";
        case motion::Crush:    return "Crush: top = clean, bottom = most crushed";
        case motion::Drive:    return "Drive: top = clean, bottom = most driven";
        default:               return "Wobble: top = steady, bottom = most pitch bend";
    }
}
}

// ============================================================ look and feel
MfLookAndFeel::MfLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff272338));
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1d1a2b));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff272338));
    setColour (juce::TextButton::buttonOnColourId, accent.withAlpha (0.45f));
    setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff272338));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white.withAlpha (0.85f));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, dim);
}

void MfLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (2.5f, r * 0.14f);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
    g.setGradientFill (juce::ColourGradient (accent, cx - r, cy, accent2, cx + r, cy, false));
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.2f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3450), cx, cy - ir, juce::Colour (0xff15121f), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.5f, -ir, 3.f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

void MfLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    const bool big = b.getComponentID() == "big";
    const juce::Colour c = big ? accent2 : accent;
    g.setColour (on ? c.withAlpha (big ? 0.6f : 0.28f) : juce::Colours::white.withAlpha (over ? 0.1f : 0.06f));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (on ? c : dim.withAlpha (0.6f));
    g.drawRoundedRectangle (r, 5.f, 1.2f);
    if (b.getButtonText().isNotEmpty())
    {
        g.setColour (on ? juce::Colours::white : dim);
        g.setFont (juce::FontOptions (big ? 14.f : 12.5f, big ? juce::Font::bold : juce::Font::plain));
        g.drawText (b.getButtonText(), r, juce::Justification::centred);
    }
    else
    {   // small power dot
        g.setColour (on ? c : dim.withAlpha (0.5f));
        g.fillEllipse (r.withSizeKeepingCentre (8.f, 8.f));
    }
}

void MfLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.f);
    g.setColour (c.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 5.f);
    juce::Path tri; const float cx = (float) w - 11.f, cy = (float) h * 0.5f;
    tri.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
    g.setColour (accent); g.fillPath (tri);
}

void MfLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    g.setColour (down ? accent.withAlpha (0.5f) : on ? accent.withAlpha (0.4f) : over ? c.brighter (0.15f) : c);
    g.fillRoundedRectangle (r, 5.f);
    if (on) { g.setColour (accent); g.drawRoundedRectangle (r, 5.f, 1.2f); }
}

// ============================================================ curve editor
juce::Point<float> CurveEditor::toScreen (float x, float y) const
{
    auto r = plot();
    return { r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight() };
}

juce::Point<float> CurveEditor::toShape (juce::Point<float> p) const
{
    auto r = plot();
    return { juce::jlimit (0.f, 1.f, (p.x - r.getX()) / r.getWidth()), juce::jlimit (0.f, 1.f, (r.getBottom() - p.y) / r.getHeight()) };
}

int CurveEditor::hitPoint (juce::Point<float> m, const motion::Shape& s) const
{
    int best = -1; float bd = 9.f;
    for (int i = 0; i < (int) s.size(); ++i)
    {
        const float d = toScreen (s[(size_t) i].x, s[(size_t) i].y).getDistanceFrom (m);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

int CurveEditor::hitHandle (juce::Point<float> m, const motion::Shape& s) const
{
    for (int i = 0; i + 1 < (int) s.size(); ++i)
    {
        const auto& a = s[(size_t) i]; const auto& b = s[(size_t) i + 1];
        if (std::fabs (a.y - b.y) < 0.02f || (b.x - a.x) * plot().getWidth() < 18.f) continue;
        const float mx = 0.5f * (a.x + b.x);
        if (toScreen (mx, motion::evaluate (s, mx)).getDistanceFrom (m) < 8.f) return i;
    }
    return -1;
}

float CurveEditor::snapX (float x, bool bypass) const
{
    if (grid <= 0 || bypass) return x;
    return std::round (x * (float) grid) / (float) grid;
}

void CurveEditor::paintCell (motion::Shape& s, float x, float y) const
{
    const int g = juce::jmax (1, grid);
    const int cell = juce::jlimit (0, g - 1, (int) (x * (float) g));
    const float x0 = (float) cell / (float) g, x1 = (float) (cell + 1) / (float) g;
    const float yEnd0 = motion::evaluate (s, x0 - 1.0e-4f);
    const float yAfter = motion::evaluate (s, x1 + 1.0e-4f);
    motion::Shape out;
    for (auto& p : s)
        if (p.x < x0 - 1.0e-5f || p.x > x1 + 1.0e-5f) out.push_back (p);
    if (cell > 0) out.push_back ({ x0 - 0.0005f, yEnd0, 0.f });
    out.push_back ({ x0, y, 0.f });
    out.push_back ({ x1 - 0.0005f, y, 0.f });
    if (cell < g - 1) out.push_back ({ x1, yAfter, 0.f });
    else out.push_back ({ 1.f, y, 0.f });
    std::stable_sort (out.begin(), out.end(), [] (const motion::Point& a, const motion::Point& b) { return a.x < b.x; });
    // drop near-duplicate points that carry the same value
    motion::Shape clean;
    for (auto& p : out)
        if (clean.empty() || std::fabs (p.x - clean.back().x) > 1.0e-4f || std::fabs (p.y - clean.back().y) > 1.0e-4f) clean.push_back (p);
    motion::sanitize (clean);
    s = clean;
}

void CurveEditor::paint (juce::Graphics& g)
{
    auto full = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff120f1c)); g.fillRoundedRectangle (full, 8.f);
    auto r = plot();
    const auto& s = proc.getShape (lane);

    // grid
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) i / 4.f), r.getX(), r.getRight());
    const int gd = grid > 0 ? grid : 4;
    for (int i = 1; i < gd; ++i)
    {
        g.setColour (juce::Colours::white.withAlpha (i % (gd >= 8 ? gd / 4 : 1) == 0 ? 0.09f : 0.04f));
        g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) i / (float) gd), r.getY(), r.getBottom());
    }
    g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRect (r, 1.f);

    // curve
    juce::Path line, fill;
    const int N = juce::jmax (64, (int) r.getWidth());
    for (int i = 0; i <= N; ++i)
    {
        const float x = (float) i / (float) N;
        auto pt = toScreen (x, motion::evaluate (s, x));
        if (i == 0) { line.startNewSubPath (pt); fill.startNewSubPath (r.getX(), r.getBottom()); }
        line.lineTo (pt); fill.lineTo (pt);
    }
    fill.lineTo (r.getRight(), r.getBottom()); fill.closeSubPath();
    const bool on = proc.apvts.getRawParameterValue (lid (lane, "on"))->load() > 0.5f;
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (on ? 0.35f : 0.12f), r.getX(), r.getY(), accent2.withAlpha (0.04f), r.getX(), r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (on ? accent : dim);
    g.strokePath (line, juce::PathStrokeType (2.f));

    // segment bend handles
    for (int i = 0; i + 1 < (int) s.size(); ++i)
    {
        const auto& a = s[(size_t) i]; const auto& b = s[(size_t) i + 1];
        if (std::fabs (a.y - b.y) < 0.02f || (b.x - a.x) * r.getWidth() < 18.f) continue;
        const float mx = 0.5f * (a.x + b.x);
        auto c = toScreen (mx, motion::evaluate (s, mx));
        g.setColour ((i == hoverHandle || i == dragHandle) ? accent2 : juce::Colours::white.withAlpha (0.45f));
        g.drawEllipse (c.x - 3.5f, c.y - 3.5f, 7.f, 7.f, 1.2f);
    }
    // points
    for (int i = 0; i < (int) s.size(); ++i)
    {
        auto c = toScreen (s[(size_t) i].x, s[(size_t) i].y);
        const bool hot = (i == hoverPoint || i == dragPoint);
        g.setColour (hot ? accent2 : juce::Colours::white);
        g.fillEllipse (c.x - (hot ? 5.f : 4.f), c.y - (hot ? 5.f : 4.f), hot ? 10.f : 8.f, hot ? 10.f : 8.f);
    }

    // playhead
    const float ph = proc.engine.lanePhase[lane].load();
    const float v = proc.engine.laneValue[lane].load();
    if (on)
    {
        auto top = toScreen (ph, 1.f), bot = toScreen (ph, 0.f);
        g.setColour (accent2.withAlpha (0.5f)); g.drawLine (top.x, top.y, bot.x, bot.y, 1.f);
        auto d = toScreen (ph, v);
        g.setColour (accent2); g.fillEllipse (d.x - 4.f, d.y - 4.f, 8.f, 8.f);
    }

    g.setColour (dim); g.setFont (11.5f);
    const int t = (int) proc.apvts.getRawParameterValue (lid (lane, "target"))->load();
    g.drawText (targetHelp (t), getLocalBounds().reduced (14, 12), juce::Justification::bottomLeft);
    g.drawText ("click: add  |  drag ring: bend  |  shift-drag: paint steps  |  double-click: delete",
                getLocalBounds().reduced (14, 12), juce::Justification::topRight);
}

void CurveEditor::mouseMove (const juce::MouseEvent& e)
{
    const auto& s = proc.getShape (lane);
    const int hp = hitPoint (e.position, s);
    const int hh = hp < 0 ? hitHandle (e.position, s) : -1;
    if (hp != hoverPoint || hh != hoverHandle) { hoverPoint = hp; hoverHandle = hh; repaint(); }
    setMouseCursor (hp >= 0 || hh >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
}

void CurveEditor::mouseDown (const juce::MouseEvent& e)
{
    work = proc.getShape (lane);
    dragPoint = dragHandle = -1; painting = false;
    const int hp = hitPoint (e.position, work);
    if (e.mods.isPopupMenu())
    {
        if (hp > 0 && hp < (int) work.size() - 1) { work.erase (work.begin() + hp); proc.setShape (lane, work); }
        return;
    }
    if (e.mods.isShiftDown())
    {
        painting = true;
        auto sp = toShape (e.position);
        paintCell (work, sp.x, sp.y);
        proc.setShape (lane, work);
        return;
    }
    if (hp >= 0) { dragPoint = hp; return; }
    const int hh = hitHandle (e.position, work);
    if (hh >= 0) { dragHandle = hh; dragStartC = work[(size_t) hh].c; dragStartY = e.position.y; return; }

    // add a point on the curve
    auto sp = toShape (e.position);
    sp.x = snapX (sp.x, e.mods.isAltDown());
    if (work.size() >= 64) return;
    motion::Point np { juce::jlimit (0.001f, 0.999f, sp.x), sp.y, 0.f };
    auto it = std::upper_bound (work.begin(), work.end(), np.x, [] (float x, const motion::Point& p) { return x < p.x; });
    if (it != work.begin()) np.c = 0.f;
    dragPoint = (int) std::distance (work.begin(), work.insert (it, np));
    proc.setShape (lane, work);
    work = proc.getShape (lane);
}

void CurveEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (painting)
    {
        auto sp = toShape (e.position);
        paintCell (work, sp.x, sp.y);
        proc.setShape (lane, work);
        return;
    }
    if (dragPoint >= 0 && dragPoint < (int) work.size())
    {
        auto sp = toShape (e.position);
        auto& p = work[(size_t) dragPoint];
        p.y = sp.y;
        if (dragPoint > 0 && dragPoint < (int) work.size() - 1)
        {
            const float lo = work[(size_t) dragPoint - 1].x, hi = work[(size_t) dragPoint + 1].x;
            p.x = juce::jlimit (lo, hi, snapX (sp.x, e.mods.isAltDown()));
        }
        proc.setShape (lane, work);
        // sanitize() only sorts, which the clamp above already keeps, so indices stay valid
        work = proc.getShape (lane);
        repaint();
    }
    else if (dragHandle >= 0 && dragHandle + 1 < (int) work.size())
    {
        const auto& a = work[(size_t) dragHandle]; const auto& b = work[(size_t) dragHandle + 1];
        const float dir = b.y >= a.y ? 1.f : -1.f;
        work[(size_t) dragHandle].c = juce::jlimit (-1.f, 1.f, dragStartC - (e.position.y - dragStartY) / 120.f * dir);
        proc.setShape (lane, work);
        repaint();
    }
}

void CurveEditor::mouseUp (const juce::MouseEvent&) { dragPoint = dragHandle = -1; painting = false; repaint(); }

void CurveEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    work = proc.getShape (lane);
    const int hp = hitPoint (e.position, work);
    if (hp > 0 && hp < (int) work.size() - 1) { work.erase (work.begin() + hp); proc.setShape (lane, work); }
    else
    {
        const int hh = hitHandle (e.position, work);
        if (hh >= 0) { work[(size_t) hh].c = 0.f; proc.setShape (lane, work); }
    }
    dragPoint = -1;
}

// ============================================================ morph pad
void MorphPad::setParam (const char* id, float v)
{
    if (auto* prm = proc.apvts.getParameter (id)) prm->setValueNotifyingHost (juce::jlimit (0.f, 1.f, v));
}

void MorphPad::setFrom (juce::Point<float> pt)
{
    auto r = getLocalBounds().toFloat().reduced (10.f);
    setParam ("mpX", (pt.x - r.getX()) / r.getWidth());
    setParam ("mpY", (r.getBottom() - pt.y) / r.getHeight());
    repaint();
}

void MorphPad::mouseDown (const juce::MouseEvent& e)
{
    for (auto* id : { "mpX", "mpY" }) if (auto* prm = proc.apvts.getParameter (id)) prm->beginChangeGesture();
    if (auto* on = proc.apvts.getParameter ("mpOn")) if (on->getValue() < 0.5f) on->setValueNotifyingHost (1.f);   // grabbing the pad turns Morph on
    setFrom (e.position);
}
void MorphPad::mouseDrag (const juce::MouseEvent& e) { setFrom (e.position); }
void MorphPad::mouseUp (const juce::MouseEvent&)
{
    for (auto* id : { "mpX", "mpY" }) if (auto* prm = proc.apvts.getParameter (id)) prm->endChangeGesture();
}
void MorphPad::mouseDoubleClick (const juce::MouseEvent&)
{
    setParam ("mpX", 0.f); setParam ("mpY", 0.f); repaint();
}

void MorphPad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (10.f);
    g.setColour (juce::Colour (0xff120f1c)); g.fillRoundedRectangle (r.expanded (4.f), 6.f);
    const juce::Colour cc[4] = { juce::Colour (0xff5ee6c2), juce::Colour (0xffb18cff), juce::Colour (0xffffcc66), juce::Colour (0xffff6b6b) };
    const juce::Point<float> cp[4] = { { r.getX(), r.getBottom() }, { r.getX(), r.getY() }, { r.getRight(), r.getY() }, { r.getRight(), r.getBottom() } };
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        for (int i = 0; i < 4; ++i)
        {
            const float dx = cp[i].x < r.getCentreX() ? 1.f : -1.f, dy = cp[i].y < r.getCentreY() ? 1.f : -1.f;
            g.setGradientFill (juce::ColourGradient (cc[i].withAlpha (0.4f), cp[i].x, cp[i].y, cc[i].withAlpha (0.f),
                                                     cp[i].x + dx * r.getWidth() * 0.8f, cp[i].y + dy * r.getHeight() * 0.8f, true));
            g.fillRect (r);
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawLine (r.getCentreX(), r.getY(), r.getCentreX(), r.getBottom());
    g.drawLine (r.getX(), r.getCentreY(), r.getRight(), r.getCentreY());
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    const char* names[4] = { "CLEAN", "PULSE", "CHOP", "WRECK" };
    const juce::Justification js[4] = { juce::Justification::bottomLeft, juce::Justification::topLeft, juce::Justification::topRight, juce::Justification::bottomRight };
    for (int i = 0; i < 4; ++i) { g.setColour (cc[i].withAlpha (0.9f)); g.drawText (names[i], r.reduced (4.f).toNearestInt(), js[i]); }
    const bool on = proc.apvts.getRawParameterValue ("mpOn")->load() > 0.5f;
    const float x = proc.apvts.getRawParameterValue ("mpX")->load(), y = proc.apvts.getRawParameterValue ("mpY")->load();
    const juce::Point<float> pk (r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight());
    g.setColour ((on ? accent2 : dim).withAlpha (0.35f)); g.fillEllipse (pk.x - 11.f, pk.y - 11.f, 22.f, 22.f);
    g.setColour (on ? juce::Colours::white : dim); g.fillEllipse (pk.x - 5.f, pk.y - 5.f, 10.f, 10.f);
}

// ============================================================ step grid
int StepGrid::stepAt (juce::Point<int> p) const
{
    const float w = (float) getWidth() / (float) motion::kSteps;
    return juce::jlimit (0, motion::kSteps - 1, (int) ((float) p.x / w));
}

void StepGrid::setStep (int step, int fx)
{
    if (auto* prm = proc.apvts.getParameter ("s" + juce::String (step + 1)))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) fx));
        prm->endChangeGesture();
    }
    repaint();
}

void StepGrid::paint (juce::Graphics& g)
{
    const float w = (float) getWidth() / (float) motion::kSteps, h = (float) getHeight();
    const int len = (int) proc.apvts.getRawParameterValue ("glLen")->load() + 1;
    const bool on = proc.apvts.getRawParameterValue ("glOn")->load() > 0.5f;
    const int cur = proc.engine.glitchStep.load();
    for (int i = 0; i < motion::kSteps; ++i)
    {
        const int fx = juce::jlimit (0, motion::NumGlitchFx - 1, (int) proc.apvts.getRawParameterValue ("s" + juce::String (i + 1))->load());
        auto r = juce::Rectangle<float> (w * (float) i, 0.f, w, h).reduced (2.f, 0.f);
        const bool inLen = i < len;
        g.setColour (fxColours[fx].withAlpha (inLen ? (fx ? 0.75f : 1.f) : 0.25f));
        g.fillRoundedRectangle (r, 4.f);
        if (i % 4 == 0) { g.setColour (juce::Colours::white.withAlpha (0.25f)); g.fillRect (r.getX(), r.getBottom() - 3.f, r.getWidth(), 3.f); }
        if (on && i == cur) { g.setColour (juce::Colours::white); g.drawRoundedRectangle (r, 4.f, 2.f); }
        if (proc.isStepLocked (i)) { g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillEllipse (r.getRight() - 9.f, r.getY() + 3.f, 6.f, 6.f); }
        g.setColour (fx ? juce::Colours::black.withAlpha (0.8f) : dim);
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.drawText (fx ? fxShort[fx] : juce::String (i + 1), r, juce::Justification::centred);
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    const int st = stepAt (e.getPosition());
    if (e.mods.isPopupMenu()) { setStep (st, 0); return; }
    if (e.mods.isShiftDown()) { proc.toggleStepLock (st); repaint(); return; }   // locked steps are kept by Randomize
    juce::PopupMenu m;
    const auto names = MotionFxProcessor::glitchNames();
    const int curFx = (int) proc.apvts.getRawParameterValue ("s" + juce::String (st + 1))->load();
    for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, i == curFx);
    juce::Component::SafePointer<StepGrid> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, st] (int r)
    {
        if (safe != nullptr && r > 0) safe->setStep (st, r - 1);
    });
}

void StepGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int st = stepAt (e.getPosition());
    const int curFx = (int) proc.apvts.getRawParameterValue ("s" + juce::String (st + 1))->load();
    const int d = w.deltaY > 0 ? 1 : -1;
    setStep (st, ((curFx + d) % motion::NumGlitchFx + motion::NumGlitchFx) % motion::NumGlitchFx);
}

// ============================================================ editor
MotionFxUi::MotionFxUi (MotionFxProcessor& p)
    : proc (p), curve (p), steps (p), morphPad (p)
{
    setLookAndFeel (&laf);

    // ---- header
    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save);
    refreshPresetMenu();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id < 1000) proc.applyFactory (id - 1);
        else if (id >= 1000) proc.loadUserPreset (presetBox.getText());
        curve.repaint(); steps.repaint();
    };
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    save.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("n", proc.currentPresetName);
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1) { proc.saveUserPreset (w->getTextEditorContents ("n")); refreshPresetMenu(); }
            delete w;
        }));
    };
    setupKnob (output, "Output", "Output level");
    output.s.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 64, 18);
    bindKnob (output, "output");

    // ---- shapers
    addAndMakeVisible (curve);
    for (int k = 0; k < motion::kLanes; ++k)
    {
        laneTab[k].setButtonText ("Lane " + juce::String (k + 1));
        laneTab[k].setClickingTogglesState (false);
        laneTab[k].onClick = [this, k] { selectLane (k); };
        addAndMakeVisible (laneTab[k]);
        laneOn[k].setTooltip ("Turn lane " + juce::String (k + 1) + " on or off");
        addAndMakeVisible (laneOn[k]);
        laneOnA[k] = std::make_unique<BA> (proc.apvts, lid (k, "on"), laneOn[k]);
    }
    addAndMakeVisible (shOn); shOn.setTooltip ("Turns all shaper lanes on or off");
    shOnA = std::make_unique<BA> (proc.apvts, "shOn", shOn);
    addAndMakeVisible (sync); sync.setTooltip ("On: the shape repeats in time with the song (Rate). Off: it runs at the Hz rate.");

    setupCombo (target, "Target", MotionFxProcessor::targetNames(), "What this lane's shape moves");
    setupCombo (band, "Band", { "Full", "Low", "Mid", "High" }, "Apply this lane to the whole signal or to one frequency band");
    setupCombo (trigger, "Trigger", { "Sync", "Free", "Audio", "MIDI" },
                "Sync: locked to the song position. Free: loops on its own. Audio: plays once on each hit in the input. MIDI: plays once on each note you send to the plug-in.");
    setupCombo (rate, "Rate", MotionFxProcessor::divisionNames(), "Length of one pass of the shape when Sync is on");
    {
        juce::StringArray names; for (auto& s : motion::shapeLibrary()) names.add (s.name);
        setupCombo (shapeMenu, "Shape", names, "Load a starting shape into this lane");
        shapeMenu.box.setTextWhenNothingSelected ("Load shape...");
        shapeMenu.box.onChange = [this]
        {
            const int i = shapeMenu.box.getSelectedItemIndex();
            if (i >= 0) proc.setShape (lane, motion::parse (motion::shapeLibrary()[(size_t) i].points));
            shapeMenu.box.setSelectedId (0, juce::dontSendNotification);
            curve.repaint();
        };
    }
    setupCombo (gridMenu, "Grid", { "Off", "4", "8", "16", "32" }, "Snap new points to a grid (hold Alt to place freely)");
    gridMenu.box.setSelectedItemIndex (2, juce::dontSendNotification);
    gridMenu.box.onChange = [this] { static const int g[] = { 0, 4, 8, 16, 32 }; curve.setGrid (g[juce::jlimit (0, 4, gridMenu.box.getSelectedItemIndex())]); };

    setupKnob (depth, "Depth", "How far the shape moves the target (0 = no effect)");
    setupKnob (hz, "Hz", "Rate when Sync is off");
    setupKnob (phase, "Phase", "Shifts where the shape starts");
    setupKnob (res, "Reso", "Filter resonance for the filter targets");
    setupKnob (shMix, "Mix", "Blend of the shaped and the dry signal");
    setupKnob (smooth, "Smooth", "Softens sharp jumps in the shape to avoid clicks");
    setupKnob (xlo, "Lo X", "Crossover between the Low and Mid bands");
    setupKnob (xhi, "Hi X", "Crossover between the Mid and High bands");
    setupKnob (trig, "Thresh", "Level a hit must pass to fire Audio-triggered lanes");
    bindKnob (shMix, "shMix"); bindKnob (smooth, "smooth"); bindKnob (xlo, "xlo"); bindKnob (xhi, "xhi"); bindKnob (trig, "trig");

    for (auto* b : { &invertB, &mirrorB, &clearB, &randomB, &copyB, &pasteB }) addAndMakeVisible (*b);
    invertB.setTooltip ("Flip the shape upside down");
    mirrorB.setTooltip ("Play the shape backwards");
    clearB.setTooltip ("Reset to a flat line (no effect)");
    randomB.setTooltip ("Random steps on the grid");
    copyB.setTooltip ("Copy this lane's shape"); pasteB.setTooltip ("Paste a copied shape into this lane");
    invertB.onClick = [this] { editShape ([] (motion::Shape& s) { for (auto& pt : s) pt.y = 1.f - pt.y; }); };
    mirrorB.onClick = [this] { editShape ([] (motion::Shape& s) {
        motion::Shape r;
        for (int i = (int) s.size() - 1; i >= 0; --i)
        {
            motion::Point pt = s[(size_t) i];
            pt.x = 1.f - pt.x;
            pt.c = i > 0 ? -s[(size_t) i - 1].c : 0.f;
            r.push_back (pt);
        }
        s = r; }); };
    clearB.onClick = [this] { editShape ([] (motion::Shape& s) { s = motion::parse ("0,1,0;1,1,0"); }); };
    randomB.onClick = [this] { editShape ([this] (motion::Shape& s) {
        auto& rnd = juce::Random::getSystemRandom();
        const int g = juce::jmax (4, curve.getGrid());
        s.clear();
        for (int i = 0; i < g; ++i)
        {
            const float y = rnd.nextFloat() < 0.25f ? 1.f : rnd.nextFloat();
            s.push_back ({ (float) i / (float) g, y, 0.f });
            s.push_back ({ (float) (i + 1) / (float) g - 0.0005f, y, 0.f });
        }
        s.push_back ({ 1.f, s.front().y, 0.f }); }); };
    copyB.onClick = [this] { shapeClipboard = juce::String (motion::serialize (proc.getShape (lane))); };
    pasteB.onClick = [this] { if (shapeClipboard.isNotEmpty()) editShape ([] (motion::Shape& s) { s = motion::parse (shapeClipboard.toStdString()); }); };

    // ---- half-time
    addAndMakeVisible (htOn); htOnA = std::make_unique<BA> (proc.apvts, "htOn", htOn);
    htOn.setTooltip ("Plays the input back at a slower speed, restarting every cycle so it stays in time");
    tapeStop.setComponentID ("big");
    addAndMakeVisible (tapeStop); tapeStopA = std::make_unique<BA> (proc.apvts, "tapeStop", tapeStop);
    tapeStop.setTooltip ("Slows playback to a stop (and spins back up when released). Automate it for drops.");
    setupCombo (htSpeed, "Speed", { "1/2", "2/3", "1/3", "1/4" }, "Playback speed");
    setupCombo (htCycle, "Cycle", { "1 beat", "2 beats", "1 bar", "2 bars" }, "How often playback jumps back to catch up with the song");
    setupCombo (htMode, "Mode", { "Tape", "Keep Pitch" }, "Tape: slower and lower like a record. Keep Pitch: slower but at the same pitch.");
    bindCombo (htSpeed, "htSpeed"); bindCombo (htCycle, "htCycle"); bindCombo (htMode, "htMode");
    setupKnob (htMix, "Mix", "Blend of half-time and dry");
    setupKnob (htTone, "Tone", "Darkens the half-time signal");
    setupKnob (htSmooth, "Smooth", "Crossfade length at each cycle restart");
    setupKnob (tapeTime, "Stop", "How long the tape stop takes");
    bindKnob (htMix, "htMix"); bindKnob (htTone, "htTone"); bindKnob (htSmooth, "htSmooth"); bindKnob (tapeTime, "tapeTime");

    // ---- glitch
    addAndMakeVisible (glOn); glOnA = std::make_unique<BA> (proc.apvts, "glOn", glOn);
    glOn.setTooltip ("Step sequencer that fires a glitch effect on each step");
    addAndMakeVisible (steps);
    steps.setTooltip ("Click a step to choose its effect, right-click to clear, scroll to cycle. Shift-click locks a step so Randomize leaves it alone.");
    setupCombo (glDiv, "Step", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, "Length of each step");
    {
        juce::StringArray lens; for (int i = 1; i <= motion::kSteps; ++i) lens.add (juce::String (i));
        setupCombo (glLen, "Length", lens, "Number of steps before the pattern repeats");
    }
    setupCombo (glRepeat, "Repeat", { "1/8", "1/16", "1/32", "1/64", "1/128" }, "Slice length for Repeat, Octave Up and Gate");
    bindCombo (glDiv, "glDiv"); bindCombo (glLen, "glLen"); bindCombo (glRepeat, "glRepeat");
    setupKnob (glCrush, "Crush", "Amount for Crush steps");
    setupKnob (glRes, "Reso", "Resonance for Filter steps");
    setupKnob (glChance, "Chance", "Chance that each programmed step fires");
    setupKnob (glVar, "Vary", "Chance that a step swaps to a random effect");
    setupKnob (glMix, "Mix", "Blend of glitched and dry");
    bindKnob (glCrush, "glCrush"); bindKnob (glRes, "glRes"); bindKnob (glChance, "glChance"); bindKnob (glVar, "glVar"); bindKnob (glMix, "glMix");

    // ---- glitch randomizer
    addAndMakeVisible (randomizeB); addAndMakeVisible (undoRndB);
    randomizeB.setTooltip ("Re-roll the 16 steps from Density, Variety and Mutate. Shift-click a step to lock it first.");
    undoRndB.setTooltip ("Go back to the pattern before the last Randomize");
    randomizeB.onClick = [this] { proc.randomizeGlitch(); steps.repaint(); };
    undoRndB.onClick = [this] { proc.undoRandomize(); steps.repaint(); };
    setupKnob (rnDensity, "Density", "How many steps get an effect");
    setupKnob (rnVariety, "Variety", "Low: mostly Repeat, Reverse and Gate. High: every effect in the mix.");
    setupKnob (rnMutate, "Mutate", "How many steps change on each Randomize (100% = a full re-roll)");
    bindKnob (rnDensity, "rnDensity"); bindKnob (rnVariety, "rnVariety"); bindKnob (rnMutate, "rnMutate");

    // ---- stutter edit
    stOn.setComponentID ("big");
    addAndMakeVisible (stOn); stOnA = std::make_unique<BA> (proc.apvts, "stOn", stOn);
    stOn.setTooltip ("Loops the slice that just played. Automate or hold it to stutter in time with the song.");
    addAndMakeVisible (stMidi); stMidiA = std::make_unique<BA> (proc.apvts, "stMidi", stMidi);
    stMidi.setTooltip ("Stutters for as long as a note is held on the MIDI track routed to this plug-in");
    addAndMakeVisible (stReverse); stReverseA = std::make_unique<BA> (proc.apvts, "stReverse", stReverse);
    stReverse.setTooltip ("Plays each repeat backwards");
    setupCombo (stRate, "Slice", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64" }, "Length of the looped slice");
    bindCombo (stRate, "stRate");
    setupKnob (stGate, "Gate", "How much of each repeat sounds (low = choppy)");
    setupKnob (stDecay, "Decay", "Each repeat gets quieter");
    setupKnob (stAccel, "Speed-Up", "Each repeat gets shorter, so the stutter speeds up");
    setupKnob (stMix, "Mix", "Blend of stutter and dry");
    bindKnob (stGate, "stGate"); bindKnob (stDecay, "stDecay"); bindKnob (stAccel, "stAccel"); bindKnob (stMix, "stMix");

    // ---- tremolo
    addAndMakeVisible (tremOn); tremOnA = std::make_unique<BA> (proc.apvts, "tremOn", tremOn);
    tremOn.setTooltip ("Level modulation. Sine and Triangle are smooth, Square chops, Random holds a new level each cycle.");
    addAndMakeVisible (tremSync); tremSyncA = std::make_unique<BA> (proc.apvts, "tremSync", tremSync);
    tremSync.setTooltip ("On: locked to the song (Rate). Off: runs at the Hz rate.");
    setupCombo (tremShape, "Shape", MotionFxProcessor::lfoShapeNames(), "Wave shape of the tremolo");
    setupCombo (tremRate, "Rate", MotionFxProcessor::divisionNames(), "Tremolo cycle length when Sync is on");
    bindCombo (tremShape, "tremShape"); bindCombo (tremRate, "tremRate");
    setupKnob (tremHz, "Hz", "Tremolo rate when Sync is off");
    setupKnob (tremDepth, "Depth", "How deep the level dips");
    setupKnob (tremStereo, "Stereo", "Offsets the right channel's cycle (180 deg = left and right alternate)");
    bindKnob (tremHz, "tremHz"); bindKnob (tremDepth, "tremDepth"); bindKnob (tremStereo, "tremStereo");

    // ---- auto-pan
    addAndMakeVisible (panOn); panOnA = std::make_unique<BA> (proc.apvts, "panOn", panOn);
    panOn.setTooltip ("Moves the sound between left and right with equal power");
    addAndMakeVisible (panSync); panSyncA = std::make_unique<BA> (proc.apvts, "panSync", panSync);
    panSync.setTooltip ("On: locked to the song (Rate). Off: runs at the Hz rate.");
    setupCombo (panShape, "Shape", MotionFxProcessor::lfoShapeNames(), "Wave shape of the pan movement");
    setupCombo (panRate, "Rate", MotionFxProcessor::divisionNames(), "Pan cycle length when Sync is on");
    bindCombo (panShape, "panShape"); bindCombo (panRate, "panRate");
    setupKnob (panHz, "Hz", "Pan rate when Sync is off");
    setupKnob (panDepth, "Depth", "How far the sound travels from the centre");
    setupKnob (panPhase, "Phase", "Where in the cycle the pan starts");
    bindKnob (panHz, "panHz"); bindKnob (panDepth, "panDepth"); bindKnob (panPhase, "panPhase");

    // ---- macro morph
    addAndMakeVisible (mpOn); mpOnA = std::make_unique<BA> (proc.apvts, "mpOn", mpOn);
    mpOn.setTooltip ("Drive tremolo, auto-pan, half-time, glitch and shaper amounts from the pad. Anything the pad sets above zero runs.");
    addAndMakeVisible (morphPad);
    morphPad.setTooltip ("Drag between the four corner scenes. Double-click to go back to Clean.");
    setupKnob (mpAmt, "Amount", "How far the pad moves things away from the knob settings");
    bindKnob (mpAmt, "mpAmt");
    {
        static const char* nm[4] = { "Set Clean", "Set Pulse", "Set Chop", "Set Wreck" };
        for (int i = 0; i < 4; ++i)
        {
            setCorner[i].setButtonText (nm[i]);
            setCorner[i].setTooltip (juce::String ("Store the current Trem Depth, Pan Depth, Half-Time Mix, Glitch Mix/Chance/Vary, Shaper Mix and Lane 1 Depth knobs as the ")
                                     + juce::String (nm[i]).fromFirstOccurrenceOf (" ", false, false).toLowerCase() + " corner");
            setCorner[i].onClick = [this, i] { proc.storeScene (i); };
            addAndMakeVisible (setCorner[i]);
        }
    }

    selectLane (0);
    setSize (1000, 1038);
    startTimerHz (30);
}

MotionFxUi::~MotionFxUi() { setLookAndFeel (nullptr); }

MotionFxEditor::MotionFxEditor (MotionFxProcessor& p) : AudioProcessorEditor (&p), ui (p)
{
    addAndMakeVisible (ui);
    const int w = ui.getWidth(), h = ui.getHeight();
    setResizable (true, true);
    setResizeLimits (w / 2, h / 2, w * 2, h * 2);
    getConstrainer()->setFixedAspectRatio ((double) w / (double) h);
    setSize (w * 4 / 5, h * 4 / 5);
}

void MotionFxEditor::resized()
{
    const float s = (float) getWidth() / (float) ui.getWidth();
    ui.setTransform (juce::AffineTransform::scale (s));
    ui.setTopLeftPosition (0, 0);
}

void MotionFxUi::setupKnob (Knob& k, const juce::String& title, const juce::String& tip)
{
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k.s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    k.s.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    k.s.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white.withAlpha (0.85f));
    k.s.setTooltip (tip);
    k.name.setText (title, juce::dontSendNotification);
    k.name.setJustificationType (juce::Justification::centred);
    k.name.setFont (juce::FontOptions (12.f));
    addAndMakeVisible (k.s); addAndMakeVisible (k.name);
}

void MotionFxUi::setupCombo (Combo& c, const juce::String& title, const juce::StringArray& items, const juce::String& tip)
{
    c.box.addItemList (items, 1);
    c.box.setTooltip (tip);
    c.name.setText (title, juce::dontSendNotification);
    c.name.setFont (juce::FontOptions (12.f));
    addAndMakeVisible (c.box); addAndMakeVisible (c.name);
}

void MotionFxUi::bindKnob (Knob& k, const juce::String& id)
{
    k.att.reset();
    k.att = std::make_unique<SA> (proc.apvts, id, k.s);
    if (auto* prm = proc.apvts.getParameter (id))   // double-click resets to the default, like every other knob
        k.s.setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
}
void MotionFxUi::bindCombo (Combo& c, const juce::String& id) { c.att.reset(); c.att = std::make_unique<CA> (proc.apvts, id, c.box); }

void MotionFxUi::selectLane (int k)
{
    lane = juce::jlimit (0, motion::kLanes - 1, k);
    for (int i = 0; i < motion::kLanes; ++i) laneTab[i].setToggleState (i == lane, juce::dontSendNotification);
    bindCombo (target, lid (lane, "target"));
    bindCombo (band, lid (lane, "band"));
    bindCombo (trigger, lid (lane, "trigger"));
    bindCombo (rate, lid (lane, "rate"));
    syncA.reset(); syncA = std::make_unique<BA> (proc.apvts, lid (lane, "sync"), sync);
    bindKnob (depth, lid (lane, "depth"));
    bindKnob (hz, lid (lane, "hz"));
    bindKnob (phase, lid (lane, "phase"));
    bindKnob (res, lid (lane, "res"));
    curve.setLane (lane);
}

void MotionFxUi::editShape (std::function<void (motion::Shape&)> fn)
{
    auto s = proc.getShape (lane);
    fn (s);
    proc.setShape (lane, s);
    curve.repaint();
}

void MotionFxUi::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& menu = *presetBox.getRootMenu();
    menu.clear();
    juce::String cat; juce::PopupMenu sub; int id = 1;
    auto flush = [&] { if (cat.isNotEmpty()) menu.addSubMenu (cat, sub); sub = juce::PopupMenu(); };
    for (auto& pr : motionfx::factoryPresets())
    {
        if (cat != pr.category) { flush(); cat = pr.category; }
        sub.addItem (id++, pr.name);
    }
    flush();
    auto users = proc.listUserPresets();
    if (users.size() > 0)
    {
        juce::PopupMenu um; int uid = 1000;
        for (auto& u : users) um.addItem (uid++, u);
        menu.addSubMenu ("User", um);
    }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void MotionFxUi::stepPreset (int d)
{
    const int n = (int) motionfx::factoryPresets().size();
    proc.applyFactory (((proc.currentPreset + d) % n + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    curve.repaint(); steps.repaint();
}

void MotionFxUi::timerCallback()
{
    if (! presetBox.isPopupActive()) presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    const bool synced = sync.getToggleState();
    rate.box.setEnabled (synced); hz.s.setEnabled (! synced);
    const int t = (int) proc.apvts.getRawParameterValue (lid (lane, "target"))->load();
    res.s.setEnabled (t == motion::LowPass || t == motion::HighPass || t == motion::BandPass);
    tremRate.box.setEnabled (tremSync.getToggleState()); tremHz.s.setEnabled (! tremSync.getToggleState());
    panRate.box.setEnabled (panSync.getToggleState()); panHz.s.setEnabled (! panSync.getToggleState());
    undoRndB.setEnabled (proc.canUndoRandomize());
    curve.repaint();
    steps.repaint();
    morphPad.repaint();
    repaint (pMeter);
    repaint (pHalfBar);
}

void MotionFxUi::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false));
    g.fillAll();

    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f, juce::Font::bold));
    g.drawText ("MOTION FX", 16, 8, 200, 32, juce::Justification::centredLeft);
    g.setColour (dim); g.setFont (12.f);
    g.drawText ("shapers / glitch / stutter / trem / pan / morph", 150, 8, 250, 32, juce::Justification::centredLeft);

    for (auto r : { pShaper, pHalf, pGlitch, pStutter, pTrem, pPan, pMorph })
    {
        g.setColour (panel); g.fillRoundedRectangle (r.toFloat(), 10.f);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (r.toFloat(), 10.f, 1.f);
    }

    // output meter
    {
        auto m = pMeter.toFloat();
        g.setColour (juce::Colour (0xff120f1c)); g.fillRoundedRectangle (m, 3.f);
        const float lv = juce::jlimit (0.f, 1.f, juce::Decibels::gainToDecibels (proc.outLevel.load(), -60.f) / 60.f + 1.f);
        g.setGradientFill (juce::ColourGradient (accent, m.getX(), m.getBottom(), accent2, m.getX(), m.getY(), false));
        g.fillRoundedRectangle (m.withTop (m.getBottom() - lv * m.getHeight()), 3.f);
    }
    // half-time cycle bar
    {
        auto b = pHalfBar.toFloat();
        g.setColour (juce::Colour (0xff120f1c)); g.fillRoundedRectangle (b, 3.f);
        const bool on = proc.apvts.getRawParameterValue ("htOn")->load() > 0.5f;
        if (on)
        {
            const float pr = juce::jlimit (0.f, 1.f, proc.engine.halfProgress.load());
            g.setColour (accent.withAlpha (0.7f)); g.fillRoundedRectangle (b.withWidth (b.getWidth() * pr), 3.f);
        }
        g.setColour (dim); g.setFont (10.5f);
        g.drawText (on ? "cycle" : "off", b.toNearestInt(), juce::Justification::centred);
    }
}

void MotionFxUi::placeKnob (Knob& k, juce::Rectangle<int> r)
{
    k.name.setBounds (r.removeFromTop (15));
    k.s.setBounds (r);
}

void MotionFxUi::placeCombo (Combo& c, juce::Rectangle<int> r)
{
    c.name.setBounds (r.removeFromTop (15));
    c.box.setBounds (r.removeFromTop (24));
}

void MotionFxUi::resized()
{
    auto area = getLocalBounds().reduced (12);
    auto head = area.removeFromTop (44);
    pMeter = head.removeFromRight (10).reduced (0, 4);
    head.removeFromRight (6);
    {
        auto o = head.removeFromRight (150);
        output.name.setBounds (o.removeFromLeft (44));
        output.s.setBounds (o);
    }
    head.removeFromRight (10);
    save.setBounds (head.removeFromRight (60).reduced (0, 8)); head.removeFromRight (6);
    next.setBounds (head.removeFromRight (30).reduced (0, 8));
    presetBox.setBounds (head.removeFromRight (280).reduced (0, 8)); head.removeFromRight (4);
    prev.setBounds (head.removeFromRight (30).reduced (0, 8));
    area.removeFromTop (6);

    // shapers panel
    pShaper = area.removeFromTop (372);
    area.removeFromTop (8);
    {
        auto r = pShaper.reduced (10);
        auto tabs = r.removeFromTop (28);
        for (int k = 0; k < motion::kLanes; ++k)
        {
            laneOn[k].setBounds (tabs.removeFromLeft (24).reduced (2));
            laneTab[k].setBounds (tabs.removeFromLeft (78).reduced (2, 1));
            tabs.removeFromLeft (8);
        }
        shOn.setBounds (tabs.removeFromRight (90).reduced (2, 1));
        r.removeFromTop (6);

        auto right = r.removeFromRight (318);
        r.removeFromRight (10);
        auto tools = r.removeFromBottom (40);
        curve.setBounds (r);
        placeCombo (shapeMenu, tools.removeFromLeft (150)); tools.removeFromLeft (6);
        placeCombo (gridMenu, tools.removeFromLeft (64)); tools.removeFromLeft (8);
        tools.removeFromTop (15);
        for (auto* b : { &invertB, &mirrorB, &clearB, &randomB, &copyB, &pasteB })
        {
            b->setBounds (tools.removeFromLeft (58).reduced (2, 0).withHeight (24));
        }

        auto row1 = right.removeFromTop (42);
        placeCombo (target, row1.removeFromLeft (156)); row1.removeFromLeft (6);
        placeCombo (band, row1);
        right.removeFromTop (4);
        auto row2 = right.removeFromTop (42);
        placeCombo (trigger, row2.removeFromLeft (100)); row2.removeFromLeft (6);
        sync.setBounds (row2.removeFromLeft (56).withTrimmedTop (15).withHeight (24)); row2.removeFromLeft (6);
        placeCombo (rate, row2);
        right.removeFromTop (8);
        auto row3 = right.removeFromTop (92);
        const int kw = row3.getWidth() / 4;
        placeKnob (depth, row3.removeFromLeft (kw)); placeKnob (hz, row3.removeFromLeft (kw));
        placeKnob (phase, row3.removeFromLeft (kw)); placeKnob (res, row3);
        right.removeFromTop (6);
        auto row4 = right.removeFromTop (92);
        const int kw2 = row4.getWidth() / 5;
        placeKnob (shMix, row4.removeFromLeft (kw2)); placeKnob (smooth, row4.removeFromLeft (kw2));
        placeKnob (xlo, row4.removeFromLeft (kw2)); placeKnob (xhi, row4.removeFromLeft (kw2)); placeKnob (trig, row4);
    }

    // glitch panel (full width)
    pGlitch = area.removeFromTop (196);
    area.removeFromTop (8);
    {
        auto r = pGlitch.reduced (10);
        auto top = r.removeFromTop (28);
        glOn.setBounds (top.removeFromLeft (90).reduced (0, 1));
        r.removeFromTop (6);
        steps.setBounds (r.removeFromTop (34));
        r.removeFromTop (4);
        auto row = r.removeFromTop (100);
        auto combos = row.removeFromLeft (190);
        auto c1 = combos.removeFromTop (42);
        placeCombo (glDiv, c1.removeFromLeft (90)); c1.removeFromLeft (6); placeCombo (glLen, c1);
        combos.removeFromTop (4);
        placeCombo (glRepeat, combos.removeFromTop (42).withWidth (90));
        row.removeFromLeft (8);
        auto rnd = row.removeFromRight (330);
        row.removeFromRight (10);
        const int kw = row.getWidth() / 5;
        placeKnob (glCrush, row.removeFromLeft (kw)); placeKnob (glRes, row.removeFromLeft (kw));
        placeKnob (glChance, row.removeFromLeft (kw)); placeKnob (glVar, row.removeFromLeft (kw)); placeKnob (glMix, row);
        // randomizer
        auto btns = rnd.removeFromLeft (84);
        randomizeB.setBounds (btns.removeFromTop (30).reduced (0, 1)); btns.removeFromTop (6);
        undoRndB.setBounds (btns.removeFromTop (30).reduced (0, 1));
        rnd.removeFromLeft (6);
        const int rw = rnd.getWidth() / 3;
        placeKnob (rnDensity, rnd.removeFromLeft (rw)); placeKnob (rnVariety, rnd.removeFromLeft (rw)); placeKnob (rnMutate, rnd);
    }

    // half-time and stutter
    auto row3 = area.removeFromTop (182);
    area.removeFromTop (8);
    pHalf = row3.removeFromLeft (380);
    row3.removeFromLeft (8);
    pStutter = row3;
    {
        auto r = pHalf.reduced (10);
        auto top = r.removeFromTop (28);
        htOn.setBounds (top.removeFromLeft (110).reduced (0, 1));
        top.removeFromLeft (10);
        pHalfBar = top.reduced (0, 6);
        r.removeFromTop (6);
        auto c = r.removeFromTop (42);
        const int cw = (c.getWidth() - 12) / 3;
        placeCombo (htSpeed, c.removeFromLeft (cw)); c.removeFromLeft (6);
        placeCombo (htCycle, c.removeFromLeft (cw)); c.removeFromLeft (6);
        placeCombo (htMode, c);
        r.removeFromTop (6);
        auto k = r.removeFromTop (88);
        auto stopArea = k.removeFromRight (100);
        const int kw = k.getWidth() / 4;
        placeKnob (htMix, k.removeFromLeft (kw)); placeKnob (htTone, k.removeFromLeft (kw));
        placeKnob (htSmooth, k.removeFromLeft (kw)); placeKnob (tapeTime, k);
        tapeStop.setBounds (stopArea.reduced (6, 14));
    }
    {
        auto r = pStutter.reduced (10);
        auto top = r.removeFromTop (36);
        stOn.setBounds (top.removeFromLeft (130).reduced (0, 1));
        top.removeFromLeft (12);
        stMidi.setBounds (top.removeFromLeft (170).reduced (0, 5));
        top.removeFromLeft (8);
        stReverse.setBounds (top.removeFromLeft (90).reduced (0, 5));
        r.removeFromTop (14);
        auto row = r.removeFromTop (100);
        placeCombo (stRate, row.removeFromLeft (110).withTrimmedRight (10));
        row.removeFromLeft (8);
        const int kw = row.getWidth() / 4;
        placeKnob (stGate, row.removeFromLeft (kw)); placeKnob (stDecay, row.removeFromLeft (kw));
        placeKnob (stAccel, row.removeFromLeft (kw)); placeKnob (stMix, row);
    }

    // tremolo, auto-pan, morph
    auto row4 = area;
    pTrem = row4.removeFromLeft (336);
    row4.removeFromLeft (8);
    pPan = row4.removeFromLeft (336);
    row4.removeFromLeft (8);
    pMorph = row4;
    auto lfoPanel = [this] (juce::Rectangle<int> panel, juce::ToggleButton& on, juce::ToggleButton& sy, Combo& shape, Combo& rateC, Knob& k1, Knob& k2, Knob& k3)
    {
        auto r = panel.reduced (10);
        auto top = r.removeFromTop (28);
        on.setBounds (top.removeFromLeft (96).reduced (0, 1));
        r.removeFromTop (6);
        auto c = r.removeFromTop (42);
        placeCombo (shape, c.removeFromLeft (98)); c.removeFromLeft (6);
        sy.setBounds (c.removeFromLeft (52).withTrimmedTop (15).withHeight (24)); c.removeFromLeft (6);
        placeCombo (rateC, c);
        r.removeFromTop (8);
        auto k = r.removeFromTop (88);
        const int kw = k.getWidth() / 3;
        placeKnob (k1, k.removeFromLeft (kw)); placeKnob (k2, k.removeFromLeft (kw)); placeKnob (k3, k);
    };
    lfoPanel (pTrem, tremOn, tremSync, tremShape, tremRate, tremDepth, tremStereo, tremHz);
    lfoPanel (pPan, panOn, panSync, panShape, panRate, panDepth, panPhase, panHz);
    {
        auto r = pMorph.reduced (10);
        auto top = r.removeFromTop (28);
        mpOn.setBounds (top.removeFromLeft (84).reduced (0, 1));
        r.removeFromTop (2);
        morphPad.setBounds (r.removeFromLeft (r.getHeight() + 8).expanded (0, 4).withTrimmedBottom (0));
        r.removeFromLeft (6);
        placeKnob (mpAmt, r.removeFromTop (70));
        auto bw = r.getWidth() / 2;
        auto b1 = r.removeFromTop (28);
        setCorner[1].setBounds (b1.removeFromLeft (bw).reduced (1)); setCorner[2].setBounds (b1.reduced (1));
        auto b2 = r.removeFromTop (28);
        setCorner[0].setBounds (b2.removeFromLeft (bw).reduced (1)); setCorner[3].setBounds (b2.reduced (1));
    }
}
