#include "PluginEditor.h"
#include "Visualizer.h"
#include "../Engine/Genres.h"
#include <map>


using namespace juce;
using namespace hrui;

//==============================================================================
namespace
{
String noteName (double n)
{
    const int v = jlimit (0, 127, roundToInt (n));
    return MidiMessage::getMidiNoteName (v, true, true, 3) + "  (" + String (v) + ")";
}

// A flat vector describing everything that affects the generated cycle (Settings has no operator==).
std::vector<double> signatureOf (const hat::Settings& s)
{
    std::vector<double> v { (double) (int) s.pattern, (double) s.rate, (double) s.feel, (double) s.cycleBeats,
        (double) s.ratchetCount, s.swing, s.gate, s.gateRamp, (double) s.velStart, (double) s.velEnd, s.velCurve,
        s.accent, s.humanizeVel, s.humanizeTime, s.pitchStart, s.pitchEnd, s.pitchCurve, s.pitchQuantize ? 1.0 : 0.0,
        s.probability, s.density, (double) s.seed };
    for (int i = 0; i < hat::kGridSteps; ++i)
    {
        v.push_back (s.gridOn[(size_t) i] ? 1.0 : 0.0);
        v.push_back (s.gridVel[(size_t) i]);
        v.push_back ((double) s.gridRatchet[(size_t) i]);
    }
    return v;
}

class Caption : public Component
{
public:
    explicit Caption (const String& t) : text (t) { setInterceptsMouseClicks (false, false); }
    void paint (Graphics& g) override
    {
        g.setColour (pal::dim);
        g.setFont (uiFont (10.f, true));
        g.drawText (text.toUpperCase(), getLocalBounds(), Justification::centredLeft, true);
    }
    String text;
};

PropertiesFile::Options hintOptions()
{
    PropertiesFile::Options o;
    o.applicationName = "HatRoller";
    o.filenameSuffix = ".settings";
    o.folderName = "HatRoller";
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat = PropertiesFile::storeAsXML;
    return o;
}
} // namespace

//==============================================================================
// Shows the 16-step hat grid of the current lesson step.
class LessonStrip : public Component
{
public:
    void setGrid (const std::string& g) { grid = g; repaint(); }
    void paint (Graphics& gr) override
    {
        const float gap = 4.f, w = ((float) getWidth() - gap * 15.f) / 16.f, h = (float) getHeight();
        for (int i = 0; i < 16; ++i)
        {
            const char c = i < (int) grid.size() ? grid[(size_t) i] : '.';
            const float v = c == 'X' ? 1.f : (c == 'x' ? 0.75f : (c == 'g' ? 0.4f : ((c >= '2' && c <= '6') ? 0.85f : 0.f)));
            const float x = (float) i * (w + gap);
            gr.setColour (pal::panelHi);
            gr.fillRoundedRectangle (x, 0.f, w, h, 3.f);
            if (v > 0.f)
            {
                gr.setColour ((c >= '2' && c <= '6') ? pal::pink : pal::teal);
                gr.fillRoundedRectangle (x, h * (1.f - v), w, h * v, 3.f);
            }
            gr.setColour (i % 4 == 0 ? pal::dim : pal::line);
            gr.fillRect (x, h - 2.f, w, 2.f);
        }
    }
private:
    std::string grid;
};

