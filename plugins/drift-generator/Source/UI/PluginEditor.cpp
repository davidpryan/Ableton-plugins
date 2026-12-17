#include "PluginEditor.h"
#include <map>

using namespace juce;
using namespace dgui;

namespace
{
String pct (double v) { return String (roundToInt (v * 100.0)) + "%"; }
String signedInt (double v) { const int i = roundToInt (v); return (i > 0 ? "+" : "") + String (i); }
String steps (double v) { return String (v, 1) + " st"; }
String midiNote (double n)
{
    const int v = jlimit (0, 127, roundToInt (n));
    return MidiMessage::getMidiNoteName (v, true, true, 3) + " " + String (v);
}

constexpr int kSavePresetId = 100001, kDeletePresetId = 100002, kOpenFolderId = 100003;

//==============================================================================
// Probability field of one loop: a bar per step, height = chance that the step plays.
class LoopRow : public Component
{
public:
    LoopRow (int idx, AudioProcessorValueTreeState& apvts) : index (idx), toggle (apvts, ids::loopId (idx, ids::key::on), "On", loopColour (idx))
    {
        addAndMakeVisible (toggle);
    }

    void setData (const dg::Settings& s, int playStep, int hitStep, float flashAmt, bool sel)
    {
        const bool changed = settings.seed != s.seed || ! sameLoop (settings.loops[(size_t) index], s.loops[(size_t) index])
                             || std::abs (settings.chance - s.chance) > 1e-6f || playStep != pos || hitStep != hit || sel != selected
                             || std::abs (flashAmt - flash) > 0.02f;
        settings = s; pos = playStep; hit = hitStep; flash = flashAmt; selected = sel;
        if (changed) repaint();
    }

    std::function<void (int)> onSelect;

    void resized() override { toggle.setBounds (8, 6, 56, 22); }
    void mouseDown (const MouseEvent&) override { if (onSelect) onSelect (index); }

    void paint (Graphics& g) override
    {
        const auto col = loopColour (index);
        const auto& L = settings.loops[(size_t) index];
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (selected ? pal::panelHi : pal::panel);
        g.fillRoundedRectangle (r, 6.f);
        g.setColour (selected ? col : pal::line);
        g.drawRoundedRectangle (r, 6.f, selected ? 1.6f : 1.f);

        auto head = getLocalBounds().removeFromLeft (150);
        g.setColour (L.on ? col : pal::dim);
        g.setFont (uiFont (12.f, true));
        g.drawText ("LOOP " + String (index + 1), head.withTrimmedLeft (70).withHeight (30), Justification::centredLeft, false);
        g.setColour (pal::dim);
        g.setFont (uiFont (11.f));
        g.drawText (String (L.length) + " steps  " + dg::rateName (L.rate), head.withTrimmedLeft (10).withY (30).withHeight (18), Justification::centredLeft, false);

        auto area = getLocalBounds().withTrimmedLeft (156).reduced (4, 6).toFloat();
        const int len = jlimit (1, dg::kMaxLen, L.length);
        const float cw = area.getWidth() / (float) len;
        const float gap = cw > 5.f ? 1.5f : 0.5f;
        for (int s = 0; s < len; ++s)
        {
            const float p = L.on ? dg::fieldProbability (L, s, settings.seed, index) * settings.chance : 0.f;
            auto cell = Rectangle<float> (area.getX() + cw * (float) s, area.getY(), cw, area.getHeight()).reduced (gap * 0.5f, 0.f);
            g.setColour (pal::bg.withAlpha (0.7f));
            g.fillRoundedRectangle (cell, 1.5f);
            const float h = jmax (1.5f, cell.getHeight() * p);
            const bool euclid = L.euclidPulses > 0 && L.euclidMix > 0.f && dg::euclidHit (L.euclidPulses, len, L.euclidRot, s);
            g.setColour (col.withAlpha (L.on ? 0.30f + 0.55f * p : 0.15f));
            g.fillRoundedRectangle (cell.withTop (cell.getBottom() - h), 1.5f);
            if (euclid && L.on)
            {
                g.setColour (pal::text.withAlpha (0.85f));
                g.fillEllipse (Rectangle<float> (4.f, 4.f).withCentre ({ cell.getCentreX(), cell.getY() + 4.f }));
            }
            if (s == pos && L.on)
            {
                g.setColour (pal::mint.withAlpha (0.9f));
                g.drawRoundedRectangle (cell.expanded (0.5f), 1.5f, 1.4f);
            }
            if (s == hit && flash > 0.02f)
            {
                g.setColour (pal::mint.withAlpha (flash * 0.5f));
                g.fillRoundedRectangle (cell, 1.5f);
            }
        }
    }

private:
    static bool sameLoop (const dg::LoopSettings& a, const dg::LoopSettings& b)
    {
        return a.on == b.on && a.length == b.length && a.rate == b.rate && std::abs (a.density - b.density) < 1e-6f && a.shape == b.shape
            && std::abs (a.depth - b.depth) < 1e-6f && a.euclidPulses == b.euclidPulses && a.euclidRot == b.euclidRot
            && std::abs (a.euclidMix - b.euclidMix) < 1e-6f;
    }
    int index;
    ParamToggle toggle;
    dg::Settings settings;
    int pos = -1, hit = -1;
    float flash = 0.f;
    bool selected = false;
};

//==============================================================================
// Upcoming notes of all four loops on a shared time axis, so the drift is visible.
class NoteRoll : public Component
{
public:
    void setData (const dg::Settings& s, double beat, bool run) { settings = s; playBeat = beat; running = run; repaint(); }

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const double span = 32.0;
        const double start = running ? std::floor (std::max (0.0, playBeat - 2.0)) : 0.0;
        g.setColour (pal::bg.withAlpha (0.6f));
        g.fillRoundedRectangle (r, 5.f);
        // beat grid
        for (int b = 0; b <= (int) span; ++b)
        {
            const float x = r.getX() + (float) (b / span) * r.getWidth();
            const bool bar = ((int) start + b) % 4 == 0;
            g.setColour (pal::line.withAlpha (bar ? 0.9f : 0.35f));
            g.drawVerticalLine (roundToInt (x), r.getY(), r.getBottom());
        }
        int lo = 127, hi = 0;
        struct N { double t, len; int note, vel, loop; };
        std::vector<N> notes;
        notes.reserve (256);
        for (int li = 0; li < dg::kNumLoops; ++li)
        {
            const auto& L = settings.loops[(size_t) li];
            if (! L.on) continue;
            const double sb = dg::rateBeats (L.rate);
            const auto n0 = (int64_t) std::floor (start / sb) - 8;
            const auto n1 = (int64_t) std::ceil ((start + span) / sb);
            for (int64_t n = std::max<int64_t> (0, n0); n <= n1 && notes.size() < 1500; ++n)
            {
                const auto sn = dg::evalStep (settings, li, n);
                if (! sn.play) continue;
                const double t = (double) n * sb + sn.delayBeats;
                if (t + sn.lenBeats < start || t > start + span) continue;
                notes.push_back ({ t, sn.lenBeats, sn.note, sn.velocity, li });
                lo = std::min (lo, sn.note); hi = std::max (hi, sn.note);
            }
        }
        if (hi < lo) { lo = 48; hi = 72; }
        lo -= 1; hi += 1;
        const float rowH = jlimit (2.f, 7.f, r.getHeight() / (float) (hi - lo + 1));
        for (const auto& n : notes)
        {
            const float x0 = r.getX() + (float) ((std::max (n.t, start) - start) / span) * r.getWidth();
            const float x1 = r.getX() + (float) ((std::min (n.t + n.len, start + span) - start) / span) * r.getWidth();
            const float y = r.getBottom() - 2.f - rowH * (float) (n.note - lo + 1);
            g.setColour (loopColour (n.loop).withAlpha (0.35f + 0.6f * (float) n.vel / 127.f));
            g.fillRoundedRectangle (x0, y, jmax (2.f, x1 - x0), rowH, 1.5f);
        }
        if (running)
        {
            const float x = r.getX() + (float) ((playBeat - start) / span) * r.getWidth();
            g.setColour (pal::mint);
            g.fillRect (x - 0.75f, r.getY(), 1.5f, r.getHeight());
        }
        else
        {
            g.setColour (pal::dim);
            g.setFont (uiFont (11.f));
            g.drawText ("Stopped: showing the first 32 beats. Press play, or set Trigger to Free run.", r.reduced (8.f, 2.f), Justification::bottomRight, false);
        }
    }

private:
    dg::Settings settings;
    double playBeat = 0.0;
    bool running = false;
};

