#include "PluginEditor.h"
#include "Pages.h"
#include "VoicingPage.h"
#include <map>

using namespace juce;
using namespace ceui;

namespace
{
String noteName (double n) { return MidiMessage::getMidiNoteName (jlimit (0, 127, roundToInt (n)), true, true, 3); }

PropertiesFile::Options hintOptions()
{
    PropertiesFile::Options o;
    o.applicationName = "ChordEngine";
    o.filenameSuffix = ".settings";
    o.folderName = "ChordEngine";
    o.osxLibrarySubFolder = "Application Support";
    o.storageFormat = PropertiesFile::storeAsXML;
    return o;
}
}

//==============================================================================
class ChordEngineEditor::Content : public Component, private Timer
{
public:
    explicit Content (ChordEngineProcessor& p)
        : proc (p), apvts (p.apvts),
          ctx { p, p.apvts, preview,
                [this] (Component& c, const String& n, const String& t) { describe (c, n, t); },
                [this] (Knob& k, const String& n, const String& t) { describe (k, n, t); } },
          keyBox (apvts, ids::keyRoot), scaleBox (apvts, ids::scale),
          source (apvts, ids::source, { "Manual map", "Scale keys", "Progression" }, 3),
          style (apvts, ids::style, { "Block", "Strum", "Arp", "Groove" }, 4, {}, pal::pink),
          passThru (apvts, ids::passThru, "Pass through"), scaleLock (apvts, ids::scaleLock, "Scale lock"),
          hold (apvts, ids::hold, "Hold"), ksOn (apvts, ids::ksOn, "Keyswitches"),
          midiOut (apvts, ids::midiOut, "MIDI out", pal::pink), synthOn (apvts, ids::synthOn, "Preview synth", pal::pink),
          trigLow (apvts, ids::trigLow, "Low key", noteName), trigHigh (apvts, ids::trigHigh, "High key", noteName),
          outChannel (apvts, ids::outChannel, "Channel", {}, pal::pink),
          synthVol (apvts, ids::synthVol, "Volume", {}, pal::pink), synthWave (apvts, ids::synthWave),
          secKey ("Key & scale"), secSrc ("Source & style", pal::pink), secOut ("Triggers & output")
    {
        preview.prepare (48000.0);
        setWantsKeyboardFocus (false);
        addMouseListener (this, true);

        pages.push_back (std::make_unique<PlayPage> (ctx));
        pages.push_back (std::make_unique<MapPage> (ctx));
        pages.push_back (std::make_unique<ArpPage> (ctx));
        pages.push_back (std::make_unique<GroovePage> (ctx));
        pages.push_back (std::make_unique<ProgPage> (ctx));
        pages.push_back (std::make_unique<VoicingPage> (ctx));
        const char* tabNames[] = { "PLAY", "CHORD MAP", "ARP", "GROOVE", "PROGRESSION", "VOICING" };
        for (size_t i = 0; i < pages.size(); ++i)
        {
            addChildComponent (*pages[i]);
            auto& b = tabs[i];
            b.setButtonText (tabNames[i]);
            b.setClickingTogglesState (true);
            b.setRadioGroupId (77);
            b.setColour (TextButton::buttonOnColourId, pal::teal);
            b.onClick = [this, i] { showPage ((int) i); };
            addAndMakeVisible (b);
        }
        for (auto* c : std::initializer_list<Component*> { &secKey, &secSrc, &secOut, &helpBar }) addAndMakeVisible (c);
        buildSidebar();
        buildTopBar();
        applyHelpTexts();

        propsFile = std::make_unique<PropertiesFile> (hintOptions().getDefaultFile(), hintOptions());
        hintVisible = ! propsFile->getBoolValue ("hintDismissed", false);
        hintClose.setButtonText ("Got it");
        hintClose.onClick = [this] { hintVisible = false; propsFile->setValue ("hintDismissed", true); propsFile->saveIfNeeded(); resized(); };
        addChildComponent (hintClose);

        helpBar.setHelp ({}, defaultHelp());
        const int startPage = propsFile->getIntValue ("lastPage", 0);
        showPage (jlimit (0, 5, startPage));
        syncPreview (true);
        startTimerHz (30);
    }