//==============================================================================
class HatRollerEditor::Content : public Component, private Timer
{
public:
    explicit Content (HatRollerProcessor& p)
        : proc (p), apvts (p.apvts),
          pattern (apvts, ids::pattern, makePatternNames(), 3, {}, pal::teal),
          rate (apvts, ids::rate, { "1/4", "1/8", "1/16", "1/32", "1/64" }, 5, {}, pal::teal),
          feel (apvts, ids::feel, { "Straight", "Triplet", "Dotted" }, 3, {}, pal::pink),
          cycle (apvts, ids::cycle, { "1", "2", "4", "8", "16" }, 5, { 1, 2, 4, 8, 16 }, pal::teal),
          ratchet (apvts, ids::ratchet, { "1", "2", "3", "4", "5", "6" }, 6, { 1, 2, 3, 4, 5, 6 }, pal::pink),
          viz (cycleData), grid (apvts), velCurve (cycleData, CurvePreview::Velocity, pal::teal),
          dragPad (cycleData, [this] { return proc.createMidiExportFile(); }),
          bars (apvts, ids::exportBars, { "1", "2", "4", "8" }, 4, { 1, 2, 4, 8 }, pal::pink),
          velStart (apvts, ids::velStart, "Start"), velEnd (apvts, ids::velEnd, "End"),
          velCurveK (apvts, ids::velCurve, "Curve"), accent (apvts, ids::accent, "Accent"),
          humVel (apvts, ids::humVel, "Humanize"),
          pitchStart (apvts, ids::pitchStart, "Start", {}, pal::pink), pitchEnd (apvts, ids::pitchEnd, "End", {}, pal::pink),
          pitchCurve (apvts, ids::pitchCurve, "Curve", {}, pal::pink),
          pitchQuant (apvts, ids::pitchQuant, "Quantize", pal::pink),
          swing (apvts, ids::swing, "Swing"), gate (apvts, ids::gate, "Gate"), gateRamp (apvts, ids::gateRamp, "Gate ramp"),
          humTime (apvts, ids::humTime, "Humanize"),
          prob (apvts, ids::prob, "Probability", {}, pal::pink), density (apvts, ids::density, "Density", {}, pal::pink),
          seed (apvts, ids::seed, "Seed", {}, pal::pink),
          trigMode (apvts, ids::triggerMode),
          baseNote (apvts, ids::baseNote, "Base note", noteName), outChannel (apvts, ids::outChannel, "Channel"),
          retrigger (apvts, ids::retrigger, "Retrigger"), midiOut (apvts, ids::midiOut, "MIDI out"),
          synthOn (apvts, ids::synthOn, "Preview synth on"), synthType (apvts, ids::synthType),
          synthTone (apvts, ids::synthTone, "Tone", {}, pal::pink), synthDecay (apvts, ids::synthDecay, "Decay", {}, pal::pink),
          synthVol (apvts, ids::synthVol, "Volume", {}, pal::pink),
          secPattern ("Pattern"), secRate ("Rate & feel"), secOutput ("MIDI output", pal::pink),
          secVel ("Velocity ramp"), secPitch ("Pitch ramp", pal::pink), secTiming ("Timing"), secGen ("Generative", pal::pink),
          secSynth ("Preview hat synth"), secDrag ("Export", pal::pink), secSchool ("Beat school", pal::pink),
          capRate ("Rate"), capFeel ("Feel"), capCycle ("Roll length (beats)"), capRatchet ("Ratchet count"), capBars ("Bars")
    {
        setWantsKeyboardFocus (false);
        addMouseListener (this, true);

        for (auto* c : std::initializer_list<Component*> { &secPattern, &secRate, &secOutput, &secVel, &secPitch, &secTiming,
                                                           &secGen, &secSynth, &secDrag, &viz, &grid, &secSchool, &helpBar })
            addAndMakeVisible (c);

        buildSections();
        buildTopBar();
        applyHelpTexts();
        setupPatternIcons();

        // hint strip
        propsFile = std::make_unique<PropertiesFile> (hintOptions().getDefaultFile(), hintOptions());
        hintVisible = ! propsFile->getBoolValue ("hintDismissed", false);
        hintClose.setButtonText ("Got it");
        hintClose.onClick = [this]
        {
            hintVisible = false;
            propsFile->setValue ("hintDismissed", true);
            propsFile->saveIfNeeded();
            resized();
        };
        addChildComponent (hintClose);

        helpBar.setHelp ({}, defaultHelp());
        refresh (true);
        startTimerHz (30);
    }

    ~Content() override { stopTimer(); }