//==============================================================================
class ActionButton : public TextButton
{
public:
    ActionButton (const String& label, Colour c, float fontH) : colour (c), fontHeight (fontH) { setButtonText (label); }
    void paintButton (Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        Colour fill = colour;
        if (over) fill = fill.brighter (0.12f);
        if (down) fill = fill.darker (0.25f);
        g.setGradientFill (ColourGradient (fill.brighter (0.15f), 0.f, r.getY(), fill.darker (0.25f), 0.f, r.getBottom(), false));
        g.fillRoundedRectangle (r, 7.f);
        g.setColour (colour.brighter (0.4f));
        g.drawRoundedRectangle (r, 7.f, 1.f);
        g.setColour (pal::bg);
        g.setFont (uiFont (fontHeight, true));
        g.drawText (getButtonText(), getLocalBounds(), Justification::centred, true);
    }
private:
    Colour colour;
    float fontHeight;
};

//==============================================================================
// Draggable MIDI-clip handle: dragging it out of the plug-in starts an OS file drag of the exported .mid.
class DragMidiButton : public Component
{
public:
    explicit DragMidiButton (DriftProcessor& p) : proc (p) {}
    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool over = isMouseOver();
        g.setColour (over ? pal::panelHi.brighter (0.2f) : pal::panelHi);
        g.fillRoundedRectangle (r, 6.f);
        g.setColour (over ? pal::amber : pal::line);
        g.drawRoundedRectangle (r, 6.f, 1.f);
        const float gh = jmin (r.getHeight() - 8.f, 18.f);
        auto icon = Rectangle<float> (r.getX() + 8.f, r.getCentreY() - gh * 0.5f, gh * 0.78f, gh);
        g.setColour (pal::amber);
        g.drawRoundedRectangle (icon, 2.f, 1.3f);
        g.fillEllipse (icon.getX() + icon.getWidth() * 0.18f, icon.getBottom() - gh * 0.38f, gh * 0.26f, gh * 0.2f);
        g.fillRect (icon.getX() + icon.getWidth() * 0.18f + gh * 0.22f, icon.getY() + gh * 0.22f, 1.4f, gh * 0.46f);
        g.setColour (pal::text);
        g.setFont (uiFont (12.f, true));
        g.drawText ("Drag MIDI", getLocalBounds().withTrimmedLeft ((int) (icon.getRight() + 8.f - r.getX())), Justification::centredLeft, false);
    }
    void mouseEnter (const MouseEvent&) override { repaint(); }
    void mouseExit (const MouseEvent&) override { repaint(); }
    void mouseUp (const MouseEvent&) override { dragging = false; }
    void mouseDrag (const MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() < 4 || dragging) return;
        auto* container = DragAndDropContainer::findParentDragContainerFor (this);
        if (container == nullptr) return;
        dragging = true;
        const auto file = proc.createMidiExportFile();
        DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }
