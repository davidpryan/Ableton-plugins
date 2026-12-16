#pragma once

#include "OtherPages.h"

namespace tessera::ui
{

/** Small vector-drawn icon button. */
class IconButton : public juce::Button
{
public:
    enum class Icon { Undo, Redo, Prev, Next, Help, Save, Close };
    IconButton (Icon i, const juce::String& tip) : juce::Button (tip), icon (i) { setTooltip (tip); setWantsKeyboardFocus (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    Icon icon;
};

/** Page tab in the header. */
class TabButton : public juce::Button
{
public:
    explicit TabButton (const juce::String& t) : juce::Button (t) { setClickingTogglesState (false); setWantsKeyboardFocus (true); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

class Header : public juce::Component, public Animated
{
public:
    explicit Header (UiContext& c);
    ~Header() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void tick() override;
    void setActiveTab (int t);
    void setHelpActive (bool on) { help.setToggleState (on, juce::dontSendNotification); }
    void setBrowserOpen (bool b) { browserOpen = b; repaint(); }

    std::function<void (int)> onTab;
    std::function<void()> onHelp, onPresetClick;

private:
    class PresetDisplay;
    class ABButton;
    UiContext& ctx;
    std::unique_ptr<PresetDisplay> presetDisplay;
    std::unique_ptr<ABButton> ab;
    IconButton prev { IconButton::Icon::Prev, "Previous preset" }, next { IconButton::Icon::Next, "Next preset" },
               undo { IconButton::Icon::Undo, "Undo (Ctrl+Z)" }, redo { IconButton::Icon::Redo, "Redo (Ctrl+Shift+Z)" },
               help { IconButton::Icon::Help, "Show or hide help hints. Hover over anything to read what it does." };
    juce::TextButton save { "Save" };
    std::array<std::unique_ptr<TabButton>, 4> tabs;
    ScopeView scope;
    LevelMeter meter;
    ParamCombo quality;
    ModKnob master;
    Caption qualityCap { "QUALITY", 9.0f, col::textFaint, juce::Justification::centredLeft };
    juce::Rectangle<int> voicesArea;
    int lastVoices = -1;
    int lastUndo = -1;
    bool browserOpen = false;
};

class WheelStrip : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    WheelStrip (UiContext& c, bool isPitchBend);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { setFromMouse (e); }
    void mouseDrag (const juce::MouseEvent& e) override { setFromMouse (e); }
    void mouseUp (const juce::MouseEvent&) override;
    void tick() override;
private:
    void setFromMouse (const juce::MouseEvent&);
    void send();
    UiContext& ctx;
    bool pitch;
    float value = 0.0f;     // pitch: -1..1, mod: 0..1
    bool dragging = false;
    int lastSent = -1;
};

class KeyboardBar : public juce::Component
{
public:
    explicit KeyboardBar (UiContext& c);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    UiContext& ctx;
    WheelStrip pitchWheel, modWheel;
    juce::MidiKeyboardComponent keyboard;
};

/** Floating value read-out shown while dragging a knob. */
class ValueBubble : public juce::Component
{
public:
    ValueBubble() { setInterceptsMouseClicks (false, false); setVisible (false); }
    void showAt (const juce::String& text, juce::Rectangle<int> anchorInParent, juce::Rectangle<int> limit);
    void paint (juce::Graphics&) override;
private:
    juce::String text;
};

/** Click-to-dismiss help card shown by "Explain this control". */
class ExplainBubble : public juce::Component, private juce::Timer
{
public:
    ExplainBubble() { setVisible (false); }
    void showFor (const juce::String& title, const juce::String& text, juce::Rectangle<int> anchorInParent, juce::Rectangle<int> limit);
    void hide() { stopTimer(); setVisible (false); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { hide(); }
private:
    void timerCallback() override { hide(); }
    juce::String title, text;
};

/** Bottom hint line when help mode is on. */
class HintBar : public juce::Component
{
public:
    HintBar() { setInterceptsMouseClicks (false, false); setVisible (false); }
    void setText (const juce::String& t) { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::String text;
};

} // namespace tessera::ui
