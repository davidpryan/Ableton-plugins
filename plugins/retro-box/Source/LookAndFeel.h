#pragma once
// Retro Box - dark warm "cassette / VHS" look and feel. All drawing is vector so it scales with the editor.
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace rb::ui
{
namespace col
{
inline const juce::Colour bg        { 0xff16120e };
inline const juce::Colour bgTop     { 0xff211a14 };
inline const juce::Colour panel     { 0xff261f18 };
inline const juce::Colour panelHi   { 0xff302720 };
inline const juce::Colour edge      { 0xff4a3d30 };
inline const juce::Colour text      { 0xffe8d9bd };
inline const juce::Colour textDim   { 0xff9c8c74 };
inline const juce::Colour amber     { 0xffe8a33d };
inline const juce::Colour red       { 0xffd2553a };
inline const juce::Colour teal      { 0xff4fb3a5 };
inline const juce::Colour green     { 0xff8fbf5a };
inline const juce::Colour blue      { 0xff5b8def };
inline const juce::Colour violet    { 0xff9b78d8 };
inline const juce::Colour pink      { 0xffe86f9a };
}

inline juce::Font makeFont(float h, bool bold = false)
{
    return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Colour moduleColour(const juce::String& m)
{
    if (m == "Noise")    return col::amber;
    if (m == "Wobble")   return col::teal;
    if (m == "Distort")  return col::red;
    if (m == "Digital")  return col::blue;
    if (m == "Space")    return col::violet;
    if (m == "Magnetic") return col::green;
    if (m == "Flux")     return col::pink;
    if (m == "Cassette") return col::amber.darker(0.15f);
    if (m == "Vinyl Cut") return col::teal.brighter(0.2f);
    if (m == "VHS")      return col::amber;
    return col::text;
}

class RetroLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RetroLookAndFeel()
    {
        setColourScheme(juce::LookAndFeel_V4::ColourScheme(
            col::bg, col::panel, col::panel, col::edge, col::text,
            col::amber, col::bg, col::amber, col::text));

        setColour(juce::PopupMenu::backgroundColourId, col::panel);
        setColour(juce::PopupMenu::textColourId, col::text);
        setColour(juce::PopupMenu::headerTextColourId, col::amber);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, col::amber);
        setColour(juce::PopupMenu::highlightedTextColourId, col::bg);

        setColour(juce::ComboBox::backgroundColourId, col::bg.brighter(0.05f));
        setColour(juce::ComboBox::textColourId, col::text);
        setColour(juce::ComboBox::outlineColourId, col::edge);
        setColour(juce::ComboBox::arrowColourId, col::amber);

        setColour(juce::TextButton::buttonColourId, col::panelHi);
        setColour(juce::TextButton::textColourOffId, col::text);
        setColour(juce::TextButton::textColourOnId, col::bg);

        setColour(juce::TooltipWindow::backgroundColourId, col::bg);
        setColour(juce::TooltipWindow::textColourId, col::text);
        setColour(juce::TooltipWindow::outlineColourId, col::amber);

        setColour(juce::AlertWindow::backgroundColourId, col::panel);
        setColour(juce::AlertWindow::textColourId, col::text);
        setColour(juce::AlertWindow::outlineColourId, col::amber);

        setColour(juce::TextEditor::backgroundColourId, col::bg);
        setColour(juce::TextEditor::textColourId, col::text);
        setColour(juce::TextEditor::outlineColourId, col::edge);
        setColour(juce::TextEditor::focusedOutlineColourId, col::amber);
        setColour(juce::TextEditor::highlightColourId, col::amber.withAlpha(0.4f));

        setColour(juce::Slider::rotarySliderFillColourId, col::amber);
        setColour(juce::ToggleButton::tickColourId, col::amber);
    }

    //==============================================================================
    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height, float pos,
                          float startAngle, float endAngle, juce::Slider& s) override
    {
        auto area = juce::Rectangle<float>((float) x, (float) y, (float) width, (float) height);
        const float radius = juce::jmin(area.getWidth(), area.getHeight()) * 0.5f - 2.0f;
        if (radius < 4.0f) return;
        const auto c = area.getCentre();
        const float cx = c.x, cy = c.y;
        const float arcW = juce::jmax(2.0f, radius * 0.15f);
        const float arcR = radius - arcW * 0.5f;
        const auto fill = s.findColour(juce::Slider::rotarySliderFillColourId);
        const bool hot = s.isMouseOverOrDragging();
        const float ang = startAngle + pos * (endAngle - startAngle);

        // Track
        juce::Path track;
        track.addCentredArc(cx, cy, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour(col::bg.brighter(0.12f));
        g.strokePath(track, juce::PathStrokeType(arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Value arc (bipolar if range straddles zero symmetrically)
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0
                             && std::abs(s.getMinimum() + s.getMaximum()) < 1.0e-6;
        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        if (std::abs(ang - from) > 0.002f)
        {
            juce::Path v;
            v.addCentredArc(cx, cy, arcR, arcR, 0.0f, juce::jmin(from, ang), juce::jmax(from, ang), true);
            g.setColour(fill.withAlpha(0.25f));
            g.strokePath(v, juce::PathStrokeType(arcW * 1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(hot ? fill.brighter(0.25f) : fill);
            g.strokePath(v, juce::PathStrokeType(arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Knob body
        const float br = radius * 0.66f;
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillEllipse(cx - br, cy - br + br * 0.08f, br * 2.0f, br * 2.0f);
        juce::ColourGradient grad(col::panelHi.brighter(hot ? 0.45f : 0.25f), cx - br * 0.5f, cy - br * 0.7f,
                                  col::bg.brighter(0.06f), cx + br * 0.6f, cy + br * 0.8f, false);
        g.setGradientFill(grad);
        g.fillEllipse(cx - br, cy - br, br * 2.0f, br * 2.0f);
        g.setColour(col::edge);
        g.drawEllipse(cx - br, cy - br, br * 2.0f, br * 2.0f, juce::jmax(1.0f, radius * 0.03f));

        // Pointer
        const float s0 = br * 0.25f, s1 = br * 0.88f;
        juce::Path p;
        p.startNewSubPath(cx + std::sin(ang) * s0, cy - std::cos(ang) * s0);
        p.lineTo(cx + std::sin(ang) * s1, cy - std::cos(ang) * s1);
        g.setColour(col::text);
        g.strokePath(p, juce::PathStrokeType(juce::jmax(1.5f, radius * 0.07f), juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));
    }

    //==============================================================================
    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat();
        const auto accent = b.findColour(juce::ToggleButton::tickColourId);
        const bool on = b.getToggleState();

        if ((bool) b.getProperties()["power"])
        {
            const float d = juce::jmin(r.getWidth(), r.getHeight()) * 0.8f;
            auto c = r.getCentre();
            const float rad = d * 0.5f;
            if (on)
            {
                g.setColour(accent.withAlpha(0.22f));
                g.fillEllipse(c.x - rad * 1.35f, c.y - rad * 1.35f, rad * 2.7f, rad * 2.7f);
            }
            g.setColour(col::bg);
            g.fillEllipse(c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
            const auto ic = on ? accent : col::textDim.withAlpha(highlighted ? 1.0f : 0.7f);
            g.setColour(ic);
            const float t = juce::jmax(1.5f, rad * 0.18f);
            juce::Path arc;
            arc.addCentredArc(c.x, c.y, rad * 0.58f, rad * 0.58f, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
            g.strokePath(arc, juce::PathStrokeType(t, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.drawLine(c.x, c.y - rad * 0.68f, c.x, c.y - rad * 0.08f, t);
            g.setColour(col::edge);
            g.drawEllipse(c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.0f);
            return;
        }

        // Pill toggle with text
        auto pill = r.reduced(1.0f);
        const float cr = pill.getHeight() * 0.5f;
        g.setColour(on ? accent.withAlpha(down ? 0.8f : 1.0f) : col::panelHi.brighter(highlighted ? 0.15f : 0.0f));
        g.fillRoundedRectangle(pill, cr);
        g.setColour(on ? accent.brighter(0.3f) : col::edge);
        g.drawRoundedRectangle(pill, cr, 1.0f);
        g.setColour(on ? col::bg : col::text);
        g.setFont(makeFont(pill.getHeight() * 0.46f, true));
        g.drawText(b.getButtonText(), pill.toNearestInt(), juce::Justification::centred, true);
    }

    //==============================================================================
    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& bgc,
                              bool highlighted, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced(0.5f);
        const float cr = juce::jmin(8.0f, r.getHeight() * 0.3f);
        auto c = bgc;
        if (b.getToggleState()) c = col::amber;
        if (highlighted) c = c.brighter(0.15f);
        if (down) c = c.darker(0.2f);
        g.setColour(c);
        g.fillRoundedRectangle(r, cr);
        g.setColour(col::edge);
        g.drawRoundedRectangle(r, cr, 1.0f);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
    {
        return makeFont((float) buttonHeight * 0.48f, true);
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setFont(getTextButtonFont(b, b.getHeight()));
        const bool lit = b.getToggleState();
        g.setColour(b.isEnabled() ? (lit ? col::bg : col::text) : col::textDim.withAlpha(0.5f));
        g.drawText(b.getButtonText(), b.getLocalBounds().reduced(4, 0), juce::Justification::centred, true);
    }

    //==============================================================================
    void drawComboBox(juce::Graphics& g, int width, int height, bool down, int, int, int, int,
                      juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float>(0.0f, 0.0f, (float) width, (float) height).reduced(0.5f);
        const float cr = juce::jmin(7.0f, r.getHeight() * 0.3f);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId).brighter(down ? 0.1f : 0.0f));
        g.fillRoundedRectangle(r, cr);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(r, cr, 1.0f);

        const float ah = r.getHeight() * 0.18f;
        const float ax = r.getRight() - r.getHeight() * 0.55f;
        const float ay = r.getCentreY();
        juce::Path arrow;
        arrow.addTriangle(ax - ah, ay - ah * 0.6f, ax + ah, ay - ah * 0.6f, ax, ay + ah * 0.8f);
        g.setColour(box.findColour(juce::ComboBox::arrowColourId));
        g.fillPath(arrow);
    }

    juce::Font getComboBoxFont(juce::ComboBox& box) override
    {
        return makeFont(juce::jlimit(8.0f, 18.0f, (float) box.getHeight() * 0.5f));
    }

    juce::Font getPopupMenuFont() override { return makeFont(15.0f); }
};
} // namespace rb::ui
