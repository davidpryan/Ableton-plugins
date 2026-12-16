#include "Pages.h"
#include "../Engine/MapIO.h"

namespace ceui {
using namespace juce;

namespace {
String noteNameFor (double n) { return MidiMessage::getMidiNoteName (jlimit (0, 127, roundToInt (n)), true, true, 3); }
String idn (const char* b, int i) { return String (b) + String (i); }

template <class... C> void addAll (Component& parent, C*... c) { (parent.addAndMakeVisible (*c), ...); }

void setParamValue (AudioProcessorValueTreeState& a, const String& id, float v)
{
    if (auto* p = a.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture(); }
}

uint64_t bit (const uint64_t* m, int n) { return (m[n / 64] >> (n % 64)) & 1ull; }

std::vector<int> notesFromMask (const uint64_t* m)
{
    std::vector<int> v;
    for (int n = 0; n < 128; ++n) if (bit (m, n)) v.push_back (n);
    return v;
}

// chord of progression slot `i` for naming purposes (mirrors the engine's rule for "Auto")
struct SlotInfo { int rootPc = 0; int type = 0; };
SlotInfo slotInfo (const ce::Settings& s, int i)
{
    const auto& sl = s.prog[(size_t) i];
    SlotInfo r; r.rootPc = (s.keyRoot + sl.rootOffset) % 12;
    if (sl.type >= 0) { r.type = sl.type; return r; }
    const auto cs = ce::chordScale (s.scale);
    int deg = -1; for (int d = 0; d < 7; ++d) if (cs[(size_t) d] == sl.rootOffset % 12) deg = d;
    std::vector<int> iv = deg >= 0 ? ce::diatonicIntervals (s.scale, deg, s.chordKind) : std::vector<int> { 0, 4, 7 };
    const auto id = ce::identifyIntervals (iv, r.rootPc);
    r.type = id.found ? id.type : 0;
    return r;
}
}

String Ctx::chordLabel (int key) const
{
    auto rc = preview.previewChord (key);
    if (! rc.valid || rc.notes.empty()) return {};
    bool fl = flats();
    if (rc.type >= 0 && String (ce::romanNumeral (rc.rootPc, rc.type, getInt (ids::keyRoot))).startsWith ("b")) fl = true;   // borrowed flat chords read better as Db, Eb...
    return String (ce::chordNameFromNotes (rc.notes, fl));
}
String Ctx::romanLabel (int key) const
{
    auto rc = preview.previewChord (key);
    if (! rc.valid || rc.type < 0) return {};
    return String (ce::romanNumeral (rc.rootPc, rc.type, getInt (ids::keyRoot)));
}

//==============================================================================
Rectangle<float> PadStrip::padRect (int pc) const
{
    static const int white[7] = { 0, 2, 4, 5, 7, 9, 11 };
    const float w = (float) getWidth() / 7.f, h = (float) getHeight();
    for (int i = 0; i < 7; ++i)
        if (white[i] == pc) return Rectangle<float> ((float) i * w, h * 0.5f, w, h * 0.5f).reduced (3.f, 2.f);
    static const int blackAfter[12] = { 0, 0, 0, 1, 0, 0, 3, 0, 4, 0, 5, 0 };      // white index left of the black key
    static const int blackIdx[12]   = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    (void) blackIdx;
    int left = 0;
    switch (pc) { case 1: left = 0; break; case 3: left = 1; break; case 6: left = 3; break; case 8: left = 4; break; default: left = 5; break; }
    (void) blackAfter;
    return Rectangle<float> ((float) (left + 1) * w - w * 0.5f, 0.f, w, h * 0.5f).reduced (3.f, 2.f);
}

int PadStrip::padAt (Point<int> p) const
{
    for (int pc : { 1, 3, 6, 8, 10 }) if (padRect (pc).contains (p.toFloat())) return pc;
    for (int pc : { 0, 2, 4, 5, 7, 9, 11 }) if (padRect (pc).contains (p.toFloat())) return pc;
    return -1;
}

void PadStrip::paint (Graphics& g)
{
    for (int pass = 0; pass < 2; ++pass)
        for (int pc = 0; pc < 12; ++pc)
        {
            const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
            if (black != (pass == 1)) continue;
            auto r = padRect (pc);
            const auto name = nameFor ? nameFor (pc) : String();
            const bool has = name.isNotEmpty();
            Colour c = black ? pal::panelHi : pal::panelHi.brighter (0.12f);
            if (! has) c = c.withAlpha (0.45f);
            if (lit[(size_t) pc] || pc == pressed) c = pal::teal;
            g.setColour (c);
            g.fillRoundedRectangle (r, 7.f);
            g.setColour (lit[(size_t) pc] || pc == pressed ? pal::teal.brighter() : pal::line);
            g.drawRoundedRectangle (r.reduced (0.5f), 7.f, 1.f);
            const bool on = lit[(size_t) pc] || pc == pressed;
            g.setColour (on ? pal::bg : (has ? pal::text : pal::dim));
            g.setFont (uiFont (has ? 17.f : 12.f, true));
            g.drawText (has ? name : String ("-"), r.toNearestInt().withTrimmedBottom (14), Justification::centred, true);
            if (romanFor)
            {
                g.setColour (on ? pal::bg.withAlpha (0.8f) : pal::teal);
                g.setFont (uiFont (11.f, true));
                g.drawText (romanFor (pc), r.toNearestInt().withTrimmedTop ((int) r.getHeight() - 20), Justification::centred, true);
            }
        }
}

void PadStrip::mouseDown (const MouseEvent& e)
{
    pressed = padAt (e.getPosition());
    if (pressed >= 0 && onPad) onPad (pressed, true);
    repaint();
}
void PadStrip::mouseUp (const MouseEvent&)
{
    if (pressed >= 0 && onPad) onPad (pressed, false);
    pressed = -1; repaint();
}

//==============================================================================
PlayPage::PlayPage (Ctx& c)
    : Page (c),
      kind (c.apvts, ids::chordKind, { "Triads", "7ths", "9ths", "11ths", "13ths", "Sus2", "Sus4", "Add9", "6ths", "Power" }, 5),
      spread (c.apvts, ids::spread, { "Close", "Open", "Drop 2", "Drop 3", "Dbl" }, 5),
      bass (c.apvts, ids::bass, { "Off", "Root -1", "Root -2", "Root+5th" }, 4, {}, pal::pink),
      strumDir (c.apvts, ids::strumDir, { "Up", "Down", "Alt", "Random" }, 4, {}, pal::pink),
      inversion (c.apvts, ids::inversion, "Inversion"), octave (c.apvts, ids::octave, "Octave"),
      chordOct (c.apvts, ids::chordOct, "Register", [] (double v) { return "C" + String ((int) v); }),
      strumMs (c.apvts, ids::strumMs, "Strum", [] (double v) { return String (roundToInt (v)) + " ms"; }, pal::pink),
      strumCurve (c.apvts, ids::strumCurve, "Curve", {}, pal::pink),
      velFixed (c.apvts, ids::velFixed, "Velocity", {}, pal::pink),
      humVel (c.apvts, ids::humVel, "Hum. vel", {}, pal::pink), humTime (c.apvts, ids::humTime, "Hum. time", {}, pal::pink),
      voiceLead (c.apvts, ids::voiceLead, "Voice leading"), fixedVel (c.apvts, ids::fixedVel, "Fixed velocity", pal::pink)
{
    addAll (*this, &display, &secSize, &secPads, &secVoice, &secDyn, &keys);
    secSize.addAndMakeVisible (kind);
    secPads.addAndMakeVisible (pads);
    for (auto* x : std::initializer_list<Component*> { &spread, &bass, &inversion, &octave, &chordOct, &voiceLead, &capSpread, &capBass }) secVoice.addAndMakeVisible (*x);
    for (auto* x : std::initializer_list<Component*> { &strumDir, &strumMs, &strumCurve, &velFixed, &humVel, &humTime, &fixedVel, &capDir }) secDyn.addAndMakeVisible (*x);

    secSize.layout = [this] (Rectangle<int> r) { kind.setBounds (r.reduced (0, 4)); };
    secPads.layout = [this] (Rectangle<int> r) { pads.setBounds (r); };
    secVoice.layout = [this] (Rectangle<int> r)
    {
        auto left = r.removeFromLeft (196);
        inversion.setBounds (left.removeFromLeft (64)); octave.setBounds (left.removeFromLeft (64)); chordOct.setBounds (left);
        auto top = r.removeFromTop (14); capSpread.setBounds (top);
        spread.setBounds (r.removeFromTop (28)); r.removeFromTop (4);
        auto cb = r.removeFromTop (14); capBass.setBounds (cb);
        bass.setBounds (r.removeFromTop (28)); r.removeFromTop (4);
        voiceLead.setBounds (r.removeFromTop (22));
    };
    secDyn.layout = [this] (Rectangle<int> r)
    {
        auto top = r.removeFromTop (14); capDir.setBounds (top.removeFromLeft (110));
        strumDir.setBounds (r.removeFromTop (28).removeFromLeft (200)); r.removeFromTop (6);
        auto row = r.removeFromTop (66);
        const int w = row.getWidth() / 5;
        strumMs.setBounds (row.removeFromLeft (w)); strumCurve.setBounds (row.removeFromLeft (w)); velFixed.setBounds (row.removeFromLeft (w));
        humVel.setBounds (row.removeFromLeft (w)); humTime.setBounds (row);
        fixedVel.setBounds (r.removeFromTop (22).removeFromLeft (150));
    };

    pads.nameFor = [this] (int pc) { return ctx.chordLabel (60 + pc); };
    pads.romanFor = [this] (int pc) { return ctx.romanLabel (60 + pc); };
    pads.onPad = [this] (int pc, bool down) { ctx.proc.auditionNote (60 + pc, down); };
    keys.onKey = [this] (int n, bool down) { ctx.proc.auditionNote (n, down); };
    keys.setHighlightRange (ctx.getInt (ids::trigLow), ctx.getInt (ids::trigHigh));

    ctx.describe (display, "Chord display", "Shows the chord that is sounding right now: its name, its Roman numeral in the current key, and the notes.");
    ctx.describe (kind, "Chord size", "How many notes each diatonic chord gets. Triads = 3 notes, 7ths/9ths/11ths/13ths stack more thirds, Sus2/Sus4 replace the third, Add9 adds a ninth to a triad, 6ths add a sixth, Power = root and fifth. Used by the Scale Keys source and by progression slots set to Auto.");
    ctx.describe (pads, "Chord pads", "One octave of chord pads. The white pads are the seven chords of your key; the black pads are borrowed chords (bII, bIII, #IV dim, bVI, bVII). Click and hold to hear a chord, or just play the matching keys on your keyboard.");
    ctx.describe (keys, "Keyboard", "Teal keys are the notes you play; pink keys are the notes Chord Engine is sending out. Click to audition. The lighter keys are the trigger range.");
    ctx.describe (spread, "Voicing", "How the chord notes are spread out. Close = stacked tightly, Open = every second note up an octave, Drop 2 / Drop 3 = jazz voicings, Doubled = root repeated an octave up.");
    ctx.describe (bass, "Bass note", "Adds a bass note under the chord: the root one or two octaves down, or root + fifth.");
    ctx.describeKnob (inversion, "Inversion", "Rotates the chord so a different note is on the bottom. Positive moves the lowest note up an octave, negative moves the top note down.");
    ctx.describeKnob (octave, "Octave", "Shifts the whole chord up or down in octaves.");
    ctx.describeKnob (chordOct, "Register", "Where the chord roots sit (Scale Keys and Progression sources). C2 is a good start for pads; go higher for leads.");
    ctx.describe (voiceLead, "Voice leading", "On: each new chord is placed in the inversion that moves the least from the previous chord, like a keyboard player would. Off: chords always use the same shape.");
    ctx.describe (strumDir, "Strum direction", "Order in which the chord notes start when Strum or Groove is the play style. Alt flips every strum.");
    ctx.describeKnob (strumMs, "Strum time", "Total time from the first to the last note of the chord (0 = all at once). Only used by the Strum and Groove styles.");
    ctx.describeKnob (strumCurve, "Strum curve", "Negative = notes bunch up at the start, positive = they speed up toward the end.");
    ctx.describeKnob (velFixed, "Velocity", "The velocity every chord note gets when Fixed velocity is on.");
    ctx.describeKnob (humVel, "Humanize velocity", "Random velocity differences between the notes of a chord.");
    ctx.describeKnob (humTime, "Humanize timing", "Tiny random delays so the notes of a chord do not land on exactly the same sample.");
    ctx.describe (fixedVel, "Fixed velocity", "On: ignore how hard you play and use the Velocity knob.");
}

void PlayPage::resized()
{
    display.setBounds (0, 0, 236, 100);
    secSize.setBounds (244, 0, 486, 100);
    secPads.setBounds (0, 106, 730, 124);
    secVoice.setBounds (0, 236, 430, 140);
    secDyn.setBounds (438, 236, 292, 140);
    keys.setBounds (0, 384, 730, 64);
}

void PlayPage::refresh (bool slow)
{
    auto& e = ctx.proc.engine;
    const uint64_t s[2] = { e.soundingMask[0].load(), e.soundingMask[1].load() }, in[2] = { e.inputMask[0].load(), e.inputMask[1].load() };
    keys.setActivity (s[0], s[1], in[0], in[1]);
    for (int pc = 0; pc < 12; ++pc)
    {
        bool l = false;
        for (int n = pc; n < 128; n += 12) if (bit (in, n)) { l = true; break; }
        pads.lit[(size_t) pc] = l;
    }
    pads.repaint();
    auto sounding = notesFromMask (s);
    if (sounding.empty())
    {
        const auto held = notesFromMask (in);
        if (! held.empty()) { auto rc = ctx.preview.previewChord (held.front()); if (rc.valid) sounding = rc.notes; }
    }
    if (sounding.size() >= 2)
    {
        const auto id = ce::identifyChord (sounding);
        String ns;
        for (int n : sounding) ns << String (ce::noteNameMidi (n, ctx.flats())) << "  ";
        display.set (String (ce::chordName (id, ctx.flats())), id.found ? String (ce::romanNumeral (id.rootPc, id.type, ctx.getInt (ids::keyRoot))) : String(),
                     ns.trim(), (s[0] | s[1]) != 0);
    }
    else display.set ({}, {}, {}, false);
    if (slow)
    {
        keys.setHighlightRange (ctx.getInt (ids::trigLow), ctx.getInt (ids::trigHigh));
        keys.repaint();
    }
}

//==============================================================================
MapPage::MapPage (Ctx& c)
    : Page (c), wrap (c.apvts, ids::mapWrap, "Wrap octaves"),
      baseKey (c.apvts, ids::mapWrapBase, "Base key", noteNameFor, pal::pink)
{
    addAll (*this, &secKey, &secSet, &secStrip, &keys);
    secStrip.addAndMakeVisible (strip);
    for (auto* x : std::initializer_list<Component*> { &rootBox, &typeBox, &learnBtn, &clearBtn, &copyBtn, &pasteBtn, &capRoot, &capType }) secKey.addAndMakeVisible (*x);
    for (auto* x : std::initializer_list<Component*> { &setBox, &fillBtn, &importBtn, &clearAllBtn, &wrap, &baseKey, &capSet }) secSet.addAndMakeVisible (*x);

    for (int i = 0; i < 12; ++i) rootBox.addItem (ce::pcName (i, false), i + 1);
    typeBox.addItem ("(no chord)", 1);
    for (int t = 0; t < ce::numChordTypes(); ++t) typeBox.addItem (String (ce::chordType (t).name) + "  " + ce::chordType (t).symbol, t + 2);
    for (int i = 0; i < ce::numChordSets(); ++i) setBox.addItem (ce::chordSetName (i), i + 1);
    setBox.setSelectedId (1, dontSendNotification);
    learnBtn.setClickingTogglesState (true);

    rootBox.onChange = [this] { applyChord(); };
    typeBox.onChange = [this] { applyChord(); };
    learnBtn.onClick = [this] { learning = learnBtn.getToggleState(); learned.clear(); learnHeld = false; };
    clearBtn.onClick = [this] { ctx.proc.clearMapChord (selectedKey); };
    copyBtn.onClick = [this]
    {
        clipboard.clear();
        const auto& mc = map.c[(size_t) selectedKey];
        for (int i = 0; i < mc.n; ++i) clipboard.push_back (mc.off[(size_t) i]);
    };
    pasteBtn.onClick = [this]
    {
        if (clipboard.empty()) return;
        std::vector<int> notes; for (int o : clipboard) notes.push_back (jlimit (0, 127, selectedKey + o));
        ctx.proc.setMapChord (selectedKey, notes);
    };
    fillBtn.onClick = [this] { fillFromSet(); };
    importBtn.onClick = [this] { showImport(); };
    clearAllBtn.onClick = [this] { ctx.proc.clearMap(); };

    keys.selected = selectedKey;
    keys.setLabels ([this] (int n) { const auto& mc = map.c[(size_t) jlimit (0, 127, n)]; if (mc.n == 0) return String(); std::vector<int> v; for (int i = 0; i < mc.n; ++i) v.push_back (n + mc.off[(size_t) i]); return String (ce::chordNameFromNotes (v, ctx.flats())); });
    keys.onKey = [this] (int n, bool down)
    {
        if (down) selectKey (n);
        if (! learning) ctx.proc.auditionNote (n, down);
    };

    secKey.layout = [this] (Rectangle<int> r)
    {
        auto top = r.removeFromTop (14); capRoot.setBounds (top.removeFromLeft (120)); capType.setBounds (top.removeFromLeft (200).withTrimmedLeft (4));
        auto row = r.removeFromTop (26);
        rootBox.setBounds (row.removeFromLeft (110)); row.removeFromLeft (6); typeBox.setBounds (row);
        r.removeFromTop (8);
        auto b1 = r.removeFromTop (28);
        learnBtn.setBounds (b1.removeFromLeft (140)); b1.removeFromLeft (6); clearBtn.setBounds (b1.removeFromLeft (80));
        r.removeFromTop (6);
        auto b2 = r.removeFromTop (28);
        copyBtn.setBounds (b2.removeFromLeft (80)); b2.removeFromLeft (6); pasteBtn.setBounds (b2.removeFromLeft (80));
    };
    secSet.layout = [this] (Rectangle<int> r)
    {
        capSet.setBounds (r.removeFromTop (14));
        setBox.setBounds (r.removeFromTop (26)); r.removeFromTop (8);
        auto left = r.removeFromLeft (170);
        fillBtn.setBounds (left.removeFromTop (28)); left.removeFromTop (6);
        importBtn.setBounds (left.removeFromTop (28)); left.removeFromTop (6);
        clearAllBtn.setBounds (left.removeFromTop (28));
        baseKey.setBounds (r.removeFromLeft (70)); wrap.setBounds (r.removeFromTop (26).withWidth (110));
    };
    secStrip.layout = [this] (Rectangle<int> r) { strip.setBounds (r.withTrimmedTop (2)); };

    ctx.describe (keys, "Chord map keyboard", "Click a key to select it (and hear its chord). Keys with a dot already have a chord. Every chord is stored relative to its key, so the same chord shape follows you if you wrap it to other octaves.");
    ctx.describe (rootBox, "Chord root", "The root note of the chord assigned to the selected key. It does not have to be the key itself: map D to an F chord if you like.");
    ctx.describe (typeBox, "Chord type", "Pick any of 32 chord types (triads, 7ths, 9ths, sus, altered...). Choose (no chord) to clear the key.");
    ctx.describe (learnBtn, "Learn from MIDI", "Switch on, then play a chord on your MIDI keyboard and let go. It is stored on the selected key and the selection moves up one key so you can keep going.");
    ctx.describe (clearBtn, "Clear key", "Removes the chord from the selected key.");
    ctx.describe (copyBtn, "Copy", "Copies the selected key's chord shape.");
    ctx.describe (pasteBtn, "Paste", "Pastes the copied chord shape onto the selected key.");
    ctx.describe (setBox, "Chord set", "Ready-made sets of 12 chords: chromatic major/minor/7th chords, in-key triads/7ths/9ths, neo-soul, jazz and more.");
    ctx.describe (fillBtn, "Fill 12 keys", "Writes the chosen chord set onto the 12 keys starting at the Base key.");
    ctx.describe (importBtn, "Import MIDI", "Reads a MIDI file, finds the chords in it (notes that start together) and maps them onto the keys starting at the Base key. Great for turning a progression clip into a playable chord set.");
    ctx.describe (clearAllBtn, "Clear all", "Empties the whole chord map.");
    ctx.describe (wrap, "Wrap octaves", "On: a key without its own chord plays the chord of the same note in the Base-key octave, moved to the right octave. So you only have to map one octave.");
    ctx.describeKnob (baseKey, "Base key", "First key of the mapped octave used for wrapping, Fill 12 keys and Import.");
}

void MapPage::Strip::paint (Graphics& g)
{
    auto& o = owner;
    const int base = o.ctx.getInt (ids::mapWrapBase);
    const int w = getWidth() / 12;
    for (int i = 0; i < 12; ++i)
    {
        auto c = Rectangle<int> (i * w + 2, 2, w - 4, getHeight() - 4);
        const int key = jlimit (0, 127, base + i);
        const bool sel = key == o.selectedKey;
        const auto& mc = o.map.c[(size_t) key];
        g.setColour (sel ? pal::teal.withAlpha (0.3f) : pal::panelHi);
        g.fillRoundedRectangle (c.toFloat(), 6.f);
        g.setColour (sel ? pal::teal : pal::line);
        g.drawRoundedRectangle (c.toFloat().reduced (0.5f), 6.f, 1.f);
        g.setColour (pal::dim);
        g.setFont (uiFont (10.f, true));
        g.drawText (noteNameFor (key), c.withHeight (16), Justification::centred);
        std::vector<int> v; for (int k = 0; k < mc.n; ++k) v.push_back (key + mc.off[(size_t) k]);
        g.setColour (mc.n ? pal::text : pal::dim);
        g.setFont (uiFont (mc.n ? 15.f : 11.f, true));
        g.drawText (mc.n ? String (ce::chordNameFromNotes (v, o.ctx.flats())) : String ("-"), c.withTrimmedTop (14), Justification::centred, true);
    }
}

void MapPage::Strip::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, 11, e.x / jmax (1, getWidth() / 12));
    const int key = jlimit (0, 127, owner.ctx.getInt (ids::mapWrapBase) + i);
    owner.selectKey (key);
    if (! owner.learning) { owner.ctx.proc.auditionNote (key, true); owner.pendingOff = key; }
}
void MapPage::Strip::mouseUp (const MouseEvent&)
{
    if (owner.pendingOff >= 0) { owner.ctx.proc.auditionNote (owner.pendingOff, false); owner.pendingOff = -1; }
}

