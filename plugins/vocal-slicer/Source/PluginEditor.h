#pragma once
#include "PluginProcessor.h"

class VsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VsLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
};

// Waveform with slice markers: click = select + audition, drag marker = move, double-click = add / remove, wheel = zoom.
class WaveformView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WaveformView (VocalSlicerProcessor&);
    void refresh();                       // model changed
    void fit();
    void paint (juce::Graphics&) override;
    void resized() override { cacheValid = false; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool dropHighlight = false;
private:
    int xOf (double sample) const;
    double sampleAt (int x) const;
    int markerNear (int x) const;
    int sliceAt (double sample) const;
    void rebuildCache();
    int auditionNote (int slice) const;
    void stopAudition();

    VocalSlicerProcessor& proc;
    std::shared_ptr<const vs::Model> model;
    juce::Image cache; bool cacheValid = false;
    double viewStart = 0, viewLen = 1;
    int dragMarker = -1, hoverMarker = -1, heldNote = -1;
};

class DragMidiButton : public juce::TextButton
{
public:
    explicit DragMidiButton (VocalSlicerProcessor& p) : juce::TextButton ("Drag MIDI"), proc (p) {}
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent& e) override { dragged = false; juce::TextButton::mouseUp (e); }
private:
    VocalSlicerProcessor& proc; bool dragged = false;
};

class VocalSlicerEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget,
                          private juce::Timer, private juce::ChangeListener
{
public:
    explicit VocalSlicerEditor (VocalSlicerProcessor&);
    ~VocalSlicerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { wave.dropHighlight = true; wave.repaint(); }
    void fileDragExit (const juce::StringArray&) override { wave.dropHighlight = false; wave.repaint(); }

private:
    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refreshPresetMenu();
    void stepPreset (int);
    void refreshSliceControls();
    void chooseFile();
    void loadFile (const juce::File&);
    void applySlicing();
    void editSelected (std::function<void (vs::Slice&)>);

    VocalSlicerProcessor& proc;
    VsLookAndFeel laf;
    WaveformView wave;
    Knob tune, fine, formant, gain, velocity, glide, attack, decay, sustain, release, root;
    juce::ToggleButton lock { "Formant Lock" }, mono { "Mono" }, reverse { "Reverse" }, oneshot { "One-Shot" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lockA, monoA, reverseA, oneshotA;
    juce::ComboBox modeBox, sliceModeBox, divBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeA, sliceModeA, divA;
    juce::Slider sens;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sensA;
    juce::Label sensLabel, divLabel, modeLabel, fileLabel, sliceInfo, help;
    juce::TextButton load { "Load..." }, slice { "Slice" }, fitBtn { "Fit" }, rootFromSlice { "Root = slice pitch" };
    DragMidiButton dragMidi;
    juce::Slider sStart, sEnd, sFadeIn, sFadeOut;
    juce::Label lStart, lEnd, lFadeIn, lFadeOut;
    bool updatingSlice = false;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::MidiKeyboardComponent keys;
    juce::TooltipWindow tips { this, 600 };
    std::unique_ptr<juce::FileChooser> chooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalSlicerEditor)
};
