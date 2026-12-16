#pragma once

#include "UiContext.h"
#include "HelpText.h"

namespace tessera::ui
{

using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonAttachment   = juce::AudioProcessorValueTreeState::ButtonAttachment;
using ComboAttachment    = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

//==============================================================================
/** Evenly lays components out in a row. */
void layoutRow (juce::Rectangle<int> r, std::initializer_list<juce::Component*> comps, int gap = 0);

/** Non-interactive text. */
class Caption : public juce::Component
{
public:
    Caption (const juce::String& t = {}, float size = 11.0f, juce::Colour c = col::textDim, juce::Justification j = juce::Justification::centred, bool bold = false)
        : text (t), fontSize (size), colour (c), just (j), isBold (bold) { setInterceptsMouseClicks (false, false); }
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void setColour (juce::Colour c) { colour = c; repaint(); }
    void paint (juce::Graphics& g) override { g.setColour (colour); g.setFont (uiFont (fontSize, isBold)); g.drawText (text, getLocalBounds(), just, true); }
    int getTextWidthGuess() const { return textWidth (uiFont (fontSize, isBold), text) + 8; }
private:
    juce::String text; float fontSize; juce::Colour colour; juce::Justification just; bool isBold;
};

/** Titled rounded container. */
class Panel : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Panel (const juce::String& t = {}, juce::Colour a = col::accent) : title (t), accent (a) {}
    void setTitle (const juce::String& t) { title = t; repaint(); }
    void paint (juce::Graphics& g) override { drawPanel (g, getLocalBounds().toFloat(), title, accent, titleX); }
    juce::String title; juce::Colour accent; float titleX = 10.0f;
};

//==============================================================================
/** Combo box bound to a choice parameter. */
class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (UiContext& c, PID p);
    void mouseDown (const juce::MouseEvent& e) override;
    PID pid;
    UiContext& ctx;
private:
    std::unique_ptr<ComboAttachment> att;
};

/** Toggle / LED / power button, optionally bound to a bool parameter. */
class Pill : public juce::Button
{
public:
    enum class Style { Led, Text, Power };
    Pill (const juce::String& text, Style s = Style::Led, juce::Colour accent = col::accent);
    void bind (UiContext& c, PID p);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void setAccent (juce::Colour c) { accent = c; repaint(); }
    PID pid = PID::Count;
private:
    Style style; juce::Colour accent;
    UiContext* ctx = nullptr;
    std::unique_ptr<ButtonAttachment> att;
};

//==============================================================================
/** Rotary knob with modulation display, drag-and-drop mod routing and help. */
class ModKnob : public juce::Slider, public juce::DragAndDropTarget, public Animated
{
public:
    ModKnob (UiContext& c, PID p, const juce::String& label = {});
    ~ModKnob() override;

    void setLabel (const juce::String& l) { label = l; repaint(); }
    void setAccent (juce::Colour c) { accent = c; repaint(); }
    void setDimmed (bool d) { if (d != dimmed) { dimmed = d; repaint(); } }
    PID getPid() const { return pid; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void valueChanged() override;
    void tick() override;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

private:
    struct Route { int slot; ModSource src; float amount; bool bipolar; bool enabled; };
    void reloadRoutes();
    void showMenu();
    juce::Rectangle<float> knobArea() const;
    bool hitRing (juce::Point<float>) const;
    float modCentre (const Route& r, float base, float& lo, float& hi) const;
    void setRouteAmount (int slot, float amount);

    UiContext& ctx;
    PID pid;
    juce::String label;
    juce::Colour accent { col::accent };
    std::unique_ptr<SliderAttachment> att;
    std::vector<Route> routes;
    int seenVersion = -1;
    int selectedSlot = -1;
    bool hovering = false, dropHover = false, dimmed = false, modEditing = false, baseActive = false, bipolarKnob = false, modulatable = false;
    float modStartAmount = 0.0f, lastMod = -1.0f;
    int flash = 0;
    std::vector<std::pair<juce::Rectangle<int>, int>> chipRects;
    float startAngle = juce::MathConstants<float>::pi * 1.2f, endAngle = juce::MathConstants<float>::pi * 2.8f;
};

//==============================================================================
/** Draggable / clickable modulation source tab. */
class SourceChip : public juce::Component, public juce::SettableTooltipClient
{
public:
    SourceChip (UiContext& c, ModSource s, const juce::String& text = {});
    void setSelected (bool b) { if (b != selected) { selected = b; repaint(); } }
    void setText (const juce::String& t) { text = t; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    std::function<void()> onClick;
    ModSource source;
private:
    UiContext& ctx;
    juce::String text;
    bool selected = false, over = false, dragging = false;
};

/** Reads a MIDI-source-like description for drag and drop. */
inline bool parseModSourceDrag (const juce::var& d, ModSource& out)
{
    const auto s = d.toString();
    if (! s.startsWith ("modsrc:")) return false;
    out = (ModSource) s.fromFirstOccurrenceOf (":", false, false).getIntValue();
    return true;
}

/** Builds a popup menu of all modulatable destination parameters, grouped by parameter group. */
void addDestinationMenu (juce::PopupMenu& m, int firstId, int currentDest);
juce::String destinationName (int dest);

} // namespace tessera::ui
