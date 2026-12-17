#pragma once
#include "Widgets.h"

namespace gv::ui
{
// Main pitch controls: mode, pitch/formant knobs, pitch display, engine settings.
class HeroSection : public juce::Component
{
public:
    explicit HeroSection (GhostVoiceProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refreshEnabled (Mode mode, bool harmonyUsed);
    void updateTelemetry (Mode mode);
private:
    GhostVoiceProcessor& proc;
    Segmented modeSel;
    Knob pitch, formant;
    GhostToggle link, snap, latch;
    PitchDisplay display;
    LabelledCombo key, scale;
    Knob retune, glide, robot, sens;
    Segmented range;
    juce::Label rangeCaption;
};

class LayersPanel : public juce::Component
{
public:
    explicit LayersPanel (GhostVoiceProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    Knob octDown, octUp, h1, h1l, h2, h2l, humanize, width;
};

class CharacterPanel : public juce::Component
{
public:
    explicit CharacterPanel (GhostVoiceProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void tick (float phase) { freeze.setPhase (phase); }
private:
    Knob alpha, bend, harmonics;
    FreezeButton freeze;
    Segmented len;
};

class OutputPanel : public juce::Component
{
public:
    explicit OutputPanel (GhostVoiceProcessor&);
    void resized() override;
    void tick (float inPeak, float outPeak) { inMeter.push (inPeak); outMeter.push (outPeak); }
private:
    LevelMeter inMeter { "IN" }, outMeter { "OUT" };
    Knob drive, lowCut, highCut, reverb, reverbSize, mix, output;
};

// Wave 2: hyperpop chain
class HyperPanel : public juce::Component
{
public:
    explicit HyperPanel (GhostVoiceProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    Knob hyper, crush, shine, smash;
    GhostToggle snap;
};

// Wave 2: pitch-riser swells
class RiserPanel : public juce::Component
{
public:
    explicit RiserPanel (GhostVoiceProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void tick (float phase) { if (std::abs (phase - shownPhase) > 0.001f) { shownPhase = phase; repaint(); } }
private:
    GhostToggle rise;
    Segmented len;
    Knob depth, curve, swell;
    float shownPhase = 0.0f;
};

// Wave 2: harmonizer mode controls
class HarmonizerPanel : public juce::Component
{
public:
    explicit HarmonizerPanel (GhostVoiceProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    LabelledCombo chord;
    GhostToggle leadSnap;
    Knob h1l, h2l, harmFormant, width;
};

class MorphPanel : public juce::Component
{
public:
    explicit MorphPanel (GhostVoiceProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();
    juce::Slider morph;
private:
    GhostVoiceProcessor& proc;
    GhostToggle enable;
    juce::TextButton storeA { "Store current as A" }, storeB { "Store current as B" };
    APVTS::SliderAttachment attachment;
    bool hasA = false, hasB = false;
};
} // namespace gv::ui
