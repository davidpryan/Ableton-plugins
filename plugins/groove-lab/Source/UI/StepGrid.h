// Groove Lab: the 8-lane step grid (click to toggle, drag to paint or edit values, right-click for a menu).
#pragma once
#include "../PluginProcessor.h"
#include "UIKit.h"

namespace glui {

inline const juce::Colour laneColours[gl::kLanes] = {
    juce::Colour (0xff2ee6c8), juce::Colour (0xffff4f9a), juce::Colour (0xffffb454), juce::Colour (0xff6ea8ff),
    juce::Colour (0xffb58cff), juce::Colour (0xff7cf06a), juce::Colour (0xffff7a59), juce::Colour (0xfff2e86d) };

class StepGridView : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Layer { Velocity = 0, Probability, Ratchet };

    explicit StepGridView (GrooveLabProcessor&);
    void refresh();                         // called from the editor timer (message thread)
    void setLayer (int l) { layer = l; repaint(); }
    int getSelectedLane() const { return selectedLane; }
    void setSelectedLane (int l);
    std::function<void (int)> onLaneSelected;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverLane = hoverStep = -1; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    struct LaneInfo { bool mute = false, solo = false, lock = false; int len = 16, rot = 0; };
    static constexpr int headerW = 156, rulerH = 16;

    int slot() const { return proc.currentSlot(); }
    float rowH() const { return (float) (getHeight() - rulerH) / (float) gl::kLanes; }
    float cellW() const { return (float) (getWidth() - headerW - 4) / (float) shown; }
    juce::Rectangle<float> cellRect (int lane, int i) const;
    bool hit (juce::Point<int> p, int& lane, int& step) const;
    gl::Step& stepAt (int lane, int i) { return bank.p[(size_t) slot()].s[(size_t) lane][(size_t) i]; }
    float layerValue (const gl::Step&) const;
    void setLayerValue (gl::Step&, float) const;
    void turnOn (gl::Step&) const;
    void commit() { proc.commitBank (bank); }
    void toggleParam (int lane, const char* suffix);
    void showMenu (int lane, int step);

    GrooveLabProcessor& proc;
    gl::Bank bank;
    int bankSeen = -1, shown = 16, layer = Velocity, selectedLane = 0, hoverLane = -1, hoverStep = -1;
    long long playStep = -1;
    std::array<LaneInfo, gl::kLanes> info {};
    std::array<float, gl::kLanes> hits {};

    enum class DragMode { None, Undecided, Paint, Value } dragMode = DragMode::None;
    int dragLane = -1, dragStep = -1, lastPaintStep = -1;
    bool dragWasOn = false;
    float dragStartValue = 0.f;
};

} // namespace glui
