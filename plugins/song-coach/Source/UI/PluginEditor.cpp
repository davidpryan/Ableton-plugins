#include "PluginEditor.h"
#include "Pages.h"
#include <map>

using namespace juce;
using namespace scui;

//==============================================================================
class SongCoachEditor::Content : public Component, private Timer
{
public:
    explicit Content (SongCoachProcessor& p)
        : proc (p), apvts (p.apvts),
          ctx { p, p.apvts, shared,
                [this] (Component& c, const String& n, const String& t) { describe (c, n, t); },
                [this] (Knob& k, const String& n, const String& t) { describe (k, n, t); } },
          keyBox (apvts, ids::keyRoot), scaleBox (apvts, ids::scale), genreBox (apvts, ids::genre),
          syncBox (apvts, ids::syncMode), loopBox (apvts, ids::loop),
          playBtn (apvts, ids::run, "PLAY", pal::pink), midiOut (apvts, ids::midiOut, "MIDI out", pal::pink), synthOn (apvts, ids::synthOn, "Preview", pal::teal)
    {
        shared.showPage = [this] (int i) { showPage (i); };
        pages.push_back (makeCoachPage (ctx));
        pages.push_back (makeSongPage (ctx));
        pages.push_back (makePartsPage (ctx));
        pages.push_back (makeCheckPage (ctx));
        pages.push_back (makeLearnPage (ctx));
        const char* tabNames[] = { "COACH", "SONG", "PARTS", "CHECK", "LEARN" };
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
        for (auto* c : std::initializer_list<Component*> { &keyBox, &scaleBox, &genreBox, &syncBox, &loopBox, &playBtn, &midiOut, &synthOn, &tempo, &helpBar,
                                                           &prevBtn, &presetBtn, &nextBtn, &saveBtn, &undoBtn, &redoBtn })
            addAndMakeVisible (*c);
        prevBtn.setButtonText ("<");  nextBtn.setButtonText (">");
        saveBtn.setButtonText ("Save"); undoBtn.setButtonText ("Undo"); redoBtn.setButtonText ("Redo");
        presetBtn.setColour (TextButton::textColourOffId, pal::teal);
        prevBtn.onClick = [this] { proc.presets.prev(); refreshTop(); };
        nextBtn.onClick = [this] { proc.presets.next(); refreshTop(); };
        presetBtn.onClick = [this] { showPresetMenu(); };
        saveBtn.onClick = [this] { showSaveDialog(); };
        undoBtn.onClick = [this] { proc.undo.undo(); };
        redoBtn.onClick = [this] { proc.undo.redo(); };
        tempo.setSliderStyle (Slider::IncDecButtons);
        tempo.setTextBoxStyle (Slider::TextBoxLeft, false, 52, 28);
        tempo.setIncDecButtonsMode (Slider::incDecButtonsDraggable_Vertical);
        tempo.setTextValueSuffix (" BPM");
        tempoAtt = std::make_unique<SliderParameterAttachment> (*findParam (apvts, ids::tempo), tempo);

        describe (presetBtn, "Presets", "Starting points for whole songs: key, chords, arrangement and sounds. Use the [ and ] keys to step through them.");
        describe (saveBtn, "Save preset", "Saves all settings into your Documents/SongCoach/Presets folder.");
        describe (prevBtn, "Previous preset", "Loads the previous preset ([).");
        describe (nextBtn, "Next preset", "Loads the next preset (]).");
        describe (undoBtn, "Undo", "Undoes the last change (Ctrl+Z).");
        describe (redoBtn, "Redo", "Redoes the last undone change (Ctrl+Shift+Z).");
        describe (keyBox, "Key", "The home note of your song. Everything Song Coach writes stays in this key.");
        describe (scaleBox, "Scale", "Major, minor, modes, pentatonics and more. Decides which chords and melody notes are in key.");
        describe (genreBox, "Genre", "The style used when Song Coach generates chord progressions.");
        describe (tempo, "Tempo", "Used when Sync is set to Internal. With Sync set to Host, Song Coach follows Ableton's tempo.");
        describe (syncBox, "Sync", "Host: play and stop with Ableton's transport. Internal: use the PLAY button and the tempo box.");
        describe (playBtn, "Play", "Starts the song when Sync is set to Internal.");
        describe (loopBox, "Loop", "Play the whole song or loop a single section.");
        describe (midiOut, "MIDI out", "Sends the parts as MIDI. In Live, put an instrument on a second MIDI track and set its MIDI From to Song Coach (Monitor In), or drag the MIDI from the Song page.");
        describe (synthOn, "Preview sound", "A built-in sound so you can hear everything without another instrument.");
        for (size_t i = 0; i < tabs.size(); ++i) describe (tabs[i], tabNames[i],
            i == 0 ? "Hear the chords of your key, detect the key of what you play, and see what to play next." :
            i == 1 ? "Arrange sections, edit the chord progressions, preview the song and drag MIDI into Live." :
            i == 2 ? "Tune the chord, melody, bass and drum generators." :
            i == 3 ? "Topline coach and counterpoint checker: score the melody against the chords and check melody against bass." : "Short lessons on keys, chords, cadences, melody, bass and rhythm.");

        propsFile = std::make_unique<PropertiesFile> (propertyOptions().getDefaultFile(), propertyOptions());
        helpBar.setHelp ({}, defaultHelp());
        showPage (jlimit (0, 4, propsFile->getIntValue ("lastPage", 0)));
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
        g.drawText ("SONG", 14, 6, 60, 32, Justification::centredLeft);
        g.setColour (pal::teal);
        g.drawText ("COACH", 70, 6, 90, 32, Justification::centredLeft);
        for (int i = 0; i < 3; ++i)    // tiny rising-notes glyph
        {
            g.setColour (i == 1 ? pal::pink : pal::teal);
            g.fillRoundedRectangle (164.f + (float) i * 5.f, 26.f - (float) (i * 2 + 4) * 2.f, 3.f, (float) (i * 2 + 4) * 2.f + 2.f, 1.f);
        }
        const bool run = proc.transportRunning.load();
        auto led = Rectangle<float> (14.f, 52.f, 0.f, 0.f);
        (void) led; (void) run;
    }

