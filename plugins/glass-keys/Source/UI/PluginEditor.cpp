#include "PluginEditor.h"

using namespace gk;
using juce::Colour;

namespace
{
const Colour kBg { 0xff0a131c }, kPanel { 0xff112130 }, kPanelEdge { 0xff1f3b50 }, kText { 0xffd3e8f3 }, kDim { 0xff7f9bac },
             kCyan { 0xff6fe3ff }, kViolet { 0xffa497ff }, kPink { 0xffff8fbd }, kAmber { 0xffffc86e };
const Colour kOpColour[kNumOps] = { kCyan, kViolet, kPink, kAmber, Colour (0xff8cf0b4), Colour (0xffff9a7a) };

const ParamSpec* findSpec (const juce::String& id)
{
    for (const auto& s : specs()) if (id == juce::String (s.id)) return &s;
    return nullptr;
}

juce::String formatValue (const ParamSpec& s, double v)
{
    if (s.kind == ParamSpec::Choice)
        return juce::String (s.choices[(size_t) juce::jlimit (0, (int) s.choices.size() - 1, (int) std::lround (v))]);
    const double range = (double) s.hi - (double) s.lo;
    int dp = range >= 100 ? 0 : (range >= 10 ? 1 : 2);
    if (s.suffix == " s" && std::fabs (v) < 0.1) dp = 3;
    return juce::String (v, dp) + s.suffix;
}
} // namespace

namespace gkui
{
// ------------------------------------------------------------------ look and feel
GlassLookAndFeel::GlassLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, kBg);
    setColour (juce::Slider::textBoxTextColourId, kText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, kDim);
    setColour (juce::ComboBox::textColourId, kText);
    setColour (juce::ComboBox::backgroundColourId, Colour (0xff0d1a26));
    setColour (juce::ComboBox::outlineColourId, kPanelEdge);
    setColour (juce::ComboBox::arrowColourId, kCyan);
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff0d1a26));
    setColour (juce::PopupMenu::textColourId, kText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Colour (0xff1f4a63));
    setColour (juce::PopupMenu::headerTextColourId, kCyan);
    setColour (juce::TextButton::textColourOffId, kText);
    setColour (juce::TextButton::textColourOnId, kText);
}

void GlassLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.f);
    const float d = std::min (b.getWidth(), b.getHeight()), r = d * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

    g.setColour (Colour (0xff0b1620));
    g.fillEllipse (c.x - r, c.y - r, d, d);
    juce::Path track; track.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0.f, a0, a1, true);
    g.setColour (Colour (0xff223a4c)); g.strokePath (track, juce::PathStrokeType (3.f));

    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? a0 + (a1 - a0) * (float) s.valueToProportionOfLength (0.0) : a0;
    juce::Path val; val.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0.f, std::min (from, ang), std::max (from, ang), true);
    g.setColour (accent); g.strokePath (val, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // glassy cap
    const float cr = r - 6.f;
    g.setGradientFill (juce::ColourGradient (Colour (0xff2b4a60), c.x, c.y - cr, Colour (0xff0f1d29), c.x, c.y + cr, false));
    g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
    g.setColour (Colour (0x33ffffff)); g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 1.f);
    juce::Path hi; hi.addCentredArc (c.x, c.y, cr - 2.f, cr - 2.f, 0.f, -2.5f, -0.7f, true);
    g.setColour (Colour (0x22ffffff)); g.strokePath (hi, juce::PathStrokeType (2.f));
    juce::Path ptr; ptr.addRoundedRectangle (-1.5f, -cr + 1.f, 3.f, cr * 0.45f, 1.5f);
    g.setColour (juce::Colours::white); g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void GlassLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hi, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    g.setColour (on ? kCyan.withAlpha (0.25f) : Colour (0xff0d1a26));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (on ? kCyan : (hi ? kDim : kPanelEdge));
    g.drawRoundedRectangle (r, 5.f, 1.2f);
    g.setColour (on ? kText : kDim);
    g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void GlassLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto r = juce::Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (0.5f);
    g.setColour (Colour (0xff0d1a26)); g.fillRoundedRectangle (r, 5.f);
    g.setColour (kPanelEdge); g.drawRoundedRectangle (r, 5.f, 1.f);
    juce::Path arrow; const float ax = (float) w - 12.f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 3.5f, ay - 2.f, ax + 3.5f, ay - 2.f, ax, ay + 3.f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId)); g.fillPath (arrow);
}

void GlassLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? Colour (0xff1f4a63) : (hi ? Colour (0xff183247) : Colour (0xff0d1a26)));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (kPanelEdge); g.drawRoundedRectangle (r, 5.f, 1.f);
}

// ------------------------------------------------------------------ controls
Knob::Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::String& heading, float sc) : scale (sc)
{
    title.setText (heading, juce::dontSendNotification);
    title.setJustificationType (juce::Justification::centred);
    title.setFont (juce::Font (juce::FontOptions (11.f)));
    title.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (title);

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 14);
    slider.setColour (juce::Slider::rotarySliderFillColourId, kCyan);
    slider.setScrollWheelEnabled (false);
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);

    if (const auto* s = findSpec (id))
    {
        const ParamSpec spec = *s;
        slider.textFromValueFunction = [spec] (double v) { return formatValue (spec, v); };
        slider.valueFromTextFunction = [spec] (const juce::String& t) { return spec.kind == ParamSpec::Float ? t.getDoubleValue() : (double) spec.def; };
        slider.setDoubleClickReturnValue (true, spec.def);
        slider.setPopupDisplayEnabled (false, false, nullptr);
        slider.updateText();
    }
}

void Knob::resized()
{
    auto r = getLocalBounds();
    title.setBounds (r.removeFromTop (12));
    slider.setBounds (r);
}

Choice::Choice (juce::AudioProcessorValueTreeState& apvts, const juce::String& id)
{
    if (const auto* s = findSpec (id))
        for (size_t i = 0; i < s->choices.size(); ++i) box.addItem (s->choices[i], (int) i + 1);
    addAndMakeVisible (box);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, box);
}

Toggle::Toggle (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::String& label)
{
    setButtonText (label);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id, *this);
}

// ------------------------------------------------------------------ algorithm diagram
AlgoView::AlgoView (juce::AudioProcessorValueTreeState& a) : apvts (a) { startTimerHz (15); setMouseCursor (juce::MouseCursor::PointingHandCursor); }

void AlgoView::timerCallback()
{
    const int cur = (int) std::lround (apvts.getRawParameterValue ("algo")->load());
    if (cur != shown) { shown = cur; repaint(); }
}

void AlgoView::mouseDown (const juce::MouseEvent& e)
{
    const int cur = (int) std::lround (apvts.getRawParameterValue ("algo")->load());
    const int next = (cur + (e.mods.isRightButtonDown() ? kNumAlgos - 1 : 1)) % kNumAlgos;
    if (auto* p = apvts.getParameter ("algo")) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) next)); p->endChangeGesture(); }
}