void MapPage::resized()
{
    secKey.setBounds (0, 0, 360, 150);
    secSet.setBounds (368, 0, 362, 150);
    secStrip.setBounds (0, 158, 730, 78);
    keys.setBounds (0, 244, 730, 190);
    secKey.resized(); secSet.resized(); secStrip.resized();
}

void MapPage::selectKey (int key)
{
    selectedKey = jlimit (0, 127, key);
    keys.selected = selectedKey;
    const auto& mc = map.c[(size_t) selectedKey];
    ScopedValueSetter<bool> guard (suppress, true);
    if (mc.n > 0)
    {
        std::vector<int> v; for (int i = 0; i < mc.n; ++i) v.push_back (selectedKey + mc.off[(size_t) i]);
        const auto id = ce::identifyChord (v);
        rootBox.setSelectedId ((id.found ? id.rootPc : selectedKey % 12) + 1, dontSendNotification);
        typeBox.setSelectedId (id.found ? id.type + 2 : 1, dontSendNotification);
    }
    else
    {
        rootBox.setSelectedId (selectedKey % 12 + 1, dontSendNotification);
        typeBox.setSelectedId (1, dontSendNotification);
    }
    keys.repaint(); repaint();
}

void MapPage::applyChord()
{
    if (suppress) return;
    const int typeId = typeBox.getSelectedId();
    if (typeId <= 1) { ctx.proc.clearMapChord (selectedKey); return; }
    const int rootPc = jmax (1, rootBox.getSelectedId()) - 1;
    int d = ((rootPc - selectedKey) % 12 + 12) % 12; if (d > 6) d -= 12;
    const int root = selectedKey + d;
    const auto& t = ce::chordType (typeId - 2);
    std::vector<int> notes;
    for (int i = 0; i < t.count; ++i) if (root + t.iv[i] >= 0 && root + t.iv[i] <= 127) notes.push_back (root + t.iv[i]);
    ctx.proc.setMapChord (selectedKey, notes);
}