    void resized() override
    {
        int x = 190;
        prevBtn.setBounds (x, 8, 28, 28);       x += 32;
        presetBtn.setBounds (x, 8, 220, 28);    x += 224;
        nextBtn.setBounds (x, 8, 28, 28);       x += 36;
        saveBtn.setBounds (x, 8, 52, 28);       x += 56;
        undoBtn.setBounds (x, 8, 42, 28);       x += 44;
        redoBtn.setBounds (x, 8, 42, 28);       x += 54;
        keyBox.setBounds (x, 8, 62, 28);        x += 66;
        scaleBox.setBounds (x, 8, 128, 28);     x += 132;
        genreBox.setBounds (x, 8, 988 - x, 28);
        for (size_t i = 0; i < tabs.size(); ++i) tabs[i].setBounds (12 + (int) i * 78, 46, 75, 30);
        tempo.setBounds (410, 46, 118, 30);
        syncBox.setBounds (534, 46, 80, 30);
        playBtn.setBounds (620, 46, 64, 30);
        loopBox.setBounds (690, 46, 112, 30);
        midiOut.setBounds (806, 46, 92, 30);
        synthOn.setBounds (900, 46, 90, 30);
        for (auto& p : pages) p->setBounds (12, 86, 976, 500);
        helpBar.setBounds (12, 592, 976, 26);
        repaint();
    }

    void mouseEnter (const MouseEvent& e) override { updateHelp (e); }
    void mouseMove (const MouseEvent& e) override { updateHelp (e); }
    void mouseExit (const MouseEvent& e) override { if (e.eventComponent == this) helpBar.setHelp ({}, defaultHelp()); }

    void analyseFile (const File& f)
    {
        if (proc.analyseMidiFile (f)) { showPage (0); helpBar.setHelp ("Key detected", "Read " + f.getFileName() + " and set the key to match."); }
    }

private:
    static String defaultHelp()
    {
        return "Hover any control to see what it does. In Live: put Song Coach on a MIDI track, then drag MIDI from the Song page, or route its MIDI out to another track.";
    }
    static PropertiesFile::Options propertyOptions()
    {
        PropertiesFile::Options o;
        o.applicationName = "SongCoach"; o.filenameSuffix = ".settings"; o.folderName = "SongCoach";
        o.osxLibrarySubFolder = "Application Support"; o.storageFormat = PropertiesFile::storeAsXML;
        return o;
    }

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
        StringArray cats;
        for (int i = 0; i < names.size(); ++i) cats.addIfNotAlreadyThere (proc.presets.getCategory (i));
        for (auto& cat : cats)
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

    void refreshTop()
    {
        const auto name = proc.presets.getCurrentName();
        if (name != presetBtn.getButtonText()) presetBtn.setButtonText (name);
        undoBtn.setEnabled (proc.undo.canUndo());
        redoBtn.setEnabled (proc.undo.canRedo());
        const bool internal = proc.getInt (ids::syncMode) == 1;
        playBtn.setEnabled (internal);
        tempo.setEnabled (internal);
    }

    void timerCallback() override
    {
        ++tick;
        const bool slow = tick % 6 == 0;
        if (slow) refreshTop();
        pages[(size_t) current]->refresh (slow);
    }

    //----------------------------------------------------------------------
    SongCoachProcessor& proc;
    AudioProcessorValueTreeState& apvts;
    Shared shared;
    Ctx ctx;
    std::vector<std::unique_ptr<Page>> pages;
    std::array<TextButton, 5> tabs;
    int current = 0, tick = 0;

    ChoiceCombo keyBox, scaleBox, genreBox, syncBox, loopBox;
    ParamToggle playBtn, midiOut, synthOn;
    Slider tempo;
    std::unique_ptr<SliderParameterAttachment> tempoAtt;
    TextButton prevBtn, presetBtn, nextBtn, saveBtn, undoBtn, redoBtn;

    std::unique_ptr<PropertiesFile> propsFile;
    HelpBar helpBar;
    std::map<Component*, std::pair<String, String>> help;

    friend class SongCoachEditor;
};

//==============================================================================
SongCoachEditor::SongCoachEditor (SongCoachProcessor& p)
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

SongCoachEditor::~SongCoachEditor()
{
    content.reset();
    setLookAndFeel (nullptr);
}

void SongCoachEditor::paint (juce::Graphics& g) { g.fillAll (pal::bg); }

void SongCoachEditor::resized()
{
    if (content == nullptr) return;
    content->setBounds (0, 0, baseWidth, baseHeight);
    content->setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth));
}

bool SongCoachEditor::keyPressed (const juce::KeyPress& k) { return content != nullptr && content->handleKey (k); }

bool SongCoachEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi")) return true;
    return false;
}

void SongCoachEditor::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".mid") || f.endsWithIgnoreCase (".midi")) { if (content) content->analyseFile (juce::File (f)); break; }
}
