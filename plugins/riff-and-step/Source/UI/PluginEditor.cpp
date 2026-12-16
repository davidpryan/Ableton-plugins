#include "PluginEditor.h"
#include "LaneEditor.h"
#include <map>

using namespace juce;
using namespace rsui;

namespace
{
String pct (double v) { return String (roundToInt (v * 100.0)) + "%"; }
String signedPct (double v) { const int p = roundToInt (v * 100.0); return (p > 0 ? "+" : "") + String (p) + "%"; }
String signedInt (double v) { const int i = roundToInt (v); return (i > 0 ? "+" : "") + String (i); }
String twoDp (double v) { return String (v, 2); }
String midiNote (double n)
{
    const int v = jlimit (0, 127, roundToInt (n));
    return MidiMessage::getMidiNoteName (v, true, true, 3) + " " + String (v);
}

// Large accent action button (ROLL / EVOLVE / APPLY).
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
        if (hasKeyboardFocus (false))
        {
            g.setColour (pal::text.withAlpha (0.7f));
            g.drawRoundedRectangle (r.expanded (1.5f), 8.f, 1.2f);
        }
    }
private:
    Colour colour;
    float fontHeight;
};

constexpr int kSavePresetId = 100001, kDeletePresetId = 100002, kOpenFolderId = 100003;
}

//==============================================================================
class RiffStepEditor::Content : public Component, private Timer
{
public:
    explicit Content (RiffStepProcessor& p)
        : proc (p), apvts (p.apvts),
          secRiff ("Riff generator"), secPreview ("Pattern preview", pal::violet), secLanes ("Step lanes"),
          secScale ("Scale & time", pal::violet), secOutput ("Output"), secSynth ("Preview synth", pal::violet),
          noteRoll (p), laneStrip (p), laneEditor (p), dragMidi (p),
          rollBtn ("ROLL", pal::amber, 22.f), evolveBtn ("EVOLVE", pal::violet, 17.f), applyBtn ("APPLY", pal::violet, 13.f),
          evolveAmount ("Amount", 0.0, 1.0, 0.3, pct, pal::violet),
          diceBtn ("RESEED")
    {
        setWantsKeyboardFocus (false);
        addMouseListener (this, true);

        for (auto* c : std::initializer_list<Component*> { &secRiff, &secPreview, &secLanes, &secScale, &secOutput, &secSynth,
                                                           &helpBar, &prevBtn, &presetBtn, &nextBtn, &slotA, &slotB,
                                                           &undoBtn, &redoBtn, &dragMidi, &barsSlider })
            addAndMakeVisible (c);

        buildTopBar();
        buildRiff();
        buildPreviewAndLanes();
        buildScale();
        buildOutput();
        buildSynth();
        applyHelpTexts();

        helpBar.setHelp ({}, defaultHelp());
        refreshState (true);
        startTimerHz (30);
    }

    ~Content() override { stopTimer(); }

    //--------------------------------------------------------------------------
    void paint (Graphics& g) override
    {
        // wordmark
        const float x = 16.f, y = 8.f;
        g.setFont (uiFont (24.f, true));
        const String a = "RIFF", b = " & ", c = "STEP";
        const float wa = GlyphArrangement::getStringWidth (uiFont (24.f, true), a);
        const float wb = GlyphArrangement::getStringWidth (uiFont (24.f, true), b);
        g.setColour (pal::amber);  g.drawText (a, Rectangle<float> (x, y, wa + 4.f, 36.f), Justification::centredLeft, false);
        g.setColour (pal::dim);    g.drawText (b, Rectangle<float> (x + wa, y, wb + 4.f, 36.f), Justification::centredLeft, false);
        g.setColour (pal::violet); g.drawText (c, Rectangle<float> (x + wa + wb, y, 80.f, 36.f), Justification::centredLeft, false);

        // status (right side of the top bar)
        auto s = statusArea();
        const bool host = lastHost;
        // note flash dot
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
        g.setColour (host ? pal::mint : pal::dim);
        g.drawText (host ? "HOST PLAYING" : "FREE", t.removeFromLeft (96), Justification::centredLeft, true);
        if (lastTranspose != 0)
        {
            g.setColour (pal::amber);
            g.drawText ("TRANSPOSE " + signedInt (lastTranspose) + " st", t, Justification::centredLeft, true);
        }
    }

