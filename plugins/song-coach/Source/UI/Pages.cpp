#include "Pages.h"
#include "../Engine/Topline.h"
#include <algorithm>

namespace scui {
using namespace juce;

String functionTag (sc::Function f)
{
    switch (f) { case sc::Function::Tonic: return "Tonic"; case sc::Function::Subdominant: return "Subdom."; case sc::Function::Dominant: return "Dom."; case sc::Function::Colour: break; }
    return "Colour";
}

Colour functionColour (sc::Function f)
{
    switch (f) { case sc::Function::Tonic: return pal::teal; case sc::Function::Subdominant: return pal::amber; case sc::Function::Dominant: return pal::pink; case sc::Function::Colour: break; }
    return pal::violet;
}

std::vector<int> Ctx::chordNotes (int off, int type) const
{
    const auto& ct = sc::chordType (jlimit (0, sc::numChordTypes() - 1, type));
    std::vector<int> iv (ct.iv, ct.iv + ct.count);
    sc::VoicingOpts vo; vo.spread = proc.getInt (ids::spread);
    return sc::voiceChord (iv, sc::placeRoot ((keyRoot() + off) % 12, 48), vo);
}

namespace {
bool sameChord (int offA, int typeA, int offB, int typeB) { return ((offA % 12 + 12) % 12) == ((offB % 12 + 12) % 12) && typeA == typeB; }

uint64_t maskOf (const std::vector<int>& notes, int half)
{
    uint64_t m = 0;
    for (int n : notes) if (n >= half * 64 && n < half * 64 + 64) m |= 1ull << (n - half * 64);
    return m;
}

// Chord (offset above the key, type) for the notes currently held; false when fewer than 3 notes are held.
bool heldChord (Ctx& c, int& off, int& type)
{
    const auto held = c.proc.heldNotes();
    if (held.size() < 3) return false;
    const auto id = sc::identifyChord (held);
    if (! id.found) return false;
    off = ((id.rootPc - c.keyRoot()) % 12 + 12) % 12; type = id.type;
    return true;
}

// Slot of the progression that is sounding right now (-1 when stopped or another progression is playing).
int playingSlot (Ctx& c, int prog)
{
    if (! c.proc.transportRunning.load() || ! c.shared.rendered) return -1;
    const double beat = c.proc.playBeat.load();
    for (auto& s : c.shared.rendered->secs)
        if (beat >= s.start && beat < s.start + s.len)
        {
            if (sc::progForSection (s.kind) != prog) return -1;
            const int n = c.getInt (ids::progLen (prog).toRawUTF8());
            int total = 0;
            for (int i = 0; i < n; ++i) total += c.getInt (ids::progBeats (prog, i).toRawUTF8());
            if (total <= 0) return -1;
            const double local = std::fmod (beat - s.start, (double) total);
            double acc = 0;
            for (int i = 0; i < n; ++i) { acc += c.getInt (ids::progBeats (prog, i).toRawUTF8()); if (local < acc) return i; }
        }
    return -1;
}
}

//==============================================================================
// COACH: key detection, the chords of the key, what to play next, and a plain-English explanation.
class CoachPage : public Page
{
public:
    explicit CoachPage (Ctx& c)
        : Page (c), secKey ("Your key"), secChords ("Chords of the key", pal::pink), secNext ("What next?", pal::amber),
          kindButtons (c.apvts, ids::kind, { "Triads", "7ths", "9ths", "11ths", "13ths", "Sus2", "Sus4", "Add9", "6ths", "Power" }, 5),
          follow (c.apvts, ids::followKey, "Follow key"), perform (c.apvts, ids::perform, "Perform chords", pal::pink),
          kb (48, 3)
    {
        for (auto* s : { &secKey, &secChords, &secNext }) addAndMakeVisible (*s);
        for (auto* w : std::initializer_list<Component*> { &circle, &detectLabel, &useKey, &resetKey, &loadMidi, &follow, &perform, &performNote })
            secKey.addAndMakeVisible (*w);
        for (auto* w : std::initializer_list<Component*> { &kindButtons, &kb, &playing, &explain })
            secChords.addAndMakeVisible (*w);
        secNext.addAndMakeVisible (sug);
        for (auto& card : cards) secChords.addAndMakeVisible (card);

        playing.setFont (uiFont (12.f, true)); playing.setColour (Label::textColourId, pal::text.withAlpha (0.85f));
        detectLabel.setFont (uiFont (12.f, true));
        detectLabel.setColour (Label::textColourId, pal::text);
        detectLabel.setJustificationType (Justification::centred);
        useKey.setButtonText ("Use this key");
        resetKey.setButtonText ("Reset");
        loadMidi.setButtonText ("Detect from MIDI file...");
        useKey.onClick = [this] { ctx.proc.undo.beginNewTransaction ("Use detected key"); ctx.proc.applyKeyGuess (ctx.proc.getDetectedKey()); };
        resetKey.onClick = [this] { ctx.proc.resetKeyDetection(); };
        loadMidi.onClick = [this]
        {
            chooser = std::make_unique<FileChooser> ("Choose a MIDI file to detect its key", File(), "*.mid;*.midi");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f.existsAsFile() && ! ctx.proc.analyseMidiFile (f)) detectLabel.setText ("Could not read that file", dontSendNotification);
            });
        };
        performNote.setFont (uiFont (10.5f));
        performNote.setColour (Label::textColourId, pal::dim);
        performNote.setJustificationType (Justification::topLeft);
        performNote.setText ("Perform: white keys play the chords of your key, black keys play borrowed chords. Great for trying ideas on a keyboard.", dontSendNotification);

        for (int i = 0; i < 7; ++i)
        {
            auto& card = cards[(size_t) i];
            card.onDown = [this, i] (const MouseEvent&) { pickCard (i, true); };
            card.onUp = [this, i] (const MouseEvent&) { pickCard (i, false); };
            card.onDouble = [this, i] { if (i < (int) keyCards.size()) ctx.proc.appendChord (ctx.shared.editProg, keyCards[(size_t) i].rootOffset, keyCards[(size_t) i].type); };
            ctx.describe (card, "Chord of the key", "Click to hear it and ask what could follow. Double-click to add it to the progression you are editing on the Song page.");
        }
        sug.onAudition = [this] (const SuggestionRow& r, bool down) { ctx.proc.auditionChord (ctx.chordNotes (r.rootOffset, r.type), down); };
        sug.onPick = [this] (const SuggestionRow& r)
        {
            ctx.proc.appendChord (ctx.shared.editProg, r.rootOffset, r.type);
            ctx.shared.hasCoachChord = true; ctx.shared.coachOff = r.rootOffset; ctx.shared.coachType = r.type;
        };
        kb.onKey = [this] (int note, bool down) { ctx.proc.auditionChord ({ note }, down); };
        ctx.describe (sug, "Next-chord suggestions", "The most natural moves after the chord you picked, ranked, with the reason each one works. Click one to hear it and add it to your progression.");
        ctx.describe (circle, "Circle of fifths", "Your key is teal, notes in the scale are bright. Neighbours on the circle share most of their notes, so chords next to each other sound closely related.");
        ctx.describe (useKey, "Use this key", "Sets Key and Scale to what Song Coach heard in the notes you played or in the audio sent to its input.");
        ctx.describe (resetKey, "Reset", "Forgets what it has heard so far and starts detecting again.");
        ctx.describe (loadMidi, "Detect from a MIDI file", "Reads a MIDI file (you can also drop one onto the plug-in) and sets the key to match. Drum tracks are ignored.");
        ctx.describe (follow, "Follow key", "Changes Key and Scale automatically when the key you play in is clear and stable.");
        ctx.describe (perform, "Perform chords", "Turns your keyboard into a chord player: each white key plays the chord of that degree of your key.");
        ctx.describe (kindButtons, "Chord size", "Triads, 7ths, 9ths and so on. Used by the chord cards and Perform mode.");
        ctx.describe (kb, "Keyboard", "Teal = notes you are playing, pink = the chord you picked. Click to play.");
        ctx.describe (explain, "Explanation", "Why the chord you picked sounds the way it does, and feedback on your current progression.");
    }

    void resized() override
    {
        auto r = getLocalBounds();
        secKey.setBounds (r.removeFromLeft (236)); r.removeFromLeft (8);
        secNext.setBounds (r.removeFromRight (238)); r.removeFromRight (8);
        secChords.setBounds (r);

        secKey.layout = [this] (Rectangle<int> a)
        {
            circle.setBounds (a.removeFromTop (206).reduced (4, 0));
            detectLabel.setBounds (a.removeFromTop (22)); a.removeFromTop (2);
            useKey.setBounds (a.removeFromTop (24)); a.removeFromTop (3);
            resetKey.setBounds (a.removeFromTop (24)); a.removeFromTop (3);
            loadMidi.setBounds (a.removeFromTop (24)); a.removeFromTop (6);
            follow.setBounds (a.removeFromTop (22)); a.removeFromTop (2);
            perform.setBounds (a.removeFromTop (22)); a.removeFromTop (2);
            performNote.setBounds (a);
        };
        secChords.layout = [this] (Rectangle<int> a)
        {
            kindButtons.setBounds (a.removeFromTop (44)); a.removeFromTop (6);
            auto row = a.removeFromTop (100);
            const int w = row.getWidth() / 7;
            for (int i = 0; i < 7; ++i) cards[(size_t) i].setBounds (row.removeFromLeft (w).reduced (2, 0));
            a.removeFromTop (6);
            playing.setBounds (a.removeFromTop (18)); a.removeFromTop (2);
            kb.setBounds (a.removeFromTop (70)); a.removeFromTop (6);
            explain.setBounds (a);
        };
        secNext.layout = [this] (Rectangle<int> a) { sug.setBounds (a); };
        secKey.resized(); secChords.resized(); secNext.resized();
    }

    void refresh (bool slow) override
    {
        const int key = ctx.keyRoot(), scale = ctx.scaleIdx(), kind = ctx.getInt (ids::kind);
        const auto held = ctx.proc.heldNotes();
        int hOff = 0, hType = 0;
        const bool haveHeld = heldChord (ctx, hOff, hType);
        if (haveHeld) { ctx.shared.hasCoachChord = true; ctx.shared.coachOff = hOff; ctx.shared.coachType = hType; }
        const bool haveCoach = ctx.shared.hasCoachChord;
        int cOff = ctx.shared.coachOff, cType = ctx.shared.coachType;
        if (! haveCoach)
        {
            const int p = ctx.shared.editProg;
            cOff = ctx.getInt (ids::progRoot (p, 0).toRawUTF8()); cType = ctx.getInt (ids::progType (p, 0).toRawUTF8());
        }
        keyCards = sc::keyChords (key, scale, kind);
        for (int i = 0; i < 7; ++i)
        {
            const auto& k = keyCards[(size_t) i];
            cards[(size_t) i].setState (k.name, k.roman, functionTag (k.fn), functionColour (k.fn),
                                        haveCoach && sameChord (k.rootOffset, k.type, cOff, cType), false,
                                        haveHeld && sameChord (k.rootOffset, k.type, hOff, hType), false);
        }
        const auto notes = ctx.chordNotes (cOff, cType);
        kb.setActivity (maskOf (notes, 0), maskOf (notes, 1), ctx.proc.heldLo.load(), ctx.proc.heldHi.load());
        playing.setText (haveHeld ? "You are playing " + ctx.chordName (hOff, hType) + " (" + ctx.roman (hOff, hType) + ")"
                                  : "Play 3 or more notes and Song Coach names the chord", dontSendNotification);

        std::vector<std::pair<int, int>> prog;
        const int p = ctx.shared.editProg;
        for (int i = 0; i < ctx.getInt (ids::progLen (p).toRawUTF8()); ++i)
            prog.push_back ({ ctx.getInt (ids::progRoot (p, i).toRawUTF8()), ctx.getInt (ids::progType (p, i).toRawUTF8()) });
        const auto sig = String (key) + "/" + String (scale) + "/" + String (cOff) + "/" + String (cType) + "/" + String ((int) haveCoach) + "/" + String (p);
        String progSig; for (auto& c : prog) progSig << c.first << ':' << c.second << ',';
        if (sig != lastSig || progSig != lastProgSig)
        {
            lastSig = sig; lastProgSig = progSig;
            std::vector<SuggestionRow> rows;
            for (auto& s : sc::suggestChords (key, scale, cOff, cType, 6))
                rows.push_back ({ s.name, s.roman, s.reason, s.rootOffset, s.type });
            sug.setRows (std::move (rows));
            sug.setHeader ("After " + ctx.chordName (cOff, cType) + " (" + ctx.roman (cOff, cType) + ")");
            String body = String (sc::explainChord (key, scale, cOff, cType));
            body << "\n\n" << String (sc::progName (p)) << " progression:";
            for (auto& l : sc::progressionReport (key, scale, prog)) body << "\n- " << String (l);
            explain.setText (ctx.chordName (cOff, cType) + " in " + String (sc::pcName (key, ctx.flats())) + " " + sc::scaleDef (scale).name, body, pal::pink);
            std::vector<int> roots; for (auto& c : prog) roots.push_back (c.first);
            circle.set (key, scale, roots, playingSlot (ctx, p));
        }
        if (slow)
        {
            const auto g = ctx.proc.getDetectedKey();
            if (g.valid)
            {
                detectLabel.setText ("Heard: " + String (sc::pcName (g.rootPc, sc::keyUsesFlats (g.rootPc, g.minor ? 1 : 0))) + (g.minor ? " minor" : " major")
                                     + "  (" + String (roundToInt (g.confidence * 100.f)) + "%)", dontSendNotification);
                useKey.setEnabled (! (g.rootPc == key && g.minor == ctx.minor()));
            }
            else { detectLabel.setText (ctx.proc.audioInLevel.load() > 0.003f ? "Listening to audio..." : "Play notes or send audio to detect the key", dontSendNotification); useKey.setEnabled (false); }
        }
        (void) held;
    }

