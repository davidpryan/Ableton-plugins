#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "Views.h"

class StyleCoachEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StyleCoachEditor (StyleCoachProcessor&);
    ~StyleCoachEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum Page { TonePage, LevelsPage, EnergyPage, AlertsPage, RefsPage, AiPage };
    void timerCallback() override;
    void showPage (Page p);
    void refreshPresetBox();
    void savePresetDialog();
    void refreshTips (bool force);
    void refreshEnergy();
    void refreshReferencePage();
    void loadReference();
    void buildCustomTarget();
    void saveTarget();
    void loadTarget();
    void keyDialog();
    void sendQuestion (const juce::String& q);
    void appendChat (const juce::String& who, const juce::String& msg, juce::Colour c);
    void setupCombo (juce::ComboBox&, int param, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>&);

    StyleCoachProcessor& proc;
    sc::ui::LnF lnf;
    juce::TooltipWindow tooltips { this, 600 };

    // header
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" }, delBtn { "Delete" }, resetBtn { "Reset" }, bypassBtn { "Bypass" };
    juce::ComboBox targetBox, compareBox, stageBox, goalBox, windowBox, listenBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetAtt, compareAtt, stageAtt, goalAtt, windowAtt, listenAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;

    // tabs
    juce::TextButton toneTab { "Tone" }, levelsTab { "Levels & Width" }, energyTab { "Energy Map" }, alertsTab { "Alerts" },
                     refsTab { "References" }, aiTab { "Ask AI" };
    Page page = TonePage;

    // tone
    sc::ui::SpectrumView spectrum;
    juce::TextButton fineBtn { "Fine" }, broadBtn { "Broad" }, diffBtn { "Difference" };

    // levels
    sc::ui::LoudnessView loudness;
    sc::ui::WidthView width;

    // energy map and alerts
    sc::ui::EnergyView energy;
    sc::ui::AlertsView alertsView;
    juce::ComboBox templateBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> templateAtt;
    juce::Label energyNotes;
    int lastEnergyVer = -1, lastTemplate = -1;

    // references
    juce::TextButton slotBtns[4] { juce::TextButton ("A"), juce::TextButton ("B"), juce::TextButton ("C"), juce::TextButton ("D") };
    juce::TextButton loadBtn { "Load..." }, clearBtn { "Clear" }, buildTargetBtn { "Build custom target from loaded references" },
                     saveTargetBtn { "Save target..." }, loadTargetBtn { "Load target..." };
    juce::ToggleButton loopTgl { "Loop region" }, followTgl { "Follow transport" }, matchTgl { "Level match" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> loopAtt, followAtt, matchAtt;
    juce::Slider trimSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> trimAtt;
    juce::Label refStatus, refInfo, customInfo, refHelp;
    sc::ui::WaveformView waveform;
    int lastRefVersion = -1;

    // AI
    juce::Label aiInfo;
    juce::TextButton keyBtn { "API key & model" }, newChatBtn { "New chat" }, sendBtn { "Send" };
    juce::TextButton quickBtns[4] { juce::TextButton ("What's wrong with my mix?"), juce::TextButton ("How do I get closer to the target?"),
                                    juce::TextButton ("Explain my numbers"), juce::TextButton ("What should I fix first?") };
    juce::TextEditor chatLog, input;

    // coach panel
    sc::ui::ScoreView scores;
    juce::TextButton wrongBtn { "What's wrong with my mix?" }, allBtn { "All tips" };
    juce::Viewport tipsView;
    sc::ui::TipsList tipsList;
    bool showTop3 = false;
    juce::String lastTipsKey;
    double lastTipsTime = 0;
    juce::TextButton mixBtn { "Your Mix" }, refBtn { "Reference" };

    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StyleCoachEditor)
};
