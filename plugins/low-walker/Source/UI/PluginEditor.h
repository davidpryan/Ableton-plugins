#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "../PluginProcessor.h"

namespace lwui {
/** A captioned rotary bound to a parameter; rebind() moves it to another pattern's parameter. */
class Dial : public juce::Component {
public:
    Dial (const juce::String& caption, const juce::String& tip);
    void bind (juce::AudioProcessorValueTreeState&, const juce::String& id);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::Slider slider;
private:
    juce::String caption;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

/** The line as it will play: pitch bars, a note/velocity row and a tie row. Edits freeze that aspect. */
class StepView : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit StepView (LowWalkerProcessor& p);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
private:
    enum class Zone { none, pitch, note, tie };
    juce::Rectangle<float> pitchArea() const, noteArea() const, tieArea() const;
    int columnAt (float x, int steps) const;
    void apply (const juce::MouseEvent&, bool first);
    LowWalkerProcessor& proc;
    Zone zone = Zone::none;
    int startStep = 0, startPitch = 0, startVelocity = 0;
    bool tieValue = false, startOn = false;
};

/** Two-axis rhythm picker: across = on-beat pattern, up = off-beat pattern. */
class GroovePad : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit GroovePad (LowWalkerProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void set (const juce::MouseEvent&);
    juce::Rectangle<float> pad() const { return getLocalBounds().toFloat().withTrimmedBottom (34.f).reduced (2.f); }
    LowWalkerProcessor& proc;
    int draggingSlot = -1;
};

class DragMidi : public juce::TextButton {
public:
    explicit DragMidi (LowWalkerProcessor& p) : juce::TextButton ("Drag MIDI"), proc (p) {}
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { dragging = false; juce::TextButton::mouseUp (e); }
private:
    LowWalkerProcessor& proc;
    bool dragging = false;
};

class Look : public juce::LookAndFeel_V4 {
public:
    Look();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};
}

class LowWalkerEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit LowWalkerEditor (LowWalkerProcessor&);
    ~LowWalkerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void bindSlot (int slot);
    void chooseFile (bool save);

    LowWalkerProcessor& proc;
    lwui::Look look;
    juce::TooltipWindow tooltips { this, 500 };

    juce::ComboBox presetBox, modeBox, rateBox, shapeBox, onBankBox, offBankBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, runBtn { "Run" }, saveBtn { "Save" }, loadBtn { "Load" },
                     diceBtn { "Randomize" }, copyBtn { "Copy to..." }, clearBtn { "Clear" },
                     manualRhythm { "Hold Rhythm" }, manualPitch { "Hold Pitch" };
    std::array<juce::TextButton, lw::kNumSlots> slotBtns;
    juce::ToggleButton followPitch { "Follow pitch" }, followVel { "Follow velocity" }, matchChord { "Match minor chords" },
                       followOct { "Follow octave" }, midiOut { "MIDI out" }, synthOn { "Preview synth" };
    std::vector<std::unique_ptr<juce::ButtonParameterAttachment>> buttonAttachments;
    std::unique_ptr<juce::ComboBoxParameterAttachment> modeAttach, rateAttach, shapeAttach, onBankAttach, offBankAttach;

    lwui::DragMidi dragMidi;
    lwui::StepView stepView;
    lwui::GroovePad pad;

    // per-pattern dials
    lwui::Dial root, steps, shuffle, shift, onVel, offVel, onLen, offLen, onVary, offVary, range, minor, line, movement, slide, accent;
    // global dials
    lwui::Dial octave, velAdj, lenAdj, channel, synthVol, synthTone;

    std::vector<std::pair<juce::String, juce::Rectangle<int>>> panels;
    std::unique_ptr<juce::FileChooser> chooser;
    int boundSlot = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowWalkerEditor)
};
