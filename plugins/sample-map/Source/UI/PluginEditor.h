#pragma once
#include "../PluginProcessor.h"
#include "LookAndFeel.h"
#include "MapView.h"
#include "Widgets.h"

namespace sm
{
class DragOutButton : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    std::function<juce::File()> makeFile;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override { started = false; juce::TextButton::mouseUp(e); }
private:
    bool started = false;
};

class SampleMapEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit SampleMapEditor(SampleMapProcessor&);
    ~SampleMapEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectPad(int p);
    void refreshPads();
    void updateFilter();
    void showFolderMenu();
    void chooseFolder();
    void setInfo(const juce::String& s) { infoLabel.setText(s, juce::dontSendNotification); }

    SampleMapProcessor& proc;
    ui::SampleMapLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    // Top bar
    juce::ComboBox kitBox;
    juce::TextButton addFolderBtn { "Add folder" }, foldersBtn { "Library" };
    juce::Label statusLabel;
    juce::ToggleButton hoverToggle { "Hover to listen" };
    juce::Slider master { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterAtt;

    // Map + filters
    ui::MapView map;
    juce::TextEditor search;
    std::array<std::unique_ptr<juce::TextButton>, kNumCategories> catButtons;

    // Selected pad
    int selectedPad = 0;
    juce::Label padTitle;
    std::array<juce::Slider, 6> knobs;
    std::array<juce::Label, 6> knobLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 6> knobAtts;
    juce::ComboBox chokeBox;
    juce::ToggleButton reverseToggle { "Reverse" }, muteToggle { "Mute" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAtt;
    juce::TextButton similarBtn { "Show similar" };

    // Generator
    juce::Label genTitle;
    juce::ComboBox genCat;
    juce::Slider genVar { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Label genVarLabel;
    juce::TextButton genNewBtn { "New hit" }, genVaryBtn { "Variation" }, genSaveBtn { "Save to library" };

    // Kit
    juce::TextButton randomKitBtn { "Random kit" }, genKitBtn { "Generated kit" }, exportBtn { "Export kit" };

    // Pads and sequencer
    std::array<std::unique_ptr<ui::PadView>, kNumPads> pads;
    ui::StepGrid grid;
    juce::TextButton playBtn { "Play" }, clearBtn { "Clear" }, genPatBtn { "Generate" };
    juce::ToggleButton followToggle { "Follow Live" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> followAtt;
    juce::ComboBox rateBox, lengthBox, styleBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rateAtt;
    juce::Slider swing { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> swingAtt;
    juce::Label swingLabel;
    DragOutButton dragMidiBtn { "Drag MIDI" };
    juce::Label infoLabel;

    std::unique_ptr<juce::FileChooser> chooser;
    int lastStateVersion = -1, lastLibVersion = -1;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SampleMapEditor)
};
} // namespace sm
