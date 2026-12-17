#pragma once
#include "PluginProcessor.h"
#include "UI/GraphView.h"
#include "UI/Panels.h"
#include "UI/Wave2Panels.h"

class PrismEqEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PrismEqEditor (PrismEqProcessor&);
    ~PrismEqEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void selectTab (int);
    void selectBand (int i) { graph.selected = i; bandPanel.setBand (i); }

private:
    void timerCallback() override;
    void showPresetMenu();
    void showAnalyzerMenu();
    void stepPreset (int dir);
    void rememberPreset();

    PrismEqProcessor& proc;
    ui::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };

    GraphView graph;
    BandPanel bandPanel;
    SmartPanel smartPanel;
    MatchPanel matchPanel;
    SpacerPanel spacerPanel;
    InstancePanel instancePanel;
    ColourPanel colourPanel;
    SplitPanel splitPanel;
    PitchPanel pitchPanel;
    MaskPanel maskPanel;

    juce::TextButton presetBtn { "Init" }, prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" };
    juce::TextButton abA { "A" }, abB { "B" }, abCopy { "A>B" };
    juce::TextButton undoBtn { "Undo" }, redoBtn { "Redo" }, anaBtn { "Analyzer" };
    ui::ParamCombo phase;
    juce::Slider outSlider, scaleSlider;
    std::unique_ptr<juce::SliderParameterAttachment> outAtt, scaleAtt;
    juce::Label outLbl { {}, "Output" }, scaleLbl { {}, "Gain scale" }, titleLbl { {}, "PRISM EQ" };
    ui::ParamToggle autoGain { "Auto gain" }, bypass { "Bypass", ui::col::warn };
    static constexpr int kTabs = 9;
    juce::TextButton tabs[kTabs] { juce::TextButton ("Band"), juce::TextButton ("Smart EQ"), juce::TextButton ("EQ Match"), juce::TextButton ("Spacer"), juce::TextButton ("Instances"),
                                   juce::TextButton ("Air + Colour"), juce::TextButton ("Split EQ"), juce::TextButton ("Pitch Bands"), juce::TextButton ("Masking") };
    int tab = 0;
    juce::String currentPreset = "Init";
    int currentFactory = -1;
    float meterIn = 0.f, meterOut = 0.f;
    juce::Rectangle<int> meterArea;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrismEqEditor)
};
