#pragma once

#include "SynthPage.h"

namespace tessera::ui
{

//==============================================================================
class MatrixPage : public juce::Component, public Animated
{
public:
    explicit MatrixPage (UiContext& c);
    ~MatrixPage() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void tick() override;
    void visibilityChanged() override { if (isVisible()) rebuildOrder(); }
    void rebuildOrder();
    void noteOwnEdit();

    class Row;
private:
    friend class Row;
    struct Holder : juce::Component { void paint (juce::Graphics&) override {} };
    UiContext& ctx;
    Holder holder;
    juce::Viewport viewport;
    std::vector<std::unique_ptr<Row>> rows;
    std::array<int, kNumModSlots> order {};
    juce::TextButton clearAll { "Clear all" };
    Caption usage { "", 11.5f, col::textDim, juce::Justification::centredRight };
    Caption tip { "Tip: you can also drag any source tab from the SYNTH page straight onto a knob.", 11.5f, col::textDim, juce::Justification::centredLeft };
    int seenVersion = -1;
    int lastUsed = -1;
};

//==============================================================================
class FxPage : public juce::Component, public Animated
{
public:
    explicit FxPage (UiContext& c);
    ~FxPage() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void tick() override;
    void select (FxType t);
private:
    class RackList;
    class Detail;
    friend class RackList;
    UiContext& ctx;
    std::unique_ptr<RackList> list;
    std::unique_ptr<Detail> detail;
    FxType selected = FxType::Distortion;
    uint32_t sig = 0;
};

//==============================================================================
class VoicePage : public juce::Component, public Animated
{
public:
    explicit VoicePage (UiContext& c);
    void resized() override;
    void tick() override;
private:
    struct StepView : juce::Component, juce::SettableTooltipClient
    {
        explicit StepView (UiContext& c) : ctx (c) { setTooltip ("Lit step = the arpeggiator's current position."); }
        void paint (juce::Graphics&) override;
        UiContext& ctx;
    };
    UiContext& ctx;
    Panel voicing { "VOICING" }, arp { "ARPEGGIATOR" }, perf { "MASTER" };
    // voicing
    ModKnob poly, glide, glideCurve, bendUp, bendDown, velAmp, drift, tune;
    Pill mono { "MONO", Pill::Style::Text }, legato { "LEGATO", Pill::Style::Text }, glideAlways { "GLIDE ALWAYS", Pill::Style::Text }, mpe { "MPE", Pill::Style::Text };
    ParamCombo quality;
    ModKnob masterVol;
    ScopeView bigScope;
    // arp
    Pill arpOn { "ARP ON", Pill::Style::Text }, latch { "LATCH", Pill::Style::Text };
    ParamCombo mode, rate, velMode;
    ModKnob octaves, gate, swing, steps;
    Caption cMode { "MODE", 9.5f, col::textFaint, juce::Justification::centredLeft }, cRate { "RATE", 9.5f, col::textFaint, juce::Justification::centredLeft },
            cVel { "VELOCITY", 9.5f, col::textFaint, juce::Justification::centredLeft }, cQual { "QUALITY", 9.5f, col::textFaint, juce::Justification::centredLeft },
            cSteps { "STEP INDICATOR", 9.5f, col::textFaint, juce::Justification::centredLeft };
    StepView stepView { ctx };
    int lastStep = -2, lastLen = -1;
    bool lastOn = false;
};

} // namespace tessera::ui