void MapPage::fillFromSet()
{
    const int base = ctx.getInt (ids::mapWrapBase);
    const int set = jmax (1, setBox.getSelectedId()) - 1;
    const auto chords = ce::buildChordSet (set, base % 12, ctx.getInt (ids::keyRoot), ctx.getInt (ids::scale));
    auto m = ctx.proc.getMap();
    for (int k = 0; k < 12; ++k)
    {
        auto& mc = m.c[(size_t) jlimit (0, 127, base + k)];
        mc = ce::MapChord {};
        mc.n = chords[(size_t) k].n;
        for (int i = 0; i < mc.n; ++i) mc.off[(size_t) i] = (int8_t) chords[(size_t) k].off[(size_t) i];
    }
    ctx.proc.undo.beginNewTransaction ("Fill chord set");
    ctx.proc.setMapFromString (String (ce::mapToString (m)));
    selectKey (base);
}

void MapPage::showImport()
{
    chooser = std::make_unique<FileChooser> ("Choose a MIDI file with chords", File::getSpecialLocation (File::userDocumentsDirectory), "*.mid;*.midi");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        FileInputStream in (f);
        MidiFile mf;
        if (! in.openedOk() || ! mf.readFrom (in)) return;
        const int ppq = mf.getTimeFormat() > 0 ? mf.getTimeFormat() : 480;
        struct N { double t; int note; };
        std::vector<N> notes;
        for (int t = 0; t < mf.getNumTracks(); ++t)
            if (auto* seq = mf.getTrack (t))
                for (auto* ev : *seq) if (ev->message.isNoteOn()) notes.push_back ({ ev->message.getTimeStamp(), ev->message.getNoteNumber() });
        std::sort (notes.begin(), notes.end(), [] (const N& a, const N& b) { return a.t != b.t ? a.t < b.t : a.note < b.note; });
        std::vector<std::vector<int>> chords;
        double start = -1e9;
        for (auto& n : notes)
        {
            if (n.t - start > ppq / 12.0) { chords.emplace_back(); start = n.t; }
            auto& c = chords.back();
            if (std::find (c.begin(), c.end(), n.note) == c.end()) c.push_back (n.note);
        }
        auto m = ctx.proc.getMap();
        const int base = ctx.getInt (ids::mapWrapBase);
        int slot = 0; std::vector<std::vector<int>> seen;
        for (auto& c : chords)
        {
            if (c.size() < 2 || slot >= 12) continue;
            std::vector<int> pcs; for (int n : c) pcs.push_back (n % 12);
            std::sort (pcs.begin(), pcs.end());
            if (std::find (seen.begin(), seen.end(), pcs) != seen.end()) continue;
            seen.push_back (pcs);
            const int key = jlimit (0, 127, base + slot++);
            const int lowest = *std::min_element (c.begin(), c.end());
            const int shift = 12 * roundToInt ((key - lowest) / 12.0);
            auto& mc = m.c[(size_t) key]; mc = ce::MapChord {};
            for (int n : c) if (mc.n < ce::kMaxChordNotes) mc.off[(size_t) mc.n++] = (int8_t) jlimit (-127, 127, n + shift - key);
        }
        if (slot > 0)
        {
            ctx.proc.undo.beginNewTransaction ("Import chords");
            ctx.proc.setMapFromString (String (ce::mapToString (m)));
            selectKey (base);
        }
    });
}

