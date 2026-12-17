#pragma once
#include "PluginProcessor.h"

namespace vs
{
class VocalSuiteEditor : public juce::AudioProcessorEditor
{
public:
    explicit VocalSuiteEditor (VocalSuiteProcessor&);
    ~VocalSuiteEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    static constexpr int baseW = 1000, baseH = 946;

private:
    class Content;
    VocalSuiteProcessor& proc;
    std::unique_ptr<juce::LookAndFeel> lnf;   // owned per editor (a function-static LookAndFeel outlives JUCE on plug-in unload)
    std::unique_ptr<Content> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalSuiteEditor)
};
} // namespace vs
