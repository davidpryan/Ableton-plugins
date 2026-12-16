#include "Theme.h"

namespace tessera::ui
{

void drawTileGlyph (juce::Graphics& g, juce::Rectangle<float> r, bool lit)
{
    const float gap = r.getWidth() * 0.10f;
    const float s = (r.getWidth() - gap) * 0.5f;
    const juce::Colour cols[4] = { col::accent, col::accentDim, col::accentDim.darker (0.35f), col::accent.withAlpha (0.55f) };
    for (int i = 0; i < 4; ++i)
    {
        const float x = r.getX() + (float) (i % 2) * (s + gap);
        const float y = r.getY() + (float) (i / 2) * (s + gap);
        auto c = cols[i];
        if (! lit) c = col::edgeHi;
        g.setColour (c);
        g.fillRoundedRectangle (x, y, s, s, s * 0.22f);
    }
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, juce::Colour accent, float titleX)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour (accent);
        g.fillRoundedRectangle (r.getX() + 6.0f, r.getY() + 7.0f, 3.0f, 12.0f, 1.5f);
        g.setColour (col::text);
        g.setFont (uiFont (12.0f, true));
        g.drawText (title, juce::Rectangle<float> (r.getX() + titleX + 2.0f, r.getY() + 4.0f, 120.0f, 18.0f), juce::Justification::centredLeft, false);
    }
}

TesseraLookAndFeel::TesseraLookAndFeel()
{
    setDefaultSansSerifTypefaceName ("Inter");
    setColour (juce::ResizableWindow::backgroundColourId, col::bg);
    setColour (juce::PopupMenu::backgroundColourId, col::panelHi);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::accentDim);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::ComboBox::backgroundColourId, col::field);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::outlineColourId, col::edge);
    setColour (juce::ComboBox::arrowColourId, col::textDim);
    setColour (juce::TextButton::buttonColourId, col::panelHi);
    setColour (juce::TextButton::buttonOnColourId, col::accentDim);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TextEditor::backgroundColourId, col::field);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::outlineColourId, col::edge);
    setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
    setColour (juce::TextEditor::highlightColourId, col::accentDim);
    setColour (juce::CaretComponent::caretColourId, col::accent);
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::ListBox::backgroundColourId, col::field);
    setColour (juce::ListBox::outlineColourId, col::edge);
    setColour (juce::ScrollBar::thumbColourId, col::edgeHi);
    setColour (juce::Slider::trackColourId, col::accent);
    setColour (juce::Slider::backgroundColourId, col::field);
    setColour (juce::Slider::thumbColourId, col::text);
    setColour (juce::TooltipWindow::textColourId, col::text);
}

void TesseraLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool isDown, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
    g.setColour (box.isEnabled() ? (isDown ? col::panelHi : col::field) : col::field.withAlpha (0.5f));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (box.hasKeyboardFocus (true) ? col::accent : col::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    juce::Path p;
    const float cx = (float) w - 11.0f, cy = (float) h * 0.5f;
    p.addTriangle (cx - 3.5f, cy - 1.5f, cx + 3.5f, cy - 1.5f, cx, cy + 2.5f);
    g.setColour (box.isEnabled() ? col::textDim : col::textFaint);
    g.fillPath (p);
}

void TesseraLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (5, 1, box.getWidth() - 20, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

void TesseraLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (col::panelHi);
    g.setColour (col::edgeHi);
    g.drawRect (0, 0, w, h, 1);
}

void TesseraLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight, int& idealWidth, int& idealHeight)
{
    if (isSeparator) { idealWidth = 50; idealHeight = 8; return; }
    idealHeight = 24;
    idealWidth = textWidth (uiFont (13.0f), text) + 44;
    juce::ignoreUnused (standardMenuItemHeight);
}

void TesseraLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                                            const juce::String& shortcut, const juce::Drawable*, const juce::Colour*)
{
    if (isSeparator)
    {
        g.setColour (col::edge);
        g.fillRect (area.reduced (8, 0).withHeight (1).withY (area.getCentreY()));
        return;
    }
    auto r = area.reduced (3, 1);
    if (isHighlighted && isActive)
    {
        g.setColour (col::accentDim);
        g.fillRoundedRectangle (r.toFloat(), 3.0f);
    }
    g.setColour (! isActive ? col::textFaint : (isHighlighted ? juce::Colours::white : col::text));
    g.setFont (uiFont (13.0f));
    auto tr = r.reduced (22, 0);
    g.drawText (text, tr, juce::Justification::centredLeft, true);
    if (isTicked)
    {
        g.setColour (col::accent);
        g.fillEllipse ((float) r.getX() + 8.0f, (float) r.getCentreY() - 2.5f, 5.0f, 5.0f);
    }
    if (hasSubMenu)
    {
        juce::Path p;
        const float cx = (float) r.getRight() - 10.0f, cy = (float) r.getCentreY();
        p.addTriangle (cx - 2.5f, cy - 4.0f, cx - 2.5f, cy + 4.0f, cx + 2.5f, cy);
        g.setColour (isHighlighted ? juce::Colours::white : col::textDim);
        g.fillPath (p);
    }
    if (shortcut.isNotEmpty())
    {
        g.setColour (col::textDim);
        g.drawText (shortcut, r.reduced (8, 0), juce::Justification::centredRight, true);
    }
}

void TesseraLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    auto c = bg;
    if (b.getToggleState()) c = findColour (juce::TextButton::buttonOnColourId);
    if (highlighted) c = c.brighter (0.12f);
    if (down) c = c.darker (0.2f);
    if (! b.isEnabled()) c = c.withAlpha (0.4f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (b.hasKeyboardFocus (false) ? col::accent : col::edge);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
}

void TesseraLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                           juce::Slider::SliderStyle style, juce::Slider& s)
{
    if (style != juce::Slider::LinearHorizontal && style != juce::Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
        return;
    }
    const float cy = (float) y + (float) h * 0.5f;
    const float x0 = (float) x + 4.0f, x1 = (float) (x + w) - 4.0f;
    g.setColour (col::field);
    g.fillRoundedRectangle (x0, cy - 3.0f, x1 - x0, 6.0f, 3.0f);
    const bool bip = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zero = bip ? (float) s.valueToProportionOfLength (0.0) * (x1 - x0) + x0 : x0;
    const float px = juce::jlimit (x0, x1, pos);
    auto c = s.findColour (juce::Slider::trackColourId);
    if (! s.isEnabled()) c = c.withAlpha (0.3f);
    g.setColour (c);
    g.fillRoundedRectangle (juce::jmin (zero, px), cy - 3.0f, std::abs (px - zero), 6.0f, 3.0f);
    if (bip) { g.setColour (col::edgeHi); g.fillRect (zero - 0.5f, cy - 5.0f, 1.0f, 10.0f); }
    g.setColour (s.isEnabled() ? col::text : col::textFaint);
    g.fillEllipse (px - 5.0f, cy - 5.0f, 10.0f, 10.0f);
    if (s.hasKeyboardFocus (false)) { g.setColour (col::accent); g.drawEllipse (px - 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.0f); }
}

void TesseraLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                                        int thumbStart, int thumbSize, bool over, bool down)
{
    g.setColour (col::field.withAlpha (0.6f));
    g.fillRoundedRectangle ((float) x + 1, (float) y + 1, (float) w - 2, (float) h - 2, 3.0f);
    juce::Rectangle<float> t = vertical ? juce::Rectangle<float> ((float) x + 1.5f, (float) thumbStart, (float) w - 3.0f, (float) thumbSize)
                                        : juce::Rectangle<float> ((float) thumbStart, (float) y + 1.5f, (float) thumbSize, (float) h - 3.0f);
    g.setColour ((down || over) ? col::accent : col::edgeHi);
    g.fillRoundedRectangle (t, 3.0f);
}

void TesseraLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    g.setColour (te.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, 4.0f);
}

void TesseraLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    g.setColour (te.hasKeyboardFocus (true) ? col::accent : col::edge);
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1, (float) h - 1, 4.0f, 1.0f);
}

void TesseraLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    g.setColour (juce::Colour (0xf0222a33));
    g.fillRoundedRectangle (0, 0, (float) w, (float) h, 4.0f);
    g.setColour (col::accent.withAlpha (0.7f));
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1, (float) h - 1, 4.0f, 1.0f);
    juce::AttributedString as;
    as.append (text, uiFont (12.0f), col::text);
    as.setJustification (juce::Justification::centredLeft);
    as.draw (g, juce::Rectangle<float> (8.0f, 4.0f, (float) w - 16.0f, (float) h - 8.0f));
}

juce::Rectangle<int> TesseraLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea)
{
    juce::AttributedString as;
    as.append (tipText, uiFont (12.0f), col::text);
    juce::TextLayout tl;
    tl.createLayout (as, 300.0f);
    const int w = (int) tl.getWidth() + 18, h = (int) tl.getHeight() + 12;
    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - w - 12 : screenPos.x + 14,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - h - 6 : screenPos.y + 18, w, h)
        .constrainedWithin (parentArea);
}

void TesseraLookAndFeel::drawTickBox (juce::Graphics& g, juce::Component&, float x, float y, float w, float h, bool ticked, bool enabled, bool, bool)
{
    auto r = juce::Rectangle<float> (x, y, w, h).reduced (1.0f);
    g.setColour (col::field);
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (col::edgeHi);
    g.drawRoundedRectangle (r, 3.0f, 1.0f);
    if (ticked)
    {
        g.setColour (enabled ? col::accent : col::textFaint);
        g.fillRoundedRectangle (r.reduced (4.0f), 2.0f);
    }
}

void TesseraLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool down)
{
    drawTickBox (g, b, 2.0f, ((float) b.getHeight() - 16.0f) * 0.5f, 16.0f, 16.0f, b.getToggleState(), b.isEnabled(), over, down);
    g.setColour (b.isEnabled() ? col::text : col::textFaint);
    g.setFont (uiFont (12.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft (22), juce::Justification::centredLeft, true);
}

} // namespace tessera::ui