void MapPage::refresh (bool slow)
{
    auto& e = ctx.proc.engine;
    const uint64_t s[2] = { e.soundingMask[0].load(), e.soundingMask[1].load() }, in[2] = { e.inputMask[0].load(), e.inputMask[1].load() };
    keys.setActivity (s[0], s[1], in[0], in[1]);
    const auto cur = ctx.proc.apvts.state.getChildWithName ("ChordMap").getProperty ("data").toString();
    if (cur != mapStr || firstRefresh)
    {
        mapStr = cur; map = ctx.proc.getMap();
        std::array<bool, 128> mapped {};
        for (int k = 0; k < 128; ++k) mapped[(size_t) k] = map.c[(size_t) k].n > 0;
        keys.setMapped (mapped);
        if (firstRefresh) { firstRefresh = false; selectKey (jlimit (0, 127, ctx.getInt (ids::mapWrapBase))); }
        else selectKey (selectedKey);
        repaint();
    }
    if (learning)
    {
        const auto held = notesFromMask (in);
        if (! held.empty())
        {
            learnHeld = true;
            for (int n : held) if (std::find (learned.begin(), learned.end(), n) == learned.end()) learned.push_back (n);
        }
        else if (learnHeld)
        {
            learnHeld = false;
            if (learned.size() >= 2) { ctx.proc.setMapChord (selectedKey, learned); selectKey (selectedKey + 1); }
            learned.clear();
        }
    }
    if (slow) repaint (secStrip.getBounds());
}

