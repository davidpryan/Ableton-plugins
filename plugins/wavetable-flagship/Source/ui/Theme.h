#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_graphics/juce_graphics.h>

namespace tessera::ui
{

constexpr int kBaseW = 1280, kBaseH = 820;

namespace col
{
    const juce::Colour bg        { 0xff12161b };
    const juce::Colour bgTile    { 0xff161b21 };
    const juce::Colour panel     { 0xff1b2128 };
    const juce::Colour panelHi   { 0xff222a33 };
    const juce::Colour field     { 0xff0f1318 };
    const juce::Colour edge      { 0xff2c3641 };
    const juce::Colour edgeHi    { 0xff3b4856 };
    const juce::Colour text      { 0xffdde4ea };
    const juce::Colour textDim   { 0xff8a97a5 };
    const juce::Colour textFaint { 0xff5d6977 };
    const juce::Colour accent    { 0xff2ec4b6 };
    const juce::Colour accentDim { 0xff1a7f77 };
    const juce::Colour warn      { 0xffffb454 };
    const juce::Colour bad       { 0xffff6b6b };
}

inline juce::Font uiFont (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

inline int textWidth (const juce::Font& f, const juce::String& s)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, s, 0.0f, 0.0f);
    return (int) std::ceil (ga.getBoundingBox (0, -1, true).getWidth());
}

/** Draws the mosaic tile glyph used in the logo: four tiles, one lit. */
void drawTileGlyph (juce::Graphics& g, juce::Rectangle<float> r, bool lit = true);

/** Standard rounded panel background with an optional title. */
void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title = {}, juce::Colour accent = col::accent, float titleX = 10.0f);

class TesseraLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TesseraLookAndFeel();

    void drawComboBox (juce::Graphics&, int w, int h, bool isDown, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (12.0f); }
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override { return uiFont (13.0f); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area, bool isSeparator, bool isActive, bool isHighlighted,
                            bool isTicked, bool hasSubMenu, const juce::String& text, const juce::String& shortcut,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight, int& idealWidth, int& idealHeight) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override { return uiFont (juce::jmin (13.0f, buttonHeight * 0.55f + 2.0f)); }
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize, bool over, bool down) override;
    int getDefaultScrollbarWidth() override { return 9; }
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    juce::Font getLabelFont (juce::Label&) override { return uiFont (12.0f); }
    void drawTooltip (juce::Graphics&, const juce::String& text, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawTickBox (juce::Graphics&, juce::Component&, float x, float y, float w, float h, bool ticked, bool enabled, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
};

} // namespace tessera::ui