    ~Content() override { stopTimer(); }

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
        return false;
    }

    void paint (Graphics& g) override
    {
        g.fillAll (pal::bg);
        ColourGradient glow (pal::teal.withAlpha (0.07f), 0.f, 0.f, Colours::transparentBlack, 420.f, 200.f, true);
        g.setGradientFill (glow); g.fillRect (0, 0, getWidth(), 120);
        ColourGradient glow2 (pal::pink.withAlpha (0.06f), (float) getWidth(), 0.f, Colours::transparentBlack, (float) getWidth() - 420.f, 200.f, true);
        g.setGradientFill (glow2); g.fillRect (0, 0, getWidth(), 120);

        g.setColour (pal::text);
        g.setFont (uiFont (21.f, true));
        g.drawText ("CHORD", 14, 6, 70, 32, Justification::centredLeft);
        g.setColour (pal::teal);
        g.drawText ("ENGINE", 88, 6, 100, 32, Justification::centredLeft);
        for (int i = 0; i < 3; ++i)    // tiny chord glyph
        {
            g.setColour (i == 1 ? pal::pink : pal::teal);
            g.fillRoundedRectangle (190.f + (float) i * 5.f, 26.f - (float) (i * 2 + 4) * 2.f, 3.f, (float) (i * 2 + 4) * 2.f + 2.f, 1.f);
        }

        const bool live = proc.hostPlaying.load();
        auto led = Rectangle<float> (getWidth() - 150.f, 17.f, 10.f, 10.f);
        g.setColour (live ? pal::teal.withAlpha (0.45f + 0.5f * flash) : pal::line);
        g.fillEllipse (led);
        g.setColour (pal::dim);
        g.setFont (uiFont (11.5f, true));
        g.drawText (live ? "HOST PLAYING" : "HOST STOPPED", (int) led.getRight() + 6, 10, 110, 12, Justification::centredLeft);
        g.drawText (String (roundToInt (proc.lastBpm.load())) + " BPM", (int) led.getRight() + 6, 23, 110, 12, Justification::centredLeft);

        if (hintVisible)
        {
            auto r = hintArea().toFloat();
            g.setColour (pal::pink.withAlpha (0.14f)); g.fillRoundedRectangle (r, 6.f);
            g.setColour (pal::pink.withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
            g.setColour (pal::text); g.setFont (uiFont (11.f));
            g.drawFittedText ("Ableton Live: put Chord Engine on its own MIDI track, add a second MIDI track with your instrument, set that track's \"MIDI From\" to "
                              "Chord Engine, Monitor = In, and arm it. Or use Drag MIDI on the Progression tab.",
                              hintArea().reduced (10, 1).withTrimmedRight (70), Justification::centredLeft, 2, 0.9f);
        }
    }

    Rectangle<int> hintArea() const { return { 258, 544, 730, 24 }; }

    void resized() override
    {
        int x = 214;
        prevBtn.setBounds (x, 8, 28, 28);                x += 32;
        presetBtn.setBounds (x, 8, 240, 28);             x += 244;
        nextBtn.setBounds (x, 8, 28, 28);                x += 36;
        saveBtn.setBounds (x, 8, 54, 28);                x += 66;
        slotA.setBounds (x, 8, 30, 28);                  x += 32;
        slotB.setBounds (x, 8, 30, 28);                  x += 42;
        undoBtn.setBounds (x, 8, 40, 28);                x += 42;
        redoBtn.setBounds (x, 8, 40, 28);
        for (size_t i = 0; i < tabs.size(); ++i) tabs[i].setBounds (258 + (int) i * 122, 50, 117, 30);

        secKey.setBounds (12, 92, 238, 128);
        secSrc.setBounds (12, 226, 238, 124);
        secOut.setBounds (12, 356, 238, 210);
        for (auto& p : pages) p->setBounds (258, 92, 730, 448);
        if (hintVisible) { hintClose.setVisible (true); hintClose.setBounds (hintArea().removeFromRight (64).reduced (2, 2)); }
        else hintClose.setVisible (false);
        helpBar.setBounds (12, 574, 976, 40);
        repaint();
    }

    void mouseEnter (const MouseEvent& e) override { updateHelp (e); }
    void mouseMove (const MouseEvent& e) override { updateHelp (e); }
    void mouseExit (const MouseEvent& e) override { if (e.eventComponent == this) helpBar.setHelp ({}, defaultHelp()); }

private:
    static String defaultHelp() { return "Hover any control to see what it does. Play a key and Chord Engine turns it into a chord, strum, arpeggio or groove."; }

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

    void buildSidebar()
    {
        for (auto* c : std::initializer_list<Component*> { &keyBox, &scaleBox, &detectLabel, &useKeyBtn }) secKey.addAndMakeVisible (*c);
        for (auto* c : std::initializer_list<Component*> { &source, &style, &capSource, &capStyle }) secSrc.addAndMakeVisible (*c);
        for (auto* c : std::initializer_list<Component*> { &passThru, &scaleLock, &hold, &ksOn, &midiOut, &synthOn, &trigLow, &trigHigh, &outChannel, &synthVol, &synthWave })
            secOut.addAndMakeVisible (*c);
        detectLabel.setColour (Label::textColourId, pal::dim);
        detectLabel.setFont (uiFont (11.5f, true));
        detectLabel.setText ("Play some notes to detect the key", dontSendNotification);
        useKeyBtn.setButtonText ("Use detected key");
        useKeyBtn.setEnabled (false);
        useKeyBtn.onClick = [this]
        {
            if (! guess.valid) return;
            proc.undo.beginNewTransaction ("Use detected key");
            proc.setParam (ids::keyRoot, (float) guess.rootPc);
            proc.setParam (ids::scale, guess.minor ? 1.f : 0.f);
        };
        secKey.layout = [this] (Rectangle<int> r)
        {
            keyBox.setBounds (r.removeFromTop (26)); r.removeFromTop (4);
            scaleBox.setBounds (r.removeFromTop (26)); r.removeFromTop (6);
            detectLabel.setBounds (r.removeFromTop (16)); r.removeFromTop (4);
            useKeyBtn.setBounds (r.removeFromTop (24));
        };
        secSrc.layout = [this] (Rectangle<int> r)
        {
            capSource.setBounds (r.removeFromTop (12)); source.setBounds (r.removeFromTop (28)); r.removeFromTop (6);
            capStyle.setBounds (r.removeFromTop (12)); style.setBounds (r.removeFromTop (28));
        };
        secOut.layout = [this] (Rectangle<int> r)
        {
            const int w = r.getWidth() / 2;
            auto row1 = r.removeFromTop (24); passThru.setBounds (row1.removeFromLeft (w)); scaleLock.setBounds (row1);
            auto row2 = r.removeFromTop (24); hold.setBounds (row2.removeFromLeft (w)); ksOn.setBounds (row2);
            auto row3 = r.removeFromTop (24); midiOut.setBounds (row3.removeFromLeft (w)); synthOn.setBounds (row3);
            r.removeFromTop (4);
            auto k = r.removeFromTop (64);
            const int kw = k.getWidth() / 4;
            trigLow.setBounds (k.removeFromLeft (kw)); trigHigh.setBounds (k.removeFromLeft (kw)); outChannel.setBounds (k.removeFromLeft (kw)); synthVol.setBounds (k);
            r.removeFromTop (4);
            synthWave.setBounds (r.removeFromTop (26));
        };
    }

    void buildTopBar()
    {
        for (auto* b : { &prevBtn, &presetBtn, &nextBtn, &saveBtn, &slotA, &slotB, &undoBtn, &redoBtn }) addAndMakeVisible (b);
        prevBtn.setButtonText ("<");  nextBtn.setButtonText (">");
        saveBtn.setButtonText ("Save");
        slotA.setButtonText ("A");  slotB.setButtonText ("B");
        undoBtn.setButtonText ("Undo");  redoBtn.setButtonText ("Redo");
        slotA.setClickingTogglesState (false);  slotB.setClickingTogglesState (false);
        slotB.setColour (TextButton::buttonOnColourId, pal::pink);
        presetBtn.setColour (TextButton::textColourOffId, pal::teal);
        prevBtn.onClick = [this] { proc.presets.prev(); refreshTop(); };
        nextBtn.onClick = [this] { proc.presets.next(); refreshTop(); };
        presetBtn.onClick = [this] { showPresetMenu(); };
        saveBtn.onClick = [this] { showSaveDialog(); };
        slotA.onClick = [this] { switchSlot (0); };
        slotB.onClick = [this] { switchSlot (1); };
        undoBtn.onClick = [this] { proc.undo.undo(); };
        redoBtn.onClick = [this] { proc.undo.redo(); };
    }

    void applyHelpTexts()
    {
        describe (keyBox, "Key", "The root note of your song. Scale Keys and Progression use it to decide which chords are in key.");
        describe (scaleBox, "Scale", "Major, minor, modes, harmonic/melodic minor, pentatonic, blues and more. Decides the chords on the white-key pads and the notes Scale Lock allows.");
        describe (useKeyBtn, "Use detected key", "Sets Key and Scale to what Chord Engine heard in the notes you played (it listens to everything that comes in).");
        describe (detectLabel, "Key detection", "A running guess at your key from the notes you play, using the Krumhansl-Schmuckler profile method.");
        describe (source, "Source", "What a key press turns into. Manual map: any chord you assigned to any key. Scale keys: white keys = the chords of your key, black keys = borrowed chords. Progression: your chord slots, played by the transport or from the keys.");
        describe (style, "Play style", "How chords are played. Block = all notes together, Strum = spread like a guitar, Arp = arpeggiator with step lanes, Groove = rhythmic chord hits.");
        describe (passThru, "Pass through", "Notes that do not trigger a chord are sent out unchanged, so you can play a melody and chords on one keyboard.");
        describe (scaleLock, "Scale lock", "Pass-through notes are moved to the nearest note of your key and scale, so you cannot play a wrong note.");
        describe (hold, "Hold", "Latches chords so they keep playing after you release the keys.");
        describe (ksOn, "Keyswitches", "The 12 keys starting at the keyswitch note (default C0) change how you play: the first four pick Block / Strum / Arp / Groove, the next eight load chord rhythms.");
        describe (midiOut, "MIDI out", "Sends the chords out as MIDI so another track can play them. In Live: put an instrument on a second track and set its MIDI From to Chord Engine.");
        describe (synthOn, "Preview synth", "A built-in sound so you can hear what you are doing without another instrument.");
        describe (trigLow, "Low key", "Lowest key that triggers chords (Scale keys and Progression sources). Keys outside the range can pass through as normal notes.");
        describe (trigHigh, "High key", "Highest key that triggers chords.");
        describe (outChannel, "MIDI channel", "MIDI channel for the notes Chord Engine sends out.");
        describe (synthVol, "Synth volume", "Level of the preview synth.");
        describe (synthWave, "Synth sound", "Pad, Keys, Pluck, Organ or Glass for the preview synth.");
        describe (presetBtn, "Presets", "Click to browse about 100 factory presets in categories: scale keys, strums, arps, grooves, genre progressions and chord maps. Use [ and ] keys to step through them.");
        describe (saveBtn, "Save preset", "Saves all settings, including your chord map, into your Documents/ChordEngine/Presets folder.");
        describe (slotA, "A/B compare", "Switch between two versions of your settings to compare them.");
        describe (slotB, "A/B compare", "Switch between two versions of your settings to compare them.");
        describe (undoBtn, "Undo", "Undoes the last change (Ctrl+Z).");
        describe (redoBtn, "Redo", "Redoes the last undone change (Ctrl+Shift+Z).");
        capSource.text = "Source"; capStyle.text = "Play style";
    }

    void showPage (int i)
    {
        current = jlimit (0, (int) pages.size() - 1, i);
        for (size_t k = 0; k < pages.size(); ++k) { pages[k]->setVisible ((int) k == current); tabs[k].setToggleState ((int) k == current, dontSendNotification); }
        propsFile->setValue ("lastPage", current); propsFile->saveIfNeeded();
        pages[(size_t) current]->refresh (true);
    }

    void showPresetMenu()
    {
        PopupMenu m;
        const auto names = proc.presets.getNames();
        const auto cur = proc.presets.getCurrentName();
        for (auto& cat : proc.presets.getCategories())
        {
            PopupMenu sub;
            for (int i = 0; i < names.size(); ++i)
                if (proc.presets.getCategory (i) == cat) sub.addItem (i + 1, names[i], true, names[i] == cur);
            m.addSubMenu (cat, sub);
        }
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presetBtn).withMinimumWidth (presetBtn.getWidth()),
                         [safe = SafePointer<Content> (this)] (int r)
                         { if (safe != nullptr && r > 0) { safe->proc.presets.loadIndex (r - 1); safe->refreshTop(); } });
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
            if (name.isNotEmpty()) { safe->proc.presets.saveUser (name); safe->refreshTop(); }
        }), true);
    }

    void switchSlot (int target)
    {
        if (proc.presets.currentSlot == target) return;
        proc.presets.storeSlot (proc.presets.currentSlot);
        proc.presets.recallSlot (target);
        refreshTop();
    }

    void refreshTop()
    {
        const auto name = proc.presets.getCurrentName();
        if (name != presetBtn.getButtonText()) presetBtn.setButtonText (name);
        const int slot = proc.presets.currentSlot;
        slotA.setToggleState (slot == 0, dontSendNotification);
        slotB.setToggleState (slot == 1, dontSendNotification);
        undoBtn.setEnabled (proc.undo.canUndo());
        redoBtn.setEnabled (proc.undo.canRedo());
    }

    void syncPreview (bool force)
    {
        preview.setSettings (proc.buildSettings());
        const auto cur = apvts.state.getChildWithName ("ChordMap").getProperty ("data").toString();
        if (force || cur != previewMapStr) { previewMapStr = cur; preview.setMap (proc.getMap()); }
    }

    void updateDetect()
    {
        std::array<float, 12> h {};
        for (int i = 0; i < 12; ++i) h[(size_t) i] = proc.engine.hist[i].load();
        guess = ce::detectKey (h);
        if (guess.valid)
        {
            const bool flats = ce::keyUsesFlats (guess.rootPc, guess.minor ? 1 : 0);
            detectLabel.setText ("Detected: " + String (ce::pcName (guess.rootPc, flats)) + (guess.minor ? " minor" : " major")
                                 + "  (" + String (roundToInt (guess.confidence * 100.f)) + "%)", dontSendNotification);
            const bool same = guess.rootPc == proc.getInt (ids::keyRoot) && (guess.minor == ce::scaleIsMinorish (proc.getInt (ids::scale)));
            useKeyBtn.setEnabled (! same);
        }
        else { detectLabel.setText ("Play some notes to detect the key", dontSendNotification); useKeyBtn.setEnabled (false); }
    }

    void timerCallback() override
    {
        ++tick;
        flash = jmax (0.f, flash - 0.08f);
        if (proc.outLevel.load() > 0.02f) flash = 1.f;
        const bool slow = tick % 6 == 0;
        if (slow)
        {
            syncPreview (false);
            refreshTop();
            updateDetect();
            repaint (getWidth() - 160, 0, 160, 44);
        }
        pages[(size_t) current]->refresh (slow);
    }

    //----------------------------------------------------------------------
    ChordEngineProcessor& proc;
    AudioProcessorValueTreeState& apvts;
    ce::Engine preview;
    Ctx ctx;
    std::vector<std::unique_ptr<Page>> pages;
    std::array<TextButton, 6> tabs;
    int current = 0, tick = 0;
    float flash = 0.f;

    ChoiceCombo keyBox, scaleBox;
    ChoiceButtons source, style;
    ParamToggle passThru, scaleLock, hold, ksOn, midiOut, synthOn;
    Knob trigLow, trigHigh, outChannel, synthVol;
    ChoiceCombo synthWave;
    Section secKey, secSrc, secOut;
    Label detectLabel;
    TextButton useKeyBtn;
    Caption capSource { "Source" }, capStyle { "Play style" };
    ce::KeyGuess guess;
    String previewMapStr;

    TextButton prevBtn, presetBtn, nextBtn, saveBtn, slotA, slotB, undoBtn, redoBtn;

    std::unique_ptr<PropertiesFile> propsFile;
    bool hintVisible = false;
    TextButton hintClose;
    HelpBar helpBar;
    std::map<Component*, std::pair<String, String>> help;
};

//==============================================================================
ChordEngineEditor::ChordEngineEditor (ChordEngineProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p), tooltip (this, 600)
{
    setLookAndFeel (&lnf);
    content = std::make_unique<Content> (proc);
    addAndMakeVisible (*content);
    setWantsKeyboardFocus (true);
    setResizeLimits (750, 465, (int) (baseWidth * 1.8), (int) (baseHeight * 1.8));
    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
}

ChordEngineEditor::~ChordEngineEditor()
{
    content.reset();
    setLookAndFeel (nullptr);
}

void ChordEngineEditor::paint (juce::Graphics& g) { g.fillAll (pal::bg); }

void ChordEngineEditor::resized()
{
    if (content == nullptr) return;
    content->setBounds (0, 0, baseWidth, baseHeight);
    content->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}

bool ChordEngineEditor::keyPressed (const juce::KeyPress& k)
{
    return content != nullptr && content->handleKey (k);
}