    void resized() override
    {
        const int m = 8;
        // top bar
        int x = 180;
        prevBtn.setBounds (x, 12, 26, 28);        x += 28;
        presetBtn.setBounds (x, 12, 200, 28);     x += 202;
        nextBtn.setBounds (x, 12, 26, 28);        x += 38;
        slotA.setBounds (x, 12, 28, 28);          x += 30;
        slotB.setBounds (x, 12, 28, 28);          x += 40;
        undoBtn.setBounds (x, 12, 46, 28);        x += 48;
        redoBtn.setBounds (x, 12, 46, 28);        x += 58;
        dragMidi.setBounds (x, 12, 120, 28);      x += 128;
        barsSlider.setBounds (x, 12, 100, 28);

        const int top = 52, mainH = 546;
        secRiff.setBounds (m, top, 300, mainH);
        secScale.setBounds (baseW - m - 250, top, 250, mainH);
        const int cx = m + 300 + m, cw = baseW - m - 250 - m - cx;
        secPreview.setBounds (cx, top, cw, 200);
        secLanes.setBounds (cx, top + 200 + m, cw, mainH - 200 - m);
        const int by = top + mainH + m, bh = 110;
        secOutput.setBounds (m, by, 620, bh);
        secSynth.setBounds (m + 620 + m, by, baseW - 3 * m - 620, bh);
        helpBar.setBounds (m, baseH - m - 28, baseW - 2 * m, 28);
    }

    bool handleKey (const KeyPress& k)
    {
        const auto mods = k.getModifiers();
        const juce_wchar ch = CharacterFunctions::toUpperCase (k.getTextCharacter());
        if (mods.isCommandDown() && ch == 'Z')
        {
            if (mods.isShiftDown()) doRedo(); else doUndo();
            return true;
        }
        if (mods.isCommandDown() && ch == 'Y') { doRedo(); return true; }
        if (mods.isCommandDown() || mods.isAltDown()) return false;
        if (k == KeyPress::leftKey)  { proc.presets.prev(); return true; }
        if (k == KeyPress::rightKey) { proc.presets.next(); return true; }
        if (ch == 'R') { proc.rollAll(); return true; }
        if (ch == 'E') { proc.evolve ((float) evolveAmount.slider.getValue()); return true; }
        if (ch >= '1' && ch <= '9') { selectLane ((int) (ch - '1')); return true; }
        if (ch == '0') { selectLane (9); return true; }
        return false;
    }

    //--------------------------------------------------------------------------
    // help system: hovering a registered component (or one of its children) updates the help bar
    void mouseEnter (const MouseEvent& e) override { updateHelp (e); }
    void mouseMove (const MouseEvent& e) override { updateHelp (e); }
    void mouseExit (const MouseEvent& e) override { if (e.eventComponent == this) helpBar.setHelp ({}, defaultHelp()); }

private:
    static constexpr int baseW = RiffStepEditor::baseWidth, baseH = RiffStepEditor::baseHeight;

    static String defaultHelp()
    {
        return "Hover any control to see what it does. Press ROLL (R) for a fresh riff, then shape it in the lanes. Notes play from the Riff and Step MIDI output.";
    }

    Rectangle<int> statusArea() const { return { 868, 8, baseW - 868 - 12, 36 }; }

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

    void describe (Knob* k, const String& name, const String& text) { describe (*k, name, text); }
    template <typename T>
    void describe (T* c, const String& name, const String& text) { describe (static_cast<Component&> (*c), name, text); }

