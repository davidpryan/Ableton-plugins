#include "UIKit.h"
#include "../Engine/Fx.h"

using namespace va;
namespace vaui
{
VaLookAndFeel::VaLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, col::bg);
    setColour(juce::Slider::rotarySliderFillColourId, col::accent);
    setColour(juce::Slider::rotarySliderOutlineColourId, col::edge);
    setColour(juce::Slider::thumbColourId, col::text);
    setColour(juce::ComboBox::backgroundColourId, col::panel2);
    setColour(juce::ComboBox::outlineColourId, col::edge);
    setColour(juce::ComboBox::textColourId, col::text);
    setColour(juce::ComboBox::arrowColourId, col::dim);
    setColour(juce::PopupMenu::backgroundColourId, col::panel);
    setColour(juce::PopupMenu::textColourId, col::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, col::accent.withAlpha(0.75f));
    setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour(juce::TextButton::buttonColourId, col::panel2);
    setColour(juce::TextButton::textColourOffId, col::text);
    setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    setColour(juce::Label::textColourId, col::text);
    setColour(juce::AlertWindow::backgroundColourId, col::panel);
    setColour(juce::AlertWindow::textColourId, col::text);
    setColour(juce::TextEditor::backgroundColourId, col::panel2);
    setColour(juce::TextEditor::textColourId, col::text);
    setColour(juce::TextEditor::outlineColourId, col::edge);
}

void VaLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(3.f);
    const float r = std::min(b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float arcR = r - 2.f, ang = a0 + pos * (a1 - a0);
    const auto fill = s.findColour(juce::Slider::rotarySliderFillColourId);
    juce::Path track; track.addCentredArc(c.x, c.y, arcR, arcR, 0.f, a0, a1, true);
    g.setColour(col::edge); g.strokePath(track, juce::PathStrokeType(3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // bipolar controls fill from the centre
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zeroPos = bipolar ? (float) s.valueToProportionOfLength(0.0) : 0.f;
    const float from = a0 + zeroPos * (a1 - a0);
    juce::Path val; val.addCentredArc(c.x, c.y, arcR, arcR, 0.f, std::min(from, ang), std::max(from, ang), true);
    g.setColour(s.isEnabled() ? fill : col::dim); g.strokePath(val, juce::PathStrokeType(3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float kr = r - 7.f;
    g.setGradientFill(juce::ColourGradient(col::panel2.brighter(0.25f), c.x, c.y - kr, col::panel, c.x, c.y + kr, false));
    g.fillEllipse(c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour(col::edge.brighter(0.2f)); g.drawEllipse(c.x - kr, c.y - kr, kr * 2, kr * 2, 1.f);
    juce::Path tick; tick.addRoundedRectangle(-1.5f, -kr + 2.f, 3.f, kr * 0.45f, 1.5f);
    g.setColour(col::text); g.fillPath(tick, juce::AffineTransform::rotation(ang).translated(c.x, c.y));
}

void VaLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(0.f, 3.f);
    g.setColour(col::panel2); g.fillRoundedRectangle(b, 3.f);
    const float zero = (float) s.valueToProportionOfLength(s.getMinimum() < 0.0 ? 0.0 : s.getMinimum());
    const float zx = b.getX() + zero * b.getWidth();
    juce::Rectangle<float> bar(std::min(zx, pos), b.getY(), std::abs(pos - zx), b.getHeight());
    g.setColour(s.findColour(juce::Slider::rotarySliderFillColourId).withAlpha(s.isEnabled() ? 0.9f : 0.3f)); g.fillRoundedRectangle(bar, 3.f);
    g.setColour(col::edge); g.drawRoundedRectangle(b, 3.f, 1.f);
    if (s.getMinimum() < 0.0) { g.setColour(col::dim); g.drawLine(zx, b.getY() + 2, zx, b.getBottom() - 2, 1.f); }
}

void VaLookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto b = juce::Rectangle<float>(0.f, 0.f, (float) w, (float) h).reduced(0.5f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle(b, 4.f);
    g.setColour(box.isMouseOver() ? col::accent.withAlpha(0.7f) : col::edge); g.drawRoundedRectangle(b, 4.f, 1.f);
    juce::Path arrow; const float ax = (float) w - 11.f, ay = (float) h * 0.5f;
    arrow.addTriangle(ax - 3.5f, ay - 2.f, ax + 3.5f, ay - 2.f, ax, ay + 2.5f);
    g.setColour(col::dim); g.fillPath(arrow);
}

void VaLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool hl, bool)
{
    const auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    const float d = std::min(12.f, r.getHeight() - 2.f);
    const auto led = juce::Rectangle<float>(r.getX() + 2.f, r.getCentreY() - d * 0.5f, d, d);
    if (on) { g.setColour(col::accent.withAlpha(0.28f)); g.fillEllipse(led.expanded(3.f)); }
    g.setColour(on ? col::accent : col::edge); g.fillEllipse(led);
    g.setColour(hl ? col::text : col::dim); g.drawEllipse(led, 1.f);
    g.setColour(on ? col::text : col::dim); g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    g.drawText(b.getButtonText(), r.withTrimmedLeft(d + 7.f), juce::Justification::centredLeft);
}

void VaLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool hl, bool down)
{
    const auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = b.getToggleState();
    auto c = on ? col::accent : bg;
    if (hl) c = c.brighter(0.15f);
    if (down) c = c.darker(0.2f);
    g.setColour(c); g.fillRoundedRectangle(r, 5.f);
    g.setColour(on ? col::accent.brighter(0.2f) : col::edge); g.drawRoundedRectangle(r, 5.f, 1.f);
}

// ----------------------------------------------------------------------------- controls
Knob::Knob(VaLeadProcessor& p, const juce::String& paramId, const juce::String& label) : text(label)
{
    paramIndex = va::paramIndex(paramId.toStdString());
    jassert(paramIndex >= 0);
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
    slider.setPopupDisplayEnabled(false, false, nullptr);
    slider.setScrollWheelEnabled(true);
    slider.setMouseDragSensitivity(180);
    addAndMakeVisible(slider);
    slider.addMouseListener(this, false);
    attach = std::make_unique<juce::SliderParameterAttachment>(*p.paramFor(paramIndex), slider, nullptr);
    slider.setDoubleClickReturnValue(true, va::paramDefs()[(size_t) paramIndex].def);
    slider.onValueChange = [this] { repaint(); };
    slider.textFromValueFunction = [this](double v) { return juce::String(va::formatValue(paramIndex, (float) v)); };
}
void Knob::resized() { slider.setBounds(getLocalBounds().withTrimmedBottom(14)); }
void Knob::paint(juce::Graphics& g)
{
    const bool showValue = hover || slider.isMouseButtonDown();
    g.setFont(juce::FontOptions(11.5f, showValue ? juce::Font::bold : juce::Font::plain));
    g.setColour(showValue ? col::text : col::dim);
    g.drawText(showValue ? slider.getTextFromValue(slider.getValue()) : text, getLocalBounds().removeFromBottom(14), juce::Justification::centred);
}

AmountBar::AmountBar(VaLeadProcessor& p, const juce::String& paramId) : juce::Slider(juce::Slider::LinearHorizontal, juce::Slider::NoTextBox)
{
    const int idx = va::paramIndex(paramId.toStdString());
    jassert(idx >= 0);
    setColour(juce::Slider::rotarySliderFillColourId, col::accent2);
    attach = std::make_unique<juce::SliderParameterAttachment>(*p.paramFor(idx), *this, nullptr);
    setDoubleClickReturnValue(true, 0.0);
    setPopupDisplayEnabled(true, true, nullptr);
    textFromValueFunction = [](double v) { return juce::String((int) std::lround(v * 100)) + "%"; };
}

Combo::Combo(VaLeadProcessor& p, const juce::String& paramId, const juce::String& label) : text(label)
{
    const int idx = va::paramIndex(paramId.toStdString());
    jassert(idx >= 0);
    const auto& d = va::paramDefs()[(size_t) idx];
    int id = 1;
    for (auto& c : d.choices) box.addItem(juce::String(c), id++);
    box.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(box);
    attach = std::make_unique<juce::ComboBoxParameterAttachment>(*p.paramFor(idx), box, nullptr);
}
void Combo::resized() { box.setBounds(getLocalBounds().withTrimmedTop(text.isEmpty() ? 0 : 13)); }
void Combo::paint(juce::Graphics& g)
{
    if (text.isEmpty()) return;
    g.setFont(juce::FontOptions(11.f)); g.setColour(col::dim);
    g.drawText(text, getLocalBounds().removeFromTop(13), juce::Justification::centredLeft);
}

Led::Led(VaLeadProcessor& p, const juce::String& paramId, const juce::String& label)
{
    const int idx = va::paramIndex(paramId.toStdString());
    jassert(idx >= 0);
    button.setButtonText(label);
    addAndMakeVisible(button);
    attach = std::make_unique<juce::ButtonParameterAttachment>(*p.paramFor(idx), button, nullptr);
}

void Panel::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced(1.f);
    g.setColour(col::panel); g.fillRoundedRectangle(r, 8.f);
    g.setColour(col::edge); g.drawRoundedRectangle(r, 8.f, 1.f);
    g.setColour(colour); g.fillRoundedRectangle(r.getX() + 10.f, r.getY() + 8.f, 3.f, 11.f, 1.5f);
    g.setColour(col::text); g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    g.drawText(title.toUpperCase(), (int) r.getX() + 18, (int) r.getY() + 5, getWidth() - 30, 16, juce::Justification::centredLeft);
}

// ----------------------------------------------------------------------------- displays
void ScopeView::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(col::bg); g.fillRoundedRectangle(r, 6.f);
    g.setColour(col::edge); g.drawRoundedRectangle(r.reduced(0.5f), 6.f, 1.f);
    auto& e = proc.getEngine();
    const float* buf = e.scope();
    const int N = va::VaEngine::kScopeSize, w = e.scopeWritePos();
    // find a rising zero crossing in the older half for a stable picture
    int start = (w + N / 2) % N;
    for (int i = 0; i < N / 2; ++i) { const int a = (w + N / 2 + i) % N, b = (a + 1) % N; if (buf[a] <= 0.f && buf[b] > 0.f) { start = a; break; } }
    const int len = N / 2;
    juce::Path p;
    for (int i = 0; i < len; ++i)
    {
        const float v = juce::jlimit(-1.f, 1.f, buf[(start + i) % N] * 1.4f);
        const float x = r.getX() + 4.f + (r.getWidth() - 8.f) * (float) i / (float) (len - 1), y = r.getCentreY() - v * (r.getHeight() * 0.42f);
        if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
    }
    g.setColour(col::accent2.withAlpha(0.2f)); g.strokePath(p, juce::PathStrokeType(4.f));
    g.setColour(col::accent2); g.strokePath(p, juce::PathStrokeType(1.4f));
}

