#pragma once
#include "PluginProcessor.h"

class HsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    HsLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return juce::FontOptions (juce::jmin (14.f, (float) b.getHeight() * 0.55f)); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return juce::FontOptions (juce::jmin (13.f, (float) h * 0.5f)); }
};

// The partial editor: 64 bars for spectrum A or B (drag to draw, right-drag to erase), or the
// resynthesis table as a spectrogram (click a frame to select it for "Frame > A / B").
class PartialEditor : public juce::Component
{
public:
    explicit PartialEditor (HarmonicSynthProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { lastBar = -1; }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverBar = -1; repaint(); }

    int view = 0;           // 0 = A, 1 = B, 2 = resynth table
    bool dbScale = true;
    int selectedFrame = 0;
    float scale = 1.f;

private:
    juce::Rectangle<float> plot() const;
    int barAt (float x) const;
    float valueAtY (float y) const;
    float yOf (float v) const;
    void paintAt (const juce::MouseEvent&);
    HarmonicSynthProcessor& proc;
    int lastBar = -1, hoverBar = -1;
    float lastValue = 0;
};

class HarmonicSynthEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HarmonicSynthEditor (HarmonicSynthProcessor&);
    ~HarmonicSynthEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);
    void setView (int);
    void updateTools();
    void editSpectrum (const std::function<void (hs::Spectrum&)>&);
    void importAudio();
    void paintOutput (juce::Graphics&, float s);

    struct Knob
    {
        juce::Slider s; juce::Label name, value;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Toggle
    {
        juce::ToggleButton b;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
    };
    struct Combo
    {
        juce::ComboBox c; juce::Label name;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    struct Cell { Knob* knob = nullptr; Combo* combo = nullptr; Toggle* toggle = nullptr; int col = 0, row = 0, span = 1; };
    struct Section
    {
        juce::String title; juce::Colour colour; int cols = 1;
        std::vector<Cell> cells;
        juce::Rectangle<int> bounds;
    };

    Knob& knob (const char* id, const juce::String& title, const juce::String& tip, juce::Colour c);
    Toggle& toggle (const char* id, const juce::String& text, const juce::String& tip, juce::Colour c);
    Combo& combo (const char* id, const juce::String& title, const juce::String& tip);

    HarmonicSynthProcessor& proc;
    HsLookAndFeel laf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Toggle>> toggles;
    std::vector<std::unique_ptr<Combo>> combos;
    std::vector<Section> rowA, rowB;
    PartialEditor partials;

    juce::TextButton tabA { "A" }, tabB { "B" }, tabT { "RESYNTH" };
    juce::ComboBox shapeBox;
    juce::TextButton randomBtn { "Random" }, smoothBtn { "Smooth" }, clearBtn { "Clear" }, copyBtn { "A > B" }, swapBtn { "Swap" },
                     scaleBtn { "dB" }, importBtn { "Import audio..." }, toABtn { "Frame > A" }, toBBtn { "Frame > B" };
    juce::Label status;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> editorArea, outArea;
    float mOut = 0;
    int seenTable = -1;
    juce::Random rng;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonicSynthEditor)
};
