#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"

// One shared time axis for all lanes: every bar/beat/grid line runs straight down through every
// lane, and hovering or dragging a note draws guides through the other lanes so you can see
// exactly what lines up with what.
class StackGrid : public juce::Component, private juce::Timer
{
public:
    static constexpr int kRulerH = 26;
    static constexpr int kRows = 13;   // semitones per lane window: base .. base+12

    explicit StackGrid (StackRollProcessor&);
    ~StackGrid() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverLane = -1; repaint(); }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    int numTracks() const;
    static juce::Colour laneColour (int t);
    static const char* laneName (int t);

private:
    enum class Mode { None, Move, Resize };

    void timerCallback() override;
    float laneH() const { return (float) (getHeight() - kRulerH) / (float) numTracks(); }
    float pxPerTick() const { return (float) getWidth() / (float) pattern.lengthTicks(); }
    int laneAt (float y) const { return juce::jlimit (0, numTracks() - 1, (int) ((y - kRulerH) / laneH())); }
    int rowAt (int lane, float y) const;
    int pitchAt (int lane, float y) const { return processor.getLaneBase (lane) + (kRows - 1 - rowAt (lane, y)); }
    int tickAt (float x) const { return juce::jlimit (0, pattern.lengthTicks() - 1, (int) std::floor (x / pxPerTick())); }
    int gridTicks() const;
    juce::Rectangle<float> noteRect (const stackroll::Note&) const;
    bool laneAudible (int t) const;
    void replaceNote (const stackroll::Note& from, const stackroll::Note& to);

    StackRollProcessor& processor;
    stackroll::Pattern pattern;

    Mode mode = Mode::None;
    stackroll::Note active;           // note being dragged
    int grabTick = 0, lastLen = 6;
    int hoverLane = -1, hoverTick = 0, hoverPitch = 0;
    stackroll::Note hoverNote; bool hoverOnNote = false;
    double playhead = -1.0;
};