private:
    DriftProcessor& proc;
    bool dragging = false;
};

//==============================================================================
// All editable controls of one loop. Four of these exist; only the selected one is visible.
class LoopPanel : public Component
{
public:
    LoopPanel (int idx, AudioProcessorValueTreeState& apvts) : index (idx)
    {
        const auto col = loopColour (idx);
        auto id = [idx] (const char* k) { return ids::loopId (idx, k); };
        auto knob = [&] (const char* key, const String& cap, std::function<String (double)> fmt) -> Knob*
        {
            knobs.push_back (std::make_unique<Knob> (apvts, id (key), cap, std::move (fmt), col));
            addAndMakeVisible (*knobs.back());
            return knobs.back().get();
        };
        // row 1: shape of the phrase; row 2: character of the notes
        length = knob (ids::key::len, "Length", {});
        phase = knob (ids::key::phase, "Phase", {});
        density = knob (ids::key::dens, "Density", pct);
        depth = knob (ids::key::depth, "Field depth", pct);
        pulses = knob (ids::key::eucP, "Euclid", [] (double v) { return roundToInt (v) == 0 ? String ("off") : String (roundToInt (v)); });
        rotation = knob (ids::key::eucR, "Rotate", {});
        mix = knob (ids::key::eucMix, "Euclid mix", pct);
        noteLen = knob (ids::key::noteLen, "Note len", steps);
        drift = knob (ids::key::drift, "Drift", pct);
        chord = knob (ids::key::chord, "Chord bias", pct);
        low = knob (ids::key::low, "Low", signedInt);
        high = knob (ids::key::high, "High", signedInt);
        vel = knob (ids::key::vel, "Velocity", {});
        velVar = knob (ids::key::velVar, "Vel var", pct);
        oct = knob (ids::key::oct, "Octave", signedInt);
        chan = knob (ids::key::chan, "Channel", {});
        rateCombo = std::make_unique<ChoiceCombo> (apvts, id (ids::key::rate));
        shapeCombo = std::make_unique<ChoiceCombo> (apvts, id (ids::key::shape));
        addAndMakeVisible (*rateCombo); addAndMakeVisible (*shapeCombo);
        capRate = std::make_unique<Caption> ("STEP RATE"); capShape = std::make_unique<Caption> ("FIELD SHAPE");
        addAndMakeVisible (*capRate); addAndMakeVisible (*capShape);
    }

    void resized() override
    {
        auto a = getLocalBounds();
        auto left = a.removeFromLeft (150);
        auto place = [] (Rectangle<int> r, Caption& c, Component& w) { c.setBounds (r.removeFromTop (14)); w.setBounds (r.removeFromTop (28)); };
        place (left.removeFromTop (50), *capRate, *rateCombo);
        place (left.removeFromTop (50), *capShape, *shapeCombo);
        a.removeFromLeft (8);
        const int cw = a.getWidth() / 8, ch = a.getHeight() / 2;
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (a.getX() + (int) (i % 8) * cw, a.getY() + (int) (i / 8) * ch, cw, ch);
    }

    std::vector<std::unique_ptr<Knob>> knobs;
    Knob *length, *phase, *density, *depth, *pulses, *rotation, *mix, *noteLen, *drift, *chord, *low, *high, *vel, *velVar, *oct, *chan;
    std::unique_ptr<ChoiceCombo> rateCombo, shapeCombo;
    std::unique_ptr<Caption> capRate, capShape;
    int index;
};
}

//==============================================================================
class DriftEditor::Content : public Component, private Timer
{
public:
    explicit Content (DriftProcessor& p)
        : proc (p), apvts (p.apvts),
          secRoll ("Next 32 beats", pal::violet), secLoops ("Loops: probability field per step (click a loop to edit it)"),
          secDetail ("Loop 1", loopColour (0)), secScale ("Scale & time", pal::violet), secOutput ("Output"), secSynth ("Preview synth", pal::violet),
          dragMidi (p), diceBtn ("ROLL")
    {
        setWantsKeyboardFocus (false);
        addMouseListener (this, true);

        for (auto* c : std::initializer_list<Component*> { &secRoll, &secLoops, &secDetail, &secScale, &secOutput, &secSynth,
                                                           &helpBar, &prevBtn, &presetBtn, &nextBtn, &slotA, &slotB,
                                                           &undoBtn, &redoBtn, &dragMidi, &barsSlider })
            addAndMakeVisible (c);

        buildTopBar();
        buildRoll();
        buildLoops();
        buildScale();
        buildOutput();
        buildSynth();
        applyHelpTexts();

        helpBar.setHelp ({}, defaultHelp());
        selectLoop (0);
        refreshState (true);
        startTimerHz (30);
    }

    ~Content() override { stopTimer(); }

