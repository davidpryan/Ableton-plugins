#pragma once
#include "Theme.h"
#include "../PluginProcessor.h"

namespace gv::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

// Rotary slider that can snap to whole values while a flag parameter is on (Pitch Snap).
class KnobSlider : public juce::Slider
{
public:
    std::atomic<float>* snapFlag = nullptr;
    double snapValue (double v, DragMode m) override
    {
        if (snapFlag != nullptr && snapFlag->load() > 0.5f && m != notDragging)
            return std::round (v);
        return v;
    }
};

// Rotary knob with caption. Shows the value instead of the caption while hovered or dragged.
class Knob : public juce::Component, private juce::Slider::Listener
{
public:
    Knob (APVTS&, const char* paramID, const juce::String& caption,
          juce::Colour accent = col::cyan, std::atomic<float>* snapFlag = nullptr);
    ~Knob() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void setActive (bool);   // dims and disables
    KnobSlider slider;
private:
    void sliderValueChanged (juce::Slider*) override { repaint(); }
    void sliderDragStarted (juce::Slider*) override { dragging = true; repaint(); }
    void sliderDragEnded (juce::Slider*) override { dragging = false; repaint(); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

    juce::String caption;
    bool hover = false, dragging = false;
    APVTS::SliderAttachment attachment;
};

// Segmented selector bound to a choice parameter.
class Segmented : public juce::Component, public juce::SettableTooltipClient
{
public:
    Segmented (APVTS&, juce::UndoManager&, const char* paramID, juce::Colour accent = col::cyan, float fontSize = 13.5f);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { hoverIdx = indexAt (e.x); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hoverIdx = -1; repaint(); }
    void setActive (bool a) { setEnabled (a); setAlpha (a ? 1.0f : 0.38f); }
private:
    int indexAt (int x) const;
    juce::StringArray items;
    juce::Colour accent;
    float fontSize;
    int selected = 0, hoverIdx = -1;
    juce::ParameterAttachment attachment;
    juce::RangedAudioParameter& param;
};

// Caption + combo box bound to a choice parameter.
class LabelledCombo : public juce::Component
{
public:
    LabelledCombo (APVTS&, const char* paramID, const juce::String& caption);
    void resized() override;
    void paint (juce::Graphics&) override;
    void setActive (bool a) { setEnabled (a); setAlpha (a ? 1.0f : 0.38f); }
    juce::ComboBox combo;
private:
    juce::String caption;
    APVTS::ComboBoxAttachment attachment;
};

class GhostToggle : public juce::ToggleButton
{
public:
    GhostToggle (APVTS&, const char* paramID, const juce::String& label, juce::Colour accent = col::cyan);
    void setActive (bool a) { setEnabled (a); setAlpha (a ? 1.0f : 0.38f); }
private:
    APVTS::ButtonAttachment attachment;
};

class FreezeButton : public juce::ToggleButton
{
public:
    FreezeButton (APVTS&, const char* paramID);
    void paintButton (juce::Graphics&, bool hi, bool down) override;
    void setPhase (float p) { if (getToggleState()) { phase = p; repaint(); } }
private:
    float phase = 0.0f;
    APVTS::ButtonAttachment attachment;
};

// Detected/target note readout with a cents meter.
class PitchDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    void update (const UiTelemetry&, Mode);
    void paint (juce::Graphics&) override;
private:
    bool voiced = false, midiMode = false, haveTarget = false;
    juce::String detName, targetName;
    float cents = 0.0f, targetCents = 0.0f;
    float shownCents = 0.0f;
};

class LevelMeter : public juce::Component
{
public:
    explicit LevelMeter (juce::String name) : label (std::move (name)) {}
    void push (float linearPeak);
    void paint (juce::Graphics&) override;
private:
    juce::String label;
    float level = 0.0f, hold = 0.0f;   // dB-ish normalised 0..1
    int holdTicks = 0;
    bool clip = false;
};

class IconButton : public juce::Button
{
public:
    enum Icon { Prev, Next, Undo, Redo, Help };
    IconButton (Icon i, const juce::String& tip) : juce::Button (tip), icon (i) { setTooltip (tip); }
    void paintButton (juce::Graphics&, bool hi, bool down) override;
private:
    Icon icon;
};

// A/B slot button: click recalls (or stores if empty), long-press stores the current sound.
class SlotButton : public juce::Button, private juce::Timer
{
public:
    SlotButton (const juce::String& label) : juce::Button (label) {}
    std::function<void()> onRecall, onStore;
    bool active = false, stored = false;
    void paintButton (juce::Graphics&, bool hi, bool down) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    bool longFired = false;
    float flash = 0.0f;
};

void drawLogo (juce::Graphics&, juce::Rectangle<float>);
void drawCard (juce::Graphics&, juce::Rectangle<float>, const juce::String& title = {}, juce::Colour accent = col::cyan);
juce::String noteNameForHz (float hz, float* centsOut);
} // namespace gv::ui