private:
    void pickCard (int i, bool down)
    {
        if (i >= (int) keyCards.size()) return;
        const auto& k = keyCards[(size_t) i];
        if (down) { ctx.shared.hasCoachChord = true; ctx.shared.coachOff = k.rootOffset; ctx.shared.coachType = k.type; }
        ctx.proc.auditionChord (ctx.chordNotes (k.rootOffset, k.type), down);
    }
    Section secKey, secChords, secNext;
    CircleOfFifths circle;
    Label detectLabel, playing, performNote;
    TextButton useKey, resetKey, loadMidi;
    ChoiceButtons kindButtons;
    ParamToggle follow, perform;
    std::array<ChordCard, 7> cards;
    KeyboardView kb;
    TextPanel explain;
    SuggestionList sug;
    std::vector<sc::DiatonicChord> keyCards;
    std::unique_ptr<FileChooser> chooser;
    String lastSig, lastProgSig;
};

//==============================================================================
// SONG: arrangement, the three progressions, piano roll preview and MIDI export.
class SongPage : public Page
{
public:
    explicit SongPage (Ctx& c)
        : Page (c), secArr ("Arrangement"), secProg ("Progression", pal::pink), secExport ("Drag into Ableton", pal::amber), secRoll ("Section preview", pal::violet),
          genreBox (c.apvts, ids::genre), complexity (c.apvts, ids::complexity, "Complex", {}, pal::pink),
          dragAll ([this] { return ctx.proc.createMidiExportFile (0xF, true); }),
          dragChords ([this] { return ctx.proc.createMidiExportFile (1u << sc::PartChords, true); }),
          dragMelody ([this] { return ctx.proc.createMidiExportFile (1u << sc::PartMelody, true); }),
          dragBass ([this] { return ctx.proc.createMidiExportFile (1u << sc::PartBass, true); }),
          dragDrums ([this] { return ctx.proc.createMidiExportFile (1u << sc::PartDrums, true); })
    {
        for (auto* s : { &secArr, &secProg, &secExport, &secRoll }) addAndMakeVisible (*s);
        for (int i = 0; i < sc::kSections; ++i)
        {
            secArr.addAndMakeVisible (secBtn[(size_t) i]);
            kindBox[(size_t) i] = std::make_unique<ChoiceCombo> (ctx.apvts, ids::secKind (i));
            barsBox[(size_t) i] = std::make_unique<ChoiceCombo> (ctx.apvts, ids::secBars (i));
            secArr.addAndMakeVisible (*kindBox[(size_t) i]);
            secArr.addAndMakeVisible (*barsBox[(size_t) i]);
            auto& b = secBtn[(size_t) i];
            b.setClickingTogglesState (false);
            b.onClick = [this, i] { ctx.shared.selSection = i; };
            ctx.describe (*kindBox[(size_t) i], "Section type", "Intro, Verse, Chorus, Bridge or Outro. Verses and the intro use the Verse chords, choruses and the outro use the Chorus chords. Set to Off to skip the slot.");
            ctx.describe (*barsBox[(size_t) i], "Section length", "How many bars this section lasts.");
            ctx.describe (b, "Select section", "Shows this section in the piano roll below.");
        }
        for (int g = 0; g < sc::kProgs; ++g)
        {
            auto& t = progTab[(size_t) g];
            t.setButtonText (sc::progName (g));
            t.setClickingTogglesState (true); t.setRadioGroupId (91);
            t.setColour (TextButton::buttonOnColourId, pal::pink);
            t.onClick = [this, g] { ctx.shared.editProg = g; ctx.shared.selSlot = -1; };
            secProg.addAndMakeVisible (t);
            ctx.describe (t, String (sc::progName (g)) + " chords", "Choose which of the three progressions to edit.");
        }
        for (auto& card : slotCards) secProg.addAndMakeVisible (card);
        for (int i = 0; i < sc::kMaxProgSlots; ++i)
        {
            auto& card = slotCards[(size_t) i];
            card.onDown = [this, i] (const MouseEvent&) { selectSlot (i, true); };
            card.onUp = [this, i] (const MouseEvent&) { selectSlot (i, false); };
            card.onRight = [this, i] (const MouseEvent&) { editMenu (i); };
            card.onDouble = [this, i] { editMenu (i); };
            ctx.describe (card, "Chord", "Click to hear it. Double-click or right-click to change the chord, its quality, its length or lock it so Generate keeps it.");
        }
        for (auto* w : std::initializer_list<Component*> { &lessBtn, &moreBtn, &lenLabel, &genBtn, &genreBox, &complexity }) secProg.addAndMakeVisible (*w);
        lessBtn.setButtonText ("-"); moreBtn.setButtonText ("+");
        lenLabel.setFont (uiFont (11.f, true)); lenLabel.setColour (Label::textColourId, pal::dim); lenLabel.setJustificationType (Justification::centredLeft);
        genBtn.setButtonText ("Generate new chords");
        genBtn.setColour (TextButton::buttonColourId, pal::pink.withAlpha (0.35f));
        lessBtn.onClick = [this] { setLen (ctx.getInt (ids::progLen (ctx.shared.editProg).toRawUTF8()) - 1); };
        moreBtn.onClick = [this] { setLen (ctx.getInt (ids::progLen (ctx.shared.editProg).toRawUTF8()) + 1); };
        genBtn.onClick = [this] { ctx.proc.undo.beginNewTransaction ("Generate chords"); ctx.proc.regenerateProgression (ctx.shared.editProg, true); };
        ctx.describe (lessBtn, "Fewer chords", "Shortens the progression by one chord.");
        ctx.describe (moreBtn, "More chords", "Adds a chord (up to 8).");
        ctx.describe (genBtn, "Generate new chords", "Writes a new progression in the chosen genre. Locked chords stay where they are, so lock what you like and generate again.");
        ctx.describe (genreBox, "Genre", "The style of progression to generate: Pop, Rock, Jazz, EDM, Lo-Fi, R&B, Cinematic, Dark / Trap or Gospel.");
        ctx.describeKnob (complexity, "Complexity", "How adventurous the chords get: low = simple triads, high = 7ths, 9ths and secondary dominants.");

        for (auto* d : { &dragAll, &dragChords, &dragMelody, &dragBass, &dragDrums }) secExport.addAndMakeVisible (*d);
        dragAll.label = "SONG"; dragChords.label = "CHORDS"; dragMelody.label = "MELODY"; dragBass.label = "BASS"; dragDrums.label = "DRUMS";
        ctx.describe (dragAll, "Drag the whole song", "Drag onto a MIDI track in Live to get the full arrangement (one clip per part).");
        ctx.describe (dragChords, "Drag the chords", "Drag onto a MIDI track to get only the chord part.");
        ctx.describe (dragMelody, "Drag the melody", "Drag onto a MIDI track to get only the melody.");
        ctx.describe (dragBass, "Drag the bass", "Drag onto a MIDI track to get only the bass line.");
        ctx.describe (dragDrums, "Drag the drums", "Drag onto a drum track to get only the beat (General MIDI drum notes).");

        secRoll.addAndMakeVisible (roll);
        secRoll.addAndMakeVisible (rollLabel);
        rollLabel.setFont (uiFont (11.f, true)); rollLabel.setColour (Label::textColourId, pal::dim);
        ctx.describe (roll, "Piano roll preview", "Melody, chords, bass and drums of the selected section. The white line is the play head.");
    }

