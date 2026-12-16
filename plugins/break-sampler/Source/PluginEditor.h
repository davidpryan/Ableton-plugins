#pragma once
#include "PluginProcessor.h"

class BsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BsLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

// Waveform with slice markers: click = select + audition, drag marker = move, double-click = add / remove marker.
class WaveformView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WaveformView (BreakSamplerProcessor&);
    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override { cacheValid = false; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool dropHighlight = false;
private:
    int xOf (int sample) const;
    int sampleAt (int x) const;
    int markerNear (int x) const;
    int sliceAt (int sample) const;
    void rebuildCache();
    void stopAudition();

    BreakSamplerProcessor& proc;
    std::shared_ptr<const bsm::Model> model;
    juce::Image cache; bool cacheValid = false;
    int dragMarker = -1, heldNote = -1;
};

// 16 step cells: click = on / off, drag up or down (or wheel) = slice, right-click = probability, ratchet, reverse, accent, pitch.
class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid (BreakSamplerProcessor& p) : proc (p)
    {
        setTooltip ("Click a step to switch it on or off. Drag up or down, or use the mouse wheel, to choose its slice. Right-click for probability, ratchet, reverse, accent and pitch.");
    }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    int cellAt (int x) const;
    int sliceCount() const { auto m = proc.getModel(); return m ? std::max (1, (int) m->slices.size()) : 1; }
    void menu (int i);
    BreakSamplerProcessor& proc;
    int dragStep = -1, dragStartSlice = 0, dragY = 0; bool dragged = false, wasOn = false;
};

class BreakSamplerEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget,
                           private juce::Timer, private juce::ChangeListener
{
public:
    explicit BreakSamplerEditor (BreakSamplerProcessor&);
    ~BreakSamplerEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { wave.dropHighlight = true; wave.repaint(); }
    void fileDragExit (const juce::StringArray&) override { wave.dropHighlight = false; wave.repaint(); }

private:
    struct Knob { juce::Slider s; juce::Label name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);
    void addToggle (juce::ToggleButton&, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>&, const juce::String& id, const juce::String& tip);
    void addCombo (juce::ComboBox&, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>&, const juce::String& id, const juce::String& tip);
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refreshPresetMenu();
    void stepPreset (int);
    void chooseFile();
    void loadFile (const juce::File&);
    void savePreset();

    BreakSamplerProcessor& proc;
    BsLookAndFeel laf;
    WaveformView wave;
    StepGrid grid;
    Knob bits, rate, filter, drive, noise, alias, mix, tune, length, decay, gain, velocity, srcBpm, sens, swing, steps, freeTempo;
    juce::ToggleButton compand { "Companded" }, fit { "Fit tempo" }, choke { "Choke" }, gate { "MIDI gate" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> compandA, fitA, chokeA, gateA;
    juce::ComboBox sliceModeBox, divBox, runBox, gridBox, modelBox, presetBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sliceModeA, divA, runA, gridA;
    juce::Label fileLabel;
    juce::TextButton load { "Load..." }, prev { "<" }, next { ">" }, save { "Save" };
    juce::TextButton genOriginal { "Original" }, genShuffle { "Shuffle" }, genRandom { "Random" }, genRoll { "Roll" }, genClear { "Clear" };
    juce::TooltipWindow tips { this, 600 };
    std::unique_ptr<juce::FileChooser> chooser;
    float level = 0.f;
    juce::Rectangle<int> panelColour, panelPlay, panelSeq;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BreakSamplerEditor)
};
