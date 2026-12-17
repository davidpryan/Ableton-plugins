#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"

namespace ch::ui
{
using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

class Knob : public juce::Component
{
public:
    Knob(CharacterProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour);
    void resized() override;
    juce::Slider slider;
    juce::Label name;
private:
    std::unique_ptr<SliderAtt> att;
};

// Spectrum, band regions and draggable crossover lines.
class BandDisplay : public juce::Component
{
public:
    explicit BandDisplay(CharacterProcessor& p);
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void setSpectrum(const std::vector<float>& db, float hzPerBin) { spectrum = db; binHz = hzPerBin; repaint(); }
    std::function<void(int)> onBandSelected;
    int selectedBand = 0;

private:
    float freqToX(float f) const;
    float xToFreq(float x) const;
    int numBands() const;
    int hitCrossover(float x) const;
    CharacterProcessor& proc;
    std::vector<float> spectrum;
    int dragging = -1, hover = -1;
    float binHz = 0;
};

// Transfer curve of the selected band.
class CurveView : public juce::Component
{
public:
    explicit CurveView(CharacterProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    int band = 0;
private:
    CharacterProcessor& proc;
};

class Meter : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void push(float peak);
    juce::String label;
private:
    float level = 0, hold = 0; int holdTicks = 0;
};

class BandStrip : public juce::Component
{
public:
    BandStrip(CharacterProcessor& p, int band);
    void paint(juce::Graphics&) override;
    void resized() override;
    void setActive(bool a);
    void setSelected(bool s) { if (selected != s) { selected = s; repaint(); } }
    void setRangeText(const juce::String& t) { if (range != t) { range = t; repaint(); } }
    void mouseDown(const juce::MouseEvent&) override { if (onSelect) onSelect(); }
    std::function<void()> onSelect;
    float activity = 0;

private:
    int band;
    bool active = true, selected = false;
    juce::String range;
    juce::ComboBox style, stereo;
    juce::TextButton mute { "M" }, solo { "S" };
    std::unique_ptr<ComboAtt> styleAtt, stereoAtt;
    std::unique_ptr<ButtonAtt> muteAtt, soloAtt;
    std::unique_ptr<Knob> drive, tone, level, feedback, dynamics, lfo, mix;
};

// Colour unit (wave 2): tape, tube, console, inflator or destroy, before or after the bands.
class ColourPanel : public juce::Component
{
public:
    explicit ColourPanel(CharacterProcessor& p);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh(); // from the editor's timer
    static juce::Colour typeColour(int type);

private:
    struct Item { juce::Component* comp; int width; };
    void layoutItems(juce::Rectangle<int> area, const std::vector<Item>& items);
    juce::ComboBox& makeCombo(juce::ComboBox& box, juce::Label& label, std::unique_ptr<ComboAtt>& att, int param, const juce::String& text);
    std::unique_ptr<Knob> makeKnob(int param, const juce::String& text, int type);

    CharacterProcessor& proc;
    int shownType = -1;
    float activity = 0;
    std::array<juce::TextButton, kNumColourTypes> typeButtons;
    juce::ComboBox posBox;
    juce::Label posLabel;
    std::unique_ptr<ComboAtt> posAtt;
    std::unique_ptr<Knob> drive, mix, trim;

    juce::ComboBox tapeMachine, tapeSpeed, tubeModel, conModel;
    juce::Label tapeMachineLabel, tapeSpeedLabel, tubeModelLabel, conModelLabel;
    std::unique_ptr<ComboAtt> tapeMachineAtt, tapeSpeedAtt, tubeModelAtt, conModelAtt;
    std::unique_ptr<Knob> tapeBias, tapeWow, tapeFlutter, tapeNoise, tubeBias, tubeSag, conCrosstalk, conVariance, conNoise,
        infEffect, infCurve, dstCrush, dstBits, dstRate, dstDark, dstStarve;
    juce::TextButton infClip { "CLIP 0 dB" }, infSplit { "BAND SPLIT" };
    std::unique_ptr<ButtonAtt> infClipAtt, infSplitAtt;

    std::vector<Item> perType[kNumColourTypes];
    std::vector<juce::Component*> allTypeComps;
    juce::Rectangle<int> curveArea, typeArea;
};

class CharacterEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit CharacterEditor(CharacterProcessor&);
    ~CharacterEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshPresetBox(); }
    void refreshPresetBox();
    void selectBand(int b);
    void stepPreset(int delta);
    void savePreset();
    void importPreset();

    CharacterProcessor& proc;
    CharacterLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox, qualityBox, bandsBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, loadButton { "Load" };
    juce::TextButton punishButton { "PUNISH" }, autoButton { "AUTO GAIN" };
    std::unique_ptr<ComboAtt> qualityAtt, bandsAtt;
    std::unique_ptr<ButtonAtt> punishAtt, autoAtt;
    juce::Label qualityLabel, bandsLabel;

    BandDisplay display;
    CurveView curve;
    ColourPanel colourPanel;
    std::array<std::unique_ptr<BandStrip>, kMaxBands> strips;

    std::unique_ptr<Knob> input, lowCut, thump, highCut, lfoRate, mix, output;
    juce::ComboBox lfoSync, lfoShape;
    std::unique_ptr<ComboAtt> lfoSyncAtt, lfoShapeAtt;
    juce::Label lfoSyncLabel, lfoShapeLabel;
    Meter inMeter, outMeter;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;

    // analyser
    static constexpr int kFftOrder = 11, kFftSize = 1 << kFftOrder;
    juce::dsp::FFT fft { kFftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kFftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> ring = std::vector<float>(kFftSize, 0.0f);
    std::vector<float> fftData = std::vector<float>(kFftSize * 2, 0.0f);
    std::vector<float> smoothed = std::vector<float>(kFftSize / 2, -100.0f);
    std::vector<float> readBuf = std::vector<float>(CharacterProcessor::kFifoSize, 0.0f);
    int ringPos = 0;
    int selected = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CharacterEditor)
};
} // namespace ch::ui

using CharacterEditor = ch::ui::CharacterEditor;