void AlgoView::paint (juce::Graphics& g)
{
    const int ai = juce::jlimit (0, kNumAlgos - 1, (int) std::lround (apvts.getRawParameterValue ("algo")->load()));
    const AlgoDef& al = algos()[ai];
    auto area = getLocalBounds().toFloat().reduced (4.f);
    g.setColour (Colour (0xff0b1620)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f);

    int rank[kNumOps] = {};
    for (int i = 0; i < kNumOps; ++i)
    {
        int best = -1;
        for (int k = 0; k < i; ++k) if (al.mod[k] >> i & 1) best = std::max (best, rank[k]);
        rank[i] = best + 1;
    }
    int maxRank = 0; for (int i = 0; i < kNumOps; ++i) if (al.used >> i & 1) maxRank = std::max (maxRank, rank[i]);
    const float bw = 24.f, bh = 16.f;
    const float rowH = (area.getHeight() - bh - 8.f) / (float) std::max (1, maxRank);
    juce::Point<float> pos[kNumOps];
    for (int r = 0; r <= maxRank; ++r)
    {
        int cnt = 0; for (int i = 0; i < kNumOps; ++i) if ((al.used >> i & 1) && rank[i] == r) ++cnt;
        int k = 0;
        for (int i = 0; i < kNumOps; ++i) if ((al.used >> i & 1) && rank[i] == r)
        {
            const float cx = area.getX() + area.getWidth() * ((float) k + 1.f) / ((float) cnt + 1.f);
            pos[i] = { cx, area.getY() + (float) (maxRank - r) * rowH + bh * 0.5f };
            ++k;
        }
    }
    g.setColour (kDim.withAlpha (0.8f));
    for (int k = 0; k < kNumOps; ++k)
        for (int i = k + 1; i < kNumOps; ++i)
            if (al.mod[k] >> i & 1)
                g.drawLine (pos[i].x, pos[i].y + bh * 0.5f, pos[k].x, pos[k].y - bh * 0.5f, 1.4f);
    const float outY = area.getBottom() - 1.f;
    for (int i = 0; i < kNumOps; ++i)
        if (al.carrier >> i & 1)
        { g.setColour (kCyan.withAlpha (0.8f)); g.drawLine (pos[i].x, pos[i].y + bh * 0.5f, pos[i].x, outY, 1.4f); }
    g.setColour (kCyan.withAlpha (0.35f)); g.drawLine (area.getX(), outY, area.getRight(), outY, 1.f);
    for (int i = 0; i < kNumOps; ++i)
    {
        if (! (al.used >> i & 1)) continue;
        const auto box = juce::Rectangle<float> (bw, bh).withCentre (pos[i]);
        const bool car = al.carrier >> i & 1;
        g.setColour (kOpColour[i].withAlpha (car ? 0.28f : 0.14f)); g.fillRoundedRectangle (box, 4.f);
        g.setColour (kOpColour[i]); g.drawRoundedRectangle (box, 4.f, car ? 1.8f : 1.f);
        g.setColour (kText); g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
        g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + i)), box.toNearestInt(), juce::Justification::centred);
    }
    // feedback loop on the algorithm's feedback operator
    juce::Path fb; const auto d = pos[al.fbOp];
    fb.addCentredArc (d.x + bw * 0.5f + 3.f, d.y, 5.f, 5.f, 0.f, -2.4f, 2.4f, true);
    g.setColour (kAmber.withAlpha (0.9f)); g.strokePath (fb, juce::PathStrokeType (1.2f));
}

// ------------------------------------------------------------------ envelope display
EnvView::EnvView (juce::AudioProcessorValueTreeState& v, int o, juce::Colour c) : apvts (v), op (o), colour (c) { startTimerHz (20); }

float EnvView::read (const char* suffix) const
{
    const juce::String id = op >= 0 ? "op" + juce::String (op + 1) + "_" + suffix : juce::String ("flt_") + suffix;
    return apvts.getRawParameterValue (id)->load();
}

void EnvView::timerCallback()
{
    const float na = read ("a"), nd = read ("d"), ns = read ("s"), nr = read ("r");
    const float ts = std::exp2 ((apvts.getRawParameterValue ("decay")->load() - 0.5f) * 4.f);
    if (na != a || nd * ts != d || ns != s || nr * ts != r) { a = na; d = nd * ts; s = ns; r = nr * ts; repaint(); }
}

void EnvView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0b1620)); g.fillRoundedRectangle (b, 5.f);
    b = b.reduced (6.f, 5.f);
    auto f = [] (float t) { return std::log10 (1.f + t * 30.f) / std::log10 (301.f); };
    float wa = 0.06f + 0.22f * f (a), wd = 0.08f + 0.36f * f (d), ws = 0.14f, wr = 0.06f + 0.3f * f (r);
    const float sum = wa + wd + ws + wr; wa /= sum; wd /= sum; ws /= sum; wr /= sum;
    const float W = b.getWidth(), H = b.getHeight(), x0 = b.getX(), yb = b.getBottom();
    auto Y = [&] (float v) { return yb - v * H; };
    juce::Path p; p.startNewSubPath (x0, Y (0.f));
    p.lineTo (x0 + wa * W, Y (1.f));
    const int n = 24;
    for (int i = 1; i <= n; ++i) { const float t = (float) i / n; p.lineTo (x0 + (wa + wd * t) * W, Y (s + (1.f - s) * std::exp (-4.6f * t))); }
    p.lineTo (x0 + (wa + wd + ws) * W, Y (s));
    const float xr = x0 + (wa + wd + ws) * W;
    for (int i = 1; i <= n; ++i) { const float t = (float) i / n; p.lineTo (xr + wr * W * t, Y (s * std::exp (-4.6f * t) * (1.f - t))); }
    juce::Path fill (p); fill.lineTo (xr + wr * W, Y (0.f)); fill.closeSubPath();
    g.setColour (colour.withAlpha (0.14f)); g.fillPath (fill);
    g.setColour (colour); g.strokePath (p, juce::PathStrokeType (1.6f));
}

