// Song Coach editor. All drawing is done in code; layout is designed at 1000x620 and scaled.
#pragma once
#include "../PluginProcessor.h"
#include "UIKit.h"

class SongCoachEditor : public juce::AudioProcessorEditor,
                        public juce::DragAndDropContainer,
                        public juce::FileDragAndDropTarget
{
public:
    explicit SongCoachEditor (SongCoachProcessor&);
    ~SongCoachEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;

    static constexpr int baseWidth = 1000, baseHeight = 620;

private:
    class Content;
    SongCoachProcessor& proc;
    scui::SongLookAndFeel lnf;                // must outlive content
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SongCoachEditor)
};