void MeterView::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    auto& e = proc.getEngine();
    const float v = juce::jlimit(0.f, 1.2f, e.outputPeak);
    shown = std::max(v, shown * 0.9f);
    g.setColour(col::bg); g.fillRoundedRectangle(r, 3.f);
    const float db = juce::Decibels::gainToDecibels(shown, -60.f);
    const float f = juce::jmap(db, -60.f, 3.f, 0.f, 1.f);
    juce::ColourGradient gr(col::accent2, r.getX(), r.getBottom(), col::warn, r.getX(), r.getY(), false);
    gr.addColour(0.75, col::accent3);
    g.setGradientFill(gr);
    g.fillRoundedRectangle(r.reduced(1.f).withTrimmedTop(r.getHeight() * (1.f - juce::jlimit(0.f, 1.f, f))), 2.f);
}

namespace
{
inline float hashParams(VaLeadProcessor& p, int a, int n)
{
    float h = 0.f;
    for (int i = a; i < a + n; ++i) h += p.getValue(i) * (float) (1 + (i - a) % 17) * 0.37f;
    return h;
}
}

void FilterView::timerCallback()
{
    float h = hashParams(proc, va::kFiltBase, 16) + proc.getValue(va::G_FILTROUTE) * 3.1f;
    if (h != lastHash) { lastHash = h; repaint(); }
}