    //--------------------------------------------------------------------------
    bool handleKey (const KeyPress& k)
    {
        const auto m = k.getModifiers();
        const juce_wchar c = k.getTextCharacter();
        if (c == '[') { proc.presets.prev(); return true; }
        if (c == ']') { proc.presets.next(); return true; }
        if (m.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z'))
        {
            if (m.isShiftDown()) proc.undo.redo(); else proc.undo.undo();
            return true;
        }
        if (m.isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { proc.undo.redo(); return true; }
        if (! m.isAnyModifierKeyDown() && (c == 'r' || c == 'R')) { reseed(); return true; }
        return false;
    }

    void paint (Graphics& g) override
    {
        g.fillAll (pal::bg);
        ColourGradient glow (pal::teal.withAlpha (0.07f), 0.f, 0.f, Colours::transparentBlack, 400.f, 200.f, true);
        g.setGradientFill (glow);
        g.fillRect (0, 0, getWidth(), 120);
        ColourGradient glow2 (pal::pink.withAlpha (0.06f), (float) getWidth(), 0.f, Colours::transparentBlack, (float) getWidth() - 400.f, 200.f, true);
        g.setGradientFill (glow2);
        g.fillRect (0, 0, getWidth(), 120);

        // logo
        g.setColour (pal::text);
        g.setFont (uiFont (21.f, true));
        g.drawText ("HAT", 14, 6, 50, 32, Justification::centredLeft);
        g.setColour (pal::teal);
        g.drawText ("ROLLER", 54, 6, 100, 32, Justification::centredLeft);
        for (int i = 0; i < 4; ++i)   // tiny roll glyph
        {
            g.setColour (i % 2 ? pal::pink : pal::teal);
            g.fillRoundedRectangle (150.f + (float) i * 5.f, 26.f - (float) (i + 1) * 3.f, 3.f, (float) (i + 1) * 3.f + 2.f, 1.f);
        }

        // top bar status
        const bool live = proc.hostPlaying.load();
        const int note = proc.activeNote.load();
        const float lvl = flash;
        auto led = Rectangle<float> (getWidth() - 160.f, 17.f, 10.f, 10.f);
        g.setColour (live ? pal::teal.withAlpha (0.35f + 0.5f * lvl) : pal::line);
        g.fillEllipse (led);
        g.setColour (pal::dim);
        g.setFont (uiFont (11.5f, true));
        g.drawText (live ? "HOST PLAYING" : "HOST STOPPED", (int) led.getRight() + 6, 10, 110, 12, Justification::centredLeft);
        g.drawText (note >= 0 ? "Note " + MidiMessage::getMidiNoteName (note, true, true, 3) : String ("No note held"),
                    (int) led.getRight() + 6, 23, 110, 12, Justification::centredLeft);
        if (hintVisible)
        {
            auto r = hintArea().toFloat();
            g.setColour (pal::pink.withAlpha (0.14f));
            g.fillRoundedRectangle (r, 6.f);
            g.setColour (pal::pink.withAlpha (0.6f));
            g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
            g.setColour (pal::text);
            g.setFont (uiFont (11.5f));
            g.drawFittedText ("Ableton Live: put Hat Roller on its own MIDI track, create a second MIDI track with your drum sound, set that track's "
                              "\"MIDI From\" to Hat Roller, and arm it. Hold a note and press play. Or just use Drag MIDI.",
                              hintArea().reduced (10, 1).withTrimmedRight (70), Justification::centredLeft, 2, 0.9f);
        }
    }

    Rectangle<int> hintArea() const { return { 12, 546, 936, 22 }; }

    void resized() override
    {
        // top bar
        int x = 200;
        prevBtn.setBounds (x, 8, 28, 28);                x += 32;
        presetBtn.setBounds (x, 8, 220, 28);             x += 224;
        nextBtn.setBounds (x, 8, 28, 28);                x += 36;
        saveBtn.setBounds (x, 8, 54, 28);                x += 66;
        slotA.setBounds (x, 8, 30, 28);                  x += 32;
        slotB.setBounds (x, 8, 30, 28);                  x += 42;
        undoBtn.setBounds (x, 8, 36, 28);                x += 38;
        redoBtn.setBounds (x, 8, 36, 28);                x += 48;
        schoolBtn.setBounds (x, 8, 70, 28);
        secSchool.setBounds (266, 48, 682, 294);

        const bool custom = cycleData.settings.pattern == hat::PatternType::Custom;
        secPattern.setBounds (12, 48, 246, 140);
        secRate.setBounds (12, 194, 246, 172);
        secOutput.setBounds (12, 372, 246, 170);
        if (custom)
        {
            viz.setBounds (266, 48, 682, 94);
            grid.setBounds (266, 146, 682, 86);
            grid.setVisible (true);
        }
        else
        {
            viz.setBounds (266, 48, 682, 184);
            grid.setVisible (false);
        }
        secVel.setBounds (266, 238, 404, 104);
        secPitch.setBounds (676, 238, 272, 104);
        secTiming.setBounds (266, 348, 270, 104);
        secGen.setBounds (542, 348, 406, 104);
        secSynth.setBounds (266, 458, 404, 84);
        secDrag.setBounds (676, 458, 272, 84);

        auto bottom = Rectangle<int> (12, 546, 936, 52);
        if (hintVisible)
        {
            hintClose.setVisible (true);
            hintClose.setBounds (hintArea().removeFromRight (64).reduced (2, 2));
            helpBar.setBounds (12, 570, 936, 28);
        }
        else
        {
            hintClose.setVisible (false);
            helpBar.setBounds (bottom.withTrimmedTop (4));
        }
        repaint();
    }

    //--------------------------------------------------------------------------
    // help system: hovering a registered component (or one of its children) updates the help bar
    void mouseEnter (const MouseEvent& e) override { updateHelp (e); }
    void mouseMove (const MouseEvent& e) override { updateHelp (e); }
    void mouseExit (const MouseEvent& e) override { if (e.eventComponent == this) helpBar.setHelp ({}, defaultHelp()); }

private:
    static StringArray makePatternNames()
    {
        StringArray a;
        for (int i = 0; i < (int) hat::PatternType::Count; ++i) a.add (hat::patternName ((hat::PatternType) i));
        return a;
    }
    static String defaultHelp() { return "Hover any control to see what it does. Hold a note (or play the host) and Hat Roller turns it into a hi-hat roll."; }

    void describe (Component& c, const String& name, const String& text)
    {
        help[&c] = { name, text };
        if (auto* t = dynamic_cast<SettableTooltipClient*> (&c))
            t->setTooltip (name + ": " + text);
    }
    void describe (Knob& k, const String& name, const String& text)
    {
        help[&k] = { name, text };
        k.setHelp (name, text);
    }

    void updateHelp (const MouseEvent& e)
    {
        for (Component* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        {
            auto it = help.find (c);
            if (it != help.end()) { helpBar.setHelp (it->second.first, it->second.second); return; }
        }
        helpBar.setHelp ({}, defaultHelp());
    }

    void applyHelpTexts()
    {
        describe (secPattern, "Pattern", "The shape of the roll. Straight repeats evenly, Trap Roll builds from 1/8s to 1/32 bursts, Accelerate/Decelerate speed up or slow down, Stutter plays fast pairs, Ratchet splits each step into quick hits, Skip leaves gaps, Triplet Bounce plays accented triplets, Custom lets you draw your own 16 steps.");
        describe (pattern, "Pattern", "Pick the roll shape. Choose Custom to edit the 16-step grid below the display.");
        describe (rate, "Rate", "How fast the hits repeat: 1/4 is slow, 1/64 is a very fast buzz. Think of it like Note Repeat rate in a DAW.");
        describe (feel, "Feel", "Straight = even divisions. Triplet = three hits where two would fit (bouncy trap hats). Dotted = 1.5x longer, a skippy feel.");
        describe (cycle, "Roll length", "How many beats one roll lasts before the pattern starts over: 1 beat up to 16 beats (4 bars). Use longer rolls for builds.");
        describe (ratchet, "Ratchet count", "How many fast hits each step is split into, 1 to 6. Used by the Ratchet pattern and as the default for Custom steps.");
        describe (viz, "Roll display", "Shows one full cycle of the roll. Bar height is velocity, colour shifts toward pink with pitch change, and the dots on top show pitch. The pink line is the live playhead.");
        describe (grid, "Custom step grid", "Click a step to switch it on or off. Drag up/down to set its velocity (drag sideways to paint several). Shift-click or right-click-drag sets the ratchet count, or click the row underneath to cycle 1 to 6.");
        describe (secVel, "Velocity ramp", "Controls how loud the hits are from the start to the end of the roll.");
        describe (velStart, "Start velocity", "Loudness of the first hit, 1 to 127.");
        describe (velEnd, "End velocity", "Loudness of the last hit. Set it higher than Start for a crescendo, lower for a fade.");
        describe (velCurve, "Velocity curve", "Shows the velocity of every hit in the roll, so you can see the ramp shape.");
        describe (velCurveK, "Velocity curve", "Bends the ramp. Negative = changes fast then levels off, positive = stays low then rises late, 0 = straight line.");
        describe (accent, "Accent", "Adds extra velocity to hits that land on the beat so the roll keeps a pulse.");
        describe (humVel, "Humanize velocity", "Random velocity wobble so the hits do not sound machine-gunned. Same seed = same result.");
        describe (secPitch, "Pitch ramp", "Raises or lowers the pitch of the hits across the roll, by adding semitones to the played note. Great with pitched hat samples or 808s.");
        describe (pitchStart, "Pitch start", "Semitones added at the start of the roll (-24 to +24).");
        describe (pitchEnd, "Pitch end", "Semitones added at the end of the roll. Different from Start = the pitch glides across the roll.");
        describe (pitchCurve, "Pitch curve", "Bends how the pitch moves between Start and End. 0 = even steps.");
        describe (pitchQuant, "Quantize pitch", "On: pitch moves in whole semitones, which is safe for drum racks. Off: fractional values are rounded by the plug-in anyway when sent as MIDI notes.");
        describe (secTiming, "Timing", "Swing, note length and timing looseness.");
        describe (swing, "Swing", "Delays every second hit for a shuffled, laid-back groove. 0 = rigid grid.");
        describe (gate, "Gate", "Length of each note as a fraction of the step. Short = tight clicky hats, long = open ringing hats.");
        describe (gateRamp, "Gate ramp", "Makes notes get shorter (negative) or longer (positive) across the roll.");
        describe (humTime, "Humanize timing", "Randomly nudges each hit slightly early or late for a played-by-hand feel.");
        describe (secGen, "Generative", "Add controlled randomness. The same Seed always gives the same roll.");
        describe (prob, "Probability", "Chance that each hit actually plays. 100% = every hit, lower values drop hits at random.");
        describe (density, "Density", "Thins out hits from the end of the roll so it fades away. 100% = nothing removed.");
        describe (seed, "Seed", "The random pattern number. Change it to get a different (but repeatable) variation of the randomness.");
        describe (dice, "Reseed", "Roll the dice: pick a new random seed and hear a new variation. Shortcut: R.");
        describe (secOutput, "MIDI output", "How Hat Roller reads your input notes and sends MIDI out.");
        describe (trigMode, "Trigger mode", "Held notes: the roll follows whatever you play. Fixed note: always plays the Base note whenever the host is running. Latch: keeps rolling after you release the key.");
        describe (baseNote, "Base note", "The MIDI note used in Fixed note mode and for exported MIDI (C1 = kick, F#1 = closed hat on many drum racks).");
        describe (outChannel, "MIDI channel", "MIDI channel (1 to 16) the roll is sent on.");
        describe (retrigger, "Retrigger", "On: the roll restarts from the beginning every time you press a key. Off: it stays locked to the song grid.");
        describe (midiOut, "MIDI out", "Send the generated roll out as MIDI. In Ableton Live, set another MIDI track's \"MIDI From\" to Hat Roller to receive it.");
        describe (secSynth, "Preview hat synth", "A tiny built-in hi-hat sound so you can audition rolls without a drum kit. It does not affect the MIDI.");
        describe (synthOn, "Preview synth", "Turn the built-in preview hat on or off. Turn it off when your own drum sound is playing.");
        describe (synthType, "Hat type", "The flavour of the preview hat sound.");
        describe (synthTone, "Tone", "Brightness of the preview hat. Low = dark, high = bright and sizzly.");
        describe (synthDecay, "Decay", "How long each preview hat rings. Short = closed hat, long = open hat.");
        describe (synthVol, "Preview volume", "Loudness of the preview synth only.");
        describe (secDrag, "Export", "Drag the current roll out as a MIDI file.");
        describe (dragPad, "Drag MIDI", "Click and drag this pad onto a MIDI track or clip slot in your DAW to drop the current roll as a MIDI clip.");
        describe (bars, "Export length", "How many bars the dragged MIDI clip covers. The roll is repeated to fill them.");
        describe (presetBtn, "Preset", "Click to choose a preset from the list.");
        describe (prevBtn, "Previous preset", "Load the previous preset. Shortcut: [");
        describe (nextBtn, "Next preset", "Load the next preset. Shortcut: ]");
        describe (saveBtn, "Save preset", "Save the current settings as your own preset.");
        describe (slotA, "Compare A", "Switch to snapshot A. Your settings are stored when you switch, so you can A/B two variations.");
        describe (slotB, "Compare B", "Switch to snapshot B to compare against A.");
        describe (undoBtn, "Undo", "Undo the last parameter change. Shortcut: Ctrl/Cmd+Z");
        describe (redoBtn, "Redo", "Redo the change you just undid. Shortcut: Ctrl/Cmd+Shift+Z");
        describe (hintClose, "Dismiss", "Hide the setup tip. It stays hidden next time.");
    }

    void buildSections()
    {
        auto addAll = [] (Component& parent, std::initializer_list<Component*> cs) { for (auto* c : cs) parent.addAndMakeVisible (c); };

        addAll (secPattern, { &pattern });
        secPattern.layout = [this] (Rectangle<int> r) { pattern.setBounds (r.withTrimmedTop (2)); };
        pattern.labelHeightRatio = 1.f;

        addAll (secRate, { &capRate, &rate, &capFeel, &feel, &capCycle, &cycle, &capRatchet, &ratchet });
        secRate.layout = [this] (Rectangle<int> r)
        {
            auto row = [&r] (Component& cap, Component& c, int h)
            {
                cap.setBounds (r.removeFromTop (11));
                c.setBounds (r.removeFromTop (h));
                r.removeFromTop (0);
            };
            row (capRate, rate, 25);
            row (capFeel, feel, 22);
            row (capCycle, cycle, 22);
            row (capRatchet, ratchet, 22);
        };

        addAll (secOutput, { &trigMode, &baseNote, &outChannel, &retrigger, &midiOut });
        secOutput.layout = [this] (Rectangle<int> r)
        {
            trigMode.setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
            auto k = r.removeFromTop (66);
            baseNote.setBounds (k.removeFromLeft (r.getWidth() / 2));
            outChannel.setBounds (k);
            r.removeFromTop (2);
            retrigger.setBounds (r.removeFromTop (22));
            midiOut.setBounds (r.removeFromTop (22));
        };

        addAll (secVel, { &velStart, &velEnd, &velCurveK, &accent, &humVel, &velCurve });
        secVel.layout = [this] (Rectangle<int> r)
        {
            for (auto* k : { &velStart, &velEnd, &velCurveK, &accent, &humVel }) k->setBounds (r.removeFromLeft (58));
            velCurve.setBounds (r.reduced (6, 10));
        };

        addAll (secPitch, { &pitchStart, &pitchEnd, &pitchCurve, &pitchQuant });
        secPitch.layout = [this] (Rectangle<int> r)
        {
            for (auto* k : { &pitchStart, &pitchEnd, &pitchCurve }) k->setBounds (r.removeFromLeft (58));
            pitchQuant.setBounds (r.withSizeKeepingCentre (r.getWidth(), 22));
        };

        addAll (secTiming, { &swing, &gate, &gateRamp, &humTime });
        secTiming.layout = [this] (Rectangle<int> r)
        {
            for (auto* k : { &swing, &gate, &gateRamp, &humTime }) k->setBounds (r.removeFromLeft (62));
        };

        addAll (secGen, { &prob, &density, &seed, &dice });
        secGen.layout = [this] (Rectangle<int> r)
        {
            for (auto* k : { &prob, &density, &seed }) k->setBounds (r.removeFromLeft (66));
            dice.setBounds (r.reduced (12, 0).withSizeKeepingCentre (jmin (110, r.getWidth() - 24), 28));
        };
        dice.onClick = [this] { reseed(); };

        addAll (secSynth, { &synthOn, &synthType, &synthTone, &synthDecay, &synthVol });
        secSynth.layout = [this] (Rectangle<int> r)
        {
            auto left = r.removeFromLeft (120);
            synthOn.setBounds (left.removeFromTop (24));
            left.removeFromTop (4);
            synthType.setBounds (left.removeFromTop (24));
            for (auto* k : { &synthTone, &synthDecay, &synthVol }) k->setBounds (r.removeFromLeft (62));
        };

        addAll (secDrag, { &dragPad, &capBars, &bars });
        secDrag.layout = [this] (Rectangle<int> r)
        {
            auto right = r.removeFromRight (78);
            dragPad.setBounds (r.reduced (0, 2));
            right.removeFromLeft (6);
            capBars.setBounds (right.removeFromTop (11));
            bars.setBounds (right.removeFromTop (22).withWidth (right.getWidth()));
            bars.setBounds (bars.getBounds().withHeight (24));
        };
    }

    void buildTopBar()
    {
        for (auto* b : { &prevBtn, &presetBtn, &nextBtn, &saveBtn, &slotA, &slotB, &undoBtn, &redoBtn })
            addAndMakeVisible (b);
        prevBtn.setButtonText ("<");  nextBtn.setButtonText (">");
        saveBtn.setButtonText ("Save");
        slotA.setButtonText ("A");  slotB.setButtonText ("B");
        undoBtn.setButtonText ("Undo");  redoBtn.setButtonText ("Redo");
        slotA.setClickingTogglesState (false);  slotB.setClickingTogglesState (false);
        slotB.setColour (TextButton::buttonOnColourId, pal::pink);
        presetBtn.setColour (TextButton::textColourOffId, pal::teal);
        undoBtn.setTooltip ({});
        prevBtn.onClick = [this] { proc.presets.prev(); refresh (true); };
        nextBtn.onClick = [this] { proc.presets.next(); refresh (true); };
        presetBtn.onClick = [this] { showPresetMenu(); };
        saveBtn.onClick = [this] { showSaveDialog(); };
        slotA.onClick = [this] { switchSlot (0); };
        slotB.onClick = [this] { switchSlot (1); };
        undoBtn.onClick = [this] { proc.undo.undo(); };
        redoBtn.onClick = [this] { proc.undo.redo(); };
        buildSchool();
    }

    void buildSchool()
    {
        addAndMakeVisible (schoolBtn);
        schoolBtn.setButtonText ("School");
        schoolBtn.setClickingTogglesState (true);
        schoolBtn.setColour (TextButton::buttonOnColourId, pal::pink);
        schoolBtn.setColour (TextButton::textColourOnId, pal::bg);
        schoolBtn.onClick = [this] { secSchool.setVisible (schoolBtn.getToggleState()); if (schoolBtn.getToggleState()) selectLesson (schoolGenre, schoolStep); };
        for (int g = 0; g < hat::kNumGenres; ++g)
        {
            auto& b = genreBtns[(size_t) g];
            b.setButtonText (hat::genreInfo (g).name);
            b.setClickingTogglesState (true);
            b.setRadioGroupId (5101);
            b.setColour (TextButton::buttonOnColourId, pal::pink);
            b.setColour (TextButton::textColourOnId, pal::bg);
            b.onClick = [this, g] { selectLesson (g, 0); };
            secSchool.addAndMakeVisible (b);
        }
        for (int n = 0; n < hat::kNumLessons; ++n)
        {
            auto& b = stepBtns[(size_t) n];
            b.setButtonText ("Lesson " + String (n + 1));
            b.setClickingTogglesState (true);
            b.setRadioGroupId (5102);
            b.setColour (TextButton::buttonOnColourId, pal::teal);
            b.setColour (TextButton::textColourOnId, pal::bg);
            b.onClick = [this, n] { selectLesson (schoolGenre, n); };
            secSchool.addAndMakeVisible (b);
        }
        lessonTitle.setFont (uiFont (17.f, true));
        lessonTitle.setColour (Label::textColourId, pal::teal);
        lessonBody.setFont (uiFont (14.f));
        lessonBody.setColour (Label::textColourId, pal::text);
        lessonMeta.setFont (uiFont (12.5f));
        lessonMeta.setColour (Label::textColourId, pal::dim);
        for (auto* l : { &lessonTitle, &lessonBody, &lessonMeta })
        {
            l->setJustificationType (Justification::topLeft);
            l->setInterceptsMouseClicks (false, false);
            secSchool.addAndMakeVisible (l);
        }
        nextLessonBtn.setButtonText ("Next lesson");
        nextLessonBtn.onClick = [this]
        {
            if (schoolStep + 1 < hat::kNumLessons) selectLesson (schoolGenre, schoolStep + 1);
            else selectLesson ((schoolGenre + 1) % hat::kNumGenres, 0);
        };
        closeSchoolBtn.setButtonText ("Back to roller");
        closeSchoolBtn.onClick = [this] { schoolBtn.setToggleState (false, dontSendNotification); secSchool.setVisible (false); };
        secSchool.addAndMakeVisible (lessonStrip);
        secSchool.addAndMakeVisible (nextLessonBtn);
        secSchool.addAndMakeVisible (closeSchoolBtn);
        secSchool.layout = [this] (Rectangle<int> r)
        {
            auto row1 = r.removeFromTop (28);
            const int gw = row1.getWidth() / hat::kNumGenres;
            for (auto& b : genreBtns) b.setBounds (row1.removeFromLeft (gw).reduced (2, 0));
            r.removeFromTop (8);
            auto row2 = r.removeFromTop (26);
            const int sw = jmin (110, row2.getWidth() / hat::kNumLessons);
            for (auto& b : stepBtns) b.setBounds (row2.removeFromLeft (sw).reduced (2, 0));
            r.removeFromTop (12);
            lessonTitle.setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
            auto bottom = r.removeFromBottom (28);
            nextLessonBtn.setBounds (bottom.removeFromLeft (130));
            closeSchoolBtn.setBounds (bottom.removeFromRight (130));
            r.removeFromBottom (8);
            lessonStrip.setBounds (r.removeFromBottom (60));
            r.removeFromBottom (8);
            lessonMeta.setBounds (r.removeFromBottom (36));
            lessonBody.setBounds (r);
        };
        secSchool.setVisible (false);
        genreBtns[0].setToggleState (true, dontSendNotification);
        stepBtns[hat::kNumLessons - 1].setToggleState (true, dontSendNotification);
        describe (schoolBtn, "Beat school", "Genre hat lessons: footwork, amapiano, dembow, Dilla swing, baile funk and phonk. Each genre builds its hat groove in four steps, and every step loads into the roller so you can hear it.");
        describe (nextLessonBtn, "Next lesson", "Go to the next lesson step, then on to the next genre after the last one.");
    }

    void selectLesson (int genre, int step)
    {
        schoolGenre = jlimit (0, hat::kNumGenres - 1, genre);
        schoolStep = jlimit (0, hat::kNumLessons - 1, step);
        genreBtns[(size_t) schoolGenre].setToggleState (true, dontSendNotification);
        stepBtns[(size_t) schoolStep].setToggleState (true, dontSendNotification);
        const auto& gi = hat::genreInfo (schoolGenre);
        lessonTitle.setText (hat::lessonTitle (schoolGenre, schoolStep), dontSendNotification);
        lessonBody.setText (hat::lessonText (schoolGenre, schoolStep), dontSendNotification);
        lessonMeta.setText ("Typical tempo " + String (gi.bpm) + " BPM, swing " + String (roundToInt (gi.swing * 100.f))
                            + "%. Each step loads into the roller as a Custom pattern at 1/16 over one bar. Press play or hold a note to hear it.",
                            dontSendNotification);
        lessonStrip.setGrid (hat::lessonGrid (schoolGenre, schoolStep));
        proc.presets.applyLessonStep (schoolGenre, schoolStep);
        refresh (true);
    }

    void setupPatternIcons()
    {
        for (int i = 0; i < (int) hat::PatternType::Count; ++i)
        {
            hat::Settings s;
            s.pattern = (hat::PatternType) i;
            s.rate = 2; s.cycleBeats = 4; s.ratchetCount = 3; s.velStart = s.velEnd = 100;
            iconEvents.push_back (hat::generateCycle (s));
        }
        pattern.iconPainter = [this] (Graphics& g, Rectangle<float> r, int idx, bool sel)
        {
            if (idx < 0 || idx >= (int) iconEvents.size()) return;
            g.setColour (sel ? pal::bg.withAlpha (0.8f) : pal::teal.withAlpha (0.8f));
            for (auto& e : iconEvents[(size_t) idx])
            {
                const float x = r.getX() + r.getWidth() * (float) (e.startBeats / 4.0);
                const float h = jmax (1.5f, r.getHeight() * (float) e.velocity / 127.f);
                g.fillRect (x, r.getBottom() - h, 1.4f, h);
            }
        };
    }

    void showPresetMenu()
    {
        PopupMenu m;
        const auto names = proc.presets.getNames();
        const auto cur = proc.presets.getCurrentName();
        for (int i = 0; i < names.size(); ++i)
            m.addItem (i + 1, names[i], true, names[i] == cur);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetBtn).withMinimumWidth (presetBtn.getWidth()),
                         [safe = SafePointer<Content> (this)] (int r)
                         {
                             if (safe != nullptr && r > 0) { safe->proc.presets.loadIndex (r - 1); safe->refresh (true); }
                         });
    }

    void showSaveDialog()
    {
        auto* w = new AlertWindow ("Save preset", "Name your preset:", MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", proc.presets.getCurrentName());
        w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
        w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
        w->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<Content> (this), w] (int r)
        {
            if (safe == nullptr || r != 1) return;
            auto name = w->getTextEditorContents ("name").trim();
            if (name.isNotEmpty()) { safe->proc.presets.saveUser (name); safe->refresh (true); }
        }), true);
    }

    void switchSlot (int target)
    {
        if (proc.presets.currentSlot == target) return;
        proc.presets.storeSlot (proc.presets.currentSlot);
        proc.presets.recallSlot (target);
        refresh (true);
    }

    void reseed()
    {
        if (auto* p = apvts.getParameter (ids::seed))
        {
            const auto range = p->getNormalisableRange();
            const float v = range.start + Random::getSystemRandom().nextFloat() * (range.end - range.start);
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    }

    //--------------------------------------------------------------------------
    void refresh (bool force)
    {
        const auto s = proc.buildSettings();
        auto sig = signatureOf (s);
        if (force || sig != lastSig)
        {
            const bool patternChanged = s.pattern != cycleData.settings.pattern;
            lastSig = std::move (sig);
            cycleData.settings = s;
            cycleData.events = hat::generateCycle (s);
            viz.repaint(); velCurve.repaint(); dragPad.repaint();
            if (patternChanged) resized();
        }
        const auto name = proc.presets.getCurrentName();
        if (name != presetBtn.getButtonText()) presetBtn.setButtonText (name);
        const int slot = proc.presets.currentSlot;
        slotA.setToggleState (slot == 0, dontSendNotification);
        slotB.setToggleState (slot == 1, dontSendNotification);
        undoBtn.setEnabled (proc.undo.canUndo());
        redoBtn.setEnabled (proc.undo.canRedo());
    }

    void timerCallback() override
    {
        refresh (false);

        const bool live = proc.hostPlaying.load() || proc.activeNote.load() >= 0;
        const float pos = proc.cyclePosition.load();
        viz.setPlayhead (pos, live);

        // flash when the playhead crosses a hit, scaled by the engine's reported hit level
        int idx = -1;
        const double beats = jmax (1, cycleData.settings.cycleBeats);
        if (live)
            for (size_t i = 0; i < cycleData.events.size(); ++i)
                if (cycleData.events[i].startBeats / beats <= pos) idx = (int) i;
        const float level = proc.lastHitLevel.load();
        if (idx != lastIdx && idx >= 0)
            flash = jmax (flash, jmax (level, (float) cycleData.events[(size_t) idx].velocity / 127.f));
        else if (level != lastLevel && level > 0.f)
            flash = jmax (flash, level);
        lastIdx = idx;
        lastLevel = level;
        flash *= 0.82f;
        if (flash < 0.01f) flash = 0.f;
        viz.setFlash (flash);

        if (grid.isVisible())
        {
            int step = -1;
            if (live)
            {
                const double slot = hat::slotBeats (cycleData.settings.rate, cycleData.settings.feel);
                if (slot > 0.0) step = ((int) std::floor (pos * beats / slot)) % hat::kGridSteps;
            }
            grid.setPlayhead (step);
            grid.repaint();
        }
        // status area of the top bar
        repaint (getWidth() - 170, 0, 170, 44);
    }

    //--------------------------------------------------------------------------
    HatRollerProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    CycleData cycleData;
    std::vector<double> lastSig;
    std::vector<std::vector<hat::NoteEvent>> iconEvents;
    std::map<Component*, std::pair<String, String>> help;
    float flash = 0.f, lastLevel = 0.f;
    int lastIdx = -1;
    bool hintVisible = true;
    std::unique_ptr<PropertiesFile> propsFile;

    ChoiceButtons pattern, rate, feel, cycle, ratchet;
    Visualizer viz;
    StepGrid grid;
    CurvePreview velCurve;
    DragPad dragPad;
    ChoiceButtons bars;
    Knob velStart, velEnd, velCurveK, accent, humVel;
    Knob pitchStart, pitchEnd, pitchCurve;
    ParamToggle pitchQuant;
    Knob swing, gate, gateRamp, humTime;
    Knob prob, density, seed;
    DiceButton dice;
    ChoiceCombo trigMode;
    Knob baseNote, outChannel;
    ParamToggle retrigger, midiOut, synthOn;
    ChoiceCombo synthType;
    Knob synthTone, synthDecay, synthVol;
    Section secPattern, secRate, secOutput, secVel, secPitch, secTiming, secGen, secSynth, secDrag, secSchool;
    Caption capRate, capFeel, capCycle, capRatchet, capBars;
    TextButton prevBtn, presetBtn, nextBtn, saveBtn, slotA, slotB, undoBtn, redoBtn, hintClose;
    TextButton schoolBtn, nextLessonBtn, closeSchoolBtn;
    std::array<TextButton, hat::kNumGenres> genreBtns;
    std::array<TextButton, hat::kNumLessons> stepBtns;
    Label lessonTitle, lessonBody, lessonMeta;
    LessonStrip lessonStrip;
    int schoolGenre = 0, schoolStep = hat::kNumLessons - 1;
    HelpBar helpBar;
};

//==============================================================================
HatRollerEditor::HatRollerEditor (HatRollerProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), tooltip (this, 600)
{
    setLookAndFeel (&lnf);
    content = std::make_unique<Content> (proc);
    addAndMakeVisible (*content);
    setWantsKeyboardFocus (true);
    setResizeLimits (720, 450, (int) (baseWidth * 1.8), (int) (baseHeight * 1.8));
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
}

HatRollerEditor::~HatRollerEditor()
{
    content.reset();
    setLookAndFeel (nullptr);
}

void HatRollerEditor::paint (juce::Graphics& g) { g.fillAll (pal::bg); }

void HatRollerEditor::resized()
{
    if (content == nullptr) return;
    content->setBounds (0, 0, baseWidth, baseHeight);
    content->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}

bool HatRollerEditor::keyPressed (const juce::KeyPress& k)
{
    return content != nullptr && content->handleKey (k);
}