void Meter::paint (juce::Graphics& g)
{
    l = std::max (proc.meterL.exchange (0.f), l * 0.85f);
    r = std::max (proc.meterR.exchange (0.f), r * 0.85f);
    auto b = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0b1620)); g.fillRoundedRectangle (b, 4.f);
    auto bar = [&] (juce::Rectangle<float> rc, float v)
    {
        const float db = juce::Decibels::gainToDecibels (v, -60.f);
        const float t = juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f);
        g.setGradientFill (juce::ColourGradient (kCyan, rc.getX(), 0.f, db > -3.f ? Colour (0xffff6b6b) : kAmber, rc.getRight(), 0.f, false));
        g.fillRoundedRectangle (rc.withWidth (rc.getWidth() * t), 2.f);
    };
    bar (b.reduced (3.f).removeFromTop (b.getHeight() * 0.5f - 3.f), l);
    bar (b.reduced (3.f).removeFromBottom (b.getHeight() * 0.5f - 3.f), r);
}

// Small helper so GlassLookAndFeel can use plain white without an extra include.
} // namespace gkui

// ====================================================================== editor content
struct GlassKeysEditor::Content : public juce::Component
{
    static constexpr int W = 1040, H = 970;
    static constexpr int KW = 56, KH = 76;

    struct PanelRect { juce::Rectangle<int> r; juce::String title; };
    std::vector<PanelRect> panels;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> captions;

    std::vector<std::unique_ptr<gkui::Knob>> knobs;
    std::vector<std::unique_ptr<gkui::Choice>> choices;
    std::vector<std::unique_ptr<gkui::Toggle>> toggles;
    std::vector<std::unique_ptr<gkui::EnvView>> envs;
    std::unique_ptr<gkui::AlgoView> algo;
    std::unique_ptr<gkui::Meter> meter;
    juce::ComboBox presetBox;
    juce::TextButton prev { "<" }, next { ">" }, save { "Save" }, load { "Load" }, importDx { "DX7 .syx" };
    juce::MidiKeyboardComponent keyboard;
    juce::Label hint;

    gkui::Knob* K (juce::AudioProcessorValueTreeState& v, const juce::String& id, const juce::String& title, int x, int y, Colour c = kCyan, float sc = 1.f)
    {
        auto k = std::make_unique<gkui::Knob> (v, id, title, sc);
        k->slider.setColour (juce::Slider::rotarySliderFillColourId, c);
        const int w = (int) (KW * sc), h = (int) (KH * sc);
        k->setBounds (x, y, w, h);
        addAndMakeVisible (*k);
        knobs.push_back (std::move (k));
        return knobs.back().get();
    }
    gkui::Choice* C (juce::AudioProcessorValueTreeState& v, const juce::String& id, juce::Rectangle<int> r)
    {
        auto c = std::make_unique<gkui::Choice> (v, id); c->setBounds (r); addAndMakeVisible (*c);
        choices.push_back (std::move (c)); return choices.back().get();
    }

    explicit Content (GlassKeysProcessor& p)
        : keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        auto& v = p.apvts;
        setSize (W, H);

        // ---- preset bar
        prev.setBounds (300, 12, 28, 26); next.setBounds (640, 12, 28, 26);
        presetBox.setBounds (332, 12, 304, 26);
        save.setBounds (676, 12, 52, 26); load.setBounds (732, 12, 52, 26); importDx.setBounds (788, 12, 78, 26);
        importDx.setTooltip ("Import DX7 voices (.syx single voice or 32-voice bank) as 6-operator patches");
        for (auto* c : std::initializer_list<juce::Component*> { &prev, &next, &save, &load, &importDx, &presetBox }) addAndMakeVisible (*c);
        meter = std::make_unique<gkui::Meter> (p); meter->setBounds (880, 14, 150, 22); addAndMakeVisible (*meter);

        // ---- macros
        panels.push_back ({ { 10, 56, 316, 134 }, "MACROS" });
        K (v, "bright", "Brightness", 14, 74, kCyan, 1.5f);
        K (v, "glass", "Glass", 14 + 100, 74, kViolet, 1.5f);
        K (v, "decay", "Decay", 14 + 200, 74, kPink, 1.5f);

