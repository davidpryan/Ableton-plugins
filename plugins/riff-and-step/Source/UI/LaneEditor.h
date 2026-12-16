// Riff and Step - pattern editing components. All edit the processor's Pattern via getPattern()/setPattern().
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "Theme.h"

namespace rsui {

// Large bar editor for ONE lane (10 lanes selectable with setLane). 32 columns max, columns beyond the lane
// length are drawn dimmed/inactive. Features (all required):
//  - click/drag to paint values (bars for Pitch/Octave/Velocity/Length/Prob/Ratchet/CC; toggle cells for Trig & Slide:
//    click cycles Trig rest->note->tie when clicked without drag, drag paints the first-chosen value)
//  - Pitch lane shows note names for the current scale/root under a degree grid; Octave shows -3..3 centred bars
//  - alt/option-click on a bar resets that step to the lane default; shift-click (or right-click) toggles the
//    step lock (locked steps draw a red lock tab and survive dice)
//  - mouse wheel over a bar nudges its value; cmd/ctrl+wheel anywhere changes the lane length
//  - a thin handle at the right edge of the active region can be dragged to change the lane length (1..32)
//  - a header strip with: lane name, Length slider-like drag box, Direction combo, Speed combo, Lock toggle (laneLock),
//    Dice button (proc.rollLane), Clear, Rotate < >, Reverse, Double, Random-fill-values-in-range actions
//  - playhead column highlighted from proc.lanePlayPos[lane]; repaints at 30 Hz only when something changed
//  - every gesture produces ONE undo step (setPattern(p, true) at mouse-down, then setPattern(p, false) while dragging)
//  - tooltips / help text via an optional callback onHelp(title, body)
class LaneEditor : public juce::Component, private juce::Timer
{
public:
    explicit LaneEditor(RiffStepProcessor&);
    ~LaneEditor() override;
    void setLane(int lane);
    int  getLane() const { return lane; }
    std::function<void(const juce::String&, const juce::String&)> onHelp;
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMove(const juce::MouseEvent&) override;
private:
    struct Impl; std::unique_ptr<Impl> impl;
    RiffStepProcessor& proc;
    int lane = 0;
    void timerCallback() override;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LaneEditor)
};

// Overview of all lanes stacked as mini bar graphs (one row each, ~22 px). Click a row to select that lane
// (onSelect), shows each lane's length/direction/speed as small text, lock badge, playhead per lane, and a lane
// colour swatch. Selected row is highlighted.
class LaneStrip : public juce::Component, private juce::Timer
{
public:
    explicit LaneStrip(RiffStepProcessor&);
    ~LaneStrip() override;
    void setSelected(int lane) { selected = lane; repaint(); }
    std::function<void(int)> onSelect;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
private:
    RiffStepProcessor& proc;
    int selected = 0, lastVersion = -1;
    void timerCallback() override;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LaneStrip)
};

// Piano-roll preview of the notes the pattern will actually play (uses rs::generateRange over one pattern period,
// capped at 16 beats, with current Settings via proc.buildSettings()). Vertical axis = MIDI note range of the
// result (auto-fit with margin), note-name gutter, beat/bar lines, slides drawn as connectors, ties as long
// notes, ratchets as split notes. Moving playhead from proc.playBeat (wrapped to the displayed span). A highlight
// flash on note-on. Repaints on patternVersion / parameter change.
class NoteRoll : public juce::Component, private juce::Timer
{
public:
    explicit NoteRoll(RiffStepProcessor&);
    ~NoteRoll() override;
    void paint(juce::Graphics&) override;
private:
    RiffStepProcessor& proc;
    int lastVersion = -1; double lastSig = 0;
    std::vector<rs::NoteEvent> notes;
    std::vector<rs::CcEvent> ccs;
    double span = 4.0;
    void rebuild();
    void timerCallback() override;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NoteRoll)
};

// A draggable MIDI-clip handle: dragging it out of the plug-in starts an OS file drag of proc.createMidiExportFile()
// (use juce::DragAndDropContainer::performExternalDragDropOfFiles on the nearest container). Click also works:
// it reveals nothing, just drags. Label "Drag MIDI".
class DragMidiButton : public juce::Component
{
public:
    explicit DragMidiButton(RiffStepProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseDrag(const juce::MouseEvent&) override;
private:
    RiffStepProcessor& proc;
    bool dragging = false;
};

} // namespace rsui