void FilterView::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(col::bg); g.fillRoundedRectangle(r, 6.f);
    g.setColour(col::edge); g.drawRoundedRectangle(r.reduced(0.5f), 6.f, 1.f);
    const auto plot = r.reduced(6.f, 8.f);
    // grid
    g.setColour(col::edge.withAlpha(0.5f));
    for (float f : { 100.f, 1000.f, 10000.f }) { const float x = plot.getX() + plot.getWidth() * std::log(f / 20.f) / std::log(1000.f); g.drawVerticalLine((int) x, plot.getY(), plot.getBottom()); }
    g.drawHorizontalLine((int) (plot.getY() + plot.getHeight() * 0.5f), plot.getX(), plot.getRight());
    const float sr = 48000.f;
    const int route = (int) std::lround(proc.getValue(va::G_FILTROUTE));
    const int points = 120, ir = 768;
    std::vector<float> mag[2];
    for (int f = 0; f < 2; ++f)
    {
        va::VoiceFilter vf;
        vf.set((int) std::lround(proc.getValue(va::filtP(f, va::F_TYPE))), proc.getValue(va::filtP(f, va::F_CUT)), proc.getValue(va::filtP(f, va::F_RES)), 0.f, sr);
        std::vector<float> h((size_t) ir);
        for (int i = 0; i < ir; ++i) h[(size_t) i] = vf.tick(i == 0 ? 1.f : 0.f, 0);
        mag[f].resize((size_t) points);
        for (int k = 0; k < points; ++k)
        {
            const float fr = 20.f * std::pow(1000.f, (float) k / (float) (points - 1));
            double re = 0, im = 0; const double w = 2.0 * 3.14159265358979 * fr / sr;
            for (int i = 0; i < ir; ++i) { re += h[(size_t) i] * std::cos(w * i); im -= h[(size_t) i] * std::sin(w * i); }
            mag[f][(size_t) k] = (float) std::sqrt(re * re + im * im);
        }
    }
    auto drawCurve = [&](const std::vector<float>& m, juce::Colour c, bool fill)
    {
        juce::Path p;
        for (int k = 0; k < points; ++k)
        {
            const float db = juce::jlimit(-36.f, 24.f, juce::Decibels::gainToDecibels(m[(size_t) k] + 1e-6f));
            const float x = plot.getX() + plot.getWidth() * (float) k / (float) (points - 1), y = plot.getBottom() - plot.getHeight() * (db + 36.f) / 60.f;
            if (k == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        if (fill) { juce::Path f2 = p; f2.lineTo(plot.getRight(), plot.getBottom()); f2.lineTo(plot.getX(), plot.getBottom()); f2.closeSubPath(); g.setColour(c.withAlpha(0.12f)); g.fillPath(f2); }
        g.setColour(c); g.strokePath(p, juce::PathStrokeType(1.6f));
    };
    if (route == va::RT_SERIAL)
    {
        std::vector<float> both((size_t) points);
        for (int k = 0; k < points; ++k) both[(size_t) k] = mag[0][(size_t) k] * mag[1][(size_t) k];
        drawCurve(mag[0], col::accent.withAlpha(0.45f), false); drawCurve(mag[1], col::accent2.withAlpha(0.45f), false); drawCurve(both, col::text, true);
    }
    else
    {
        drawCurve(mag[0], col::accent, true);
        if (route != va::RT_F1ONLY) drawCurve(mag[1], col::accent2, true);
    }
    g.setColour(col::dim); g.setFont(juce::FontOptions(10.f));
    g.drawText("100", (int) (plot.getX() + plot.getWidth() * 0.233f) + 2, (int) plot.getBottom() - 10, 30, 10, juce::Justification::left);
    g.drawText("1k", (int) (plot.getX() + plot.getWidth() * 0.5f) + 2, (int) plot.getBottom() - 10, 30, 10, juce::Justification::left);
    g.drawText("10k", (int) (plot.getX() + plot.getWidth() * 0.766f) + 2, (int) plot.getBottom() - 10, 30, 10, juce::Justification::left);
}

void EnvView::timerCallback()
{
    const float h = hashParams(proc, va::kEnvBase + env * va::E_STRIDE, 4);
    if (h != lastHash) { lastHash = h; repaint(); }
}

void EnvView::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(col::bg); g.fillRoundedRectangle(r, 6.f);
    g.setColour(col::edge); g.drawRoundedRectangle(r.reduced(0.5f), 6.f, 1.f);
    const auto b = r.reduced(8.f, 8.f);
    const float a = proc.getValue(va::envP(env, va::E_A)), d = proc.getValue(va::envP(env, va::E_D)), s = proc.getValue(va::envP(env, va::E_S)), rel = proc.getValue(va::envP(env, va::E_R));
    auto seg = [](float ms) { return std::sqrt(std::max(1.f, ms)) ; };
    const float sa = seg(a) + 2.f, sd = seg(d) + 2.f, ss = 40.f, sr = seg(rel) + 2.f, total = sa + sd + ss + sr;
    auto X = [&](float acc) { return b.getX() + b.getWidth() * acc / total; };
    const float y1 = b.getY(), y0 = b.getBottom(), ys = y0 - (y0 - y1) * s;
    juce::Path p;
    p.startNewSubPath(X(0), y0);
    p.lineTo(X(sa), y1);
    p.quadraticTo(X(sa + sd * 0.25f), ys, X(sa + sd), ys);
    p.lineTo(X(sa + sd + ss), ys);
    p.quadraticTo(X(sa + sd + ss + sr * 0.25f), y0, X(total), y0);
    juce::Path fill = p; fill.lineTo(X(total), y0); fill.closeSubPath();
    g.setColour(colour.withAlpha(0.14f)); g.fillPath(fill);
    g.setColour(colour); g.strokePath(p, juce::PathStrokeType(1.8f));
    g.setColour(col::text);
    for (float px : { X(sa), X(sa + sd), X(sa + sd + ss) }) { g.fillEllipse(px - 2.5f, (px == X(sa) ? y1 : ys) - 2.5f, 5.f, 5.f); }
}