//==============================================================================
ArpPage::ArpPage (Ctx& c)
    : Page (c),
      pattern (c.apvts, ids::arpPattern, { "Up", "Down", "Up-Down", "Down-Up", "Up & Down", "Converge", "Diverge", "Random", "Walk", "Chord", "Thumb Up", "Pinky Up", "Cascade" }, 5),
      rate (c.apvts, ids::arpRate, { "1/4", "1/8", "1/16", "1/32" }, 4, {}, pal::pink),
      feel (c.apvts, ids::arpFeel, { "Straight", "Triplet", "Dotted" }, 3, {}, pal::pink),
      octaves (c.apvts, ids::arpOctaves, { "1", "2", "3", "4" }, 4, { 1, 2, 3, 4 }, pal::pink),
      gate (c.apvts, ids::arpGate, "Gate", {}, pal::pink), swing (c.apvts, ids::arpSwing, "Swing", {}, pal::pink),
      hum (c.apvts, ids::arpHum, "Humanize", {}, pal::pink), steps (c.apvts, ids::arpLen, "Steps", {}, pal::pink),
      hold (c.apvts, ids::hold, "Hold (latch)"), retrig (c.apvts, ids::arpRetrig, "Restart on new chord"),
      laneOn (c.apvts, "aOn", 16, LaneEditor::Toggle, 0, 1, pal::teal, "On"),
      laneNote (c.apvts, "aIdx", 16, LaneEditor::IntRange, 0, 8, pal::violet, "Note"),
      laneOct (c.apvts, "aOct", 16, LaneEditor::IntRange, -2, 2, pal::amber, "Octave"),
      laneVel (c.apvts, "aVel", 16, LaneEditor::Value, 0, 1, pal::teal, "Velocity"),
      laneGate (c.apvts, "aGate", 16, LaneEditor::Value, 0.1f, 2, pal::pink, "Gate")
{
    addAll (*this, &secPattern, &secTime, &secLanes);
    secPattern.addAndMakeVisible (pattern);
    for (auto* x : std::initializer_list<Component*> { &rate, &feel, &octaves, &gate, &swing, &hum, &steps, &capRate, &capFeel, &capOct }) secTime.addAndMakeVisible (*x);
    for (auto* x : std::initializer_list<Component*> { &laneOn, &laneNote, &laneOct, &laneVel, &laneGate, &randomBtn, &resetBtn, &hold, &retrig }) secLanes.addAndMakeVisible (*x);
    laneNote.valueText = [] (float v) { return v < 0.5f ? String ("auto") : String ((int) v); };
    laneOct.valueText = [] (float v) { return v > 0.f ? "+" + String ((int) v) : String ((int) v); };
    laneGate.valueText = [] (float v) { return String (v, 1); };

    secPattern.layout = [this] (Rectangle<int> r) { pattern.setBounds (r.reduced (0, 4)); };
    secTime.layout = [this] (Rectangle<int> r)
    {
        capRate.setBounds (r.removeFromTop (12)); rate.setBounds (r.removeFromTop (24)); r.removeFromTop (2);
        capFeel.setBounds (r.removeFromTop (12)); feel.setBounds (r.removeFromTop (24)); r.removeFromTop (2);
        capOct.setBounds (r.removeFromTop (12)); octaves.setBounds (r.removeFromTop (24)); r.removeFromTop (2);
        const int w = r.getWidth() / 4;
        gate.setBounds (r.removeFromLeft (w)); swing.setBounds (r.removeFromLeft (w)); hum.setBounds (r.removeFromLeft (w)); steps.setBounds (r);
    };
    secLanes.layout = [this] (Rectangle<int> r)
    {
        auto top = r.removeFromTop (24);
        retrig.setBounds (top.removeFromLeft (190)); hold.setBounds (top.removeFromLeft (130));
        resetBtn.setBounds (top.removeFromRight (100)); top.removeFromRight (6); randomBtn.setBounds (top.removeFromRight (100));
        r.removeFromTop (2);
        const int h = r.getHeight() / 5;
        laneOn.setBounds (r.removeFromTop (h)); laneNote.setBounds (r.removeFromTop (h)); laneOct.setBounds (r.removeFromTop (h));
        laneVel.setBounds (r.removeFromTop (h)); laneGate.setBounds (r);
    };
    randomBtn.onClick = [this] { ctx.proc.randomizeArp(); };
    resetBtn.onClick = [this]
    {
        ctx.proc.undo.beginNewTransaction ("Reset arp lanes");
        for (int i = 0; i < 16; ++i)
        {
            setParamValue (ctx.apvts, idn ("aOn", i), 1.f); setParamValue (ctx.apvts, idn ("aOct", i), 0.f); setParamValue (ctx.apvts, idn ("aIdx", i), 0.f);
            setParamValue (ctx.apvts, idn ("aVel", i), 1.f); setParamValue (ctx.apvts, idn ("aGate", i), 1.f);
        }
    };

    ctx.describe (pattern, "Arp pattern", "The order the chord notes are played in. Up/Down/Up-Down/Down-Up are the classics; Converge goes outside-in, Diverge inside-out, Random picks any note, Walk drifts up and down one note at a time, Chord plays all notes together, Thumb Up/Pinky Up alternate the lowest or highest note with a climb, Cascade overlaps rising pairs.");
    ctx.describe (rate, "Rate", "Step length, synced to the host tempo. 1/16 is a normal arp speed.");
    ctx.describe (feel, "Feel", "Straight = even steps, Triplet = three per beat division, Dotted = 1.5x longer steps.");
    ctx.describe (octaves, "Octave range", "How many octaves the arp climbs through before repeating.");
    ctx.describeKnob (gate, "Gate", "Note length as a fraction of a step. Under 1 = short staccato notes, over 1 = notes overlap (legato).");
    ctx.describeKnob (swing, "Swing", "Delays every second step for a shuffled feel.");
    ctx.describeKnob (hum, "Humanize", "Random timing and velocity wobble. Same seed = same result.");
    ctx.describeKnob (steps, "Steps", "How many steps the lanes below use before they loop (1 to 16). Use odd lengths for polyrhythmic patterns.");
    ctx.describe (hold, "Hold", "Latches the chord: keep playing after you let go. The next key press replaces it.");
    ctx.describe (retrig, "Restart on new chord", "On: the pattern starts from its first step whenever you play a chord from silence. Off: the pattern keeps running underneath.");
    ctx.describe (laneOn, "Step on/off lane", "Click steps to turn them into rests. Drag across to paint.");
    ctx.describe (laneNote, "Chord note lane", "Force a step to play a specific chord note (1 = lowest). 'auto' lets the pattern decide.");
    ctx.describe (laneOct, "Octave lane", "Shifts a step up or down by whole octaves for jumpy, bouncing arps.");
    ctx.describe (laneVel, "Velocity lane", "Accent or soften individual steps.");
    ctx.describe (laneGate, "Gate lane", "Make single steps shorter or longer than the main Gate setting.");
    ctx.describe (randomBtn, "Randomize", "Fills the lanes with a fresh random variation (rests, accents, octave jumps).");
    ctx.describe (resetBtn, "Reset lanes", "Puts every lane back to its default.");
}

void ArpPage::resized()
{
    secPattern.setBounds (0, 0, 380, 196);
    secTime.setBounds (388, 0, 342, 196);
    secLanes.setBounds (0, 204, 730, 244);
    secPattern.resized(); secTime.resized(); secLanes.resized();
}