    void resized() override
    {
        auto r = getLocalBounds();
        secArr.setBounds (r.removeFromTop (92)); r.removeFromTop (8);
        auto mid = r.removeFromTop (178); r.removeFromTop (8);
        secExport.setBounds (mid.removeFromRight (300)); mid.removeFromRight (8);
        secProg.setBounds (mid);
        secRoll.setBounds (r);
        secArr.layout = [this] (Rectangle<int> a)
        {
            const int w = a.getWidth() / sc::kSections;
            for (int i = 0; i < sc::kSections; ++i)
            {
                auto c = a.removeFromLeft (w).reduced (2, 0);
                secBtn[(size_t) i].setBounds (c.removeFromTop (20)); c.removeFromTop (2);
                kindBox[(size_t) i]->setBounds (c.removeFromTop (22)); c.removeFromTop (2);
                barsBox[(size_t) i]->setBounds (c.removeFromTop (22));
            }
        };
        secProg.layout = [this] (Rectangle<int> a)
        {
            auto top = a.removeFromTop (24);
            for (int g = 0; g < sc::kProgs; ++g) progTab[(size_t) g].setBounds (top.removeFromLeft (76).reduced (2, 0));
            top.removeFromLeft (10);
            lessBtn.setBounds (top.removeFromLeft (26)); moreBtn.setBounds (top.removeFromLeft (26).translated (2, 0));
            lenLabel.setBounds (top.withTrimmedLeft (8));
            a.removeFromTop (6);
            auto row = a.removeFromTop (88);
            const int w = row.getWidth() / sc::kMaxProgSlots;
            for (int i = 0; i < sc::kMaxProgSlots; ++i) slotCards[(size_t) i].setBounds (row.removeFromLeft (w).reduced (2, 0));
            a.removeFromTop (6);
            genreBox.setBounds (a.removeFromLeft (150).removeFromTop (26)); a.removeFromLeft (10);
            complexity.setBounds (a.removeFromLeft (64).withTrimmedBottom (0)); a.removeFromLeft (10);
            genBtn.setBounds (a.removeFromLeft (170).removeFromTop (26));
        };
        secExport.layout = [this] (Rectangle<int> a)
        {
            dragAll.setBounds (a.removeFromLeft (112)); a.removeFromLeft (6);
            const int h = a.getHeight() / 2;
            auto r1 = a.removeFromTop (h - 3); a.removeFromTop (6);
            dragChords.setBounds (r1.removeFromLeft (r1.getWidth() / 2 - 3)); r1.removeFromLeft (6); dragMelody.setBounds (r1);
            dragBass.setBounds (a.removeFromLeft (a.getWidth() / 2 - 3)); a.removeFromLeft (6); dragDrums.setBounds (a);
        };
        secRoll.layout = [this] (Rectangle<int> a) { rollLabel.setBounds (a.removeFromTop (16)); roll.setBounds (a); };
        for (auto* s : { &secArr, &secProg, &secExport, &secRoll }) s->resized();
    }

