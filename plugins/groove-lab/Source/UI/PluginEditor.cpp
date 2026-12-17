#include "PluginEditor.h"
#include "StepGrid.h"
#include <map>

using namespace juce;
using namespace glui;

namespace
{
String noteName (double n)
{
    const int v = jlimit (0, 127, roundToInt (n));
    return MidiMessage::getMidiNoteName (v, true, true, 3) + " (" + String (v) + ")";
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
    o.applicationName = "GrooveLab";
    o.filenameSuffix = ".settings";
    o.folderName = "GrooveLab";
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat = PropertiesFile::storeAsXML;
    return o;
}

// Drag the current pattern out as a .mid file into a Live clip slot / track.
class DragPad : public Component, public SettableTooltipClient
{
public:
    DragPad (std::function<File()> maker, std::function<std::vector<gl::NoteEvt>()> preview)
        : makeFile (std::move (maker)), getPreview (std::move (preview))
    {
        setMouseCursor (MouseCursor::DraggingHandCursor);
        setWantsKeyboardFocus (true);
    }
    void refresh() { events = getPreview(); repaint(); }
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.f);
        ColourGradient grad (pal::pink.withAlpha (over ? 0.45f : 0.3f), r.getX(), r.getY(),
                             pal::teal.withAlpha (over ? 0.4f : 0.22f), r.getRight(), r.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (r, 8.f);
        g.setColour (pal::pink.withAlpha (0.9f));
        const float dashes[] = { 6.f, 4.f };
        Path outline; outline.addRoundedRectangle (r.reduced (1.f), 8.f);
        Path dashed;
        PathStrokeType (1.5f).createDashedStroke (dashed, outline, dashes, 2);
        g.fillPath (dashed);
        auto glyph = r.reduced (10.f, 6.f).withTrimmedRight (r.getWidth() * 0.45f);
        for (auto& e : events)
        {
            g.setColour (laneColours[e.lane].withAlpha (0.9f));
            const float x = glyph.getX() + glyph.getWidth() * (float) (e.beat / 4.0);
            const float y = glyph.getY() + glyph.getHeight() * ((float) e.lane + 0.5f) / (float) gl::kLanes;
            g.fillRect (x, y - 1.f, 1.8f, 2.f);
        }
        g.setColour (pal::text);
        g.setFont (uiFont (15.f, true));
        g.drawText ("DRAG MIDI", r.withTrimmedLeft (r.getWidth() * 0.55f), Justification::centred);
    }
    void mouseEnter (const MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const MouseEvent&) override { over = false; repaint(); }
    void mouseDown (const MouseEvent&) override { started = false; }
    void mouseDrag (const MouseEvent& e) override
    {
        if (started || e.getDistanceFromDragStart() < 6) return;
        started = true;
        auto f = makeFile();
        if (f.existsAsFile()) DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }
    void mouseUp (const MouseEvent&) override { started = false; repaint(); }
private:
    std::function<File()> makeFile;
    std::function<std::vector<gl::NoteEvt>()> getPreview;
    std::vector<gl::NoteEvt> events;
    bool over = false, started = false;
};

struct LaneStrip : Component
{
    LaneStrip (AudioProcessorValueTreeState& a, int lane)
        : note (a, GrooveLabProcessor::laneId (lane, ids::sNote), "Note", noteName, laneColours[lane]),
          len (a, GrooveLabProcessor::laneId (lane, ids::sLen), "Length", {}, laneColours[lane]),
          rot (a, GrooveLabProcessor::laneId (lane, ids::sRot), "Rotate", {}, laneColours[lane]),
          shift (a, GrooveLabProcessor::laneId (lane, ids::sShift), "Push/Pull", {}, laneColours[lane]),
          lvl (a, GrooveLabProcessor::laneId (lane, ids::sLvl), "Level", {}, laneColours[lane]),
          dec (a, GrooveLabProcessor::laneId (lane, ids::sDec), "Decay", {}, laneColours[lane]),
          chainP (a, GrooveLabProcessor::laneId (lane, ids::sChainP), "Follow %", {}, laneColours[lane]),
          chain (a, GrooveLabProcessor::laneId (lane, ids::sChain)),
          capChain ("Follows")
    {
        for (auto* c : std::initializer_list<Component*> { &note, &len, &rot, &shift, &lvl, &dec, &chainP, &chain, &capChain })
            addAndMakeVisible (c);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        auto row1 = r.removeFromTop (66);
        const int w = row1.getWidth() / 4;
        for (auto* k : { &note, &len, &rot, &shift }) k->setBounds (row1.removeFromLeft (w));
        r.removeFromTop (2);
        auto row2 = r.removeFromTop (66);
        for (auto* k : { &lvl, &dec, &chainP }) k->setBounds (row2.removeFromLeft (w));
        auto right = row2.reduced (2, 0);
        capChain.setBounds (right.removeFromTop (12));
        chain.setBounds (right.removeFromTop (22));
    }
    Knob note, len, rot, shift, lvl, dec, chainP;
    ChoiceCombo chain;
    Caption capChain;
};
} // namespace

