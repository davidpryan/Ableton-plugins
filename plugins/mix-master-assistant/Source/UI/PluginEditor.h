#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"

namespace mma::ui
{
using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

class Knob : public juce::Component
{
public:
    Knob(MmaProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour);
    void resized() override;
    juce::Slider slider;
    juce::Label name;
private:
    std::unique_ptr<SliderAtt> att;
};

// A labelled combo box bound to a choice parameter.
class Choice : public juce::Component
{
public:
    Choice(MmaProcessor& p, int paramIndex, const juce::String& label);
    void resized() override;
    juce::ComboBox box;
    juce::Label name;
private:
    std::unique_ptr<ComboAtt> att;
};

// A toggle bound to a bool parameter.
class Toggle : public juce::TextButton
{
public:
    Toggle(MmaProcessor& p, int paramIndex, const juce::String& text, juce::Colour on);
private:
    std::unique_ptr<ButtonAtt> att;
};

// Spectrum (input and output), EQ curve with draggable band nodes, auto-EQ and resonance curves.
class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView(MmaProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void setSpectra(const std::vector<float>& in, const std::vector<float>& out, float hzPerBin) { inDb = in; outDb = out; binHz = hzPerBin; repaint(); }
    std::function<void(int)> onBandSelected;
    int selectedBand = 2;

private:
    float freqToX(float f) const;
    float xToFreq(float x) const;
    float gainToY(float db) const;
    float yToGain(float y) const;
    float specToY(float db) const;
    int hitNode(juce::Point<float> p) const;
    MmaProcessor& proc;
    std::vector<float> inDb, outDb;
    float binHz = 0;
    int dragging = -1, hover = -1;
};

class MeterPanel : public juce::Component
{
public:
    explicit MeterPanel(MmaProcessor& p);
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    MmaProcessor& proc;
    juce::TextButton resetButton { "Reset" };
};

// One module's controls, laid out in a grid of knobs with a header row.
class ModulePanel : public juce::Component
{
public:
    ModulePanel(MmaProcessor& p, int onParam, const juce::String& title, const juce::String& blurb);
    void paint(juce::Graphics&) override;
    void resized() override;
    Knob& addKnob(int param, const juce::String& label, juce::Colour c = colours::accent);
    Choice& addChoice(int param, const juce::String& label);
    Toggle& addToggle(int param, const juce::String& text);
    std::function<void(juce::Rectangle<int>)> layoutExtra; // remaining area below the knobs
    std::function<void(juce::Graphics&)> paintExtra;
    int knobsPerRow = 7;

protected:
    MmaProcessor& proc;
    juce::String title, blurb;
    std::unique_ptr<Toggle> power;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Choice>> choices;
    std::vector<std::unique_ptr<Toggle>> toggles;
};

class AssistantPanel : public juce::Component, private juce::ChangeListener
{
public:
    explicit AssistantPanel(MmaProcessor& p);
    ~AssistantPanel() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void tick();
private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void refresh();
    MmaProcessor& proc;
    std::unique_ptr<Choice> mode, genre;
    std::unique_ptr<Knob> target, amount;
    juce::TextButton learnButton { "Learn" }, applyButton { "Apply" }, undoButton { "Undo" }, refButton { "Reference..." };
    juce::TextEditor notes;
    std::unique_ptr<juce::FileChooser> chooser;
};

class MmaEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit MmaEditor(MmaProcessor&);
    ~MmaEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void showTab(int t);

private:
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshPresetBox(); }
    void refreshPresetBox();
    void stepPreset(int delta);
    void savePreset();
    void importPreset();
    void selectEqBand(int b);
    void buildPanels();

    MmaProcessor& proc;
    MmaLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, loadButton { "Load" };
    SpectrumView spectrum;
    AssistantPanel assistant;
    MeterPanel meters;

    static constexpr int kTabs = 5;
    juce::TextButton tabs[kTabs];
    std::unique_ptr<ModulePanel> panels[kTabs];
    int currentTab = 2;
    juce::TextButton eqBandButtons[kEqBands];
    std::unique_ptr<Knob> eqFreq, eqGain, eqQ;
    int eqBand = 2;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;

    // analyser
    static constexpr int kFftOrder = 12, kFftSize = 1 << kFftOrder;
    juce::dsp::FFT fft { kFftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kFftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> ringIn = std::vector<float>(kFftSize, 0.0f), ringOut = std::vector<float>(kFftSize, 0.0f);
    std::vector<float> fftData = std::vector<float>(kFftSize * 2, 0.0f);
    std::vector<float> smIn = std::vector<float>(kFftSize / 2, -120.0f), smOut = std::vector<float>(kFftSize / 2, -120.0f);
    std::vector<float> readBuf = std::vector<float>(MmaProcessor::kFifoSize, 0.0f);
    int ringPosIn = 0, ringPosOut = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MmaEditor)
};
} // namespace mma::ui

using MmaEditor = mma::ui::MmaEditor;
