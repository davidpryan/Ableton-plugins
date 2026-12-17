#pragma once

#include "Displays.h"
#include "Dialogs.h"

namespace tessera::ui
{

class OscPanel : public Panel, public Animated
{
public:
    OscPanel (UiContext& c, int oscIndex);
    void resized() override;
    void tick() override;
private:
    void showTableMenu();
    void stepTable (int dir);
    void importWavetable();
    void exportWavetable();
    void loadSample();
    juce::String currentTableLabel() const;

    UiContext& ctx;
    int osc;
    Pill power { "", Pill::Style::Power };
    Caption titleCaption;
    ParamCombo engine, route, warp1, warp2, warpSrc;
    Pill keyTrack { "KEY", Pill::Style::Text };
    juce::TextButton prev { "<" }, next { ">" }, tableButton;
    WavetableView view;
    ModKnob level, pan, oct, semi, fine, pos, phase, rand, warp1Amt, warp2Amt, uni, detune, blend, width, gSize, gDens, gSpray;
    int lastEngine = -1, lastWarpState = -1, lastTableVersion = -1, lastSampleVersion = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};

class SubPanel : public Panel
{
public:
    explicit SubPanel (UiContext& c);
    void resized() override;
private:
    Pill power { "", Pill::Style::Power };
    ParamCombo shape, route;
    ModKnob oct, level, pan;
    Caption lShape { "SHAPE", 9.5f, col::textFaint, juce::Justification::centredLeft },
            lRoute { "TO", 9.5f, col::textFaint, juce::Justification::centredLeft };
};

class NoisePanel : public Panel
{
public:
    explicit NoisePanel (UiContext& c);
    void resized() override;
private:
    Pill power { "", Pill::Style::Power };
    ParamCombo type, route;
    Pill key { "KEY", Pill::Style::Text };
    ModKnob level, pan, color;
    Caption lType { "TYPE", 9.5f, col::textFaint, juce::Justification::centredLeft },
            lRoute { "TO", 9.5f, col::textFaint, juce::Justification::centredLeft };
};

class FilterPanel : public Panel
{
public:
    FilterPanel (UiContext& c, int filterIndex);
    void resized() override;
private:
    int f;
    Pill power { "", Pill::Style::Power };
    ParamCombo type;
    std::unique_ptr<ParamCombo> routing;
    Caption routingCap { "ROUTING", 9.5f, col::textFaint, juce::Justification::centredRight };
    FilterView view;
    ModKnob cutoff, res, drive, morph, key, mix, pan, level;
};

/** The lower strip: ENV 1-4, LFO 1-8, macros, and all other draggable sources. */
class ModStrip : public Panel, public Animated
{
public:
    explicit ModStrip (UiContext& c);
    void resized() override;
    void paint (juce::Graphics&) override;
    void tick() override;
    void selectTab (int tab);
private:
    struct EnvGroup { std::unique_ptr<EnvView> view; std::vector<std::unique_ptr<ModKnob>> knobs; };
    struct LfoGroup
    {
        std::unique_ptr<LfoView> view;
        std::vector<std::unique_ptr<ModKnob>> knobs;   // rate, delay, rise, phase, smooth
        std::unique_ptr<Pill> sync;
        std::unique_ptr<ParamCombo> mode, div;
        std::unique_ptr<juce::TextButton> presets;
        std::unique_ptr<juce::ComboBox> grid;
        std::unique_ptr<Caption> modeCap, gridCap, rateCap;
    };
    UiContext& ctx;
    std::vector<std::unique_ptr<SourceChip>> tabChips;     // 13 tabs
    std::vector<std::unique_ptr<SourceChip>> perfChips;
    std::array<EnvGroup, kNumEnvs> envs;
    std::array<LfoGroup, kNumLfos> lfos;
    std::vector<std::unique_ptr<ModKnob>> macroKnobs;
    std::vector<std::unique_ptr<SourceChip>> macroChips;
    std::vector<std::unique_ptr<juce::Label>> macroNames;
    std::unique_ptr<juce::TextButton> growlButton;
    Caption perfCap { "PERFORMANCE", 9.5f, col::textFaint, juce::Justification::centredRight };
    int tab = 0;
    int seenMacroNames = -1;
    std::array<int, kNumLfos> lastSync {};
};

class SynthPage : public juce::Component
{
public:
    explicit SynthPage (UiContext& c);
    void resized() override;
    void selectModTab (int t);
    ModStrip& strip() { return modStrip; }
private:
    UiContext& ctx;
    OscPanel oscA, oscB, oscC;
    SubPanel sub;
    NoisePanel noise;
    FilterPanel filter1, filter2;
    ModStrip modStrip;
};

} // namespace tessera::ui