    void refresh (bool slow) override
    {
        const int g = ctx.shared.editProg;
        const int len = ctx.getInt (ids::progLen (g).toRawUTF8());
        const int playing = playingSlot (ctx, g);
        for (int i = 0; i < sc::kMaxProgSlots; ++i)
        {
            auto& card = slotCards[(size_t) i];
            if (i >= len) { card.setState ({}, {}, {}, pal::dim, false, false, false, true); continue; }
            const int off = ctx.getInt (ids::progRoot (g, i).toRawUTF8()), type = ctx.getInt (ids::progType (g, i).toRawUTF8());
            const auto fn = sc::functionOf (off, type, ctx.minor());
            card.setState (ctx.chordName (off, type), ctx.roman (off, type), functionTag (fn), functionColour (fn),
                           ctx.shared.selSlot == i, ctx.proc.rawParam (ids::progLock (g, i)) > 0.5f, playing == i, false,
                           String (ctx.getInt (ids::progBeats (g, i).toRawUTF8())) + " beats");
        }
        for (int t = 0; t < sc::kProgs; ++t) progTab[(size_t) t].setToggleState (t == g, dontSendNotification);
        lenLabel.setText (String (len) + (len == 1 ? " chord" : " chords"), dontSendNotification);

        ctx.shared.rendered = ctx.proc.getRendered();
        const auto& R = ctx.shared.rendered;
        const double beat = ctx.proc.playBeat.load();
        const bool running = ctx.proc.transportRunning.load();
        if (R)
        {
            for (int i = 0; i < sc::kSections; ++i)
            {
                const int kind = ctx.getInt (ids::secKind (i).toRawUTF8());
                bool isPlaying = false;
                for (auto& s : R->secs) if (s.index == i && running && beat >= s.start && beat < s.start + s.len) isPlaying = true;
                auto& b = secBtn[(size_t) i];
                b.setButtonText (String (i + 1) + (kind == 0 ? "" : ".  " + String (sc::sectionKindName (kind))));
                b.setColour (TextButton::buttonColourId, isPlaying ? pal::pink : (ctx.shared.selSection == i ? pal::teal.withAlpha (0.45f) : pal::panelHi));
                b.setColour (TextButton::textColourOffId, kind == 0 ? pal::dim : pal::text);
                kindBox[(size_t) i]->setEnabled (true);
            }
            // piano roll of the selected section (when a single section loops, it sits at the start of the loop)
            double start = 0, length = 4;
            int shown = ctx.shared.selSection; int kind = 0, bars = 4;
            const auto& sel = R->settings.sec[(size_t) jlimit (0, sc::kSections - 1, shown)];
            kind = sel.kind; bars = sel.bars;
            if (kind != 0)
            {
                bool found = false;
                for (auto& s : R->secs) if (s.index == shown) { start = s.start; length = s.len; found = true; }
                if (! found)
                {   // section is not part of the current loop: render it on its own for the preview
                    if (previewFor != R.get() || previewSection != shown || ! previewNotes)
                    {
                        previewNotes = std::make_shared<std::vector<sc::Note>> (sc::renderSection (R->settings, shown));
                        previewFor = R.get(); previewSection = shown;
                    }
                    roll.set (previewNotes, 0, 4.0 * bars, -1.0);
                }
                else
                    roll.set (std::shared_ptr<const std::vector<sc::Note>> (R, &R->notes), start, length, running ? beat : -1.0);
                rollLabel.setText ("Section " + String (shown + 1) + ": " + sc::sectionKindName (kind) + ", " + String (bars) + " bars (" + sc::progName (sc::progForSection (kind)) + " chords)", dontSendNotification);
            }
            else
            {
                roll.set (nullptr, 0, 4, -1.0);
                rollLabel.setText ("Section " + String (shown + 1) + " is off. Pick a type above to use it.", dontSendNotification);
            }
        }
        (void) slow;
    }

private:
    void setLen (int n)
    {
        n = jlimit (1, sc::kMaxProgSlots, n);
        const int g = ctx.shared.editProg;
        const int old = ctx.getInt (ids::progLen (g).toRawUTF8());
        if (n > old)    // a new slot repeats the last chord until you change it
            for (int i = old; i < n; ++i)
                ctx.proc.setProgSlot (g, i, ctx.getInt (ids::progRoot (g, old - 1).toRawUTF8()), ctx.getInt (ids::progType (g, old - 1).toRawUTF8()), 4);
        ctx.proc.setParam (ids::progLen (g), (float) n);
    }