void ArpPage::refresh (bool slow)
{
    const int len = ctx.getInt (ids::arpLen);
    const int step = ctx.proc.engine.uiArpStep.load();
    const bool arp = ctx.getInt (ids::style) == ce::StyleArp;
    for (auto* l : { &laneOn, &laneNote, &laneOct, &laneVel, &laneGate }) { l->setActiveLength (len); l->setPlayStep (arp ? step : -1); l->refresh(); }
    (void) slow;
}

//==============================================================================
GroovePage::GroovePage (Ctx& c)
    : Page (c),
      rate (c.apvts, ids::gvRate, { "1/4", "1/8", "1/16", "1/32" }, 4, {}, pal::pink),
      feel (c.apvts, ids::gvFeel, { "Straight", "Triplet", "Dotted" }, 3, {}, pal::pink),
      swing (c.apvts, ids::gvSwing, "Swing", {}, pal::pink), gate (c.apvts, ids::gvGate, "Gate", {}, pal::pink),
      steps (c.apvts, ids::gvLen, "Steps", {}, pal::pink), humTime (c.apvts, ids::humTime, "Humanize", {}, pal::pink),
      strumMs (c.apvts, ids::strumMs, "Strum", [] (double v) { return String (roundToInt (v)) + " ms"; }, pal::pink),
      hold (c.apvts, ids::hold, "Hold (latch)"),
      laneHit (c.apvts, "gOn", 16, LaneEditor::Toggle, 0, 1, pal::teal, "Hit"),
      laneVel (c.apvts, "gVel", 16, LaneEditor::Value, 0, 1, pal::teal, "Velocity"),
      laneLen (c.apvts, "gLen", 16, LaneEditor::IntRange, 1, 8, pal::amber, "Length")
{
    addAll (*this, &secPresets, &secTime, &secLanes);
    for (int i = 0; i < ce::numRhythmPresets(); ++i)
    {
        auto b = std::make_unique<TextButton> (ce::rhythmPreset (i).name);
        b->onClick = [this, i]
        {
            ctx.proc.applyRhythmPreset (i);
            if (ctx.getInt (ids::style) != ce::StyleGroove) setParamValue (ctx.apvts, ids::style, (float) ce::StyleGroove);
        };
        secPresets.addAndMakeVisible (*b);
        ctx.describe (*b, ce::rhythmPreset (i).name, String ("Loads this chord rhythm into the pattern below and switches the play style to Groove. Pattern: ") + ce::rhythmPreset (i).steps);
        presetBtns.push_back (std::move (b));
    }
    for (auto* x : std::initializer_list<Component*> { &rate, &feel, &swing, &gate, &steps, &humTime, &strumMs, &capRate, &capFeel }) secTime.addAndMakeVisible (*x);
    for (auto* x : std::initializer_list<Component*> { &laneHit, &laneVel, &laneLen, &randomBtn, &complexity, &capCx, &hold }) secLanes.addAndMakeVisible (*x);
    complexity.setSliderStyle (Slider::LinearHorizontal); complexity.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    complexity.setRange (0.0, 1.0); complexity.setValue (0.5);
    complexity.setColour (Slider::thumbColourId, pal::pink); complexity.setColour (Slider::trackColourId, pal::line);
    laneLen.valueText = [] (float v) { return String ((int) v); };

    secPresets.layout = [this] (Rectangle<int> r)
    {
        const int cols = 4, rows = 4, gap = 4;
        const int w = (r.getWidth() - gap * (cols - 1)) / cols, h = (r.getHeight() - gap * (rows - 1)) / rows;
        for (size_t i = 0; i < presetBtns.size(); ++i)
            presetBtns[i]->setBounds (r.getX() + (int) (i % cols) * (w + gap), r.getY() + (int) (i / cols) * (h + gap), w, h);
    };
    secTime.layout = [this] (Rectangle<int> r)
    {
        capRate.setBounds (r.removeFromTop (12)); rate.setBounds (r.removeFromTop (24)); r.removeFromTop (2);
        capFeel.setBounds (r.removeFromTop (12)); feel.setBounds (r.removeFromTop (24)); r.removeFromTop (6);
        const int w = r.getWidth() / 5;
        swing.setBounds (r.removeFromLeft (w)); gate.setBounds (r.removeFromLeft (w)); steps.setBounds (r.removeFromLeft (w));
        humTime.setBounds (r.removeFromLeft (w)); strumMs.setBounds (r);
    };
    secLanes.layout = [this] (Rectangle<int> r)
    {
        auto top = r.removeFromTop (26);
        hold.setBounds (top.removeFromLeft (130));
        randomBtn.setBounds (top.removeFromRight (100)); top.removeFromRight (8);
        complexity.setBounds (top.removeFromRight (150)); capCx.setBounds (top.removeFromRight (70));
        r.removeFromTop (4);
        laneHit.setBounds (r.removeFromTop (44)); r.removeFromTop (4);
        laneVel.setBounds (r.removeFromTop (88)); r.removeFromTop (4);
        laneLen.setBounds (r.removeFromTop (60));
    };
    randomBtn.onClick = [this]
    {
        ctx.proc.randomizeGroove ((float) complexity.getValue());
        if (ctx.getInt (ids::style) != ce::StyleGroove) setParamValue (ctx.apvts, ids::style, (float) ce::StyleGroove);
    };
    ctx.describe (rate, "Rate", "Step length of the chord rhythm grid, synced to the host tempo.");
    ctx.describe (feel, "Feel", "Straight, triplet or dotted steps.");
    ctx.describeKnob (swing, "Swing", "Delays every second step for a shuffled groove.");
    ctx.describeKnob (gate, "Gate", "How long chords ring relative to their length in steps. 1.0 = until the next step.");
    ctx.describeKnob (steps, "Steps", "How many steps of the pattern are used before it loops (1 to 16).");
    ctx.describeKnob (humTime, "Humanize", "Small random timing and velocity changes so the groove breathes.");
    ctx.describeKnob (strumMs, "Strum", "Spreads the notes of each chord hit over a few milliseconds for a played-by-hand feel.");
    ctx.describe (hold, "Hold", "Latches the chord so the groove keeps playing after you let go.");
    ctx.describe (laneHit, "Hit lane", "Click steps to place chord hits. Drag across to paint.");
    ctx.describe (laneVel, "Velocity lane", "How hard each hit plays. Make accents and ghost hits.");
    ctx.describe (laneLen, "Length lane", "How many steps a hit sustains. Long lengths make held pads between stabs.");
    ctx.describe (randomBtn, "Randomize", "Writes a new random rhythm. The Complexity slider sets how busy it is.");
    ctx.describe (complexity, "Complexity", "Low = sparse and simple, high = busy and syncopated.");
}

void GroovePage::resized()
{
    secPresets.setBounds (0, 0, 430, 176);
    secTime.setBounds (438, 0, 292, 176);
    secLanes.setBounds (0, 184, 730, 264);
    secPresets.resized(); secTime.resized(); secLanes.resized();
}
void GroovePage::refresh (bool)
{
    const int len = ctx.getInt (ids::gvLen);
    const int step = ctx.proc.engine.uiGrooveStep.load();
    const bool on = ctx.getInt (ids::style) == ce::StyleGroove;
    for (auto* l : { &laneHit, &laneVel, &laneLen }) { l->setActiveLength (len); l->setPlayStep (on ? step : -1); l->refresh(); }
}

