// Chord Engine editor pages. Each page is a component bound to the processor's parameters.
#pragma once
#include "../PluginProcessor.h"
#include "UIKit.h"
#include "Widgets.h"
#include <functional>

namespace ceui {

struct Ctx
{
    ChordEngineProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    ce::Engine& preview;                         // message-thread copy used to name chords (kept in sync by the editor)
    std::function<void (juce::Component&, const juce::String&, const juce::String&)> describe;
    std::function<void (Knob&, const juce::String&, const juce::String&)> describeKnob;
    int  getInt (const char* id) const { return proc.getInt (id); }
    bool flats() const { return ce::keyUsesFlats (getInt (ids::keyRoot), getInt (ids::scale)); }
    juce::String chordLabel (int key) const;     // name of the chord a trigger key plays right now ("" if none)
    juce::String romanLabel (int key) const;
};

class Caption : public juce::Component
{
public:
    explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (pal::dim);
        g.setFont (uiFont (10.f, true));
        g.drawText (text.toUpperCase(), getLocalBounds(), juce::Justification::centredLeft, true);
    }
    juce::String text;
};

class Page : public juce::Component
{
public:
    explicit Page (Ctx& c) : ctx (c) {}
    virtual void refresh (bool /*slow*/) {}
protected:
    Ctx& ctx;
};

// Pads laid out like one octave of a piano; each pad plays the chord its key triggers.
class PadStrip : public juce::Component
{
public:
    std::function<juce::String (int pc)> nameFor, romanFor;
    std::function<void (int pc, bool down)> onPad;
    std::array<bool, 12> lit {};
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> padRect (int pc) const;
    int padAt (juce::Point<int>) const;
    int pressed = -1;
};

//==============================================================================
class PlayPage : public Page
{
public:
    explicit PlayPage (Ctx&);
    void refresh (bool slow) override;
    void resized() override;
private:
    ChordDisplay display;
    Section secSize { "Chord size" }, secPads { "Chord pads  (click, or play the keys)" }, secVoice { "Voicing" }, secDyn { "Strum & dynamics", pal::pink };
    ChoiceButtons kind, spread, bass, strumDir;
    PadStrip pads;
    KeyboardView keys { 36, 5 };
    Knob inversion, octave, chordOct, strumMs, strumCurve, velFixed, humVel, humTime;
    ParamToggle voiceLead, fixedVel;
    Caption capSpread { "Spread" }, capBass { "Bass note" }, capDir { "Strum direction" };
    juce::String lastNames;
};

//==============================================================================
class MapPage : public Page
{
public:
    explicit MapPage (Ctx&);
    void refresh (bool slow) override;
    void resized() override;
private:
    class Strip : public juce::Component
    {
    public:
        explicit Strip (MapPage& o) : owner (o) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
    private:
        MapPage& owner;
    };
    Strip strip { *this };
    void selectKey (int key);
    void applyChord();
    void showImport();
    void fillFromSet();
    ce::ChordMap map;
    int selectedKey = 60;
    bool learning = false;
    std::vector<int> learned; bool learnHeld = false;
    std::vector<int> clipboard;
    juce::String mapStr; bool suppress = false, firstRefresh = true; int pendingOff = -1;
    Section secKey { "Selected key" }, secSet { "Chord sets & import", ceui::pal::pink }, secStrip { "Mapped octave" };
    KeyboardView keys { 24, 5 };
    juce::ComboBox rootBox, typeBox, setBox;
    juce::TextButton setBtn { "Set chord" }, learnBtn { "Learn from MIDI" }, clearBtn { "Clear key" }, copyBtn { "Copy" }, pasteBtn { "Paste" },
                     fillBtn { "Fill 12 keys" }, importBtn { "Import MIDI..." }, clearAllBtn { "Clear all" };
    ParamToggle wrap;
    Knob baseKey;
    Caption capRoot { "Chord root" }, capType { "Chord type" }, capSet { "Chord set" };
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
class ArpPage : public Page
{
public:
    explicit ArpPage (Ctx&);
    void refresh (bool slow) override;
    void resized() override;
private:
    Section secPattern { "Arp pattern" }, secTime { "Rate & timing", pal::pink }, secLanes { "Step lanes  (drag to edit, shift-click resets)" };
    ChoiceButtons pattern, rate, feel, octaves;
    Knob gate, swing, hum, steps;
    ParamToggle hold, retrig;
    LaneEditor laneOn, laneNote, laneOct, laneVel, laneGate;
    juce::TextButton randomBtn { "Randomize" }, resetBtn { "Reset lanes" };
    Caption capRate { "Rate" }, capFeel { "Feel" }, capOct { "Octave range" };
};

//==============================================================================
class GroovePage : public Page
{
public:
    explicit GroovePage (Ctx&);
    void refresh (bool slow) override;
    void resized() override;
private:
    Section secPresets { "Chord rhythm presets" }, secTime { "Timing", pal::pink }, secLanes { "Pattern  (drag to edit, shift-click resets)" };
    std::vector<std::unique_ptr<juce::TextButton>> presetBtns;
    ChoiceButtons rate, feel;
    Knob swing, gate, steps, humTime, strumMs;
    ParamToggle hold;
    LaneEditor laneHit, laneVel, laneLen;
    juce::TextButton randomBtn { "Randomize" };
    juce::Slider complexity;
    Caption capRate { "Rate" }, capFeel { "Feel" }, capCx { "Complexity" };
};

//==============================================================================
class ProgPage : public Page
{
public:
    explicit ProgPage (Ctx&);
    ~ProgPage() override;
    void refresh (bool slow) override;
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    class Card;
    void showSuggestions();
    std::vector<std::unique_ptr<Card>> cards;
    int selected = 0;
    Section secGen { "Generator" }, secPlay { "Playback & export", pal::pink }, secCircle { "Circle of fifths" }, secIdeas { "Next chord ideas", pal::pink };
    ChoiceCombo genre;
    Knob complexity, beats;
    ChoiceButtons length, mode;
    juce::TextButton generateBtn { "Generate" }, rerollBtn { "New seed" }, auditionBtn { "Audition" };
    std::unique_ptr<juce::ButtonParameterAttachment> auditionAtt;
    DragPad drag;
    ChoiceButtons bars;
    CircleOfFifths circle;
    std::vector<std::unique_ptr<juce::TextButton>> ideaBtns;
    std::vector<std::string> ideaTokens;
    Caption capGenre { "Genre" }, capLen { "Chords" }, capMode { "Playback mode" }, capBars { "Export bars" }, capIdeas { "" };
    int lastSel = -1; juce::String lastSig;
    friend class Card;
};

} // namespace ceui
