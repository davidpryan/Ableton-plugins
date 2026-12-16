#pragma once
#include "PluginProcessor.h"
#include "ui/GhostLookAndFeel.h"
#include "ui/TopBar.h"
#include "ui/Panels.h"

namespace gv
{
class GhostVoiceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GhostVoiceEditor (GhostVoiceProcessor&);
    ~GhostVoiceEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr int baseW = 920, baseH = 580;

private:
    class Content;
    void timerCallback() override;
    void showTab (int);
    void setFooter (const juce::String& name, const juce::String& body);

    GhostVoiceProcessor& proc;
    ui::GhostLookAndFeel lnf;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 900 };

    std::unique_ptr<ui::TopBar> topBar;
    std::unique_ptr<ui::HeroSection> hero;
    std::unique_ptr<ui::LayersPanel> layers;
    std::unique_ptr<ui::CharacterPanel> character;
    std::unique_ptr<ui::OutputPanel> output;
    std::unique_ptr<ui::MorphPanel> morph;
    std::unique_ptr<ui::HyperPanel> hyperPanel;
    std::unique_ptr<ui::RiserPanel> riserPanel;
    std::unique_ptr<ui::HarmonizerPanel> harmonizerPanel;
    juce::TextButton tabButtons[7];

    std::atomic<float>* modeRaw = nullptr;
    std::atomic<float>* harm1Raw = nullptr;
    std::atomic<float>* harm2Raw = nullptr;
    int lastMode = -1;
    bool lastHarm = false, helpOn = false, ready = false;
    int tab = 0;
    float freezePhase = 0.0f;
    int tickCount = 0;
    juce::String hoverId;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GhostVoiceEditor)
};
} // namespace gv
