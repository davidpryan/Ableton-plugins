#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "LookAndFeel.h"

namespace seed::ui
{
// The seed in the middle and its 8 branches. Click a pod to hear it, drag it to grow
// the branch (further = more different), double-click to plant it as the next seed.
class GardenView : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GardenView(SeedSynthProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { hover = -2; repaint(); }
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

    int getPartner() const { return partner; }
    void clearPartner() { partner = -2; repaint(); }
    void tick(float level) { pulse = pulse * 0.8f + level * 0.2f; phase += 0.03f; repaint(); }

private:
    juce::Point<float> centre() const { return getLocalBounds().toFloat().getCentre().translated(0, 8); }
    float radius() const { return juce::jmin((float) getWidth(), (float) getHeight() - 30.0f) * 0.42f; }
    juce::Point<float> dirOf(int i) const;
    juce::Point<float> tipOf(int i, float len) const;
    int nodeAt(juce::Point<float> p) const; // -1 seed, 0..7 branch, -2 nothing
    void drawBranch(juce::Graphics&, int i);

    SeedSynthProcessor& proc;
    int hover = -2, dragBranch = -2, partner = -2;
    bool dragMoved = false;
    float pulse = 0, phase = 0;
};

// All 39 genes as a strip of bars, grouped. Drag to edit (drag across to paint), double-click
// to reset, click a group name to lock it. The white tick is the seed's value.
class DnaView : public juce::Component
{
public:
    explicit DnaView(SeedSynthProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { hoverGene = -1; repaint(); }
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> barArea() const;
    juce::Rectangle<float> barRect(int gene) const;
    juce::Rectangle<float> groupHeader(int group) const;
    int geneAt(float x) const;
    void setFromY(int gene, float y);

    SeedSynthProcessor& proc;
    int hoverGene = -1, lastPainted = -1;
};

// Drop a recording here and let the synth grow a patch that sounds like it.
class MatchPanel : public juce::Component
{
public:
    explicit MatchPanel(SeedSynthProcessor& p);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refresh();
    void setDragHover(bool h) { dragHover = h; repaint(); }
    void loadFile(const juce::File& f);

private:
    SeedSynthProcessor& proc;
    juce::TextButton loadButton { "Load sound..." }, matchButton { "Match" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String error;
    bool dragHover = false;
    juce::Rectangle<int> dropArea;
};
} // namespace seed::ui