void LfoView::paint(juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour(col::bg); g.fillRoundedRectangle(r, 6.f);
    g.setColour(col::edge); g.drawRoundedRectangle(r.reduced(0.5f), 6.f, 1.f);
    const auto b = r.reduced(8.f, 8.f);
    const int shape = (int) std::lround(proc.getValue(va::lfoP(lfo, va::L_SHAPE)));
    const float phase = proc.getValue(va::lfoP(lfo, va::L_PHASE)) / 360.f;
    juce::Random rnd(1234 + lfo);
    float rv[4]; for (float& x : rv) x = rnd.nextFloat() * 2.f - 1.f;
    juce::Path p;
    const int N = 160;
    for (int i = 0; i < N; ++i)
    {
        float t = (float) i / (float) (N - 1) * 2.f + phase; // two cycles
        const int cyc = (int) std::floor(t); float ph = t - (float) cyc;
        float v;
        switch (shape)
        {
            case va::LS_SINE: v = std::sin(ph * va::kTwoPi); break;
            case va::LS_TRI: v = 1.f - 4.f * std::fabs(ph - 0.5f); break;
            case va::LS_SAWUP: v = 2.f * ph - 1.f; break;
            case va::LS_SAWDN: v = 1.f - 2.f * ph; break;
            case va::LS_SQUARE: v = ph < 0.5f ? 1.f : -1.f; break;
            case va::LS_SH: v = rv[(cyc + 4) % 4]; break;
            default: { const float t2 = ph * ph * (3.f - 2.f * ph); v = rv[(cyc + 4) % 4] + (rv[(cyc + 5) % 4] - rv[(cyc + 4) % 4]) * t2; break; }
        }
        const float x = b.getX() + b.getWidth() * (float) i / (float) (N - 1), y = b.getCentreY() - v * b.getHeight() * 0.45f;
        if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
    }
    g.setColour(col::accent3.withAlpha(0.2f)); g.strokePath(p, juce::PathStrokeType(4.f));
    g.setColour(col::accent3); g.strokePath(p, juce::PathStrokeType(1.5f));
}

// ----------------------------------------------------------------------------- step grid
juce::Rectangle<float> StepGrid::laneArea(int lane) const
{
    // lane 0 = on/off row (short), 1 = transpose, 2 = velocity, 3 = gate
    const auto r = getLocalBounds().toFloat().reduced(6.f, 4.f);
    const float labelW = 66.f;
    const float hOn = 22.f, rest = r.getHeight() - hOn - 3 * 4.f;
    const float hLane = rest / 3.f;
    const float y = lane == 0 ? r.getY() : r.getY() + hOn + 4.f + (float) (lane - 1) * (hLane + 4.f);
    return { r.getX() + labelW, y, r.getWidth() - labelW, lane == 0 ? hOn : hLane };
}