    void selectSlot (int i, bool down)
    {
        const int g = ctx.shared.editProg;
        if (i >= ctx.getInt (ids::progLen (g).toRawUTF8())) return;
        const int off = ctx.getInt (ids::progRoot (g, i).toRawUTF8()), type = ctx.getInt (ids::progType (g, i).toRawUTF8());
        if (down) { ctx.shared.selSlot = i; ctx.shared.hasCoachChord = true; ctx.shared.coachOff = off; ctx.shared.coachType = type; }
        ctx.proc.auditionChord (ctx.chordNotes (off, type), down);
    }

    void editMenu (int slot)
    {
        const int g = ctx.shared.editProg;
        const int len = ctx.getInt (ids::progLen (g).toRawUTF8());
        if (slot >= len) return;
        const int curOff = ctx.getInt (ids::progRoot (g, slot).toRawUTF8()), curType = ctx.getInt (ids::progType (g, slot).toRawUTF8());
        const bool locked = ctx.proc.rawParam (ids::progLock (g, slot)) > 0.5f;
        PopupMenu m, other, quality, beats, sec;
        const auto keyChords = sc::keyChords (ctx.keyRoot(), ctx.scaleIdx(), ctx.getInt (ids::kind));
        m.addSectionHeader ("Chords of the key");
        for (int d = 0; d < 7; ++d)
            m.addItem (100 + d, keyChords[(size_t) d].roman + "   " + keyChords[(size_t) d].name, true, sameChord (keyChords[(size_t) d].rootOffset, keyChords[(size_t) d].type, curOff, curType));
        static const int borrowed[] = { 1, 3, 6, 8, 10 };
        for (int off : borrowed) other.addItem (200 + off, ctx.roman (off, 0) + "   " + ctx.chordName (off, 0));
        m.addSubMenu ("Borrowed chords", other);
        static const int secondary[] = { 9, 11, 0, 2, 4 };
        static const char* secName[] = { "V7 of ii", "V7 of iii", "V7 of IV", "V7 of V", "V7 of vi" };
        for (int k = 0; k < 5; ++k) sec.addItem (300 + secondary[k], String (secName[k]) + "   " + ctx.chordName (secondary[k], 8));
        m.addSubMenu ("Secondary dominants", sec);
        for (int t = 0; t < sc::numChordTypes(); ++t) quality.addItem (400 + t, String (sc::chordType (t).name) + "   " + ctx.chordName (curOff, t), true, t == curType);
        m.addSubMenu ("Change quality", quality);
        static const int beatChoices[] = { 1, 2, 3, 4, 6, 8 };
        for (int b : beatChoices) beats.addItem (500 + b, String (b) + (b == 1 ? " beat" : " beats"), true, ctx.getInt (ids::progBeats (g, slot).toRawUTF8()) == b);
        m.addSubMenu ("Length", beats);
        m.addSeparator();
        m.addItem (600, locked ? "Unlock chord" : "Lock chord (keep when generating)");
        m.addItem (601, "Remove chord", len > 1);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&slotCards[(size_t) slot]), [this, g, slot, curOff, curType, len] (int r)
        {
            if (r == 0) return;
            ctx.proc.undo.beginNewTransaction ("Edit chord");
            if (r >= 100 && r < 107)
            {
                const auto kc = sc::keyChords (ctx.keyRoot(), ctx.scaleIdx(), ctx.getInt (ids::kind));
                ctx.proc.setProgSlot (g, slot, kc[(size_t) (r - 100)].rootOffset, kc[(size_t) (r - 100)].type, -1);
            }
            else if (r >= 200 && r < 212) ctx.proc.setProgSlot (g, slot, r - 200, 0, -1);
            else if (r >= 300 && r < 312) ctx.proc.setProgSlot (g, slot, r - 300, 8, -1);
            else if (r >= 400 && r < 400 + sc::numChordTypes()) ctx.proc.setProgSlot (g, slot, curOff, r - 400, -1);
            else if (r >= 500 && r < 520) ctx.proc.setParam (ids::progBeats (g, slot), (float) (r - 500));
            else if (r == 600) ctx.proc.setParam (ids::progLock (g, slot), ctx.proc.rawParam (ids::progLock (g, slot)) > 0.5f ? 0.f : 1.f);
            else if (r == 601 && len > 1)
            {
                for (int i = slot; i < len - 1; ++i)
                {
                    ctx.proc.setProgSlot (g, i, ctx.getInt (ids::progRoot (g, i + 1).toRawUTF8()), ctx.getInt (ids::progType (g, i + 1).toRawUTF8()), ctx.getInt (ids::progBeats (g, i + 1).toRawUTF8()));
                    ctx.proc.setParam (ids::progLock (g, i), ctx.proc.rawParam (ids::progLock (g, i + 1)));
                }
                ctx.proc.setParam (ids::progLock (g, len - 1), 0.f);
                ctx.proc.setParam (ids::progLen (g), (float) (len - 1));
            }
            (void) curType;
        });
    }

    Section secArr, secProg, secExport, secRoll;
    std::array<TextButton, sc::kSections> secBtn;
    std::array<std::unique_ptr<ChoiceCombo>, sc::kSections> kindBox, barsBox;
    std::array<TextButton, sc::kProgs> progTab;
    std::array<ChordCard, sc::kMaxProgSlots> slotCards;
    TextButton lessBtn, moreBtn, genBtn;
    Label lenLabel, rollLabel;
    ChoiceCombo genreBox;
    Knob complexity;
    DragPad dragAll, dragChords, dragMelody, dragBass, dragDrums;
    RollView roll;
    std::shared_ptr<std::vector<sc::Note>> previewNotes;
    const void* previewFor = nullptr; int previewSection = -1;
};

