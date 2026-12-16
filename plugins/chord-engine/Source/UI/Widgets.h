// Chord Engine custom widgets: piano keyboard, step lane editor, drag-MIDI pad, circle of fifths, chord display.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <vector>
#include "UIKit.h"
#include "../Engine/Theory.h"

namespace ceui {

//==============================================================================
// Clickable piano keyboard that shows input (teal) and sounding output (pink) notes.
class KeyboardView : public juce::Component
{
public:
    KeyboardView (int firstNote, int numOctaves);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

    void setActivity (uint64_t s0, uint64_t s1, uint64_t i0, uint64_t i1);
    void setMapped (const std::array<bool, 128>& m) { mapped = m; repaint(); }
    void setLabels (std::function<juce::String (int)> f) { labelFor = std::move (f); }
    void setHighlightRange (int lo, int hi) { rangeLo = lo; rangeHi = hi; repaint(); }
    int  selected = -1;
    bool showNoteNames = true;
    std::function<void (int note, bool down)> onKey;      // down==false on release
private:
    int noteAt (juce::Point<int>) const;
    juce::Rectangle<float> keyRect (int note) const;
    static bool isBlack (int n) { const int p = n % 12; return p == 1 || p == 3 || p == 6 || p == 8 || p == 10; }
    int first, octaves, whiteCount;
    uint64_t sound[2] {}, input[2] {};
    std::array<bool, 128> mapped {};
    int hover = -1, pressed = -1, rangeLo = -1, rangeHi = -1;
    std::function<juce::String (int)> labelFor;
};

//==============================================================================
// A row of N steps bound to parameters "<base>0".."<base>N-1". Handles toggles, integer ranges and 0..1 floats.
class LaneEditor : public juce::Component
{
public:
    enum Kind { Toggle, IntRange, Value };
    LaneEditor (juce::AudioProcessorValueTreeState&, const juce::String& idBase, int steps, Kind, float minV, float maxV,
                juce::Colour accent, const juce::String& caption);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { paintValueSet = false; }
    void setActiveLength (int n) { if (n != activeLen) { activeLen = n; repaint(); } }
    void setPlayStep (int s) { if (s != playStep) { playStep = s; repaint(); } }
    void refresh();                                   // call from a timer: repaints when parameter values changed
    std::function<juce::String (float)> valueText;    // optional label under/inside a step
    float labelWidth = 62.f;
private:
    int stepAt (juce::Point<int>) const;
    juce::Rectangle<float> cell (int i) const;
    float get (int i) const;
    void set (int i, float v);
    void applyFromMouse (const juce::MouseEvent&, bool first);
    juce::AudioProcessorValueTreeState& apvts;
    juce::String base, caption;
    int n; Kind kind; float lo, hi; juce::Colour accent;
    int activeLen, playStep = -1, lastStep = -1;
    bool paintValueSet = false; float paintValue = 0.f;
    std::vector<float> cache;
};

//==============================================================================
// Draggable pad that exports the progression as a MIDI file to the host / desktop.
class DragPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragPad (std::function<juce::File()> fileMaker) : makeFile (std::move (fileMaker))
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { started = false; repaint(); }
    juce::String label = "DRAG MIDI";
private:
    std::function<juce::File()> makeFile;
    bool over = false, started = false;
};

//==============================================================================
// Circle of fifths: shows the key, its scale notes and the chords of the progression.
class CircleOfFifths : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void set (int keyRoot, int scale, std::vector<int> chordRoots, int activeIndex)
    { key = keyRoot; scaleIdx = scale; roots = std::move (chordRoots); active = activeIndex; repaint(); }
private:
    int key = 0, scaleIdx = 0, active = -1;
    std::vector<int> roots;
};

//==============================================================================
// Large readout of the chord that is sounding (or about to be played).
class ChordDisplay : public juce::Component
{
public:
    void set (const juce::String& name, const juce::String& roman, const juce::String& notes, bool live)
    { if (name != n || roman != r || notes != nt || live != on) { n = name; r = roman; nt = notes; on = live; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::String n, r, nt; bool on = false;
};

} // namespace ceui