void StepGrid::paint(juce::Graphics& g)
{
    const int steps = (int) std::lround(proc.getValue(va::kArpBase + va::A_STEPS));
    const int cur = proc.getEngine().arpStepIndex();
    static const char* names[4] = { "STEP", "TRANSPOSE", "VELOCITY", "GATE" };
    for (int lane = 0; lane < 4; ++lane)
    {
        const auto area = laneArea(lane);
        g.setColour(col::dim); g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.drawText(names[lane], (int) area.getX() - 66, (int) area.getY(), 64, (int) area.getHeight(), juce::Justification::centredLeft);
        const float cw = area.getWidth() / 16.f;
        for (int s = 0; s < 16; ++s)
        {
            const auto cell = juce::Rectangle<float>(area.getX() + cw * (float) s, area.getY(), cw, area.getHeight()).reduced(2.f, 0.f);
            const bool active = s < steps, on = proc.getValue(va::laneP(va::LN_ON, s)) > 0.5f;
            g.setColour(active ? col::panel2 : col::panel2.withAlpha(0.35f)); g.fillRoundedRectangle(cell, 3.f);
            if (s == cur) { g.setColour(col::accent3.withAlpha(0.18f)); g.fillRoundedRectangle(cell, 3.f); }
            const float alpha = active ? (on || lane == 0 ? 1.f : 0.35f) : 0.2f;
            if (lane == 0)
            {
                if (on) { g.setColour(col::accent.withAlpha(alpha)); g.fillRoundedRectangle(cell.reduced(3.f), 2.f); }
                g.setColour(col::dim); g.setFont(juce::FontOptions(9.5f)); g.drawText(juce::String(s + 1), cell, juce::Justification::centred);
                if (on) { g.setColour(juce::Colours::white); g.drawText(juce::String(s + 1), cell, juce::Justification::centred); }
            }
            else if (lane == 1)
            {
                const float v = proc.getValue(va::laneP(va::LN_TRANS, s)), mid = cell.getCentreY(); const float h = (v / 12.f) * (cell.getHeight() * 0.5f - 2.f);
                g.setColour(col::edge); g.drawHorizontalLine((int) mid, cell.getX(), cell.getRight());
                g.setColour(col::accent2.withAlpha(alpha)); g.fillRect(cell.getX() + 3.f, std::min(mid, mid - h), cell.getWidth() - 6.f, std::max(2.f, std::abs(h)));
                g.setColour(col::text.withAlpha(alpha)); g.setFont(juce::FontOptions(9.f)); g.drawText(juce::String((int) v), cell, juce::Justification::centredTop);
            }
            else
            {
                const bool isVel = lane == 2;
                const float v = isVel ? proc.getValue(va::laneP(va::LN_VEL, s)) : proc.getValue(va::laneP(va::LN_GATE, s)) / 2.f;
                g.setColour((isVel ? col::accent3 : col::accent).withAlpha(alpha));
                const float h = std::max(2.f, v * (cell.getHeight() - 2.f));
                g.fillRect(cell.getX() + 3.f, cell.getBottom() - h, cell.getWidth() - 6.f, h);
            }
        }
    }
}

void StepGrid::edit(const juce::MouseEvent& e, bool begin)
{
    if (begin)
    {
        dragLane = -1;
        for (int l = 0; l < 4; ++l) if (laneArea(l).expanded(0.f, 2.f).contains(e.position)) dragLane = l;
        lastStep = -1;
    }
    if (dragLane < 0) return;
    const auto area = laneArea(dragLane);
    const int s = juce::jlimit(0, 15, (int) ((e.position.x - area.getX()) / (area.getWidth() / 16.f)));
    const float t = juce::jlimit(0.f, 1.f, 1.f - (e.position.y - area.getY()) / area.getHeight());
    if (dragLane == 0)
    {
        if (begin || s != lastStep)
        {
            if (begin) { toggleTarget = proc.getValue(va::laneP(va::LN_ON, s)) > 0.5f ? 0.f : 1.f; }
            if (auto* p = proc.paramFor(va::laneP(va::LN_ON, s))) { p->beginChangeGesture(); p->setValueNotifyingHost(toggleTarget); p->endChangeGesture(); }
        }
    }
    else
    {
        const int idx = va::laneP(dragLane, s);
        float real;
        if (dragLane == 1) real = std::round((t * 2.f - 1.f) * 12.f);
        else if (dragLane == 2) real = t;
        else real = std::max(0.1f, t * 2.f);
        if (auto* p = proc.paramFor(idx)) { p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(real)); p->endChangeGesture(); }
    }
    lastStep = s;
}

void StepGrid::mouseDown(const juce::MouseEvent& e)
{
    if (e.mods.isRightButtonDown() || e.mods.isAltDown())
    {   // reset step on right click
        for (int l = 1; l < 4; ++l)
        {
            const auto a = laneArea(l);
            if (a.expanded(0.f, 2.f).contains(e.position))
            {
                const int s = juce::jlimit(0, 15, (int) ((e.position.x - a.getX()) / (a.getWidth() / 16.f)));
                if (auto* p = proc.paramFor(va::laneP(l, s))) p->setValueNotifyingHost(p->convertTo0to1(va::paramDefs()[(size_t) va::laneP(l, s)].def));
            }
        }
        return;
    }
    edit(e, true);
}
void StepGrid::mouseDrag(const juce::MouseEvent& e) { if (!e.mods.isRightButtonDown()) edit(e, false); }
void StepGrid::mouseUp(const juce::MouseEvent&) { dragLane = -1; }
} // namespace vaui