    //--------------------------------------------------------------------------
    void paint (Graphics& g) override
    {
        const float x = 16.f, y = 8.f;
        const String a = "DRIFT", b = " ", c = "GENERATOR";
        const auto f = uiFont (22.f, true);
        const float wa = GlyphArrangement::getStringWidth (f, a);
        const float wb = GlyphArrangement::getStringWidth (f, b);
        g.setFont (f);
        g.setColour (pal::amber);  g.drawText (a, Rectangle<float> (x, y, wa + 4.f, 36.f), Justification::centredLeft, false);
        g.setColour (pal::dim);    g.drawText (b, Rectangle<float> (x + wa, y, wb + 4.f, 36.f), Justification::centredLeft, false);
        g.setColour (pal::violet); g.drawText (c, Rectangle<float> (x + wa + wb, y, 130.f, 36.f), Justification::centredLeft, false);

        auto s = statusArea();
        auto dot = Rectangle<float> (14.f, 14.f).withCentre ({ (float) s.getX() + 8.f, (float) s.getCentreY() });
        g.setColour (pal::line);
        g.fillEllipse (dot);
        if (flash > 0.02f)
        {
            g.setColour (pal::mint.withAlpha (flash * 0.35f));
            g.fillEllipse (dot.expanded (4.f * flash));
            g.setColour (pal::mint.withAlpha (jlimit (0.f, 1.f, flash)));
            g.fillEllipse (dot);
        }
        auto t = s.withTrimmedLeft (22);
        g.setFont (uiFont (12.f, true));
        g.setColour (lastRunning ? pal::mint : pal::dim);
        g.drawText (lastRunning ? (lastHost ? "HOST PLAYING" : "RUNNING") : "IDLE", t.removeFromLeft (100), Justification::centredLeft, true);
        if (lastTranspose != 0)
        {
            g.setColour (pal::amber);
            g.drawText ("TRANSPOSE " + signedInt (lastTranspose) + " st", t, Justification::centredLeft, true);
        }
    }

    void resized() override
    {
        const int m = 8;
        int x = 232;
        prevBtn.setBounds (x, 12, 26, 28);        x += 28;
        presetBtn.setBounds (x, 12, 200, 28);     x += 202;
        nextBtn.setBounds (x, 12, 26, 28);        x += 38;
        slotA.setBounds (x, 12, 28, 28);          x += 30;
        slotB.setBounds (x, 12, 28, 28);          x += 40;
        undoBtn.setBounds (x, 12, 46, 28);        x += 48;
        redoBtn.setBounds (x, 12, 46, 28);        x += 58;
        dragMidi.setBounds (x, 12, 110, 28);      x += 116;
        barsSlider.setBounds (x, 12, 84, 28);

        secRoll.setBounds (m, 56, baseW - 2 * m, 104);
        secLoops.setBounds (m, 164, baseW - 2 * m, 230);
        secDetail.setBounds (m, 398, baseW - 2 * m, 168);
        const int by = 570, bh = 140;
        secScale.setBounds (m, by, 400, bh);
        secOutput.setBounds (m + 400 + m, by, 318, bh);
        secSynth.setBounds (m + 400 + m + 318 + m, by, baseW - 4 * m - 400 - 318, bh);
        helpBar.setBounds (m, baseH - m - 28, baseW - 2 * m, 28);
    }

    bool handleKey (const KeyPress& k)
    {
        const auto mods = k.getModifiers();
        const juce_wchar ch = CharacterFunctions::toUpperCase (k.getTextCharacter());
        if (mods.isCommandDown() && ch == 'Z') { if (mods.isShiftDown()) proc.undo.redo(); else proc.undo.undo(); return true; }
        if (mods.isCommandDown() && ch == 'Y') { proc.undo.redo(); return true; }
        if (mods.isCommandDown() || mods.isAltDown()) return false;
        if (k == KeyPress::leftKey)  { proc.presets.prev(); return true; }
        if (k == KeyPress::rightKey) { proc.presets.next(); return true; }
        if (ch == 'R') { proc.rerollSeed(); return true; }
        if (ch >= '1' && ch <= '4') { selectLoop ((int) (ch - '1')); return true; }
        return false;
    }

    void mouseEnter (const MouseEvent& e) override { updateHelp (e); }
    void mouseMove (const MouseEvent& e) override { updateHelp (e); }
    void mouseExit (const MouseEvent& e) override { if (e.eventComponent == this) helpBar.setHelp ({}, defaultHelp()); }

private:
    static constexpr int baseW = DriftEditor::baseWidth, baseH = DriftEditor::baseHeight;

    static String defaultHelp()
    {
        return "Four loops of different lengths play against each other and slowly drift out of phase. Hover any control to see what it does. Press R for a new seed.";
    }

    Rectangle<int> statusArea() const { return { 880, 8, baseW - 880 - 12, 36 }; }

    void describe (Component& c, const String& name, const String& text)
    {
        help[&c] = { name, text };
        if (auto* t = dynamic_cast<SettableTooltipClient*> (&c)) t->setTooltip (name + ": " + text);
    }
    void describe (Knob& k, const String& name, const String& text) { help[&k] = { name, text }; k.setHelp (name, text); }