        // ---- algorithm
        panels.push_back ({ { 334, 56, 236, 134 }, "ALGORITHM  (click to cycle)" });
        algo = std::make_unique<gkui::AlgoView> (v); algo->setBounds (342, 74, 220, 86); addAndMakeVisible (*algo);
        C (v, "algo", { 342, 164, 220, 22 });

        // ---- voice
        panels.push_back ({ { 578, 56, 452, 134 }, "VOICE" });
        const int vx = 586, vy = 76;
        K (v, "feedback", "Feedback", vx, vy, kAmber);
        K (v, "click", "Click", vx + 60, vy, kAmber);
        K (v, "spread", "Key Spread", vx + 120, vy);
        K (v, "glide", "Glide", vx + 180, vy);
        K (v, "bend", "Bend", vx + 240, vy);
        K (v, "master", "Master", vx + 300, vy, kText);
        K (v, "transpose", "Transpose", vx + 360, vy, kText);
        toggles.push_back (std::make_unique<gkui::Toggle> (v, "mono", "MONO")); toggles.back()->setBounds (vx + 366, vy + 84, 66, 24); addAndMakeVisible (*toggles.back());
        hint.setText ("Mod wheel: brightness + vibrato.  Sustain pedal supported.", juce::dontSendNotification);
        hint.setFont (juce::Font (juce::FontOptions (11.f))); hint.setColour (juce::Label::textColourId, kDim);
        hint.setBounds (vx, vy + 84, 350, 16); addAndMakeVisible (hint);

        // ---- operators (3 across, 2 rows)
        const juce::String names[kNumOps] = { "A", "B", "C", "D", "E", "F" };
        for (int o = 0; o < kNumOps; ++o)
        {
            const int px = 10 + (o % 3) * 342, py = 198 + (o / 3) * 236, pw = 336, ph = 228;
            panels.push_back ({ { px, py, pw, ph }, "OPERATOR " + names[o] });
            const juce::String pre = "op" + juce::String (o + 1) + "_";
            const Colour col = kOpColour[o];
            C (v, pre + "wave", { px + 150, py + 4, 72, 20 });
            toggles.push_back (std::make_unique<gkui::Toggle> (v, pre + "fixed", "FIXED")); toggles.back()->setBounds (px + 228, py + 4, 58, 20); addAndMakeVisible (*toggles.back());
            auto env = std::make_unique<gkui::EnvView> (v, o, col); env->setBounds (px + 8, py + 28, pw - 16, 40); addAndMakeVisible (*env); envs.push_back (std::move (env));
            const int y1 = py + 72, y2 = y1 + KH, x0 = px + 4, dx = 55;
            K (v, pre + "level", "Level", x0, y1, col);
            K (v, pre + "coarse", "Ratio", x0 + dx, y1, col);
            K (v, pre + "fine", "Fine", x0 + 2 * dx, y1, col);
            K (v, pre + "fixed_hz", "Fixed Hz", x0 + 3 * dx, y1, col);
            K (v, pre + "vel", "Velocity", x0 + 4 * dx, y1, col);
            K (v, pre + "key", "Key Scale", x0 + 5 * dx, y1, col);
            K (v, pre + "a", "Attack", x0, y2, col);
            K (v, pre + "d", "Decay", x0 + dx, y2, col);
            K (v, pre + "s", "Sustain", x0 + 2 * dx, y2, col);
            K (v, pre + "r", "Release", x0 + 3 * dx, y2, col);
            K (v, pre + "am", "LFO AM", x0 + 4 * dx, y2, col);
        }

        // ---- filter
        const int fy = 678;
        panels.push_back ({ { 10, fy, 590, 104 }, "FILTER" });
        C (v, "flt_type", { 18, fy + 40, 66, 22 });
        const char* fid[9] = { "flt_cut", "flt_res", "flt_env", "flt_key", "flt_vel", "flt_a", "flt_d", "flt_s", "flt_r" };
        const char* fnm[9] = { "Cutoff", "Reso", "Env Amt", "Key Track", "Vel", "Attack", "Decay", "Sustain", "Release" };
        for (int i = 0; i < 9; ++i) K (v, fid[i], fnm[i], 90 + i * 56 + (i >= 5 ? 6 : 0), fy + 22, i >= 5 ? kAmber : kCyan);

