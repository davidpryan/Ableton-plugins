#pragma once
#include "PluginProcessor.h"

class MfLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MfLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

// Draw an LFO shape: click to add a point, drag to move, double-click or right-click to delete,
// drag the small ring in the middle of a segment to bend it, shift-drag to paint steps on the grid.
class CurveEditor : public juce::Component
{
public:
    explicit CurveEditor (MotionFxProcessor& p) : proc (p) {}
    void setLane (int l) { lane = l; repaint(); }
    int getLane() const { return lane; }
    void setGrid (int divisions) { grid = divisions; repaint(); }
    int getGrid() const { return grid; }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (10.f, 10.f); }
    juce::Point<float> toScreen (float x, float y) const;
    juce::Point<float> toShape (juce::Point<float>) const;
    int hitPoint (juce::Point<float>, const motion::Shape&) const;
    int hitHandle (juce::Point<float>, const motion::Shape&) const;
    float snapX (float x, bool bypass) const;
    void paintCell (motion::Shape&, float x, float y) const;

    MotionFxProcessor& proc;
    int lane = 0, grid = 8;
    int dragPoint = -1, dragHandle = -1, hoverPoint = -1, hoverHandle = -1;
    bool painting = false;
    float dragStartC = 0.f, dragStartY = 0.f;
    motion::Shape work;
};

// 16 glitch steps: click for the effect menu, right-click to clear, mouse wheel to cycle.
class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid (MotionFxProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    int stepAt (juce::Point<int>) const;
    void setStep (int step, int fx);
    MotionFxProcessor& proc;
};

// XY pad for the macro morph: drag the puck between the four corner scenes.
class MorphPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit MorphPad (MotionFxProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    void setFrom (juce::Point<float>);
    void setParam (const char* id, float v);
    MotionFxProcessor& proc;
};

// The whole UI at its design size. MotionFxEditor wraps it and scales it to whatever size the host window has.
class MotionFxUi : public juce::Component, private juce::Timer
{
public:
    explicit MotionFxUi (MotionFxProcessor&);
    ~MotionFxUi() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label name;
        std::unique_ptr<SA> att;
    };
    struct Combo
    {
        juce::ComboBox box;
        juce::Label name;
        std::unique_ptr<CA> att;
    };

    void timerCallback() override;
    void setupKnob (Knob&, const juce::String& title, const juce::String& tip);
    void setupCombo (Combo&, const juce::String& title, const juce::StringArray& items, const juce::String& tip);
    void bindKnob (Knob&, const juce::String& id);
    void bindCombo (Combo&, const juce::String& id);
    void selectLane (int);
    void refreshPresetMenu();
    void stepPreset (int);
    void editShape (std::function<void (motion::Shape&)>);
    void placeKnob (Knob&, juce::Rectangle<int>);
    void placeCombo (Combo&, juce::Rectangle<int>);

    MotionFxProcessor& proc;
    MfLookAndFeel laf;
    CurveEditor curve;
    StepGrid steps;
    MorphPad morphPad;
    int lane = 0;

    // header
    juce::ComboBox presetBox;
    juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    Knob output;

    // shapers
    juce::TextButton laneTab[motion::kLanes];
    juce::ToggleButton laneOn[motion::kLanes];
    std::unique_ptr<BA> laneOnA[motion::kLanes];
    juce::ToggleButton shOn { "Shapers" };
    std::unique_ptr<BA> shOnA;
    Combo target, band, trigger, rate, shapeMenu, gridMenu;
    juce::ToggleButton sync { "Sync" };
    std::unique_ptr<BA> syncA;
    Knob depth, hz, phase, res, shMix, smooth, xlo, xhi, trig;
    juce::TextButton invertB { "Invert" }, mirrorB { "Mirror" }, clearB { "Clear" }, randomB { "Random" }, copyB { "Copy" }, pasteB { "Paste" };

    // half-time
    juce::ToggleButton htOn { "Half-Time" }, tapeStop { "TAPE STOP" };
    std::unique_ptr<BA> htOnA, tapeStopA;
    Combo htSpeed, htCycle, htMode;
    Knob htMix, htTone, htSmooth, tapeTime;

    // glitch
    juce::ToggleButton glOn { "Glitch" };
    std::unique_ptr<BA> glOnA;
    Combo glDiv, glLen, glRepeat;
    Knob glCrush, glRes, glChance, glVar, glMix;

    // glitch randomizer
    juce::TextButton randomizeB { "Randomize" }, undoRndB { "Undo" };
    Knob rnDensity, rnVariety, rnMutate;

    // stutter edit
    juce::ToggleButton stOn { "STUTTER" }, stMidi { "Hold on MIDI notes" }, stReverse { "Reverse" };
    std::unique_ptr<BA> stOnA, stMidiA, stReverseA;
    Combo stRate;
    Knob stGate, stDecay, stAccel, stMix;

    // tremolo and auto-pan
    juce::ToggleButton tremOn { "Tremolo" }, tremSync { "Sync" }, panOn { "Auto-Pan" }, panSync { "Sync" };
    std::unique_ptr<BA> tremOnA, tremSyncA, panOnA, panSyncA;
    Combo tremShape, tremRate, panShape, panRate;
    Knob tremHz, tremDepth, tremStereo, panHz, panDepth, panPhase;

    // macro morph
    juce::ToggleButton mpOn { "Morph" };
    std::unique_ptr<BA> mpOnA;
    Knob mpAmt;
    juce::TextButton setCorner[4];

    juce::TooltipWindow tips { this, 600 };
    juce::Rectangle<int> pShaper, pHalf, pGlitch, pStutter, pTrem, pPan, pMorph, pMeter, pHalfBar;
    int lastShapeVersion = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MotionFxUi)
};

class MotionFxEditor : public juce::AudioProcessorEditor
{
public:
    explicit MotionFxEditor (MotionFxProcessor&);
    void resized() override;
private:
    MotionFxUi ui;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MotionFxEditor)
};