//==============================================================================
class ProgPage::Card : public Component
{
public:
    Card (ProgPage& o, int i) : owner (o), index (i)
    {
        for (auto* b : { &rootBtn, &typeBtn, &beatsBtn }) { addAndMakeVisible (*b); b->setConnectedEdges (0); }
        addAndMakeVisible (lockBtn);
        lockBtn.setButtonText ("Lock");
        lockAtt = std::make_unique<ButtonParameterAttachment> (*o.ctx.apvts.getParameter (idn ("pLock", i)), lockBtn);
        rootBtn.onClick = [this] { rootMenu(); };
        typeBtn.onClick = [this] { typeMenu(); };
        beatsBtn.onClick = [this] { beatsMenu(); };
    }
    void refresh()
    {
        const auto s = owner.ctx.proc.buildSettings();
        const auto info = slotInfo (s, index);
        const bool flats = ce::keyUsesFlats (s.keyRoot, s.scale);
        const String nm = String (ce::pcName (info.rootPc, flats)) + ce::chordType (info.type).symbol;
        const String rn = String (ce::romanNumeral (info.rootPc, info.type, s.keyRoot));
        const String rb = ce::pcName (info.rootPc, flats), tb = s.prog[(size_t) index].type < 0 ? String ("Auto") : String (ce::chordType (info.type).name);
        const String bb = String (s.prog[(size_t) index].beats) + (s.prog[(size_t) index].beats == 1 ? " beat" : " beats");
        const bool act = owner.ctx.proc.engine.activeSlot.load() == index;
        const bool dim = index >= s.progLen;
        if (nm != name || rn != roman || act != active || dim != dimmed || rb != rootBtn.getButtonText() || tb != typeBtn.getButtonText() || bb != beatsBtn.getButtonText())
        {
            name = nm; roman = rn; active = act; dimmed = dim;
            rootBtn.setButtonText (rb); typeBtn.setButtonText (tb); beatsBtn.setButtonText (bb);
            setAlpha (dim ? 0.4f : 1.f);
            repaint();
        }
    }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.f);
        const bool sel = owner.selected == index;
        g.setColour (active ? pal::pink.withAlpha (0.35f) : pal::panelHi);
        g.fillRoundedRectangle (r, 8.f);
        g.setColour (sel ? pal::teal : (active ? pal::pink : pal::line));
        g.drawRoundedRectangle (r.reduced (0.5f), 8.f, sel ? 2.f : 1.f);
        g.setColour (pal::dim); g.setFont (uiFont (10.f, true));
        g.drawText (String (index + 1), 8, 4, 20, 12, Justification::centredLeft);
        g.setColour (pal::teal); g.setFont (uiFont (13.f, true));
        g.drawText (roman, getLocalBounds().withTrimmedTop (4).withHeight (18), Justification::centred, true);
        g.setColour (pal::text); g.setFont (uiFont (22.f, true));
        g.drawText (name, getLocalBounds().withTrimmedTop (20).withHeight (30), Justification::centred, true);
    }
    void mouseDown (const MouseEvent&) override { owner.selected = index; owner.lastSel = -1; owner.repaint(); for (auto& c : owner.cards) c->repaint(); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (5, 0).withTrimmedTop (52).withTrimmedBottom (4);
        const int h = r.getHeight() / 4 - 2;
        rootBtn.setBounds (r.removeFromTop (h)); r.removeFromTop (2);
        typeBtn.setBounds (r.removeFromTop (h)); r.removeFromTop (2);
        beatsBtn.setBounds (r.removeFromTop (h)); r.removeFromTop (2);
        lockBtn.setBounds (r);
    }
private:
    void rootMenu()
    {
        owner.selected = index;
        PopupMenu m; const auto s = owner.ctx.proc.buildSettings(); const bool flats = ce::keyUsesFlats (s.keyRoot, s.scale);
        for (int off = 0; off < 12; ++off)
            m.addItem (off + 1, String (ce::pcName ((s.keyRoot + off) % 12, flats)) + "   " + ce::romanNumeral ((s.keyRoot + off) % 12, 0, s.keyRoot),
                       true, s.prog[(size_t) index].rootOffset == off);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&rootBtn), [this, safe = SafePointer<Card> (this)] (int r)
        { if (safe != nullptr && r > 0) { const auto s = owner.ctx.proc.buildSettings(); owner.ctx.proc.setProgSlot (index, r - 1, s.prog[(size_t) index].type, s.prog[(size_t) index].beats); } });
    }
    void typeMenu()
    {
        owner.selected = index;
        PopupMenu m; const auto s = owner.ctx.proc.buildSettings();
        m.addItem (1, "Auto (diatonic)", true, s.prog[(size_t) index].type < 0);
        m.addSeparator();
        for (int t = 0; t < ce::numChordTypes(); ++t)
            m.addItem (t + 2, String (ce::chordType (t).name) + "   " + ce::chordType (t).symbol, true, s.prog[(size_t) index].type == t);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&typeBtn), [this, safe = SafePointer<Card> (this)] (int r)
        { if (safe != nullptr && r > 0) { const auto s = owner.ctx.proc.buildSettings(); owner.ctx.proc.setProgSlot (index, s.prog[(size_t) index].rootOffset, r - 2, s.prog[(size_t) index].beats); } });
    }
    void beatsMenu()
    {
        owner.selected = index;
        PopupMenu m; const auto s = owner.ctx.proc.buildSettings();
        const int opts[] = { 1, 2, 3, 4, 6, 8, 12, 16 };
        for (int b : opts) m.addItem (b, String (b) + (b == 1 ? " beat" : " beats") + (b % 4 == 0 ? String ("  (") + String (b / 4) + (b == 4 ? " bar)" : " bars)") : String()), true, s.prog[(size_t) index].beats == b);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&beatsBtn), [this, safe = SafePointer<Card> (this)] (int r)
        { if (safe != nullptr && r > 0) { const auto s = owner.ctx.proc.buildSettings(); owner.ctx.proc.setProgSlot (index, s.prog[(size_t) index].rootOffset, s.prog[(size_t) index].type, r); } });
    }
    ProgPage& owner; int index;
    TextButton rootBtn, typeBtn, beatsBtn; ToggleButton lockBtn;
    std::unique_ptr<ButtonParameterAttachment> lockAtt;
    String name, roman; bool active = false, dimmed = false;
};