//==============================================================================
// PARTS: the four generators and the feel controls.
class PartsPage : public Page
{
public:
    explicit PartsPage (Ctx& c)
        : Page (c), secFeel ("Feel", pal::amber),
          swing (c.apvts, ids::swing, "Swing", {}, pal::amber), humanize (c.apvts, ids::humanize, "Humanize", {}, pal::amber),
          span (c.apvts, ids::melSpan, "Melody range", [] (double v) { return String (roundToInt (v)) + " st"; }, pal::pink),
          synthVol (c.apvts, ids::synthVol, "Preview vol", {}, pal::teal),
          voiceLead (c.apvts, ids::voiceLead, "Voice leading"), voicing (c.apvts, ids::spread),
          contour (c.apvts, ids::contour, { "Arch", "Rise", "Fall", "Wave", "Flat" }, 5, {}, pal::pink)
    {
        static const Colour cols[] = { pal::teal, pal::pink, pal::amber, pal::violet };
        static const char* helpStyle[] = {
            "How the chords are played: Sustain, Pop stabs, Arp up, Offbeat, 8th pulse, Strum, Ballad arp or Piano comp.",
            "The rhythm family of the melody: Hook, Flowing 8ths, Sparse, Driving 16ths, Arp-like (chord tones) or Call and response.",
            "The bass pattern: Root sustain, 8ths, Root and fifth, Octave pump, Walking, Syncopated, 808 sub, Walking jazz (chord tones and approach notes) or Root-fifth country.",
            "The drum groove: Pop rock, Four on floor, Trap, Boom bap, Lo-fi, Half-time, Breakbeat or Ballad. Bridges drop to half-time." };
        for (int p = 0; p < sc::NumParts; ++p)
        {
            auto& col = columns[(size_t) p];
            col.sec = std::make_unique<Section> (sc::partName (p), cols[p]);
            addAndMakeVisible (*col.sec);
            StringArray labels; for (int i = 0; i < sc::numStyles (p); ++i) labels.add (sc::styleName (p, i));
            col.on = std::make_unique<ParamToggle> (ctx.apvts, ids::part (p, "On"), "On", cols[p]);
            col.style = std::make_unique<ChoiceButtons> (ctx.apvts, ids::part (p, "Style"), labels, 2, std::vector<int>(), cols[p]);
            col.dens = std::make_unique<Knob> (ctx.apvts, ids::part (p, "Dens"), "Density", nullptr, cols[p]);
            col.var = std::make_unique<Knob> (ctx.apvts, ids::part (p, "Var"), "Variation", nullptr, cols[p]);
            col.oct = std::make_unique<Knob> (ctx.apvts, ids::part (p, "Oct"), "Octave", [] (double v) { return (v > 0 ? "+" : "") + String (roundToInt (v)); }, cols[p]);
            col.vel = std::make_unique<Knob> (ctx.apvts, ids::part (p, "Vel"), "Velocity", nullptr, cols[p]);
            col.vol = std::make_unique<Knob> (ctx.apvts, ids::part (p, "Vol"), "Level", nullptr, cols[p]);
            for (auto* w : std::initializer_list<Component*> { col.on.get(), col.style.get(), col.dens.get(), col.var.get(), col.oct.get(), col.vel.get(), col.vol.get(), &col.dice })
                col.sec->addAndMakeVisible (*w);
            ctx.describe (*col.on, String (sc::partName (p)) + " on", "Switches this part on or off. An off part is silent and left out of the MIDI you drag.");
            ctx.describe (*col.style, String (sc::partName (p)) + " style", helpStyle[p]);
            ctx.describeKnob (*col.dens, "Density", "How busy the part is: more notes, hits and ghost notes.");
            ctx.describeKnob (*col.var, "Variation", "How far the part strays from its pattern: fills, extra notes, motif changes.");
            ctx.describeKnob (*col.oct, "Octave", "Moves the part up or down in octaves.");
            ctx.describeKnob (*col.vel, "Velocity", "How hard the part plays (also scales the velocities in the MIDI you drag out).");
            ctx.describeKnob (*col.vol, "Preview level", "Volume of this part in the built-in preview sound. It does not change the MIDI.");
            ctx.describe (col.dice, "Re-roll " + String (sc::partName (p)), "Gives this part a new random seed: same style and settings, new notes.");
            col.dice.onClick = [this, p] { ctx.proc.undo.beginNewTransaction ("Re-roll"); ctx.proc.rerollPart (p); };
            col.sec->layout = [this, p] (Rectangle<int> a)
            {
                auto& cl = columns[(size_t) p];
                auto top = a.removeFromTop (26);
                cl.on->setBounds (top.removeFromLeft (70));
                cl.dice.setBounds (top.removeFromRight (30)); a.removeFromTop (4);
                cl.style->setBounds (a.removeFromTop (104)); a.removeFromTop (6);
                const int w = a.getWidth() / 3;
                auto r1 = a.removeFromTop (74);
                cl.dens->setBounds (r1.removeFromLeft (w)); cl.var->setBounds (r1.removeFromLeft (w)); cl.oct->setBounds (r1);
                auto r2 = a.removeFromTop (74);
                cl.vel->setBounds (r2.removeFromLeft (w)); cl.vol->setBounds (r2.removeFromLeft (w));
            };
        }
        addAndMakeVisible (secFeel);
        for (auto* w : std::initializer_list<Component*> { &swing, &humanize, &span, &synthVol, &voiceLead, &voicing, &contour, &capContour, &capVoicing, &rerollAll })
            secFeel.addAndMakeVisible (*w);
        rerollAll.setButtonText ("Re-roll everything");
        rerollAll.setColour (TextButton::buttonColourId, pal::pink.withAlpha (0.35f));
        rerollAll.onClick = [this]
        {
            ctx.proc.undo.beginNewTransaction ("Re-roll everything");
            for (int p = 0; p < sc::NumParts; ++p) ctx.proc.rerollPart (p);
            for (int g = 0; g < sc::kProgs; ++g) ctx.proc.regenerateProgression (g, g == 0);
        };
        capContour.text = "Melody contour"; capVoicing.text = "Chord voicing";
        ctx.describeKnob (swing, "Swing", "Delays every second sixteenth note for a loose, shuffled feel in every part.");
        ctx.describeKnob (humanize, "Humanize", "Random velocity variation so the parts sound played, not programmed.");
        ctx.describeKnob (span, "Melody range", "How many semitones the melody can span (12 = one octave).");
        ctx.describeKnob (synthVol, "Preview volume", "Overall level of the built-in preview sound.");
        ctx.describe (voiceLead, "Voice leading", "Each chord moves as little as possible from the one before, like a good pianist. Turn off for blocky root-position chords.");
        ctx.describe (voicing, "Chord voicing", "Close, Open, Drop 2, Drop 3 or Doubled root.");
        ctx.describe (contour, "Melody contour", "The shape of each four-bar phrase: Arch (up then down), Rise, Fall, Wave or Flat.");
        ctx.describe (rerollAll, "Re-roll everything", "New seeds for every part and a new verse progression.");
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (330);
        const int w = (top.getWidth() - 3 * 8) / 4;
        for (int p = 0; p < sc::NumParts; ++p) { columns[(size_t) p].sec->setBounds (top.removeFromLeft (w)); top.removeFromLeft (8); columns[(size_t) p].sec->resized(); }
        r.removeFromTop (8);
        secFeel.setBounds (r.removeFromTop (150));
        secFeel.layout = [this] (Rectangle<int> a)
        {
            auto k = a.removeFromLeft (4 * 78);
            swing.setBounds (k.removeFromLeft (78)); humanize.setBounds (k.removeFromLeft (78)); span.setBounds (k.removeFromLeft (78)); synthVol.setBounds (k);
            a.removeFromLeft (14);
            auto mid = a.removeFromLeft (330);
            capContour.setBounds (mid.removeFromTop (14)); contour.setBounds (mid.removeFromTop (32)); mid.removeFromTop (8);
            capVoicing.setBounds (mid.removeFromTop (14)); voicing.setBounds (mid.removeFromTop (26).removeFromLeft (150));
            a.removeFromLeft (14);
            voiceLead.setBounds (a.removeFromTop (26).removeFromLeft (150)); a.removeFromTop (8);
            rerollAll.setBounds (a.removeFromTop (30).removeFromLeft (170));
        };
        secFeel.resized();
    }

private:
    struct Column
    {
        std::unique_ptr<Section> sec;
        std::unique_ptr<ParamToggle> on;
        std::unique_ptr<ChoiceButtons> style;
        std::unique_ptr<Knob> dens, var, oct, vel, vol;
        DiceButton dice;
    };
    std::array<Column, sc::NumParts> columns;
    Section secFeel;
    Knob swing, humanize, span, synthVol;
    ParamToggle voiceLead;
    ChoiceCombo voicing;
    ChoiceButtons contour;
    Caption capContour { "Melody contour" }, capVoicing { "Chord voicing" };
    TextButton rerollAll;
};

