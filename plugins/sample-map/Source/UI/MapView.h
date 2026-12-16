#pragma once
// The sound map: every library sound as a dot, placed so similar sounds sit together.
#include "../PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace sm::ui
{
class MapView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit MapView(SampleMapProcessor& p);
    ~MapView() override;

    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;

    void setFilter(const juce::String& text, uint32_t categoryMask);
    void setSelectedPad(int p) { selectedPad = p; repaint(); }
    void highlightSimilarTo(int pad);
    void resetView() { zoom = 1.0f; centre = { 0.5f, 0.5f }; repaint(); }

    std::function<void(int entryIndex)> onAssign;   // double-click / Enter: put the sound on the selected pad
    std::function<void(const juce::String&)> onInfo; // status line text

private:
    void timerCallback() override;
    juce::Point<float> toScreen(float x, float y) const;
    juce::Point<float> toMap(juce::Point<float> s) const;
    int hitTest(juce::Point<float> pos) const;
    bool visible(const LibEntry& e) const;
    void select(int idx, bool audition);

    SampleMapProcessor& proc;
    std::shared_ptr<const LibSnapshot> snap;
    int snapVersion = -1;
    int hover = -1, selected = -1, selectedPad = 0, lastAuditioned = -1;
    juce::String filterText;
    uint32_t catMask = 0xffffffffu;
    std::vector<int> similar;
    float zoom = 1.0f;
    juce::Point<float> centre { 0.5f, 0.5f };
    juce::Point<float> dragStart, regionStart, regionEnd;
    juce::Point<float> centreAtDragStart;
    enum class Drag { None, Pan, Region, Item } drag = Drag::None;
    juce::uint32 hoverSince = 0;
    int pendingHover = -1;
    std::array<juce::String, kNumPads> padPaths;
};
} // namespace sm::ui