    void updateHelp (const MouseEvent& e)
    {
        for (Component* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        {
            auto it = help.find (c);
            if (it != help.end()) { helpBar.setHelp (it->second.first, it->second.second); return; }
        }
        helpBar.setHelp ({}, defaultHelp());
    }

    Knob* mk (const char* id, const String& caption, std::function<String (double)> fmt = {}, Colour accent = pal::amber)
    {
        knobs.push_back (std::make_unique<Knob> (apvts, id, caption, std::move (fmt), accent));
        return knobs.back().get();
    }
    ChoiceButtons* mkChoice (const char* id, StringArray labels, int cols, Colour accent = pal::amber)
    {
        choices.push_back (std::make_unique<ChoiceButtons> (apvts, id, std::move (labels), cols, std::vector<int>{}, accent));
        return choices.back().get();
    }
    ParamToggle* mkToggle (const char* id, const String& label, Colour accent = pal::amber)
    {
        toggles.push_back (std::make_unique<ParamToggle> (apvts, id, label, accent));
        return toggles.back().get();
    }
    Caption* mkCaption (const String& t)
    {
        captions.push_back (std::make_unique<Caption> (t));
        return captions.back().get();
    }

    //--------------------------------------------------------------------------
    void buildTopBar()
    {
        for (auto* b : { &prevBtn, &presetBtn, &nextBtn, &slotA, &slotB, &undoBtn, &redoBtn })
        {
            b->setColour (TextButton::buttonOnColourId, pal::amber);
            b->setWantsKeyboardFocus (false);
        }
        prevBtn.setButtonText ("<");  nextBtn.setButtonText (">");
        slotA.setButtonText ("A");    slotB.setButtonText ("B");
        undoBtn.setButtonText ("Undo"); redoBtn.setButtonText ("Redo");
        slotB.setColour (TextButton::buttonOnColourId, pal::violet);
        prevBtn.onClick = [this] { proc.presets.prev(); };
        nextBtn.onClick = [this] { proc.presets.next(); };
        presetBtn.onClick = [this] { showPresetMenu(); };
        slotA.onClick = [this] { switchSlot (0); };
        slotB.onClick = [this] { switchSlot (1); };
        undoBtn.onClick = [this] { proc.undo.undo(); };
        redoBtn.onClick = [this] { proc.undo.redo(); };

        barsSlider.setSliderStyle (Slider::LinearBar);
        barsSlider.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        barsSlider.setTextValueSuffix (" bars");
        barsSlider.setColour (Slider::rotarySliderFillColourId, pal::violet);
        barsSlider.setMouseDragSensitivity (200);
        if (auto* p = findParam (apvts, ids::exportBars))
        {
            barsAttach = std::make_unique<SliderParameterAttachment> (*p, barsSlider);
            barsSlider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
        }
    }

    void switchSlot (int n)
    {
        auto& pm = proc.presets;
        if (pm.currentSlot != n)
        {
            pm.storeSlot (pm.currentSlot);
            pm.currentSlot = n;
            pm.recallSlot (n);
        }
        refreshState (true);
    }

    void showPresetMenu()
    {
        auto& pm = proc.presets;
        const auto names = pm.getNames();
        PopupMenu menu;
        for (const auto& cat : pm.getCategories())
        {
            PopupMenu sub;
            for (int i = 0; i < names.size(); ++i)
                if (pm.getCategory (i) == cat)
                    sub.addItem (i + 1, names[i], true, i == pm.getCurrentIndex());
            menu.addSubMenu (cat, sub);
        }
        menu.addSeparator();
        menu.addItem (kSavePresetId, "Save as...");
        const int cur = pm.getCurrentIndex();
        menu.addItem (kDeletePresetId, "Delete user preset", cur >= 0 && ! pm.isFactory (cur) && cur < pm.getNumPresets());
        menu.addItem (kOpenFolderId, "Open preset folder");

        SafePointer<Content> safe (this);
        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetBtn).withMinimumWidth (presetBtn.getWidth()),
                            [safe] (int result)
        {
            if (safe == nullptr || result == 0) return;
            safe->handleMenuResult (result);
        });
    }

    void handleMenuResult (int result)
    {
        auto& pm = proc.presets;
        if (result == kSavePresetId)
        {
            auto* w = new AlertWindow ("Save preset", "Name for the new preset:", MessageBoxIconType::NoIcon, this);
            w->setLookAndFeel (&getLookAndFeel());
            w->addTextEditor ("name", pm.getCurrentName() == "Init" ? String() : pm.getCurrentName());
            w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
            w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
            SafePointer<Content> safe (this);
            w->enterModalState (true, ModalCallbackFunction::create ([safe, w] (int r)
            {
                if (r != 1 || safe == nullptr) return;
                const String name = w->getTextEditorContents ("name").trim();
                if (name.isNotEmpty())
                {
                    safe->proc.presets.saveUser (name);
                    safe->refreshState (true);
                }
            }), true);
        }
        else if (result == kDeletePresetId)
        {
            const int cur = pm.getCurrentIndex();
            if (cur >= 0 && ! pm.isFactory (cur)) { pm.deleteUser (pm.getCurrentName()); refreshState (true); }
        }
        else if (result == kOpenFolderId)
        {
            auto f = pm.getUserFolder();
            f.createDirectory();
            f.revealToUser();
        }
        else
        {
            pm.loadIndex (result - 1);
            refreshState (true);
        }
    }

    //--------------------------------------------------------------------------
    void selectLoop (int i)
    {
        selected = jlimit (0, dg::kNumLoops - 1, i);
        for (int k = 0; k < dg::kNumLoops; ++k) panels[(size_t) k]->setVisible (k == selected);
        secDetail.title = "Loop " + String (selected + 1) + ": phrase, probability field, Euclid, notes";
        secDetail.accent = loopColour (selected);
        secDetail.repaint();
    }

    void buildRoll()
    {
        secRoll.addAndMakeVisible (roll);
        secRoll.layout = [this] (Rectangle<int> a) { roll.setBounds (a); };
    }

    void buildLoops()
    {
        for (int i = 0; i < dg::kNumLoops; ++i)
        {
            rows[(size_t) i] = std::make_unique<LoopRow> (i, apvts);
            rows[(size_t) i]->onSelect = [this] (int l) { selectLoop (l); };
            secLoops.addAndMakeVisible (*rows[(size_t) i]);
            panels[(size_t) i] = std::make_unique<LoopPanel> (i, apvts);
            secDetail.addAndMakeVisible (*panels[(size_t) i]);
        }
        secLoops.layout = [this] (Rectangle<int> a)
        {
            const int h = a.getHeight() / dg::kNumLoops;
            for (int i = 0; i < dg::kNumLoops; ++i)
                rows[(size_t) i]->setBounds (a.getX(), a.getY() + i * h, a.getWidth(), h - 3);
        };
        secDetail.layout = [this] (Rectangle<int> a) { for (auto& p : panels) p->setBounds (a); };

        reseedLoopBtn.setButtonText ("New phrase");
        reseedLoopBtn.setColour (TextButton::buttonOnColourId, pal::violet);
        reseedLoopBtn.setWantsKeyboardFocus (false);
        reseedLoopBtn.onClick = [this] { proc.reseedLoop (selected); };
        secDetail.addAndMakeVisible (reseedLoopBtn);
        auto oldLayout = secDetail.layout;
        secDetail.layout = [this, oldLayout] (Rectangle<int> a)
        {
            oldLayout (a);
            for (auto& p : panels) p->setBounds (a.withTrimmedBottom (0));
            reseedLoopBtn.setBounds (a.getX(), a.getBottom() - 26, 150, 24);
        };
    }

    void buildScale()
    {
        scaleCombo = std::make_unique<ChoiceCombo> (apvts, ids::scale);
        rootCombo = std::make_unique<ChoiceCombo> (apvts, ids::root);
        capScale = mkCaption ("SCALE"); capRoot = mkCaption ("ROOT");
        trans = mk (ids::transpose, "Transpose", signedInt, pal::violet);
        chanceK = mk (ids::chance, "Chance", pct, pal::violet);
        seedK = mk (ids::seed, "Seed", {}, pal::violet);
        htime = mk (ids::humTime, "Hum time", pct, pal::violet);
        hvel = mk (ids::humVel, "Hum vel", pct, pal::violet);
        diceBtn.onClick = [this] { proc.rerollSeed(); };
        for (auto* c : std::initializer_list<Component*> { scaleCombo.get(), rootCombo.get(), capScale, capRoot, trans, chanceK, seedK, htime, hvel, &diceBtn })
            secScale.addAndMakeVisible (c);
        secScale.layout = [this] (Rectangle<int> a)
        {
            auto top = a.removeFromTop (44);
            auto l = top.removeFromLeft (230);
            capScale->setBounds (l.removeFromTop (14)); scaleCombo->setBounds (l.removeFromTop (28));
            top.removeFromLeft (10);
            auto r = top.removeFromLeft (90);
            capRoot->setBounds (r.removeFromTop (14)); rootCombo->setBounds (r.removeFromTop (28));
            const int w = a.getWidth() / 6;
            int x = a.getX();
            for (auto* k : { trans, chanceK, seedK, htime, hvel }) { k->setBounds (x, a.getY(), w, a.getHeight()); x += w; }
            diceBtn.setBounds (x + 2, a.getY() + 20, w - 4, 26);
        };
    }

    void buildOutput()
    {
        trig = mkChoice (ids::triggerMode, { "Host", "Free run", "Held", "Latch" }, 4);
        follow = mkToggle (ids::followMidi, "Follow MIDI");
        mout = mkToggle (ids::midiOut, "MIDI out");
        baseK = mk (ids::baseNote, "Base note", midiNote);
        capTrig = mkCaption ("TRIGGER");
        for (auto* c : std::initializer_list<Component*> { trig, follow, mout, baseK, capTrig }) secOutput.addAndMakeVisible (c);
        secOutput.layout = [this] (Rectangle<int> a)
        {
            capTrig->setBounds (a.removeFromTop (14));
            trig->setBounds (a.removeFromTop (28));
            a.removeFromTop (6);
            auto left = a.removeFromLeft (150);
            follow->setBounds (left.removeFromTop (24));
            mout->setBounds (left.removeFromTop (24));
            baseK->setBounds (a.withTrimmedLeft (10).withWidth (110));
        };
    }

    void buildSynth()
    {
        synOn = mkToggle (ids::synthOn, "On", pal::violet);
        wave = mkChoice (ids::synthWave, { "Sine", "Tri", "Saw", "Pad" }, 4, pal::violet);
        vol = mk (ids::synthVol, "Volume", pct, pal::violet);
        atk = mk (ids::synthAttack, "Attack", pct, pal::violet);
        rel = mk (ids::synthRelease, "Release", pct, pal::violet);
        cut = mk (ids::synthCutoff, "Cutoff", pct, pal::violet);
        space = mk (ids::synthSpace, "Space", pct, pal::violet);
        for (auto* c : std::initializer_list<Component*> { synOn, wave, vol, atk, rel, cut, space }) secSynth.addAndMakeVisible (c);
        secSynth.layout = [this] (Rectangle<int> a)
        {
            auto top = a.removeFromTop (28);
            synOn->setBounds (top.removeFromLeft (70));
            wave->setBounds (top.removeFromLeft (200));
            const int w = a.getWidth() / 5;
            int x = a.getX();
            for (auto* k : { vol, atk, rel, cut, space }) { k->setBounds (x, a.getY() + 2, w, a.getHeight() - 2); x += w; }
        };
    }

    void applyHelpTexts()
    {
        describe (secRoll, "Preview", "The next 32 beats of notes from all four loops, coloured by loop. Watch the loops slide against each other: this is the drift.");
        describe (secLoops, "Loops", "Each loop repeats its own phrase of 1-64 steps. Different lengths mean the loops only line up again after the least common multiple of their lengths. Bars show the chance each step plays.");
        describe (secDetail, "Loop controls", "Everything about the selected loop. Click a loop above (or press 1-4) to edit another.");
        for (int i = 0; i < dg::kNumLoops; ++i)
        {
            auto& p = *panels[(size_t) i];
            describe (*p.length, "Length", "Number of steps in this loop's phrase, 1 to 64. Use different (ideally coprime) lengths on each loop so they drift apart slowly.");
            describe (*p.phase, "Phase", "Starts the phrase this many steps in, so two loops with the same length can be offset against each other.");
            describe (*p.density, "Density", "Overall chance that a step plays. Also host-automatable for each loop.");
            describe (*p.depth, "Field depth", "How strongly the Field Shape shapes the per-step probability. Zero is flat.");
            describe (*p.pulses, "Euclid pulses", "Spreads this many hits as evenly as possible over the phrase (Euclidean rhythm). Zero turns it off.");
            describe (*p.rotation, "Euclid rotate", "Shifts the Euclidean pattern along the phrase.");
            describe (*p.mix, "Euclid mix", "0 ignores the Euclidean pattern, 100% plays only its hits. In between it pulls the probability towards the hits.");
            describe (*p.noteLen, "Note length", "How long each note lasts, measured in steps of this loop. Long notes overlap into soft chords.");
            describe (*p.drift, "Drift", "How much the phrase mutates from one cycle to the next. 0 repeats exactly, 100% re-rolls every note every time.");
            describe (*p.chord, "Chord bias", "Favours the root, third and fifth of the scale over the other notes in the pitch range.");
            describe (*p.low, "Low", "Lowest scale degree this loop may play, counted from the root (negative is below).");
            describe (*p.high, "High", "Highest scale degree this loop may play.");
            describe (*p.vel, "Velocity", "Base note velocity.");
            describe (*p.velVar, "Velocity variation", "How much the velocity of each step varies around the base velocity.");
            describe (*p.oct, "Octave", "Moves the whole loop up or down in octaves.");
            describe (*p.chan, "MIDI channel", "MIDI channel this loop sends on, so each loop can play a different instrument.");
            describe (*p.rateCombo, "Step rate", "How long one step lasts, from sixteenth notes to two bars. Slow rates give a floating, ambient feel.");
            describe (*p.shapeCombo, "Field shape", "Shapes the chance of each step across the phrase: ramps, arch, accents, scatter or waves.");
        }
        describe (reseedLoopBtn, "New phrase", "Gives the selected loop a new random starting point without touching the other three loops.");
        describe (secScale, "Scale & time", "Which notes the loops use, global probability, the random seed and humanize.");
        describe (*scaleCombo, "Scale", "The set of notes all loops pick from. Pentatonic and whole-tone scales never clash, so they drift beautifully.");
        describe (*rootCombo, "Root", "The key. Degree 0 of every loop plays this note.");
        describe (*trans, "Transpose", "Shifts everything up or down in semitones. Notes you play add to this when Follow MIDI is on.");
        describe (*chanceK, "Chance", "Global probability multiplier on top of each loop's density. Lower it for a sparser, thinner texture.");
        describe (*seedK, "Seed", "The number behind every random choice. The same seed always plays the same music, so playback and exports are repeatable.");
        describe (diceBtn, "Roll new seed", "Picks a new random seed: a whole new set of phrases.");
        describe (*htime, "Humanize timing", "Delays notes by a small random amount so they do not sit on the grid.");
        describe (*hvel, "Humanize velocity", "Adds random wobble to note velocities.");
        describe (secOutput, "Output", "How the plug-in is triggered and what MIDI it sends. Route its MIDI to an instrument track in Live.");
        describe (*trig, "Trigger mode", "Host: plays while Live plays. Free run: always plays. Held: plays only while you hold a key. Latch: a key starts it and it keeps going.");
        describe (*follow, "Follow MIDI", "Transposes the loops by the key you play, relative to the Base note.");
        describe (*mout, "MIDI out", "Turns the MIDI output on or off. Turn it off to hear only the preview synth.");
        describe (*baseK, "Base note", "The key that plays the loops untransposed when Follow MIDI is on. 60 is middle C.");
        describe (secSynth, "Preview synth", "A soft built-in synth with reverb so you can hear the loops straight away. It does not replace your real instrument.");
        describe (*synOn, "Preview synth on", "Turn it off when you route the MIDI to another instrument.");
        describe (*wave, "Waveform", "Sine and Triangle are pure, Saw is brighter, Pad is a detuned, wide sound.");
        describe (*vol, "Volume", "Level of the preview synth only. Does not affect MIDI output.");
        describe (*atk, "Attack", "How slowly each note fades in, from 4 ms to 4 seconds.");
        describe (*rel, "Release", "How long each note rings out after it ends.");
        describe (*cut, "Cutoff", "Brightness of the preview synth.");
        describe (*space, "Space", "Amount of built-in reverb.");
        describe (prevBtn, "Previous preset", "Loads the previous preset. Left arrow key also works.");
        describe (nextBtn, "Next preset", "Loads the next preset. Right arrow key also works.");
        describe (presetBtn, "Presets", "Pick a factory preset, save your own, or open the preset folder.");
        describe (slotA, "A/B compare A", "Switch to snapshot A.");
        describe (slotB, "A/B compare B", "Switch to snapshot B. The first time you switch, B starts as a copy of A.");
        describe (undoBtn, "Undo", "Undo the last parameter change.");
        describe (redoBtn, "Redo", "Redo the last undone change.");
        describe (dragMidi, "Drag MIDI", "Drag this into a MIDI clip slot or the arrangement to commit what the loops play as a real MIDI clip, for the number of bars on the right.");
        describe (barsSlider, "Export length", "How many bars Drag MIDI exports, 1 to 64.");
        describe (helpBar, "Help", "This bar explains whatever you hover over.");
    }

    //--------------------------------------------------------------------------
    void refreshState (bool force)
    {
        const String name = proc.presets.getCurrentName();
        if (force || name != lastPreset) { lastPreset = name; presetBtn.setButtonText (name.isEmpty() ? "Init" : name); }
        const int slot = proc.presets.currentSlot;
        slotA.setToggleState (slot == 0, dontSendNotification);
        slotB.setToggleState (slot == 1, dontSendNotification);
        undoBtn.setEnabled (proc.undo.canUndo());
        redoBtn.setEnabled (proc.undo.canRedo());
    }

    void timerCallback() override
    {
        refreshState (false);
        bool dirty = false;
        int tickSum = 0;
        for (auto& t : proc.loopHitTick) tickSum += t.load();
        if (tickSum != lastTick) { lastTick = tickSum; flash = 1.f; dirty = true; }
        else if (flash > 0.f) { flash = flash > 0.05f ? flash * 0.85f : 0.f; dirty = true; }
        const bool host = proc.hostPlaying.load(), run = proc.running.load();
        if (host != lastHost || run != lastRunning) { lastHost = host; lastRunning = run; dirty = true; }
        const int tr = proc.transposeLive.load();
        if (tr != lastTranspose) { lastTranspose = tr; dirty = true; }
        if (dirty) repaint (statusArea());

        const auto s = proc.buildSettings();
        for (int i = 0; i < dg::kNumLoops; ++i)
        {
            const int hitTick = proc.loopHitTick[(size_t) i].load();
            if (hitTick != lastLoopTick[(size_t) i]) { lastLoopTick[(size_t) i] = hitTick; rowFlash[(size_t) i] = 1.f; }
            else rowFlash[(size_t) i] = rowFlash[(size_t) i] > 0.05f ? rowFlash[(size_t) i] * 0.85f : 0.f;
            rows[(size_t) i]->setData (s, proc.loopPos[(size_t) i].load(), proc.loopHitStep[(size_t) i].load(), rowFlash[(size_t) i], i == selected);
        }
        roll.setData (s, proc.playBeat.load(), run);
    }

    //--------------------------------------------------------------------------
    DriftProcessor& proc;
    AudioProcessorValueTreeState& apvts;
    std::map<Component*, std::pair<String, String>> help;

    Section secRoll, secLoops, secDetail, secScale, secOutput, secSynth;
    NoteRoll roll;
    std::array<std::unique_ptr<LoopRow>, dg::kNumLoops> rows;
    std::array<std::unique_ptr<LoopPanel>, dg::kNumLoops> panels;
    TextButton reseedLoopBtn;
    DragMidiButton dragMidi;
    DiceButton diceBtn;
    TextButton prevBtn, presetBtn, nextBtn, slotA, slotB, undoBtn, redoBtn;
    Slider barsSlider;
    std::unique_ptr<SliderParameterAttachment> barsAttach;
    HelpBar helpBar;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<ChoiceButtons>> choices;
    std::vector<std::unique_ptr<ParamToggle>> toggles;
    std::vector<std::unique_ptr<Caption>> captions;
    std::unique_ptr<ChoiceCombo> scaleCombo, rootCombo;
    ChoiceButtons *trig = nullptr, *wave = nullptr;
    Knob *trans = nullptr, *chanceK = nullptr, *seedK = nullptr, *htime = nullptr, *hvel = nullptr, *baseK = nullptr,
         *vol = nullptr, *atk = nullptr, *rel = nullptr, *cut = nullptr, *space = nullptr;
    ParamToggle *follow = nullptr, *mout = nullptr, *synOn = nullptr;
    Caption *capScale = nullptr, *capRoot = nullptr, *capTrig = nullptr;

    String lastPreset;
    int selected = 0, lastTick = 0, lastTranspose = 0;
    std::array<int, dg::kNumLoops> lastLoopTick {};
    std::array<float, dg::kNumLoops> rowFlash {};
    bool lastHost = false, lastRunning = false;
    float flash = 0.f;
};

//==============================================================================
DriftEditor::DriftEditor (DriftProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), tooltip (this, 600)
{
    setLookAndFeel (&lnf);
    content = std::make_unique<Content> (proc);
    addAndMakeVisible (*content);
    setWantsKeyboardFocus (true);
    setResizeLimits ((int) (baseWidth * 0.7), (int) (baseHeight * 0.7), (int) (baseWidth * 1.6), (int) (baseHeight * 1.6));
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
}

DriftEditor::~DriftEditor()
{
    content.reset();
    setLookAndFeel (nullptr);
}

void DriftEditor::paint (juce::Graphics& g) { g.fillAll (pal::bg); }

void DriftEditor::resized()
{
    if (content == nullptr) return;
    content->setBounds (0, 0, baseWidth, baseHeight);
    content->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}

bool DriftEditor::keyPressed (const juce::KeyPress& k)
{
    return content != nullptr && content->handleKey (k);
}