//==============================================================================
// LEARN: short lessons that tie to what the plug-in does.
class LearnPage : public Page
{
public:
    explicit LearnPage (Ctx& c) : Page (c), secList ("Lessons", pal::amber)
    {
        addAndMakeVisible (secList);
        addAndMakeVisible (panel);
        panel.fontSize = 15.f;
        for (int i = 0; i < sc::numLessons(); ++i)
        {
            auto& b = buttons[(size_t) i];
            b.setButtonText (sc::lesson (i).title);
            b.setClickingTogglesState (true); b.setRadioGroupId (95);
            b.setColour (TextButton::buttonOnColourId, pal::amber);
            b.onClick = [this, i] { show (i); };
            secList.addAndMakeVisible (b);
        }
        tryBtn.setButtonText ("Try it on the Coach page");
        tryBtn.onClick = [this] { if (ctx.shared.showPage) ctx.shared.showPage (0); };
        addAndMakeVisible (tryBtn);
        ctx.describe (tryBtn, "Try it", "Jumps to the Coach page where you can hear the chords of your key and see what could come next.");
        show (0);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        secList.setBounds (r.removeFromLeft (290)); r.removeFromLeft (8);
        tryBtn.setBounds (r.removeFromBottom (30).removeFromLeft (220)); r.removeFromBottom (8);
        panel.setBounds (r);
        secList.layout = [this] (Rectangle<int> a)
        {
            const int h = jmin (32, a.getHeight() / jmax (1, sc::numLessons()));
            for (int i = 0; i < sc::numLessons(); ++i) buttons[(size_t) i].setBounds (a.removeFromTop (h).reduced (0, 1));
        };
        secList.resized();
    }
private:
    void show (int i)
    {
        buttons[(size_t) i].setToggleState (true, dontSendNotification);
        panel.setText (sc::lesson (i).title, sc::lesson (i).body, pal::amber);
    }
    Section secList;
    std::array<TextButton, 16> buttons;
    TextPanel panel;
    TextButton tryBtn;
};