        // ---- lfo
        panels.push_back ({ { 608, fy, 422, 104 }, "LFO" });
        C (v, "lfo_shape", { 616, fy + 40, 70, 22 });
        const char* lid[6] = { "lfo_rate", "lfo_fade", "lfo_pitch", "lfo_fm", "lfo_filter", "lfo_amp" };
        const char* lnm[6] = { "Rate", "Fade In", "Pitch", "FM", "Filter", "Amp" };
        for (int i = 0; i < 6; ++i) K (v, lid[i], lnm[i], 692 + i * 56, fy + 22, kViolet);

        // ---- effects
        const int ey = 790;
        panels.push_back ({ { 10, ey, 560, 104 }, "EFFECTS" });
        const char* eid[9] = { "chorus_mix", "chorus_rate", "chorus_depth", "delay_mix", "delay_time", "delay_fb", "rev_mix", "rev_size", "rev_damp" };
        const char* enm[9] = { "Mix", "Rate", "Depth", "Mix", "Time", "Feedback", "Mix", "Size", "Damp" };
        const char* grp[3] = { "CHORUS", "DELAY", "REVERB" };
        for (int i = 0; i < 9; ++i)
        {
            const int gx = 18 + (i / 3) * 184;
            K (v, eid[i], enm[i], gx + (i % 3) * 58, ey + 28, kPink);
            if (i % 3 == 0) captions.push_back ({ grp[i / 3], { gx, ey + 18, 100, 12 } });
        }
        panels.push_back ({ { 578, ey, 452, 104 }, "PITCH ENVELOPE" });
        K (v, "penv_amt", "Pitch Env", 588, ey + 22, kAmber);
        K (v, "penv_time", "Env Time", 648, ey + 22, kAmber);
        const auto* tips = "Brightness drives the modulators harder, Glass detunes them into bell ratios, Decay stretches every envelope. Pitch Env sweeps each note from an offset down to pitch.";
        auto* tip = new juce::Label ({}, tips);
        tip->setFont (juce::Font (juce::FontOptions (11.5f))); tip->setColour (juce::Label::textColourId, kDim);
        tip->setJustificationType (juce::Justification::topLeft); tip->setBounds (716, ey + 26, 304, 70); addAndMakeVisible (tip);
        tipLabel.reset (tip);

        // ---- keyboard
        keyboard.setKeyWidth (19.f);
        keyboard.setAvailableRange (24, 108);
        keyboard.setLowestVisibleKey (36);
        keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, kCyan.withAlpha (0.7f));
        keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, kCyan.withAlpha (0.25f));
        keyboard.setBounds (10, 902, W - 20, 60);
        addAndMakeVisible (keyboard);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (kBg);
        g.setGradientFill (juce::ColourGradient (Colour (0xff12283a), 0.f, 0.f, kBg, 0.f, 120.f, false));
        g.fillRect (0, 0, W, 120);
        g.setColour (kCyan);
        g.setFont (juce::Font (juce::FontOptions (26.f, juce::Font::bold)));
        g.drawText ("GLASS KEYS", 16, 6, 200, 30, juce::Justification::centredLeft);
        g.setColour (kDim); g.setFont (juce::Font (juce::FontOptions (11.f)));
        g.drawText ("6-operator FM", 18, 32, 200, 14, juce::Justification::centredLeft);
        for (const auto& p : panels)
        {
            g.setColour (kPanel); g.fillRoundedRectangle (p.r.toFloat(), 8.f);
            g.setColour (kPanelEdge); g.drawRoundedRectangle (p.r.toFloat().reduced (0.5f), 8.f, 1.f);
            g.setColour (kDim); g.setFont (juce::Font (juce::FontOptions (11.f, juce::Font::bold)));
            g.drawText (p.title, p.r.getX() + 10, p.r.getY() + 4, p.r.getWidth() - 20, 14, juce::Justification::centredLeft);
        }
        g.setColour (kPink.withAlpha (0.8f)); g.setFont (juce::Font (juce::FontOptions (10.f, juce::Font::bold)));
        for (const auto& c : captions) g.drawText (c.first, c.second, juce::Justification::centredLeft);
    }
    std::unique_ptr<juce::Label> tipLabel;
};

