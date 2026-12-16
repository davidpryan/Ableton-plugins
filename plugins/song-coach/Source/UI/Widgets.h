// Song Coach custom widgets: piano keyboard, drag-MIDI pad, circle of fifths, chord cards, mini piano roll,
// suggestion list and a text panel.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <memory>
#include <vector>
#include "../Engine/Song.h"
#include "../Engine/Theory.h"
#include "UIKit.h"

namespace scui {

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
// Draggable pad that exports MIDI to the host / desktop.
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
// A chord shown as a card: name, roman numeral and function tag. Used for the key's chords and the progression slots.
class ChordCard : public juce::Component, public juce::SettableTooltipClient
{
public:
    juce::String name, roman, tag, footer;
    juce::Colour tagColour { pal::dim };
    bool selected = false, locked = false, playing = false, empty = false;
    std::function<void (const juce::MouseEvent&)> onDown, onUp, onRight;
    std::function<void()> onDouble;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && onUp) onUp (e); }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onDouble) onDouble(); }
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void setState (const juce::String& n, const juce::String& r, const juce::String& t, juce::Colour c, bool sel, bool lock, bool play, bool emptySlot, const juce::String& foot = {});
private:
    bool over = false;
};

//==============================================================================
// Mini piano roll of one section: four lanes (melody, chords, bass, drums) with a play head.
class RollView : public juce::Component
{
public:
    void set (std::shared_ptr<const std::vector<sc::Note>> notes, double startBeat, double lenBeats, double playBeat);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
    std::function<void()> onClick;
    static juce::Colour partColour (int part);
private:
    std::shared_ptr<const std::vector<sc::Note>> data;
    double start = 0, len = 16, play = -1;
};

//==============================================================================
struct SuggestionRow { juce::String name, roman, reason; int rootOffset = 0, type = 0; };
class SuggestionList : public juce::Component
{
public:
    void setRows (std::vector<SuggestionRow> r) { rows = std::move (r); hover = -1; repaint(); }
    void setHeader (const juce::String& h) { header = h; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    std::function<void (const SuggestionRow&)> onPick;
    std::function<void (const SuggestionRow&, bool down)> onAudition;
private:
    int rowAt (juce::Point<int>) const;
    std::vector<SuggestionRow> rows;
    juce::String header;
    int hover = -1, pressed = -1;
};

//==============================================================================
// Rounded panel with a heading and wrapped text.
class TextPanel : public juce::Component
{
public:
    void setText (const juce::String& heading, const juce::String& body, juce::Colour accent = pal::teal)
    { if (heading != title || body != text) { title = heading; text = body; accentColour = accent; repaint(); } }
    void paint (juce::Graphics&) override;
    float fontSize = 12.5f;
private:
    juce::String title, text;
    juce::Colour accentColour { pal::teal };
};

} // namespace scui
