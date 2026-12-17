#pragma once
#include "PluginProcessor.h"

class AbLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AbLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

// The guitar seen from the front, with the two virtual mics hanging in front of it.
// Drag a mic left/right to move it along the guitar and up/down to change its distance.
class MicPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MicPad (AcousticBodyProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> guitarArea() const;
    float posToX (float pos) const;
    float xToPos (float x) const;
    float distToY (float cm) const;
    float yToDist (float y) const;
    juce::Point<float> micPoint (int mic) const;
    bool micVisible (int mic) const;
    void paintGuitar (juce::Graphics&, juce::Rectangle<float>);
    void setMic (int mic, juce::Point<float>);

    AcousticBodyProcessor& proc;
    juce::RangedAudioParameter *pos[2], *dist[2];
    int dragging = -1;
};

class AcousticBodyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AcousticBodyEditor (AcousticBodyProcessor&);
    ~AcousticBodyEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);
    void paintResponse (juce::Graphics&, juce::Rectangle<float>);
    void updateCurves();

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);
    struct Combo { juce::ComboBox box; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att; };
    void addCombo (Combo&, const juce::String& id, const juce::String& tip);

    AcousticBodyProcessor& proc;
    AbLookAndFeel laf;
    MicPad pad;
    Knob m1Pos, m1Dist, m2Pos, m2Dist, blend, width, bodyAmt, size, ring, piezo, lowCut, di, room, roomSize, air, mix, output;
    Combo body, setup, m1Type, m2Type;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> padArea, respArea, mic1Panel, mic2Panel, stereoPanel, bodyPanel, pickupPanel, roomPanel;

    static constexpr int NumPts = 160;
    float curve[2][NumPts] {};
    acousticbody::Params lastParams;
    double lastRate = 0;
    bool curvesValid = false;
    int lastSetup = -1;
    acousticbody::Allpass ap[3];
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcousticBodyEditor)
};