// ---------------------------------------------------------------------------------------------
// CHECK page: topline coach (melody against the chords) and counterpoint checker (melody against the bass).
class CheckPage : public Page
{
public:
    explicit CheckPage (Ctx& c) : Page (c), secPick ("Section to check", pal::pink), secTop ("Topline coach", pal::pink), secCp ("Counterpoint checker", pal::teal)
    {
        for (auto* s : { &secPick, &secTop, &secCp }) addAndMakeVisible (*s);
        for (int i = 0; i < sc::kSections; ++i)
        {
            auto& b = pick[(size_t) i];
            b.setClickingTogglesState (false);
            b.onClick = [this, i] { ctx.shared.selSection = i; analysedFor = nullptr; refresh (true); };
            secPick.addAndMakeVisible (b);
            ctx.describe (b, "Check this section", "Runs the topline coach and the counterpoint checker on this section of the song.");
        }
        secTop.addAndMakeVisible (topPanel);
        secCp.addAndMakeVisible (cpPanel);
        topPanel.fontSize = 12.f; cpPanel.fontSize = 12.f;
        ctx.describe (topPanel, "Topline coach", "Judges the melody against the chords: chord tones on strong beats, leaps, range, hook rhythm and the ending, with a score and tips.");
        ctx.describe (cpPanel, "Counterpoint checker", "Compares melody and bass: parallel fifths and octaves, voice crossing and strong-beat half-step clashes.");
    }
    void resized() override
    {
        auto r = getLocalBounds();
        secPick.setBounds (r.removeFromTop (74)); r.removeFromTop (8);
        secTop.setBounds (r.removeFromLeft (r.getWidth() / 2 - 4)); r.removeFromLeft (8);
        secCp.setBounds (r);
        secPick.layout = [this] (Rectangle<int> a)
        {
            const int w = a.getWidth() / sc::kSections;
            for (int i = 0; i < sc::kSections; ++i) pick[(size_t) i].setBounds (a.removeFromLeft (w).reduced (2, 0));
        };
        secTop.layout = [this] (Rectangle<int> a) { topPanel.setBounds (a); };
        secCp.layout = [this] (Rectangle<int> a) { cpPanel.setBounds (a); };
        for (auto* s : { &secPick, &secTop, &secCp }) s->resized();
    }
    void refresh (bool) override
    {
        auto R = ctx.proc.getRendered();
        if (! R) return;
        for (int i = 0; i < sc::kSections; ++i)
        {
            const int kind = ctx.getInt (ids::secKind (i).toRawUTF8());
            auto& b = pick[(size_t) i];
            b.setButtonText (String (i + 1) + (kind == 0 ? "" : ". " + String (sc::sectionKindName (kind))));
            b.setColour (TextButton::buttonColourId, ctx.shared.selSection == i ? pal::pink.withAlpha (0.5f) : pal::panelHi);
            b.setColour (TextButton::textColourOffId, kind == 0 ? pal::dim : pal::text);
        }
        const int sel = jlimit (0, sc::kSections - 1, ctx.shared.selSection);
        if (analysedFor == R.get() && analysedSection == sel) return;
        analysedFor = R.get(); analysedSection = sel;
        const auto& st = R->settings;
        const auto& sec = st.sec[(size_t) sel];
        if (sec.kind == 0) { topPanel.setText ("Section is off", "Pick a section that is switched on (Song page).", pal::pink); cpPanel.setText ("Section is off", "", pal::teal); return; }
        const auto notes = sc::renderSection (st, sel);
        const double beats = sc::sectionBeats (sec);
        const auto top = sc::coachTopline (st, notes, beats);
        const auto cp = sc::checkCounterpoint (notes, beats);
        topPanel.setText ("Topline score " + String (top.score) + " / 100", format (top.findings), top.score >= 75 ? pal::teal : (top.score >= 50 ? pal::amber : pal::pink));
        cpPanel.setText (cp.issues == 0 ? "No problems found" : String (cp.issues) + (cp.issues == 1 ? " problem found" : " problems found"), format (cp.findings), cp.issues == 0 ? pal::teal : pal::pink);
    }
private:
    static String format (const std::vector<sc::Finding>& f)
    {
        String out; int n = 0;
        for (auto& x : f)
        {
            if (++n > 9) break;
            out << (x.sev == sc::Sev::Good ? "[OK]  " : x.sev == sc::Sev::Warn ? "[FIX] " : "[TIP] ") << x.title << "\n" << x.text << "\n\n";
        }
        return out;
    }
    Section secPick, secTop, secCp;
    std::array<TextButton, sc::kSections> pick;
    TextPanel topPanel, cpPanel;
    const void* analysedFor = nullptr;
    int analysedSection = -1;
};

std::unique_ptr<Page> makeCoachPage (Ctx& c) { return std::make_unique<CoachPage> (c); }
std::unique_ptr<Page> makeSongPage (Ctx& c) { return std::make_unique<SongPage> (c); }
std::unique_ptr<Page> makePartsPage (Ctx& c) { return std::make_unique<PartsPage> (c); }
std::unique_ptr<Page> makeLearnPage (Ctx& c) { return std::make_unique<LearnPage> (c); }
std::unique_ptr<Page> makeCheckPage (Ctx& c) { return std::make_unique<CheckPage> (c); }

} // namespace scui
