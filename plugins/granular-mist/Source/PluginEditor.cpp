#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace col = mist::ui::col;
namespace ids = mist::ids;

namespace
{
/** Centres a button inside a grid cell. */
struct ButtonCell : public juce::Component, public juce::SettableTooltipClient
{
    ButtonCell() { addAndMakeVisible (button); }
    void resized() override { button.setBounds (getLocalBounds().withSizeKeepingCentre (getWidth() - 4, juce::jmin (getHeight(), 30))); }
    juce::TextButton button;
};
}

//==============================================================================
GranularMistAudioProcessorEditor::GranularMistAudioProcessorEditor (GranularMistAudioProcessor& p)
    : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    tooltip.setLookAndFeel (&laf);
    auto& ap = proc.apvts;

    // ---------------- header ----------------
    for (int i = 0; i < 3; ++i)
    {
        auto* b = addButton (mist::modeNames[i], i == 0 ? "Cloud mode: granular clouds from live input or a loaded sample, with per-grain filter and pitch."
                                                       : i == 1 ? "Echo mode: granular reverse and pitch-shifting echo with recycle feedback."
                                                                : "Spectral mode: freeze, blur, shift and resonate the spectrum. Adds a small processing latency.");
        b->getProperties().set ("mode", i);
        b->onClick = [this, i] { if (modeAttach) modeAttach->setValueAsCompleteGesture ((float) i); };
        modeBtns.push_back (b);
    }
    modeAttach = std::make_unique<juce::ParameterAttachment> (*ap.getParameter (ids::mode), [this] (float v) { setPage (juce::roundToInt (v)); }, &proc.undoManager);

    prevBtn = addButton ("<", "Previous preset.");
    nextBtn = addButton (">", "Next preset.");
    presetBtn = addButton ("Init", "Preset browser: pick a factory or user preset, save, or delete.");
    saveBtn = addButton ("Save", "Save the current sound as a user preset in Documents/OlAudio/Granular Mist/Presets.");
    abBtn = addButton ("A", "A/B compare: switch between two complete settings (including morph corners).");
    copyBtn = addButton ("A>B", "Copy the current settings into the other A/B slot.");
    undoBtn = addButton ("Undo", "Undo the last parameter change.");
    redoBtn = addButton ("Redo", "Redo the change you just undid.");
    helpBtn = addButton ("?", "Turn the help line and pop-up tooltips on or off.");
    helpBtn->setClickingTogglesState (true);
    helpBtn->setToggleState (true, juce::dontSendNotification);

    prevBtn->onClick = [this] { proc.presets.previous(); };
    nextBtn->onClick = [this] { proc.presets.next(); };
    presetBtn->onClick = [this] { showPresetMenu(); };
    saveBtn->onClick = [this] { promptSave(); };
    abBtn->onClick = [this] { proc.toggleAB(); updateHeader(); };
    copyBtn->onClick = [this] { proc.copyToOtherSlot(); };
    undoBtn->onClick = [this] { proc.undoManager.undo(); };
    redoBtn->onClick = [this] { proc.undoManager.redo(); };
    helpBtn->onClick = [this]
    {
        helpOn = helpBtn->getToggleState();
        tooltip.setMillisecondsBeforeTipAppears (helpOn ? 500 : 3600000);
        repaint();
    };
    proc.presets.onPresetChanged = [this] { updateHeader(); };

    // ---------------- centre ----------------
    visualizer = std::make_unique<mist::ui::Visualizer> (proc);
    addAndMakeVisible (*visualizer);
    pad = std::make_unique<mist::ui::MorphPad> (ap);
    addAndMakeVisible (*pad);
    {
        auto t = std::make_unique<mist::ui::Toggle> (ap, ids::morphOn, "Morph On", mist::getParamHelp (ids::morphOn));
        morphToggle = t.get();
        addAndMakeVisible (*t);
        owned.push_back (std::move (t));
    }
    static const char* corner[4] = { "A", "B", "C", "D" };
    for (int i = 0; i < 4; ++i)
    {
        auto* b = addButton (juce::String ("Store ") + corner[i],
                             juce::String ("Store ") + corner[i] + ": capture the current knob settings into corner " + corner[i] + " of the morph pad.");
        b->onClick = [this, i] { proc.morph.captureCorner (i); };
        storeBtns.push_back (b);
    }

    // ---------------- pages ----------------
    using mist::Cloud; using mist::Echo; using mist::Spectral;
    {
        auto* g = addPanel (pages[0], "Grains", col::modeColour (0), 11, 2);
        addKnob (*g, ids::grainSize, "Size", 0, 0);   addKnob (*g, ids::density, "Density", 1, 0);
        addKnob (*g, ids::position, "Position", 2, 0); addKnob (*g, ids::spray, "Spray", 3, 0);
        addKnob (*g, ids::pitch, "Pitch", 4, 0);       addKnob (*g, ids::pitchScatter, "Scatter", 5, 0);
        addKnob (*g, ids::reverseProb, "Reverse", 6, 0); addKnob (*g, ids::spread, "Spread", 7, 0);
        addKnob (*g, ids::jitter, "Jitter", 8, 0);     addKnob (*g, ids::feedback, "Feedback", 9, 0);
        addKnob (*g, ids::scan, "Scan", 10, 0);
        addCombo (*g, ids::source, "Source", 0, 1, 2);
        auto cell = std::make_unique<ButtonCell>();
        loadBtn = &cell->button;
        loadBtn->setButtonText ("Load Sample");
        const juce::String tip = "Load sample: choose a WAV, AIFF, FLAC or MP3 file (up to 60 seconds). You can also drop a file onto the display. Switches Source to Sample.";
        loadBtn->setTooltip (tip); cell->setTooltip (tip);
        loadBtn->onClick = [this] { launchSampleChooser(); };
        g->add (cell.get(), 2, 1, 2);
        owned.push_back (std::move (cell));
        addCombo (*g, ids::pitchQuant, "Quantize", 4, 1, 2);
        addCombo (*g, ids::window, "Window", 6, 1, 2);
        addToggle (*g, ids::densitySync, "Sync", 8, 1);
        addCombo (*g, ids::densityDiv, "Rate", 9, 1, 2);

        auto* fx = addPanel (pages[0], "Grain FX", col::modeColour (0).brighter (0.2f), 5, 2);
        addKnob (*fx, ids::grainCutoff, "Cutoff", 0, 0);   addKnob (*fx, ids::grainFilterRand, "Random", 1, 0);
        addKnob (*fx, ids::grainRes, "Reson.", 2, 0);       addKnob (*fx, ids::grainDrive, "Drive", 3, 0);
        addKnob (*fx, ids::grainDetune, "Detune", 4, 0);
        addCombo (*fx, ids::grainFilter, "Filter", 0, 1, 2);
        grainFxPanel = fx;

        // 1.1: the fragment sequencer shares the slot of Grain FX; the FX / SEQ tabs switch between them
        auto* fr = addPanel (pages[0], "Fragments", col::morph, 7, 2);
        addKnob (*fr, ids::fragSteps, "Steps", 0, 0);   addKnob (*fr, ids::fragSlices, "Slices", 1, 0);
        addKnob (*fr, ids::fragRange, "Range", 2, 0);   addKnob (*fr, ids::fragProb, "Chance", 3, 0);
        addKnob (*fr, ids::fragGate, "Gate", 4, 0);     addKnob (*fr, ids::fragSwing, "Swing", 5, 0);
        addKnob (*fr, ids::fragPitchDepth, "Depth", 6, 0);
        addToggle (*fr, ids::fragOn, "On", 0, 1);
        addCombo (*fr, ids::fragDiv, "Rate", 1, 1, 2);
        addCombo (*fr, ids::fragOrder, "Order", 3, 1, 2);
        addCombo (*fr, ids::fragPitch, "Pitch", 5, 1, 2);
        fragPanel = fr;
        fxTab = addButton ("FX", "Show the per-grain filter, drive and detune.");
        seqTab = addButton ("SEQ", "Show the fragment sequencer: plays slices of the source in a tempo-synced pattern.");
        fxTab->setClickingTogglesState (false); seqTab->setClickingTogglesState (false);
        fxTab->onClick = [this] { cloudSeqView = false; setPageVisibility(); resized(); };
        seqTab->onClick = [this] { cloudSeqView = true; setPageVisibility(); resized(); };
    }
    {
        auto* e = addPanel (pages[1], "Echo", col::modeColour (1), 8, 2);
        addKnob (*e, ids::echoTime, "Time", 0, 0);   addKnob (*e, ids::splice, "Splice", 1, 0);
        addKnob (*e, ids::echoPitch, "Pitch", 2, 0); addKnob (*e, ids::recycle, "Recycle", 3, 0);
        addKnob (*e, ids::echoTone, "Tone", 4, 0);   addKnob (*e, ids::echoSpread, "Spread", 5, 0);
        addKnob (*e, ids::echoJitter, "Jitter", 6, 0); addKnob (*e, ids::echoDrift, "Drift", 7, 0);
        addToggle (*e, ids::echoSync, "Sync", 0, 1);
        addCombo (*e, ids::echoDiv, "Rate", 1, 1, 2);
        addToggle (*e, ids::echoReverse, "Reverse", 3, 1, 2);
        auto* h = addPanel (pages[1], "Harmony", col::modeColour (1).brighter (0.2f), 2, 2);
        addKnob (*h, ids::echoPitch2, "Pitch", 0, 0); addKnob (*h, ids::echoPitch2Mix, "Mix", 1, 0);
    }
    {
        auto* b = addPanel (pages[2], "Blur & Freeze", col::modeColour (2), 2, 2);
        addKnob (*b, ids::blur, "Blur", 0, 0);   addKnob (*b, ids::freezeFade, "Fade", 1, 0);
        addKnob (*b, ids::drift, "Drift", 0, 1); addKnob (*b, ids::specGate, "Gate", 1, 1);
        auto* s = addPanel (pages[2], "Freq", col::modeColour (2).brighter (0.2f), 1, 2);
        addKnob (*s, ids::specShift, "Shift", 0, 0); addKnob (*s, ids::tilt, "Tilt", 0, 1);
        auto* r = addPanel (pages[2], "Resonator", col::modeColour (2).brighter (0.4f), 3, 2);
        addKnob (*r, ids::resonance, "Amount", 0, 0); addKnob (*r, ids::resRoot, "Root", 1, 0);
        addKnob (*r, ids::resSharpness, "Sharpness", 2, 0);
        addCombo (*r, ids::resChord, "Chord", 0, 1, 2);
        // 1.1
        auto* bf = addPanel (pages[2], "Bin FX", col::morph, 3, 2);
        addKnob (*bf, ids::binMix, "Mix", 0, 0); addKnob (*bf, ids::binChar, "Character", 1, 0);
        addKnob (*bf, ids::binMotion, "Motion", 2, 0);
        addCombo (*bf, ids::binFx, "Effect", 0, 1, 2);
        addKnob (*bf, ids::binFeedback, "Feedback", 2, 1);
        auto* sp = addPanel (pages[2], "Spectral Sampler", col::ice, 4, 2);
        addKnob (*sp, ids::spSpeed, "Speed", 0, 0); addKnob (*sp, ids::spStart, "Start", 1, 0);
        addKnob (*sp, ids::spLength, "Length", 2, 0); addKnob (*sp, ids::spScatter, "Scatter", 3, 0);
        addCombo (*sp, ids::spSource, "Source", 0, 1);
        addToggle (*sp, ids::spCapture, "Capture", 1, 1);
        addToggle (*sp, ids::spPlay, "Play", 2, 1);
        addKnob (*sp, ids::spCross, "Cross", 3, 1);
    }

    // ---------------- output strip ----------------
    {
        outputPanel = new Panel ("Output", col::ice, 12, 1);
        owned.emplace_back (outputPanel);
        addAndMakeVisible (outputPanel);
        addKnob (*outputPanel, ids::inputDb, "Input", 0, 0);   addKnob (*outputPanel, ids::lowCut, "Low Cut", 1, 0);
        addKnob (*outputPanel, ids::highCut, "High Cut", 2, 0); addKnob (*outputPanel, ids::width, "Width", 3, 0);
        addKnob (*outputPanel, ids::reverb, "Reverb", 4, 0);   addKnob (*outputPanel, ids::reverbSize, "Size", 5, 0);
        addKnob (*outputPanel, ids::reverbDecay, "Decay", 6, 0); addKnob (*outputPanel, ids::duck, "Duck", 7, 0);
        addKnob (*outputPanel, ids::mix, "Mix", 8, 0);         addKnob (*outputPanel, ids::outputDb, "Output", 9, 0);
        addToggle (*outputPanel, ids::freeze, "FREEZE", 10, 0, 2, true);
    }

    helpText = {};
    constrainer.setFixedAspectRatio (1000.0 / 640.0);
    constrainer.setSizeLimits (750, 480, 2000, 1280);
    setConstrainer (&constrainer);
    setResizable (true, true);
    const int w = juce::jlimit (750, 2000, proc.uiWidth);
    setSize (w, juce::roundToInt ((double) w * 0.64));

    modeAttach->sendInitialUpdate();
    updateHeader();
    startTimerHz (20);
}

