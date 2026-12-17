#pragma once
#include "PluginProcessor.h"

namespace lmui
{
const juce::Colour bg { 0xff121418 }, panel { 0xff1b1f26 }, panel2 { 0xff232933 }, line { 0xff333b48 }, text { 0xffe6e9ef }, dim { 0xff8a93a3 },
                   teal { 0xff3fd0c9 }, amber { 0xffffb347 }, red { 0xffff5d5d }, green { 0xff56d68a };
inline juce::Colour statusColour (lm::Status s)
{
    switch (s) { case lm::Status::Pass: return green; case lm::Status::Warn: return amber; case lm::Status::Fail: return red; default: return dim; }
}
}

class LmLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LmLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (13.f)); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (13.f)); }
};

// Scrolling input / output level history with the gain reduction hanging from the top.
class HistoryView : public juce::Component
{
public:
    explicit HistoryView (LimiterMetersProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    LimiterMetersProcessor& proc;
};

// Input, gain reduction and output meters with peak hold.
class LevelMeterView : public juce::Component
{
public:
    explicit LevelMeterView (LimiterMetersProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void tick();
private:
    void bar (juce::Graphics&, juce::Rectangle<float>, float db, float hold) const;
    LimiterMetersProcessor& proc;
    float lvl[4] { -120.f, -120.f, -120.f, -120.f }, hold[4] { -120.f, -120.f, -120.f, -120.f };
    int holdAge[4] {};
    float gr = 0.f, grMaxHold = 0.f;
};

// Pass / warn / fail panels with fix-it tips (the "mix check").
class PanelsView : public juce::Component
{
public:
    explicit PanelsView (LimiterMetersProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    LimiterMetersProcessor& proc;
};

// Streaming normalisation preview: what each service does to the measured master.
class StreamView : public juce::Component
{
public:
    explicit StreamView (LimiterMetersProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    LimiterMetersProcessor& proc;
};

class LoudHistoryView : public juce::Component
{
public:
    explicit LoudHistoryView (LimiterMetersProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { minutesIdx = (minutesIdx + 1) % 4; repaint(); }
private:
    LimiterMetersProcessor& proc;
    int minutesIdx = 1;
};

class GonioView : public juce::Component
{
public:
    explicit GonioView (LimiterMetersProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    LimiterMetersProcessor& proc;
};

class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView (LimiterMetersProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { tilt = ! tilt; repaint(); }
private:
    LimiterMetersProcessor& proc;
    bool tilt = true;
};

// Momentary / short-term / integrated loudness, range, true peak and PLR.
class LoudStrip : public juce::Component
{
public:
    explicit LoudStrip (LimiterMetersProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    LimiterMetersProcessor& proc;
};

class LimiterMetersEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LimiterMetersEditor (LimiterMetersProcessor&);
    ~LimiterMetersEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showPage (int);
    void refreshPresetMenu();
    void stepPreset (int);
    void savePresetDialog();

    struct Knob
    {
        juce::Slider s; juce::Label name, value;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    Knob& addKnob (const juce::String& id, const juce::String& title, const juce::String& tip, int page);
    void addCombo (juce::ComboBox&, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>&, const juce::String& id, const juce::String& tip, int page);
    void addToggle (juce::ToggleButton&, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>&, const juce::String& id, const juce::String& tip, int page);
    Knob* find (const juce::String& id);
    void place (const juce::String& id, int x, int y);

    LimiterMetersProcessor& proc;
    LmLookAndFeel laf;
    HistoryView history;
    LevelMeterView levels;
    PanelsView panels;
    LoudHistoryView loudHist;
    GonioView gonio;
    SpectrumView spectrum;
    StreamView stream;
    LoudStrip strip;
    std::vector<std::pair<juce::String, std::unique_ptr<Knob>>> knobs;
    std::vector<juce::Component*> pageComps[3];

    juce::ComboBox style, oversample, dither, shaping, source, target, streamPlat;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleA, osA, ditherA, shapingA, sourceA, targetA, streamPlatA;
    juce::ToggleButton truePeak { "True Peak" }, autoRel { "Auto Release" }, midSide { "Mid/Side" }, unity { "Unity Gain" },
                       delta { "Delta" }, limiterOn { "Limiter On" }, bypass { "Bypass" }, streamOn { "Preview on" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tpA, arA, msA, unA, dlA, loA, byA, streamOnA;
    juce::TextButton tabLimiter { "Limiter" }, tabMix { "Mix Check" }, tabStream { "Streaming" };
    juce::TextButton applyTarget { "Apply target" }, resetMeters { "Reset meters" };
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" }, abBtn { "A" }, copyBtn { "A>B" }, undoBtn { "Undo" }, redoBtn { "Redo" };
    juce::Label streamNote, styleBlurb, targetNote, msNote, ditherNote, listenNote;
    juce::TooltipWindow tips { this, 600 };
    int page = 0, lastPreset = -2;
    juce::String lastPresetName;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterMetersEditor)
};