ProgPage::ProgPage (Ctx& c)
    : Page (c), genre (c.apvts, ids::genGenre),
      complexity (c.apvts, ids::genComplexity, "Complexity"), beats (c.apvts, ids::genBeats, "Beats each"),
      length (c.apvts, ids::progLen, { "1", "2", "3", "4", "5", "6", "7", "8" }, 8, { 1, 2, 3, 4, 5, 6, 7, 8 }),
      mode (c.apvts, ids::progMode, { "Follow transport", "Play from keys" }, 2, {}, pal::pink),
      drag ([this] { return ctx.proc.createMidiExportFile(); }),
      bars (c.apvts, ids::exportBars, { "1", "2", "4", "8", "16" }, 5, { 1, 2, 4, 8, 16 }, pal::pink)
{
    for (int i = 0; i < ce::kMaxProgSlots; ++i) { cards.push_back (std::make_unique<Card> (*this, i)); addAndMakeVisible (*cards.back()); }
    addAll (*this, &secGen, &secPlay, &secCircle, &secIdeas);
    for (auto* x : std::initializer_list<Component*> { &genre, &complexity, &beats, &length, &generateBtn, &rerollBtn, &capGenre, &capLen }) secGen.addAndMakeVisible (*x);
    for (auto* x : std::initializer_list<Component*> { &mode, &auditionBtn, &drag, &bars, &capMode, &capBars }) secPlay.addAndMakeVisible (*x);
    secCircle.addAndMakeVisible (circle);
    secIdeas.addAndMakeVisible (capIdeas);
    auditionBtn.setClickingTogglesState (true);
    auditionAtt = std::make_unique<ButtonParameterAttachment> (*c.apvts.getParameter (ids::audition), auditionBtn);
    auditionBtn.setColour (TextButton::buttonOnColourId, pal::pink);

    secGen.layout = [this] (Rectangle<int> r)
    {
        capGenre.setBounds (r.removeFromTop (12));
        auto row = r.removeFromTop (26); genre.setBounds (row.removeFromLeft (200)); row.removeFromLeft (8);
        generateBtn.setBounds (row.removeFromLeft (92)); row.removeFromLeft (4); rerollBtn.setBounds (row.removeFromLeft (100));
        r.removeFromTop (4);
        auto k = r.removeFromRight (140);
        complexity.setBounds (k.removeFromLeft (70)); beats.setBounds (k);
        capLen.setBounds (r.removeFromTop (12)); length.setBounds (r.removeFromTop (28).removeFromLeft (250));
    };
    secPlay.layout = [this] (Rectangle<int> r)
    {
        capMode.setBounds (r.removeFromTop (12)); mode.setBounds (r.removeFromTop (26)); r.removeFromTop (6);
        auto row = r.removeFromTop (60);
        auditionBtn.setBounds (row.removeFromLeft (90).reduced (0, 10)); row.removeFromLeft (8);
        drag.setBounds (row.removeFromLeft (110)); row.removeFromLeft (8);
        auto bb = row; capBars.setBounds (bb.removeFromTop (12)); bars.setBounds (bb.removeFromTop (26));
    };
    secCircle.layout = [this] (Rectangle<int> r) { circle.setBounds (r); };
    secIdeas.layout = [this] (Rectangle<int> r)
    {
        capIdeas.setBounds (r.removeFromTop (14)); r.removeFromTop (6);
        const int w = 96, gap = 6;
        for (size_t i = 0; i < ideaBtns.size(); ++i)
            ideaBtns[i]->setBounds (r.getX() + (int) (i % 5) * (w + gap), r.getY() + (int) (i / 5) * 38, w, 32);
    };
    generateBtn.onClick = [this] { ctx.proc.regenerateProgression (true); };
    rerollBtn.onClick = [this]
    {
        ctx.proc.undo.beginNewTransaction ("Clear locks");
        for (int i = 0; i < ce::kMaxProgSlots; ++i) setParamValue (ctx.apvts, idn ("pLock", i), 0.f);
    };
    rerollBtn.setButtonText ("Unlock all");
    ctx.describe (genre, "Genre", "Style of progression to generate. 'Any' walks through chord-to-chord probabilities; the others pick from hand-written progressions of that style.");
    ctx.describeKnob (complexity, "Complexity", "Low = plain triads. Higher adds 7ths and 9ths, then borrowed chords and secondary dominants (a V7 that leads to the next chord).");
    ctx.describeKnob (beats, "Beats per chord", "Length given to each generated chord (4 = one bar).");
    ctx.describe (length, "Chords", "How many of the eight slots are used.");
    ctx.describe (generateBtn, "Generate", "Creates a new progression in the chosen genre and key. Locked chords stay where they are, so you can keep what you like and re-roll the rest.");
    ctx.describe (rerollBtn, "Unlock all", "Removes the Lock from every chord.");
    ctx.describe (mode, "Playback mode", "Follow transport: the progression plays by itself whenever the host plays. Play from keys: the white keys C D E F G A B play chords 1 to 7 and C# plays chord 8.");
    ctx.describe (auditionBtn, "Audition", "Plays the progression without the host running, so you can hear it while you edit.");
    ctx.describe (drag, "Drag MIDI", "Drag this pad onto a MIDI track or clip slot in Live to drop the progression, rendered with the current play style and voicing, as a MIDI clip.");
    ctx.describe (bars, "Export length", "How many bars the exported clip covers. The progression loops to fill them.");
    ctx.describe (circle, "Circle of fifths", "The key, its scale notes and the path your progression takes around the circle. Numbers mark the chord order.");
    for (int i = 0; i < ce::kMaxProgSlots; ++i)
        ctx.describe (*cards[(size_t) i], "Chord " + String (i + 1), "Click the card to select it. Use the buttons to change its root, chord type and length, and Lock to protect it from the generator. The Roman numeral shows its function in the key.");
}

ProgPage::~ProgPage() = default;

void ProgPage::resized()
{
    const int w = (730 - 7 * 6) / 8;
    for (int i = 0; i < 8; ++i) cards[(size_t) i]->setBounds (i * (w + 6), 0, w, 136);
    secGen.setBounds (0, 144, 400, 130);
    secPlay.setBounds (408, 144, 322, 130);
    secCircle.setBounds (0, 282, 214, 166);
    secIdeas.setBounds (222, 282, 508, 166);
    secGen.resized(); secPlay.resized(); secCircle.resized(); secIdeas.resized();
}

void ProgPage::paint (Graphics&) {}

void ProgPage::showSuggestions()
{
    for (auto& b : ideaBtns) secIdeas.removeChildComponent (b.get());
    ideaBtns.clear(); ideaTokens.clear();
    const auto s = ctx.proc.buildSettings();
    const auto info = slotInfo (s, selected);
    const bool minor = ce::scaleIsMinorish (s.scale);
    const auto toks = ce::suggestNext (s.prog[(size_t) selected].rootOffset, info.type, minor);
    const bool flats = ce::keyUsesFlats (s.keyRoot, s.scale);
    capIdeas.text = "After " + String (ce::pcName (info.rootPc, flats)) + ce::chordType (info.type).symbol + "  -  click to put it in chord " + String (jmin (selected + 2, 8));
    for (size_t i = 0; i < toks.size() && i < 10; ++i)
    {
        int off = 0, type = 0;
        if (! ce::parseNumeral (toks[i], off, type, minor)) continue;
        auto b = std::make_unique<TextButton> (String (toks[i]) + "  " + ce::pcName ((s.keyRoot + off) % 12, flats) + ce::chordType (type).symbol);
        const int target = jmin (selected + 1, 7);
        b->onClick = [this, off, type, target]
        {
            const auto st = ctx.proc.buildSettings();
            ctx.proc.setProgSlot (target, off, type, st.prog[(size_t) target].beats);
            if (target >= st.progLen) setParamValue (ctx.apvts, ids::progLen, (float) (target + 1));
            selected = target; lastSel = -1;
        };
        secIdeas.addAndMakeVisible (*b);
        ideaBtns.push_back (std::move (b));
        ideaTokens.push_back (toks[i]);
    }
    secIdeas.resized();
    capIdeas.repaint();
}

void ProgPage::refresh (bool slow)
{
    for (auto& c : cards) c->refresh();
    const auto s = ctx.proc.buildSettings();
    std::vector<int> roots;
    for (int i = 0; i < s.progLen; ++i) roots.push_back (s.prog[(size_t) i].rootOffset);
    circle.set (s.keyRoot, s.scale, roots, ctx.proc.engine.activeSlot.load());
    String sig; sig << selected << ":" << s.prog[(size_t) selected].rootOffset << ":" << s.prog[(size_t) selected].type << ":" << s.scale << ":" << s.keyRoot << ":" << s.chordKind;
    if (sig != lastSig || lastSel != selected) { lastSig = sig; lastSel = selected; showSuggestions(); }
    (void) slow;
}

} // namespace ceui
