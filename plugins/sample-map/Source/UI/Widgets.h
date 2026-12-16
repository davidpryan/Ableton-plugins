#pragma once
#include "../PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace sm::ui
{
// One drum pad: click to play and select, drop sounds on it, drag it out to Live as a WAV.
class PadView : public juce::Component,
                public juce::DragAndDropTarget,
                public juce::FileDragAndDropTarget,
                public juce::SettableTooltipClient
{
public:
    PadView(SampleMapProcessor& p, int index);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    bool isInterestedInDragSource(const SourceDetails&) override;
    void itemDragEnter(const SourceDetails&) override { dropHover = true; repaint(); }
    void itemDragExit(const SourceDetails&) override { dropHover = false; repaint(); }
    void itemDropped(const SourceDetails&) override;
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit(const juce::StringArray&) override { dropHover = false; repaint(); }
    void filesDropped(const juce::StringArray& files, int, int) override;

    void refresh();                 // sample or name changed
    void setActivity(float a) { if (a > activity) { activity = a; repaint(); } }
    void decay() { if (activity > 0.01f) { activity *= 0.8f; repaint(); } else if (activity > 0) { activity = 0; repaint(); } }
    void setSelected(bool s) { selected = s; repaint(); }

    std::function<void(int)> onSelect;
    std::function<void(int, const juce::String&)> onMessage;

private:
    SampleMapProcessor& proc;
    const int index;
    bool selected = false, dropHover = false, dragOut = false;
    float activity = 0;
    juce::Path wave;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, lockBtn { "L" };
};

// The step grid: 8 lanes, up to 32 steps. Click to add or remove, drag up/down to set velocity.
class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid(SampleMapProcessor& p);
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void setPlayStep(int s) { if (s != playStep) { playStep = s; repaint(); } }
    std::function<void(int lane)> onLaneClicked;
    static constexpr int labelWidth = 120;

private:
    bool cellAt(juce::Point<float> p, int& lane, int& step) const;
    juce::Rectangle<float> cellRect(int lane, int step) const;
    SampleMapProcessor& proc;
    int playStep = -1, dragLane = -1, dragStep = -1, dragStartVel = 0;
    bool paintOn = true, velDrag = false;
    juce::Point<float> downPos;
    std::vector<std::pair<int, int>> painted;
};
} // namespace sm::ui