GranularMistAudioProcessorEditor::~GranularMistAudioProcessorEditor()
{
    stopTimer();
    proc.presets.onPresetChanged = nullptr;
    tooltip.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

//==============================================================================
juce::TextButton* GranularMistAudioProcessorEditor::addButton (const juce::String& text, const juce::String& tip)
{
    auto b = std::make_unique<juce::TextButton> (text);
    b->setTooltip (tip);
    addAndMakeVisible (*b);
    auto* raw = b.get();
    owned.push_back (std::move (b));
    return raw;
}

GranularMistAudioProcessorEditor::Panel* GranularMistAudioProcessorEditor::addPanel (std::vector<Panel*>& page, const juce::String& title,
                                                                                      juce::Colour c, int cols, int rows)
{
    auto* p = new Panel (title, c, cols, rows);
    owned.emplace_back (p);
    addChildComponent (p);
    page.push_back (p);
    return p;
}

GranularMistAudioProcessorEditor::Knob* GranularMistAudioProcessorEditor::addKnob (Panel& p, const char* id, const juce::String& label, int c, int r, int span)
{
    auto k = std::make_unique<Knob> (proc.apvts, id, label, mist::getParamHelp (id));
    auto* raw = k.get();
    knobs.emplace_back (raw, mist::defIndex (id));
    p.add (raw, c, r, span);
    owned.push_back (std::move (k));
    return raw;
}

mist::ui::Combo* GranularMistAudioProcessorEditor::addCombo (Panel& p, const char* id, const juce::String& label, int c, int r, int span)
{
    auto k = std::make_unique<mist::ui::Combo> (proc.apvts, id, label, mist::getParamHelp (id));
    auto* raw = k.get();
    p.add (raw, c, r, span);
    owned.push_back (std::move (k));
    return raw;
}

mist::ui::Toggle* GranularMistAudioProcessorEditor::addToggle (Panel& p, const char* id, const juce::String& label, int c, int r, int span, bool big)
{
    auto k = std::make_unique<mist::ui::Toggle> (proc.apvts, id, label, mist::getParamHelp (id), big);
    auto* raw = k.get();
    p.add (raw, c, r, span);
    owned.push_back (std::move (k));
    return raw;
}

//==============================================================================
void GranularMistAudioProcessorEditor::setPage (int mode)
{
    mode = juce::jlimit (0, 2, mode);
    if (mode == currentPage) return;
    currentPage = mode;
    setPageVisibility();
    laf.accent = col::modeColour (mode);
    resized();
    updateHeader();
    sendLookAndFeelChange();
    repaint();
}

std::vector<GranularMistAudioProcessorEditor::Panel*> GranularMistAudioProcessorEditor::visiblePanels() const
{
    std::vector<Panel*> v;
    if (currentPage < 0) return v;
    for (auto* p : pages[currentPage])
        if (! ((p == grainFxPanel && cloudSeqView) || (p == fragPanel && ! cloudSeqView))) v.push_back (p);
    return v;
}

void GranularMistAudioProcessorEditor::setPageVisibility()
{
    const auto vis = visiblePanels();
    for (int m = 0; m < 3; ++m)
        for (auto* p : pages[m]) p->setVisible (std::find (vis.begin(), vis.end(), p) != vis.end());
    const bool cloud = currentPage == 0;
    fxTab->setVisible (cloud); seqTab->setVisible (cloud);
    fxTab->setToggleState (! cloudSeqView, juce::dontSendNotification);
    seqTab->setToggleState (cloudSeqView, juce::dontSendNotification);
}

juce::Rectangle<int> GranularMistAudioProcessorEditor::sc (float x, float y, float w, float h) const
{
    const float s = (float) getWidth() / 1000.0f;
    return { juce::roundToInt (x * s), juce::roundToInt (y * s), juce::roundToInt (w * s), juce::roundToInt (h * s) };
}

void GranularMistAudioProcessorEditor::resized()
{
    laf.scale = (float) getWidth() / 1000.0f;
    proc.uiWidth = getWidth(); proc.uiHeight = getHeight();

    // top bar
    for (int i = 0; i < 3; ++i) modeBtns[(size_t) i]->setBounds (sc (190.0f + 66.0f * (float) i, 9, 64, 28));
    prevBtn->setBounds (sc (402, 9, 26, 28));
    presetBtn->setBounds (sc (432, 9, 190, 28));
    nextBtn->setBounds (sc (626, 9, 26, 28));
    saveBtn->setBounds (sc (656, 9, 44, 28));
    abBtn->setBounds (sc (716, 9, 32, 28));
    copyBtn->setBounds (sc (752, 9, 40, 28));
    undoBtn->setBounds (sc (806, 9, 46, 28));
    redoBtn->setBounds (sc (856, 9, 46, 28));
    helpBtn->setBounds (sc (950, 9, 30, 28));

    visualizer->setBounds (sc (10, 52, 680, 240));
    morphToggle->setBounds (sc (846, 50, 144, 26));
    pad->setBounds (sc (700, 80, 290, 162));
    for (int i = 0; i < 4; ++i) storeBtns[(size_t) i]->setBounds (sc (700.0f + 74.0f * (float) i, 246, 68, 24));

    // mode page
    const auto pageArea = sc (10, 298, 980, 196);
    if (currentPage >= 0)
    {
        const auto v = visiblePanels();
        const int gap = juce::roundToInt (8.0f * laf.scale);
        int total = 0;
        for (auto* p : v) total += p->weight();
        const int avail = pageArea.getWidth() - gap * ((int) v.size() - 1);
        int x = pageArea.getX(), used = 0;
        for (size_t i = 0; i < v.size(); ++i)
        {
            used += v[i]->weight();
            const int right = pageArea.getX() + (int) ((double) avail * used / total) + gap * (int) i;
            v[i]->setBounds (x, pageArea.getY(), right - x, pageArea.getHeight());
            x = right + gap;
        }
    }
    outputPanel->setBounds (sc (10, 500, 980, 106));

    // FX / SEQ tabs sit in the title strip of the Cloud page's right-hand panel
    if (auto* right = cloudSeqView ? fragPanel : grainFxPanel)
    {
        const auto rb = right->getBounds();
        const int tw = juce::roundToInt (40.0f * laf.scale), th = juce::roundToInt (18.0f * laf.scale);
        seqTab->setBounds (rb.getRight() - tw - 6, rb.getY() + 3, tw, th);
        fxTab->setBounds (rb.getRight() - 2 * tw - 9, rb.getY() + 3, tw, th);
        fxTab->toFront (false); seqTab->toFront (false);
    }
}

//==============================================================================
void GranularMistAudioProcessorEditor::paint (juce::Graphics& g)
{
    const float s = (float) getWidth() / 1000.0f;
    juce::ColourGradient bg (col::bg1, 0.0f, 0.0f, col::bg0, 0.0f, (float) getHeight(), false);
    g.setGradientFill (bg);
    g.fillAll();

    g.setColour (col::bg0);
    g.fillRect (0, 0, getWidth(), juce::roundToInt (46.0f * s));
    g.setColour (col::panelEdge);
    g.drawHorizontalLine (juce::roundToInt (46.0f * s), 0.0f, (float) getWidth());

    g.setColour (col::text);
    g.setFont (juce::Font (juce::FontOptions (20.0f * s, juce::Font::bold)));
    g.drawText ("GRANULAR MIST", sc (14, 4, 180, 26), juce::Justification::centredLeft);
    g.setColour (col::ice);
    g.setFont (juce::Font (juce::FontOptions (10.0f * s, juce::Font::bold)));
    g.drawText ("OlAudio", sc (15, 27, 120, 14), juce::Justification::centredLeft);

    g.setColour (col::morph);
    g.fillRoundedRectangle (sc (700, 56, 4, 14).toFloat(), 2.0f);
    g.setColour (col::text);
    g.setFont (juce::Font (juce::FontOptions (13.0f * s, juce::Font::bold)));
    g.drawText ("XY MORPH", sc (710, 52, 130, 22), juce::Justification::centredLeft);
    g.setColour (col::textDim);
    g.setFont (juce::Font (juce::FontOptions (11.0f * s)));
    g.drawFittedText ("Store captures the current knob settings. Corners: A top-left, B top-right, C bottom-left, D bottom-right.",
                      sc (700, 272, 290, 22), juce::Justification::topLeft, 2, 0.8f);

    // help line
    auto hl = sc (10, 610, 980, 26);
    g.setColour (col::panel);
    g.fillRoundedRectangle (hl.toFloat(), 6.0f);
    if (helpOn)
    {
        g.setColour (helpText.isEmpty() ? col::textDim : col::text);
        g.setFont (juce::Font (juce::FontOptions (12.5f * s)));
        g.drawFittedText (helpText.isEmpty() ? "Hover over any control for a description. Double-click a knob to reset it, Ctrl/Cmd-drag for fine adjustment."
                                             : helpText,
                          hl.reduced (10, 2), juce::Justification::centredLeft, 2);
    }
}

//==============================================================================
juce::String GranularMistAudioProcessorEditor::findTip() const
{
    auto* c = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
    while (c != nullptr)
    {
        if (c == this) break;
        if (auto* t = dynamic_cast<juce::TooltipClient*> (c))
        {
            const auto tip = t->getTooltip();
            if (tip.isNotEmpty()) return tip;
        }
        c = c->getParentComponent();
    }
    return {};
}

void GranularMistAudioProcessorEditor::timerCallback()
{
    const bool morphOn = proc.apvts.getRawParameterValue (ids::morphOn)->load() > 0.5f;
    for (auto& k : knobs)
        k.first->setMod (morphOn ? proc.getMorphedNorm (k.second) : -1.0f);

    updateHeader();

    if (helpOn)
    {
        const auto tip = isMouseOver (true) ? findTip() : juce::String();
        if (tip != helpText) { helpText = tip; repaint (sc (10, 610, 980, 26)); }
    }

    if (loadBtn != nullptr)
    {
        const int err = proc.getSampleError();
        const auto txt = proc.isSampleLoading() ? juce::String ("Loading...")
                       : err == GranularMistAudioProcessor::SampleMissing    ? "Missing: " + proc.getSampleName()
                       : err == GranularMistAudioProcessor::SampleUnreadable ? "Unreadable: " + proc.getSampleName()
                       : proc.getEngine().hasSample() ? proc.getSampleName() : juce::String ("Load Sample");
        if (loadBtn->getButtonText() != txt) loadBtn->setButtonText (txt);
    }
}

void GranularMistAudioProcessorEditor::updateHeader()
{
    for (int i = 0; i < 3; ++i) modeBtns[(size_t) i]->setToggleState (i == currentPage, juce::dontSendNotification);
    undoBtn->setEnabled (proc.undoManager.canUndo());
    redoBtn->setEnabled (proc.undoManager.canRedo());
    abBtn->setButtonText (proc.isSlotB() ? "B" : "A");
    const auto txt = proc.presets.getCurrentName() + (proc.presets.isModifiedSinceLoad() ? " *" : "");
    if (presetBtn->getButtonText() != txt) presetBtn->setButtonText (txt);
}

//==============================================================================
void GranularMistAudioProcessorEditor::showPresetMenu()
{
    auto& pm = proc.presets;
    juce::PopupMenu menu;
    const auto& all = pm.getAll();
    for (const auto& cat : pm.getCategories())
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < all.size(); ++i)
            if (all[i].category == cat)
                sub.addItem (100 + (int) i, all[i].name, true, (int) i == pm.getCurrentIndex());
        menu.addSubMenu (cat, sub);
    }
    menu.addSeparator();
    menu.addItem (1, "Save preset...");
    juce::PopupMenu del;
    bool any = false;
    for (size_t i = 0; i < all.size(); ++i)
        if (! all[i].factory) { del.addItem (100000 + (int) i, all[i].name); any = true; }
    if (any) menu.addSubMenu ("Delete user preset", del); else menu.addItem (2, "Delete user preset", false);
    menu.addItem (3, "Open user preset folder");
    menu.addItem (4, "Rescan presets");

    juce::Component::SafePointer<GranularMistAudioProcessorEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn).withMinimumWidth (presetBtn->getWidth()),
                        [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& pm2 = safe->proc.presets;
        if (r >= 100000)      { pm2.deleteUser (r - 100000); safe->updateHeader(); }
        else if (r >= 100)    pm2.loadIndex (r - 100);
        else if (r == 1)      safe->promptSave();
        else if (r == 3)      pm2.getUserFolder().revealToUser();
        else if (r == 4)      pm2.rescan();
    });
}