// ====================================================================== editor
GlassKeysEditor::GlassKeysEditor (GlassKeysProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    content = std::make_unique<Content> (p);
    addAndMakeVisible (*content);
    setResizable (true, true);
    setResizeLimits (780, 728, 2080, 1940);
    getConstrainer()->setFixedAspectRatio ((double) Content::W / (double) Content::H);
    setSize (Content::W, Content::H);

    auto& c = *content;
    refreshPresetMenu();
    c.presetBox.onChange = [this]
    {
        const int id = content->presetBox.getSelectedId();
        if (id <= 0) return;
        if (id >= 2000) proc.loadImportedVoice (id - 2000);
        else if (id < 1000) proc.loadFactoryPreset (id - 1);
        else if (userFiles.size() > id - 1000) proc.loadUserPreset (userFiles[id - 1000]);
    };
    c.prev.onClick = [this] { stepPreset (-1); };
    c.next.onClick = [this] { stepPreset (+1); };
    c.save.onClick = [this]
    {
        const auto dir = GlassKeysProcessor::userPresetDir();
        dir.createDirectory();
        chooser = std::make_shared<juce::FileChooser> ("Save preset", dir.getChildFile (proc.getPresetName() + ".gkpreset"), "*.gkpreset");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (f != juce::File()) { proc.saveUserPreset (f.withFileExtension ("gkpreset")); refreshPresetMenu(); }
                              });
    };
    c.load.onClick = [this]
    {
        const auto dir = GlassKeysProcessor::userPresetDir();
        dir.createDirectory();
        chooser = std::make_shared<juce::FileChooser> ("Load preset", dir, "*.gkpreset");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              { const auto f = fc.getResult(); if (f.existsAsFile()) { proc.loadUserPreset (f); refreshPresetMenu(); } });
    };
    c.importDx.onClick = [this]
    {
        chooser = std::make_shared<juce::FileChooser> ("Import DX7 voices", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.syx;*.SYX;*.bin");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
                              {
                                  const auto f = fc.getResult();
                                  if (! f.existsAsFile()) return;
                                  juce::String msg;
                                  const bool ok = proc.importDxFile (f, msg);
                                  refreshPresetMenu();
                                  if (! ok)
                                      juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "DX7 import", msg);
                              });
    };
    startTimerHz (30);
}

GlassKeysEditor::~GlassKeysEditor() { stopTimer(); setLookAndFeel (nullptr); }

void GlassKeysEditor::refreshPresetMenu()
{
    auto& box = content->presetBox;
    box.clear (juce::dontSendNotification);
    juce::String lastCat;
    const auto& presets = factoryPresets();
    for (size_t i = 0; i < presets.size(); ++i)
    {
        if (presets[i].category != lastCat.toStdString()) { lastCat = presets[i].category; box.addSectionHeading (lastCat); }
        box.addItem (presets[i].name, (int) i + 1);
    }
    userFiles = GlassKeysProcessor::userPresetDir().findChildFiles (juce::File::findFiles, false, "*.gkpreset");
    userFiles.sort();
    if (userFiles.size() > 0)
    {
        box.addSectionHeading ("User");
        for (int i = 0; i < userFiles.size(); ++i) box.addItem (userFiles[i].getFileNameWithoutExtension(), 1000 + i);
    }
    const auto& imported = proc.getImportedVoices();
    if (! imported.empty())
    {
        box.addSectionHeading ("Imported DX7");
        for (size_t i = 0; i < imported.size(); ++i) box.addItem (imported[i].name, 2000 + (int) i);
    }
    lastShownName = {};
}

void GlassKeysEditor::stepPreset (int delta)
{
    const int n = (int) factoryPresets().size();
    int cur = proc.getCurrentPresetIndex();
    if (cur < 0) cur = delta > 0 ? -1 : 0;
    proc.loadFactoryPreset ((cur + delta + n) % n);
}

void GlassKeysEditor::timerCallback()
{
    const auto name = proc.getPresetName();
    if (name != lastShownName) { lastShownName = name; content->presetBox.setText (name, juce::dontSendNotification); }
    content->meter->repaint();
}

void GlassKeysEditor::paint (juce::Graphics& g) { g.fillAll (kBg); }

void GlassKeysEditor::resized()
{
    const float s = std::min ((float) getWidth() / (float) Content::W, (float) getHeight() / (float) Content::H);
    content->setBounds (0, 0, Content::W, Content::H);
    content->setTransform (juce::AffineTransform::scale (s));
}