    void updateHelp (const MouseEvent& e)
    {
        for (Component* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
        {
            if (c == &laneEditor) return;   // the lane editor reports its own context-sensitive help
            auto it = help.find (c);
            if (it != help.end()) { helpBar.setHelp (it->second.first, it->second.second); return; }
        }
        helpBar.setHelp ({}, defaultHelp());
    }

    //--------------------------------------------------------------------------
    Knob* mk (const char* id, const String& caption, std::function<String (double)> fmt = {}, Colour accent = pal::amber)
    {
        knobs.push_back (std::make_unique<Knob> (apvts, id, caption, std::move (fmt), accent));
        return knobs.back().get();
    }
    ChoiceButtons* mkChoice (const char* id, StringArray labels, int cols, std::vector<int> vals = {}, Colour accent = pal::amber)
    {
        choices.push_back (std::make_unique<ChoiceButtons> (apvts, id, std::move (labels), cols, std::move (vals), accent));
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

    static void place (Component* c, int x, int y, int w, int h) { c->setBounds (x, y, w, h); }
    static void placeGrid (Rectangle<int> area, const std::vector<Component*>& items, int cols, int cellW, int cellH, int gapY = 0)
    {
        for (size_t i = 0; i < items.size(); ++i)
        {
            const int col = (int) i % cols, row = (int) i / cols;
            items[i]->setBounds (area.getX() + col * cellW, area.getY() + row * (cellH + gapY), cellW, cellH);
        }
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
        slotA.setColour (TextButton::buttonOnColourId, pal::amber);
        slotB.setColour (TextButton::buttonOnColourId, pal::violet);
        prevBtn.onClick = [this] { proc.presets.prev(); };
        nextBtn.onClick = [this] { proc.presets.next(); };
        presetBtn.onClick = [this] { showPresetMenu(); };
        slotA.onClick = [this] { switchSlot (0); };
        slotB.onClick = [this] { switchSlot (1); };
        undoBtn.onClick = [this] { doUndo(); };
        redoBtn.onClick = [this] { doRedo(); };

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

    void doUndo() { if (! proc.undoPattern()) proc.undo.undo(); }
    void doRedo() { if (! proc.redoPattern()) proc.undo.redo(); }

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
        const auto cats = pm.getCategories();
        for (const auto& cat : cats)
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
            if (cur >= 0 && ! pm.isFactory (cur))
            {
                pm.deleteUser (pm.getCurrentName());
                refreshState (true);
            }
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
    void selectLane (int lane)
    {
        lane = jlimit (0, rs::NumLanes - 1, lane);
        laneEditor.setLane (lane);
        laneStrip.setSelected (lane);
    }

    void buildPreviewAndLanes()
    {
        secPreview.addAndMakeVisible (noteRoll);
        secPreview.layout = [this] (Rectangle<int> a) { noteRoll.setBounds (a); };

        secLanes.addAndMakeVisible (laneStrip);
        secLanes.addAndMakeVisible (laneEditor);
        secLanes.layout = [this] (Rectangle<int> a)
        {
            auto strip = a.removeFromLeft (176);
            a.removeFromLeft (8);
            laneStrip.setBounds (strip);
            laneEditor.setBounds (a);
        };
        laneStrip.onSelect = [this] (int lane) { selectLane (lane); };
        laneEditor.onHelp = [this] (const String& t, const String& b) { helpBar.setHelp (t, b.isEmpty() ? defaultHelp() : b); };
        selectLane (0);
    }

    //--------------------------------------------------------------------------
    void buildRiff()
    {
        StringArray styles;
        for (int i = 0; i < (int) rs::RiffStyle::Count; ++i) styles.add (rs::riffStyleName (i));
        style = mkChoice (ids::riffStyle, styles, 3);

        rlen = mk (ids::riffLength, "Length");
        rdens = mk (ids::riffDensity, "Density", pct);
        rrep = mk (ids::riffRepeat, "Repeat", pct);
        rleap = mk (ids::riffLeap, "Leap", pct);
        rcont = mk (ids::riffContour, "Contour", signedPct);
        rlow = mk (ids::riffLow, "Low", signedInt);
        rhigh = mk (ids::riffHigh, "High", signedInt);
        roct = mk (ids::riffOctave, "Oct jump", pct);
        racc = mk (ids::riffAccent, "Accent", pct);
        rvvar = mk (ids::riffVelVar, "Vel var", pct);
        rvel = mk (ids::riffVel, "Velocity");
        rlvar = mk (ids::riffLenVar, "Len var", pct);
        rslide = mk (ids::riffSlide, "Slide", pct);
        rtie = mk (ids::riffTie, "Tie", pct);
        rratch = mk (ids::riffRatchet, "Ratchet", pct);
        rcvar = mk (ids::riffChanceVar, "Prob var", pct);
        down = mkToggle (ids::riffDownbeat, "Downbeat");
        epulse = mk (ids::euclidPulses, "Pulses", {}, pal::violet);
        erot = mk (ids::euclidRot, "Rotate", {}, pal::violet);

        rollBtn.onClick = [this] { proc.rollAll(); };
        evolveBtn.onClick = [this] { proc.evolve ((float) evolveAmount.slider.getValue()); };
        applyBtn.onClick = [this] { proc.applyEuclidFromParams(); };

        for (auto* c : std::initializer_list<Component*> { &rollBtn, &evolveBtn, &evolveAmount, style, down, &applyBtn })
            secRiff.addAndMakeVisible (c);
        for (auto* k : { rlen, rdens, rrep, rleap, rcont, rlow, rhigh, roct, racc, rvvar, rvel, rlvar, rslide, rtie, rratch, rcvar, epulse, erot })
            secRiff.addAndMakeVisible (k);

        secRiff.layout = [this] (Rectangle<int> a)
        {
            const int x = a.getX(), y = a.getY(), cw = 56, ch = 79;
            place (&rollBtn, x, y, 110, ch);
            place (&evolveBtn, x + 114, y, 110, ch);
            place (&evolveAmount, x + 228, y, cw, ch);
            int yy = y + ch + 10;
            place (style, x, yy, a.getWidth(), 44);
            const int c3 = (a.getWidth() - 8) / 3;
            place (down, x + 2 * (c3 + 4) + 2, yy + 24, c3 - 2, 20);   // sits in the free 6th cell of the style grid
            yy += 44 + 10;
            const std::vector<Component*> grid { rlen, rdens, rrep, rleap, rcont, rlow, rhigh, roct, racc, rvvar,
                                                 rvel, rlvar, rslide, rtie, rratch, rcvar, epulse, erot };
            placeGrid ({ x, yy, a.getWidth(), 0 }, grid, 5, cw, ch, 4);
            place (&applyBtn, x + 3 * cw + 6, yy + 3 * (ch + 4) + 30, 2 * cw - 6, 32);
        };
    }

    //--------------------------------------------------------------------------
    void buildScale()
    {
        scaleCombo = std::make_unique<ChoiceCombo> (apvts, ids::scale);
        StringArray keys;
        for (int i = 0; i < 12; ++i) keys.add (rs::noteName (i));
        rootBtns = mkChoice (ids::root, keys, 6);
        rateBtns = mkChoice (ids::rate, { "1/4", "1/8", "1/16", "1/32" }, 4);
        feelBtns = mkChoice (ids::feel, { "Straight", "Triplet", "Dotted" }, 3, {}, pal::violet);
        oct = mk (ids::octave, "Octave", signedInt);
        trans = mk (ids::transpose, "Transpose", signedInt);
        swing = mk (ids::swing, "Swing", pct);
        gate = mk (ids::gate, "Gate", twoDp);
        chance = mk (ids::chance, "Chance", pct);
        hvel = mk (ids::humVel, "Hum vel", pct);
        htime = mk (ids::humTime, "Hum time", pct);
        seed = mk (ids::seed, "Seed", {}, pal::violet);
        capScale = mkCaption ("Scale"); capRoot = mkCaption ("Root note"); capRate = mkCaption ("Rate"); capFeel = mkCaption ("Feel");

        diceBtn.onClick = [this]
        {
            if (auto* p = findParam (apvts, ids::seed))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 ((float) (Random::getSystemRandom().nextInt (9999) + 1)));
                p->endChangeGesture();
            }
        };

        for (auto* c : std::initializer_list<Component*> { scaleCombo.get(), rootBtns, rateBtns, feelBtns, oct, trans, swing, gate,
                                                           chance, hvel, htime, seed, capScale, capRoot, capRate, capFeel, &diceBtn })
            secScale.addAndMakeVisible (c);

        secScale.layout = [this] (Rectangle<int> a)
        {
            const int x = a.getX(), w = a.getWidth();
            int y = a.getY();
            place (capScale, x, y, w, 12);  y += 14;
            place (scaleCombo.get(), x, y, w, 28);  y += 28 + 10;
            place (capRoot, x, y, w, 12);  y += 14;
            place (rootBtns, x, y, w, 64);  y += 64 + 10;
            place (capRate, x, y, w, 12);  y += 14;
            place (rateBtns, x, y, w, 30);  y += 30 + 10;
            place (capFeel, x, y, w, 12);  y += 14;
            place (feelBtns, x, y, w, 30);  y += 30 + 12;
            const int cw = w / 4;
            placeGrid ({ x, y, w, 0 }, { oct, trans, swing, gate, chance, hvel, htime, seed }, 4, cw, 79, 4);
            y += 2 * 79 + 4 + 6;
            place (&diceBtn, x, y, w, 28);
        };
    }

    //--------------------------------------------------------------------------
    void buildOutput()
    {
        trig = mkChoice (ids::triggerMode, { "Always", "While held", "Latch" }, 3);
        follow = mkToggle (ids::followMidi, "Follow MIDI");
        restart = mkToggle (ids::restart, "Restart");
        mout = mkToggle (ids::midiOut, "MIDI out");
        base = mk (ids::baseNote, "Base note", midiNote);
        chan = mk (ids::outChannel, "Channel");
        ccAn = mk (ids::ccANumber, "CC A", {}, pal::violet);
        ccBn = mk (ids::ccBNumber, "CC B", {}, pal::violet);
        ccAo = mkToggle (ids::ccAOn, "Send", pal::violet);
        ccBo = mkToggle (ids::ccBOn, "Send", pal::violet);

        for (auto* c : std::initializer_list<Component*> { trig, follow, restart, mout, base, chan, ccAn, ccBn, ccAo, ccBo })
            secOutput.addAndMakeVisible (c);

        secOutput.layout = [this] (Rectangle<int> a)
        {
            const int x = a.getX(), y = a.getY();
            place (trig, x, y, 196, 28);
            place (follow, x, y + 34, 100, 22);
            place (restart, x + 100, y + 34, 96, 22);
            place (mout, x, y + 58, 100, 22);
            int xx = x + 196 + 12;
            place (base, xx, y, 64, 79);  xx += 64;
            place (chan, xx, y, 56, 79);  xx += 56 + 12;
            place (ccAn, xx, y, 56, 79);  xx += 56;
            place (ccAo, xx, y + 36, 66, 22);  xx += 66 + 8;
            place (ccBn, xx, y, 56, 79);  xx += 56;
            place (ccBo, xx, y + 36, 66, 22);
        };
    }

    void buildSynth()
    {
        synOn = mkToggle (ids::synthOn, "Preview synth");
        wave = mkChoice (ids::synthWave, { "Saw", "Square", "Pulse", "Tri" }, 2, {}, pal::violet);
        cutoff = mk (ids::synthCutoff, "Cutoff", pct, pal::violet);
        res = mk (ids::synthRes, "Reso", pct, pal::violet);
        env = mk (ids::synthEnv, "Env amt", pct, pal::violet);
        decay = mk (ids::synthDecay, "Decay", pct, pal::violet);
        glide = mk (ids::synthGlide, "Glide", pct, pal::violet);
        vol = mk (ids::synthVol, "Volume", pct, pal::violet);
        for (auto* c : std::initializer_list<Component*> { synOn, wave, cutoff, res, env, decay, glide, vol })
            secSynth.addAndMakeVisible (c);
        secSynth.layout = [this] (Rectangle<int> a)
        {
            const int x = a.getX(), y = a.getY();
            place (synOn, x, y, 136, 24);
            place (wave, x, y + 30, 136, 50);
            placeGrid ({ x + 136 + 12, y, a.getWidth(), 0 }, { cutoff, res, env, decay, glide, vol }, 6, 62, 79);
        };
    }

    //--------------------------------------------------------------------------
    void applyHelpTexts()
    {
        describe (secRiff, "Riff generator", "Builds a whole new pattern for you from a few musical rules. Press ROLL for a fresh riff, EVOLVE to nudge the current one, and use the knobs to steer what kind of riff comes out. Locked steps and lanes are never changed.");
        describe (rollBtn, "Roll", "Generates a brand new riff using the settings below and writes it into the lanes. Locked steps and locked lanes are kept. Shortcut: R. Undo brings the old pattern back.");
        describe (evolveBtn, "Evolve", "Mutates the current pattern a little instead of replacing it, so the riff keeps its character but changes. The Amount knob sets how much changes. Shortcut: E.");
        describe (evolveAmount, "Evolve amount", "How much EVOLVE changes: low = a couple of steps move, high = most of the pattern is reworked.");
        describe (style, "Riff style", "The flavour of the generator. Random picks notes freely, Walk moves step by step like a melody, Chord tones sticks to notes of the chord, Motif repeats a short idea, Bass favours low, rhythmic lines.");
        describe (rlen, "Riff length", "How many steps the generated riff has, 1 to 32. Shorter loops feel tight, longer ones feel like a phrase.");
        describe (rdens, "Density", "How many steps get a note. Low = sparse and spacey, high = busy and driving.");
        describe (rrep, "Repeat", "How often a note repeats the one before it. High values give pulsing, hypnotic lines.");
        describe (rleap, "Leap", "Chance that the melody jumps a larger interval instead of moving by step. Low is smooth, high is angular.");
        describe (rcont, "Contour", "Tilts the melody. Negative favours falling lines, positive favours rising lines, zero is balanced.");
        describe (rlow, "Low limit", "Lowest scale degree the riff may use, counted from the root (negative = below). -7 is about one octave down.");
        describe (rhigh, "High limit", "Highest scale degree the riff may use, counted from the root. Together with Low this sets the range of the riff.");
        describe (roct, "Octave jump", "Chance that a note is thrown up or down an octave. Adds energy and movement to the line.");
        describe (racc, "Accent", "How strongly the main beats are accented with louder velocities.");
        describe (rvvar, "Velocity variation", "How much random velocity difference there is between notes. Zero is flat, high is very dynamic.");
        describe (rvel, "Base velocity", "The average velocity (loudness) of generated notes, 1 to 127.");
        describe (rlvar, "Length variation", "How much note lengths vary. Zero keeps every note the same length, high mixes short and long notes.");
        describe (rslide, "Slide", "Chance that a note slides (legato) into the next one, like a 303 slide.");
        describe (rtie, "Tie", "Chance that a step holds the previous note instead of starting a new one, making longer notes.");
        describe (rratch, "Ratchet", "Chance that a step is split into fast repeats, like a stutter or roll.");
        describe (rcvar, "Probability variation", "Chance that generated steps get a probability below 100 percent, so the riff plays a little differently each loop.");
        describe (*down, "Downbeat", "When on, the first step of the riff always plays a note, so the loop always lands on the one.");
        describe (epulse, "Euclid pulses", "Number of evenly spread hits for the Euclidean rhythm, out of the riff length. 4 of 16 is a kick-style pulse, 5 of 8 is a classic world rhythm.");
        describe (erot, "Euclid rotate", "Shifts the Euclidean rhythm forward by this many steps, moving where the hits land.");
        describe (applyBtn, "Apply Euclid", "Writes the Euclidean rhythm (Pulses and Rotate) into the Trig lane. Notes and other lanes stay as they are.");

        describe (secPreview, "Pattern preview", "A piano-roll preview of the notes this pattern will actually play, using the current scale, root, rate and lane settings. The moving line is the playhead.");
        describe (noteRoll, "Pattern preview", "A piano-roll preview of the notes this pattern will actually play, using the current scale, root, rate and lane settings. The moving line is the playhead.");
        describe (secLanes, "Step lanes", "Ten lanes (Trig, Pitch, Octave, Velocity, Length, Probability, Ratchet, Slide, CC A, CC B) each with their own length, direction and speed, so they drift against each other for evolving patterns.");
        describe (laneStrip, "Lane overview", "All ten lanes at a glance. Click a lane to edit it in the big editor, or press 1 to 9 and 0 on your keyboard.");
        describe (dragMidi, "Drag MIDI", "Drag this out of the plug-in and drop it onto a MIDI track in your DAW to turn the current pattern into a clip. The Export bars setting sets its length.");
        describe (barsSlider, "Export bars", "How many bars of the pattern are written into a dragged MIDI clip, 1 to 64. Drag up and down to change it.");

        describe (prevBtn, "Previous preset", "Load the previous preset. Shortcut: Left arrow.");
        describe (nextBtn, "Next preset", "Load the next preset. Shortcut: Right arrow.");
        describe (presetBtn, "Presets", "Click to browse presets by category, save your own, delete a user preset or open the preset folder.");
        describe (slotA, "Snapshot A", "Compare two versions of your sound and pattern. A and B each remember all settings and the pattern; click to switch between them.");
        describe (slotB, "Snapshot B", "Compare two versions of your sound and pattern. Switching to an empty slot starts it as a copy of the current state.");
        describe (undoBtn, "Undo", "Undo the last pattern edit or roll (or the last parameter change). Shortcut: Ctrl/Cmd+Z.");
        describe (redoBtn, "Redo", "Redo what you just undid. Shortcut: Shift+Ctrl/Cmd+Z.");

        describe (secScale, "Scale & time", "Choose which notes the pattern uses and how fast and how swung it plays.");
        describe (*scaleCombo, "Scale", "The set of notes the Pitch lane picks from. Every step is a scale degree, so changing scale re-colours the whole riff without breaking it.");
        describe (*rootBtns, "Root note", "The key of the riff. Pitch lane degree 0 plays this note.");
        describe (*rateBtns, "Rate", "How long each step lasts: 1/4 = quarter notes, 1/8 = eighths, 1/16 = sixteenths, 1/32 = very fast.");
        describe (*feelBtns, "Feel", "Straight = even steps. Triplet = three steps where two would fit. Dotted = steps one and a half times as long.");
        describe (*oct, "Octave", "Shifts everything up or down whole octaves, -3 to +3.");
        describe (*trans, "Transpose", "Shifts everything up or down in semitones, -24 to +24. Notes you play on the keyboard add to this when Follow MIDI is on.");
        describe (*swing, "Swing", "Delays every second step for a shuffled groove. Zero is straight.");
        describe (*gate, "Gate", "Note length as a multiple of the step. 1.00 fills the step, below 1 is staccato, above 1 overlaps into the next step.");
        describe (*chance, "Chance", "Global probability that a step plays, on top of each step's own probability. Lower it for a loose, ever-changing feel.");
        describe (*hvel, "Humanize velocity", "Random velocity wobble so the notes are less robotic. The same seed always gives the same result.");
        describe (*htime, "Humanize timing", "Random tiny timing offsets so the notes feel played rather than gridded.");
        describe (*seed, "Seed", "Number behind all the 'random' choices (probability, humanize). The same seed always plays the same way, so loops and exports are repeatable.");
        describe (diceBtn, "Reseed", "Picks a new random seed, giving a different roll of the probability and humanize dice.");

        describe (secOutput, "Output", "How the plug-in is triggered and what MIDI it sends out. Route it to an instrument track in Live.");
        describe (*trig, "Trigger mode", "Always = plays whenever the host plays. While held = plays only while you hold a key. Latch = a key starts it and it keeps going until you play another.");
        describe (*follow, "Follow MIDI", "Transposes the pattern by the key you play, relative to the Base note, so you can play the riff in any key.");
        describe (*restart, "Restart", "Restarts the pattern from step 1 every time you press a new key.");
        describe (*mout, "MIDI out", "Turns the MIDI output on or off. Turn it off to hear only the built-in preview synth.");
        describe (*base, "Base note", "The key that plays the pattern untransposed when Follow MIDI is on. 60 is middle C.");
        describe (*chan, "MIDI channel", "The MIDI channel the notes are sent on, 1 to 16.");
        describe (*ccAn, "CC A number", "Which MIDI controller number the CC A lane sends, 0 to 127. For example 74 is filter cutoff on many synths.");
        describe (*ccBn, "CC B number", "Which MIDI controller number the CC B lane sends, 0 to 127.");
        describe (*ccAo, "CC A on", "Sends the CC A lane as MIDI controller data so you can automate a parameter in step with the notes.");
        describe (*ccBo, "CC B on", "Sends the CC B lane as MIDI controller data.");

        describe (secSynth, "Preview synth", "A simple built-in synth so you can hear the riff without loading an instrument. It does not replace your real synth.");
        describe (*synOn, "Preview synth on", "Turns the built-in preview sound on or off. Turn it off when you route the MIDI output to another instrument.");
        describe (*wave, "Waveform", "The basic tone of the preview synth: Saw is bright, Square is hollow, Pulse is thin and nasal, Tri is soft.");
        describe (*cutoff, "Cutoff", "Opens or closes the preview synth's filter. Low is dark and muffled, high is bright.");
        describe (*res, "Resonance", "Boosts the sound around the cutoff for a squelchy, vocal character.");
        describe (*env, "Envelope amount", "How much each note opens the filter briefly, for a plucky acid-style bite.");
        describe (*decay, "Decay", "How quickly each note fades out and how fast the filter closes again.");
        describe (*glide, "Glide", "How long slid notes take to glide to the next pitch. Used by the Slide lane.");
        describe (*vol, "Volume", "Output level of the preview synth only. Does not affect MIDI output.");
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
        undoBtn.setEnabled (proc.canUndoPattern() || proc.undo.canUndo());
        redoBtn.setEnabled (proc.canRedoPattern() || proc.undo.canRedo());
    }

    void timerCallback() override
    {
        refreshState (false);
        bool dirty = false;
        const int tick = proc.lastNoteOnTick.load();
        if (tick != lastTick) { lastTick = tick; flash = 1.f; dirty = true; }
        else if (flash > 0.f) { flash = flash > 0.05f ? flash * 0.82f : 0.f; dirty = true; }
        const bool host = proc.hostPlaying.load();
        if (host != lastHost) { lastHost = host; dirty = true; }
        const int tr = proc.transposeLive.load();
        if (tr != lastTranspose) { lastTranspose = tr; dirty = true; }
        if (dirty) repaint (statusArea());
    }

    //--------------------------------------------------------------------------
    RiffStepProcessor& proc;
    AudioProcessorValueTreeState& apvts;
    std::map<Component*, std::pair<String, String>> help;

    Section secRiff, secPreview, secLanes, secScale, secOutput, secSynth;
    NoteRoll noteRoll;
    LaneStrip laneStrip;
    LaneEditor laneEditor;
    DragMidiButton dragMidi;
    ActionButton rollBtn, evolveBtn, applyBtn;
    Knob evolveAmount;
    DiceButton diceBtn;
    TextButton prevBtn, presetBtn, nextBtn, slotA, slotB, undoBtn, redoBtn;
    Slider barsSlider;
    std::unique_ptr<SliderParameterAttachment> barsAttach;
    HelpBar helpBar;

    // parameter-bound widgets (owned here; attachments live inside each widget and die with it)
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<ChoiceButtons>> choices;
    std::vector<std::unique_ptr<ParamToggle>> toggles;
    std::vector<std::unique_ptr<Caption>> captions;
    std::unique_ptr<ChoiceCombo> scaleCombo;
    ChoiceButtons *style = nullptr, *rootBtns = nullptr, *rateBtns = nullptr, *feelBtns = nullptr, *trig = nullptr, *wave = nullptr;
    Knob *rlen = nullptr, *rdens = nullptr, *rrep = nullptr, *rleap = nullptr, *rcont = nullptr, *rlow = nullptr, *rhigh = nullptr,
         *roct = nullptr, *racc = nullptr, *rvvar = nullptr, *rvel = nullptr, *rlvar = nullptr, *rslide = nullptr, *rtie = nullptr,
         *rratch = nullptr, *rcvar = nullptr, *epulse = nullptr, *erot = nullptr;
    Knob *oct = nullptr, *trans = nullptr, *swing = nullptr, *gate = nullptr, *chance = nullptr, *hvel = nullptr, *htime = nullptr, *seed = nullptr;
    Knob *base = nullptr, *chan = nullptr, *ccAn = nullptr, *ccBn = nullptr;
    Knob *cutoff = nullptr, *res = nullptr, *env = nullptr, *decay = nullptr, *glide = nullptr, *vol = nullptr;
    ParamToggle *down = nullptr, *follow = nullptr, *restart = nullptr, *mout = nullptr, *ccAo = nullptr, *ccBo = nullptr, *synOn = nullptr;
    Caption *capScale = nullptr, *capRoot = nullptr, *capRate = nullptr, *capFeel = nullptr;

    String lastPreset;
    int lastTick = 0, lastTranspose = 0;
    bool lastHost = false;
    float flash = 0.f;
};

//==============================================================================
RiffStepEditor::RiffStepEditor (RiffStepProcessor& p)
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

RiffStepEditor::~RiffStepEditor()
{
    content.reset();
    setLookAndFeel (nullptr);
}

void RiffStepEditor::paint (juce::Graphics& g) { g.fillAll (pal::bg); }

void RiffStepEditor::resized()
{
    if (content == nullptr) return;
    content->setBounds (0, 0, baseWidth, baseHeight);
    content->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}

bool RiffStepEditor::keyPressed (const juce::KeyPress& k)
{
    return content != nullptr && content->handleKey (k);
}