void GranularMistAudioProcessorEditor::promptSave()
{
    auto* aw = new juce::AlertWindow ("Save preset", "Name and category for the new user preset:", juce::MessageBoxIconType::NoIcon, this);
    aw->addTextEditor ("name", proc.presets.getCurrentName(), "Name");
    auto cats = proc.presets.getCategories();
    cats.addIfNotAlreadyThere ("User");
    aw->addComboBox ("cat", cats, "Category");
    if (auto* cb = aw->getComboBoxComponent ("cat")) cb->setText ("User", juce::dontSendNotification);
    aw->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<GranularMistAudioProcessorEditor> safe (this);
    aw->enterModalState (true, juce::ModalCallbackFunction::create ([safe, aw] (int r)
    {
        if (r == 1 && safe != nullptr)
        {
            const auto name = aw->getTextEditorContents ("name");
            auto* cb = aw->getComboBoxComponent ("cat");
            safe->proc.presets.saveUser (name, cb != nullptr ? cb->getText() : juce::String ("User"));
        }
    }), true);
}

void GranularMistAudioProcessorEditor::launchSampleChooser()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.mp3");
    juce::Component::SafePointer<GranularMistAudioProcessorEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto f = fc.getResult();
        if (f.existsAsFile())
        {
            safe->proc.loadSampleFile (f);
            if (auto* src = safe->proc.apvts.getParameter (ids::source)) src->setValueNotifyingHost (src->convertTo0to1 (1.0f));
        }
    });
}