//==============================================================================
class GrooveLabEditor::Content : public Component, private Timer
{
public:
    explicit Content (GrooveLabProcessor& p)
        : proc (p), apvts (p.apvts), grid (p),
          modeBtns (apvts, ids::mode, { "Generator", "Humanizer", "Both" }, 3, {}, pal::teal),
          audition (apvts, ids::audition, "Audition", pal::pink),
          liveTgl (apvts, ids::live, "Live generate", pal::teal),
          slotBtns (apvts, ids::slot, { "Slot A", "Slot B" }, 2, {}, pal::pink),
          styleBtns (apvts, ids::style, makeStyleNames(), 3, {}, pal::teal),
          genreBtns (apvts, ids::genre, { "Off", "Footwork", "Amapiano", "Dembow", "Dilla Swing", "Baile Funk", "Phonk" }, 7, {}, pal::pink),
          lessonBtns (apvts, ids::lesson, { "Full groove", "Lesson 1", "Lesson 2", "Lesson 3", "Lesson 4" }, 5, { 0, 1, 2, 3, 4 }, pal::teal),
          density (apvts, ids::density, "Density"), variation (apvts, ids::variation, "Variation"),
          seed (apvts, ids::seed, "Seed", {}, pal::pink), steps (apvts, ids::steps, "Steps"),
          swing (apvts, ids::swing, "Swing", {}, pal::pink), morph (apvts, ids::morph, "Morph A-B", {}, pal::pink),
          rateCombo (apvts, ids::rate), gridCombo (apvts, ids::swingGrid),
          probTgl (apvts, ids::genProb, "Probabilistic", pal::pink), rerollTgl (apvts, ids::reroll, "Re-roll each loop", pal::pink),
          hSwing (apvts, ids::hSwing, "Swing"), hQuant (apvts, ids::hQuant, "Quantize"), hSpread (apvts, ids::hSpread, "Timing"),
          hWindow (apvts, ids::hLatency, "Window"), hVelSpread (apvts, ids::hVelSpread, "Vel rnd"),
          hVelGroove (apvts, ids::hVelGroove, "Groove"), hGhost (apvts, ids::hGhost, "Ghosts", {}, pal::pink),
          hGhostVel (apvts, ids::hGhostVel, "Ghost vel", {}, pal::pink),
          hGridBtns (apvts, ids::hGrid, { "1/8", "1/16", "1/32" }, 3, {}, pal::teal),
          hGhostBtns (apvts, ids::hGhostPos, { "1/32", "1/16T", "1/16", "1/8" }, 4, {}, pal::pink),
          humGenTgl (apvts, ids::humGen, "Humanize generated hits too", pal::teal),
          randCombo (apvts, ids::randMode),
          midiOutTgl (apvts, ids::midiOut, "MIDI out"), synthOnTgl (apvts, ids::synthOn, "Preview synth"),
          kitCombo (apvts, ids::kit),
          outChannel (apvts, ids::outChannel, "Channel"), synthVol (apvts, ids::synthVol, "Volume", {}, pal::pink),
          exportBars (apvts, ids::exportBars, "Bars", {}, pal::pink),
          dragPad ([this] { return proc.createMidiExportFile(); },
                   [this]
                   {
                       std::vector<gl::NoteEvt> v;
                       gl::collectEvents (proc.getBank(), proc.buildSeqSettings(), 0.0, 4.0, v);
                       return v;
                   }),
          secGrid ("Pattern"), secSchool ("Beat school", pal::pink), secGen ("Generator", pal::pink), secHum ("Humanizer"), secLane ("Lane"),
          secOut ("Output", pal::pink),
          capRate ("Step rate"), capGrid ("Swing grid"), capHGrid ("Groove grid"), capHGhost ("Ghost position"),
          capDice ("Lane dice mode"), capKit ("Preview kit")
    {
        setWantsKeyboardFocus (false);
        addMouseListener (this, true);
        for (auto* c : std::initializer_list<Component*> { &secGrid, &secSchool, &secGen, &secHum, &secLane, &secOut, &helpBar, &modeBtns, &audition })
            addAndMakeVisible (c);

        for (int i = 0; i < gl::kLanes; ++i)
        {
            strips[(size_t) i] = std::make_unique<LaneStrip> (apvts, i);
            secLane.addChildComponent (*strips[(size_t) i]);
        }
        secLane.addAndMakeVisible (randCombo);
        secLane.addAndMakeVisible (capDice);

        buildSections();
        buildTopBar();
        applyHelpTexts();

        grid.onLaneSelected = [this] (int) { updateLane(); };
        updateLane();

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

    bool handleKey (const KeyPress& k)
    {
        const auto m = k.getModifiers();
        const juce_wchar c = k.getTextCharacter();
        if (c == '[') { proc.presets.prev(); refresh (true); return true; }
        if (c == ']') { proc.presets.next(); refresh (true); return true; }
        if (m.isCommandDown() && (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z'))
        {
            if (m.isShiftDown()) proc.undo.redo(); else proc.undo.undo();
            return true;
        }
        if (m.isCommandDown() && (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y')) { proc.undo.redo(); return true; }
        if (! m.isAnyModifierKeyDown() && (c == 'g' || c == 'G')) { proc.actionGenerate (proc.currentSlot(), true); return true; }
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

        g.setColour (pal::text);
        g.setFont (uiFont (21.f, true));
        g.drawText ("GROOVE", 14, 6, 90, 32, Justification::centredLeft);
        g.setColour (pal::pink);
        g.drawText ("LAB", 98, 6, 60, 32, Justification::centredLeft);
        for (int i = 0; i < 4; ++i)   // tiny swing glyph
        {
            g.setColour (i % 2 ? pal::pink : pal::teal);
            g.fillRoundedRectangle (143.f + (float) i * 5.f + (i % 2 ? 2.f : 0.f), 26.f - (float) (3 - (i % 2) * 2) * 3.f, 3.f, (float) (3 - (i % 2) * 2) * 3.f + 2.f, 1.f);
        }
        if (hintVisible)
        {
            auto r = hintArea().toFloat();
            g.setColour (pal::pink.withAlpha (0.14f));
            g.fillRoundedRectangle (r, 6.f);
            g.setColour (pal::pink.withAlpha (0.6f));
            g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
            g.setColour (pal::text);
            g.setFont (uiFont (11.f));
            g.drawFittedText ("Ableton Live: load Groove Lab on a MIDI track. On a second MIDI track (with your drum rack) set MIDI From to Groove Lab and Monitor to In, "
                              "then press play or Audition. To humanize notes, set Mode to Humanizer and route a MIDI track into this one. Or use Drag MIDI.",
                              hintArea().reduced (10, 1).withTrimmedRight (70), Justification::centredLeft, 2, 0.9f);
        }
    }

    Rectangle<int> hintArea() const { return { 12, 564, 976, 26 }; }

    void resized() override
    {
        prevBtn.setBounds (176, 8, 28, 28);
        presetBtn.setBounds (208, 8, 190, 28);
        nextBtn.setBounds (402, 8, 28, 28);
        saveBtn.setBounds (438, 8, 50, 28);
        slotA.setBounds (498, 8, 28, 28);
        slotB.setBounds (528, 8, 28, 28);
        undoBtn.setBounds (566, 8, 40, 28);
        redoBtn.setBounds (608, 8, 40, 28);
        audition.setBounds (658, 10, 84, 24);
        modeBtns.setBounds (750, 8, 238, 28);

        secGrid.setBounds (12, 52, 700, 300);
        secSchool.setBounds (12, 52, 700, 300);
        secGen.setBounds (720, 52, 268, 300);
        secHum.setBounds (12, 360, 380, 200);
        secLane.setBounds (400, 360, 290, 200);
        secOut.setBounds (698, 360, 290, 200);

        if (hintVisible)
        {
            hintClose.setVisible (true);
            hintClose.setBounds (hintArea().removeFromRight (64).reduced (2, 3));
            helpBar.setBounds (12, 594, 976, 40);
        }
        else
        {
            hintClose.setVisible (false);
            helpBar.setBounds (12, 568, 976, 66);
        }
        repaint();
    }

    void mouseEnter (const MouseEvent& e) override { updateHelp (e); }
    void mouseMove (const MouseEvent& e) override { updateHelp (e); }
    void mouseExit (const MouseEvent& e) override { if (e.eventComponent == this) helpBar.setHelp ({}, defaultHelp()); }

private:
    static StringArray makeStyleNames()
    {
        StringArray a;
        for (int i = 0; i < gl::kNumStyles; ++i) a.add (gl::styleName (i));
        return a;
    }
    static String defaultHelp()
    {
        return "Hover any control to see what it does. Generator mode plays an 8-lane drum pattern in time with the host. Humanizer mode swings, loosens and adds ghost notes to MIDI sent into it.";
    }

    void describe (Component& c, const String& name, const String& text)
    {
        help[&c] = { name, text };
        if (auto* t = dynamic_cast<SettableTooltipClient*> (&c)) t->setTooltip (name + ": " + text);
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
        describe (modeBtns, "Mode", "Generator: the built-in sequencer plays drums while the host runs. Humanizer: incoming MIDI notes are swung, quantized, loosened and given ghost notes. Both: do both at once.");
        describe (audition, "Audition", "Play the pattern on Groove Lab's own clock (at the host tempo) even when the host transport is stopped. Handy for sketching.");
        describe (secGrid, "Pattern", "Eight drum lanes. Click a step to switch it on or off, drag sideways to paint, drag up/down on a lit step to change the layer value. Right-click for ratchets, probability and velocity presets.");
        describe (grid, "Step grid", "Click toggles a step. Drag sideways to paint or erase. Drag up/down on a lit step to edit the selected layer (velocity, probability or ratchet). Shift-click cycles ratchet 1-4. Mouse wheel nudges the value. Right-click for more. M/S/L on each lane = mute, solo, lock (keeps the lane when you generate). The dice re-rolls just that lane.");
        for (int i = 0; i < 3; ++i)
            describe (layerBtns[(size_t) i], layerNames[i], i == 0 ? "Show and edit how hard each step hits." : (i == 1 ? "Show and edit the chance (5-100%) that each step plays. Dimmed steps are less likely." : "Show and edit how many fast repeats each step is split into (1-4)."));
        describe (schoolBtn, "Beat school", "Opens the genre beat school: footwork, amapiano, dembow, Dilla swing, baile funk and phonk patterns, each with four lessons that build the groove lane by lane.");
        describe (genreBtns, "Genre", "Writes patterns for this genre instead of the Style templates. Off goes back to the Style buttons.");
        describe (lessonBtns, "Lesson step", "Lessons 1-4 add lanes one at a time (kick, then snare and clap, then hats, then everything). Full groove plays all lanes.");
        describe (setupBtn, "Set up this groove", "Applies the genre's swing, step rate, density and per-lane push/pull (for example a late snare for Dilla swing), then generates a new pattern.");
        describe (slotBtns, "Pattern slot", "Two pattern slots, A and B. The grid edits the selected slot. Use Morph to blend between them while playing.");
        describe (copyBtn, "Copy to other slot", "Copy the pattern in the current slot into the other slot.");
        describe (swapBtn, "Swap A/B", "Swap the contents of slots A and B.");
        describe (secGen, "Generator", "Writes a pattern from hand-made templates of each style. The same Seed always gives the same pattern.");
        describe (styleBtns, "Style", "The groove family the generator imitates: 2-Step, UK Garage, Dubstep half-time, Speed Garage 4x4, Grime 140 or Broken Beat.");
        describe (density, "Density", "How many of the template's hits make it into the pattern. Low = sparse and deep, high = busy.");
        describe (variation, "Variation", "How far the pattern wanders from the template: extra ghost hits, dropped hits, ratchets and velocity changes.");
        describe (seed, "Seed", "The pattern number. Each seed makes a different (but repeatable) pattern. Press G to roll a new one.");
        describe (steps, "Steps", "Pattern length in steps, 4 to 32. 16 = one bar of 16ths.");
        describe (swing, "Swing", "Delays every second slot of the swing grid for a shuffled 2-step feel. 0 = rigid.");
        describe (morph, "Morph A-B", "Blend between pattern slot A and slot B. At 0 you hear A, at 100% you hear B, in between each step takes A or B at random (fixed per step).");
        describe (rateCombo, "Step rate", "The length of one step: 1/16 is standard. 1/16T gives triplet steps for a rolling feel.");
        describe (gridCombo, "Swing grid", "Which note value the swing applies to. 1/16 swings the 16ths, 1/8 swings the 8ths.");
        describe (genBtn, "Generate", "Roll a new seed and write a fresh pattern into the current slot. Locked lanes are kept. Shortcut: G.");
        describe (mutateBtn, "Mutate", "Make small stylistic changes: some hits move or drop, some ghost hits appear.");
        describe (clearBtn, "Clear", "Empty the current slot.");
        describe (probTgl, "Probabilistic", "On: generated steps keep a chance to play (Stochas style) instead of being fixed on or off, so the groove evolves.");
        describe (rerollTgl, "Re-roll each loop", "On: probability dice are re-rolled every loop pass, so the pattern keeps changing. Off: the same dice results repeat every pass.");
        describe (liveTgl, "Live generate", "On: changing Style, Density, Variation, Steps or Seed immediately rewrites the current slot (unlocked lanes). Turn it off to edit by hand safely.");
        describe (secHum, "Humanizer", "Works on MIDI sent into Groove Lab. Notes are held back by the Window so quantizing and timing can also move them earlier. Turn Humanize generated on to loosen the built-in drums too.");
        describe (hSwing, "Humanizer swing", "Delays every second slot of the groove grid. 8% is about 54% MPC swing, 24% about 62%.");
        describe (hQuant, "Quantize", "Pulls notes toward the groove grid before swing is applied. 100% = fully tight.");
        describe (hSpread, "Timing", "Random timing, plus or minus this many milliseconds (needs the Window to be at least as large to move notes earlier).");
        describe (hWindow, "Window", "How long every note is held back so that it can also be moved earlier. Larger = more room for quantize, but more delay.");
        describe (hVelSpread, "Velocity random", "Random velocity change per hit.");
        describe (hVelGroove, "Velocity groove", "Accents the first half of each grid pair (positive) or the second half (negative) so the groove breathes.");
        describe (hGhost, "Ghost chance", "Chance that a played note is followed by a quiet ghost note of the same pitch.");
        describe (hGhostVel, "Ghost velocity", "How loud ghost notes are compared with the note that triggered them.");
        describe (hGridBtns, "Groove grid", "The note value used by Quantize, Swing and Velocity groove.");
        describe (hGhostBtns, "Ghost position", "How long after the played note the ghost note lands.");
        describe (humGenTgl, "Humanize generated", "Apply the Timing and Velocity random settings to the built-in drum pattern as well.");
        describe (secLane, "Lane", "Settings for the lane selected in the grid.");
        describe (randCombo, "Lane dice mode", "What a lane's dice button does: Fill, Sparse, Offbeat, Euclid (evenly spread hits) or Mutate.");
        describe (secOut, "Output", "MIDI out and the preview drum synth.");
        describe (midiOutTgl, "MIDI out", "Send the notes as MIDI so another track can play them. In Live set that track's MIDI From to Groove Lab.");
        describe (synthOnTgl, "Preview synth", "The built-in drum sound for auditioning. Turn it off when your own drum rack is playing.");
        describe (kitCombo, "Preview kit", "Garage: tight and punchy. Dub: deep and long. Dirty: distorted and short.");
        describe (outChannel, "MIDI channel", "MIDI channel (1-16) for generated notes.");
        describe (synthVol, "Preview volume", "Level of the preview synth only. It does not change MIDI velocity.");
        describe (exportBars, "Export bars", "Length of the clip created by Drag MIDI.");
        describe (dragPad, "Drag MIDI", "Drag this onto a MIDI track or clip slot in your DAW to drop the current pattern as a MIDI clip.");
        describe (presetBtn, "Preset", "Click to choose a preset. Presets include the pattern.");
        describe (prevBtn, "Previous preset", "Shortcut: [");
        describe (nextBtn, "Next preset", "Shortcut: ]");
        describe (saveBtn, "Save preset", "Save settings and pattern as your own preset.");
        describe (slotA, "Compare A", "Switch to snapshot A to A/B two complete settings.");
        describe (slotB, "Compare B", "Switch to snapshot B.");
        describe (undoBtn, "Undo", "Undo the last change. Shortcut: Ctrl/Cmd+Z");
        describe (redoBtn, "Redo", "Redo. Shortcut: Ctrl/Cmd+Shift+Z");
        describe (hintClose, "Dismiss", "Hide the setup tip.");
    }

    void buildSections()
    {
        auto addAll = [] (Component& parent, std::initializer_list<Component*> cs) { for (auto* c : cs) parent.addAndMakeVisible (c); };

        // ---- pattern grid ----
        for (int i = 0; i < 3; ++i)
        {
            auto& b = layerBtns[(size_t) i];
            b.setButtonText (layerNames[i]);
            b.setClickingTogglesState (true);
            b.setRadioGroupId (4711);
            b.onClick = [this, i] { grid.setLayer (i); };
        }
        for (auto& b : layerBtns) { b.setColour (TextButton::buttonOnColourId, pal::teal); b.setColour (TextButton::textColourOnId, pal::bg); }
        layerBtns[0].setToggleState (true, dontSendNotification);
        copyBtn.setButtonText ("Copy to other");
        swapBtn.setButtonText ("Swap");
        copyBtn.onClick = [this] { proc.actionCopy (proc.currentSlot(), 1 - proc.currentSlot()); };
        swapBtn.onClick = [this] { proc.actionSwap(); };
        addAll (secGrid, { &layerBtns[0], &layerBtns[1], &layerBtns[2], &slotBtns, &copyBtn, &swapBtn, &schoolBtn, &grid });
        secGrid.layout = [this] (Rectangle<int> r)
        {
            auto top = r.removeFromTop (26);
            for (auto& b : layerBtns) b.setBounds (top.removeFromLeft (84).reduced (2, 1));
            swapBtn.setBounds (top.removeFromRight (56).reduced (2, 1));
            schoolBtn.setBounds (top.removeFromLeft (90).reduced (2, 1));
            copyBtn.setBounds (top.removeFromRight (100).reduced (2, 1));
            slotBtns.setBounds (top.removeFromRight (150).reduced (2, 1));
            r.removeFromTop (2);
            grid.setBounds (r);
        };

        // ---- beat school (overlay over the pattern grid) ----
        schoolBtn.setButtonText ("School");
        schoolBtn.setClickingTogglesState (true);
        schoolBtn.setColour (TextButton::buttonOnColourId, pal::pink);
        schoolBtn.setColour (TextButton::textColourOnId, pal::bg);
        schoolBtn.onClick = [this] { secSchool.setVisible (schoolBtn.getToggleState()); updateSchool(); };
        closeSchoolBtn.setButtonText ("Back to pattern");
        closeSchoolBtn.onClick = [this] { schoolBtn.setToggleState (false, dontSendNotification); secSchool.setVisible (false); };
        setupBtn.setButtonText ("Set up this groove");
        setupBtn.onClick = [this] { proc.actionApplyGenreSetup(); };
        auto styleLabel = [] (Label& l, float h, bool bold, Colour c)
        {
            l.setFont (uiFont (h, bold));
            l.setColour (Label::textColourId, c);
            l.setJustificationType (Justification::topLeft);
            l.setMinimumHorizontalScale (1.f);
            l.setInterceptsMouseClicks (false, false);
        };
        styleLabel (lessonTitle, 17.f, true, pal::teal);
        styleLabel (lessonBody, 14.f, false, pal::text);
        styleLabel (lessonMeta, 12.5f, false, pal::dim);
        addAll (secSchool, { &genreBtns, &lessonBtns, &lessonTitle, &lessonBody, &lessonMeta, &setupBtn, &closeSchoolBtn });
        secSchool.setVisible (false);
        secSchool.layout = [this] (Rectangle<int> r)
        {
            genreBtns.setBounds (r.removeFromTop (30));
            r.removeFromTop (8);
            lessonBtns.setBounds (r.removeFromTop (28));
            r.removeFromTop (12);
            lessonTitle.setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
            auto bottom = r.removeFromBottom (28);
            setupBtn.setBounds (bottom.removeFromLeft (170));
            closeSchoolBtn.setBounds (bottom.removeFromRight (150));
            r.removeFromBottom (6);
            lessonMeta.setBounds (r.removeFromBottom (36));
            lessonBody.setBounds (r);
        };

        // ---- generator ----
        genBtn.setButtonText ("Generate");
        mutateBtn.setButtonText ("Mutate");
        clearBtn.setButtonText ("Clear");
        genBtn.onClick = [this] { proc.actionGenerate (proc.currentSlot(), true); };
        mutateBtn.onClick = [this] { proc.actionMutate (proc.currentSlot()); };
        clearBtn.onClick = [this] { proc.actionClear (proc.currentSlot()); };
        addAll (secGen, { &styleBtns, &density, &variation, &seed, &steps, &swing, &morph, &capRate, &rateCombo, &capGrid, &gridCombo,
                          &genBtn, &mutateBtn, &clearBtn, &probTgl, &rerollTgl, &liveTgl });
        secGen.layout = [this] (Rectangle<int> r)
        {
            styleBtns.setBounds (r.removeFromTop (44));
            r.removeFromTop (4);
            auto k1 = r.removeFromTop (62);
            const int w = k1.getWidth() / 4;
            for (auto* k : { &density, &variation, &seed, &steps }) k->setBounds (k1.removeFromLeft (w));
            auto k2 = r.removeFromTop (66);
            swing.setBounds (k2.removeFromLeft (w));
            morph.setBounds (k2.removeFromLeft (w));
            auto col = k2.reduced (4, 0);
            capRate.setBounds (col.removeFromTop (12)); rateCombo.setBounds (col.removeFromTop (22));
            capGrid.setBounds (col.removeFromTop (12)); gridCombo.setBounds (col.removeFromTop (22));
            r.removeFromTop (4);
            auto act = r.removeFromTop (26);
            const int bw = act.getWidth() / 3;
            genBtn.setBounds (act.removeFromLeft (bw).reduced (2, 0));
            mutateBtn.setBounds (act.removeFromLeft (bw).reduced (2, 0));
            clearBtn.setBounds (act.reduced (2, 0));
            r.removeFromTop (6);
            auto t1 = r.removeFromTop (22);
            probTgl.setBounds (t1.removeFromLeft (t1.getWidth() / 2));
            rerollTgl.setBounds (t1);
            liveTgl.setBounds (r.removeFromTop (22));
        };

        // ---- humanizer ----
        addAll (secHum, { &hSwing, &hQuant, &hSpread, &hWindow, &hVelSpread, &hVelGroove, &hGhost, &hGhostVel, &hGridBtns, &hGhostBtns,
                          &capHGrid, &capHGhost, &humGenTgl });
        secHum.layout = [this] (Rectangle<int> r)
        {
            auto r1 = r.removeFromTop (66);
            const int w = r1.getWidth() / 6;
            for (auto* k : { &hSwing, &hQuant, &hSpread, &hWindow, &hVelSpread, &hVelGroove }) k->setBounds (r1.removeFromLeft (w));
            r.removeFromTop (2);
            auto r2 = r.removeFromTop (70);
            hGhost.setBounds (r2.removeFromLeft (w));
            hGhostVel.setBounds (r2.removeFromLeft (w));
            auto col = r2.reduced (6, 0);
            capHGrid.setBounds (col.removeFromTop (12)); hGridBtns.setBounds (col.removeFromTop (22).withWidth (150));
            capHGhost.setBounds (col.removeFromTop (12)); hGhostBtns.setBounds (col.removeFromTop (22));
            r.removeFromTop (6);
            humGenTgl.setBounds (r.removeFromTop (22));
        };

        // ---- lane inspector ----
        secLane.layout = [this] (Rectangle<int> r)
        {
            auto strip = r.removeFromTop (134);
            for (auto& s : strips) s->setBounds (strip);
            r.removeFromTop (4);
            capDice.setBounds (r.removeFromTop (12));
            randCombo.setBounds (r.removeFromTop (22).withWidth (150));
        };

        // ---- output ----
        addAll (secOut, { &midiOutTgl, &synthOnTgl, &capKit, &kitCombo, &outChannel, &synthVol, &exportBars, &dragPad });
        secOut.layout = [this] (Rectangle<int> r)
        {
            auto t = r.removeFromTop (22);
            midiOutTgl.setBounds (t.removeFromLeft (t.getWidth() / 2));
            synthOnTgl.setBounds (t);
            r.removeFromTop (2);
            auto k = r.removeFromTop (62);
            const int w = k.getWidth() / 4;
            auto kc = k.removeFromLeft (w + 20).reduced (0, 8);
            capKit.setBounds (kc.removeFromTop (12)); kitCombo.setBounds (kc.removeFromTop (22).withWidth (w + 12));
            for (auto* kn : { &outChannel, &synthVol, &exportBars }) kn->setBounds (k.removeFromLeft (w));
            r.removeFromTop (6);
            dragPad.setBounds (r.removeFromTop (46));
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
        slotA.setColour (TextButton::buttonOnColourId, pal::teal);
        slotB.setColour (TextButton::buttonOnColourId, pal::pink);
        for (auto* b : { &slotA, &slotB }) b->setColour (TextButton::textColourOnId, pal::bg);
        presetBtn.setColour (TextButton::textColourOffId, pal::teal);
        prevBtn.onClick = [this] { proc.presets.prev(); refresh (true); };
        nextBtn.onClick = [this] { proc.presets.next(); refresh (true); };
        presetBtn.onClick = [this] { showPresetMenu(); };
        saveBtn.onClick = [this] { showSaveDialog(); };
        slotA.onClick = [this] { switchSlot (0); };
        slotB.onClick = [this] { switchSlot (1); };
        undoBtn.onClick = [this] { proc.undo.undo(); };
        redoBtn.onClick = [this] { proc.undo.redo(); };
    }

    void showPresetMenu()
    {
        PopupMenu m;
        const auto names = proc.presets.getNames();
        const auto cur = proc.presets.getCurrentName();
        std::map<String, PopupMenu> subs;
        StringArray order;
        for (int i = 0; i < names.size(); ++i)
        {
            const auto cat = proc.presets.getCategory (i);
            if (! order.contains (cat)) order.add (cat);
            subs[cat].addItem (i + 1, names[i], true, names[i] == cur);
        }
        for (auto& c : order) m.addSubMenu (c, subs[c]);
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

    void updateSchool()
    {
        const int g = jlimit (0, gl::kNumGenres, roundToInt (apvts.getRawParameterValue (ids::genre)->load()));
        const int step = jlimit (0, gl::kNumLessons, roundToInt (apvts.getRawParameterValue (ids::lesson)->load()));
        String title, body, meta;
        if (g == 0)
        {
            title = "Pick a genre";
            body = "Choose footwork, amapiano, dembow, Dilla swing, baile funk or phonk above. Groove Lab writes that genre's patterns instead of the garage styles, and each genre comes with four short lessons that build the groove one lane at a time.";
            meta = "Lessons: pick Lesson 1 to hear only the kick, then step through to the full groove.";
        }
        else
        {
            const auto& su = gl::genreSetup (g);
            const int n = step == 0 ? gl::kNumLessons - 1 : step - 1;
            title = step == 0 ? String (gl::genreName (g)) + ": full groove" : String (gl::lessonTitle (g, n));
            body = step == 0 ? String (gl::lessonText (g, gl::kNumLessons - 1)) : String (gl::lessonText (g, n));
            meta = "Typical tempo " + String (su.bpm) + " BPM, swing " + String (roundToInt (su.swing * 100.f)) + "%. Set up this groove applies the swing, step rate and lane push/pull, then generates.";
        }
        lessonTitle.setText (title, dontSendNotification);
        lessonBody.setText (body, dontSendNotification);
        lessonMeta.setText (meta, dontSendNotification);
        setupBtn.setEnabled (g > 0);
    }

    void switchSlot (int target)
    {
        if (proc.presets.currentSlot == target) return;
        proc.presets.storeSlot (proc.presets.currentSlot);
        proc.presets.recallSlot (target);
        refresh (true);
    }

    void updateLane()
    {
        const int sel = grid.getSelectedLane();
        for (int i = 0; i < gl::kLanes; ++i) strips[(size_t) i]->setVisible (i == sel);
        secLane.title = String ("Lane: ") + gl::laneName (sel);
        secLane.accent = laneColours[sel];
        secLane.repaint();
    }

    void refresh (bool force)
    {
        const auto name = proc.presets.getCurrentName();
        if (name != presetBtn.getButtonText()) presetBtn.setButtonText (name);
        const int slot = proc.presets.currentSlot;
        slotA.setToggleState (slot == 0, dontSendNotification);
        slotB.setToggleState (slot == 1, dontSendNotification);
        undoBtn.setEnabled (proc.undo.canUndo());
        redoBtn.setEnabled (proc.undo.canRedo());
        const int mode = roundToInt (apvts.getRawParameterValue (ids::mode)->load());
        secGen.setAlpha (mode == 1 ? 0.45f : 1.f);
        secHum.setAlpha (mode == 0 ? 0.45f : 1.f);
        if (secSchool.isVisible()) updateSchool();
        copyBtn.setButtonText (proc.currentSlot() == 0 ? "Copy A to B" : "Copy B to A");
        if (force || bankSeen != proc.bankVersion.load())
        {
            bankSeen = proc.bankVersion.load();
            dragPad.refresh();
        }
    }

    void timerCallback() override
    {
        grid.refresh();
        refresh (false);
        float level = 0.f;
        for (auto& h : proc.laneHit) level = jmax (level, h.load());
        flash = level;
    }

    GrooveLabProcessor& proc;
    AudioProcessorValueTreeState& apvts;
    std::map<Component*, std::pair<String, String>> help;
    float flash = 0.f;
    int bankSeen = -1;
    bool hintVisible = true;
    std::unique_ptr<PropertiesFile> propsFile;
    static constexpr const char* layerNames[3] = { "Velocity", "Probability", "Ratchet" };

    StepGridView grid;
    ChoiceButtons modeBtns;
    ParamToggle audition, liveTgl;
    ChoiceButtons slotBtns, styleBtns, genreBtns, lessonBtns;
    Label lessonTitle, lessonBody, lessonMeta;
    TextButton schoolBtn, setupBtn, closeSchoolBtn;
    Knob density, variation, seed, steps, swing, morph;
    ChoiceCombo rateCombo, gridCombo;
    ParamToggle probTgl, rerollTgl;
    Knob hSwing, hQuant, hSpread, hWindow, hVelSpread, hVelGroove, hGhost, hGhostVel;
    ChoiceButtons hGridBtns, hGhostBtns;
    ParamToggle humGenTgl;
    ChoiceCombo randCombo;
    ParamToggle midiOutTgl, synthOnTgl;
    ChoiceCombo kitCombo;
    Knob outChannel, synthVol, exportBars;
    DragPad dragPad;
    std::array<std::unique_ptr<LaneStrip>, gl::kLanes> strips;
    Section secGrid, secSchool, secGen, secHum, secLane, secOut;
    Caption capRate, capGrid, capHGrid, capHGhost, capDice, capKit;
    TextButton layerBtns[3], copyBtn, swapBtn, genBtn, mutateBtn, clearBtn;
    TextButton prevBtn, presetBtn, nextBtn, saveBtn, slotA, slotB, undoBtn, redoBtn, hintClose;
    HelpBar helpBar;
};

//==============================================================================
GrooveLabEditor::GrooveLabEditor (GrooveLabProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), tooltip (this, 600)
{
    setLookAndFeel (&lnf);
    content = std::make_unique<Content> (proc);
    addAndMakeVisible (*content);
    setWantsKeyboardFocus (true);
    setResizeLimits (750, 480, (int) (baseWidth * 1.8), (int) (baseHeight * 1.8));
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
}

GrooveLabEditor::~GrooveLabEditor()
{
    content.reset();
    setLookAndFeel (nullptr);
}

void GrooveLabEditor::paint (juce::Graphics& g) { g.fillAll (glui::pal::bg); }

void GrooveLabEditor::resized()
{
    if (content == nullptr) return;
    content->setBounds (0, 0, baseWidth, baseHeight);
    content->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}

bool GrooveLabEditor::keyPressed (const juce::KeyPress& k)
{
    return content != nullptr && content->handleKey (k);
}
