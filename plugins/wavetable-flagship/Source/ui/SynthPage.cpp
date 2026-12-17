#include "SynthPage.h"
#include "presets/GrowlMacros.h"
#include "../dsp/Lfo.h"
#include <map>

namespace tessera::ui
{

void layoutRow (juce::Rectangle<int> r, std::initializer_list<juce::Component*> comps, int gap)
{
    const int n = (int) comps.size();
    if (n == 0) return;
    const int w = (r.getWidth() - gap * (n - 1)) / n;
    int x = r.getX();
    for (auto* c : comps) { c->setBounds (x, r.getY(), w, r.getHeight()); x += w + gap; }
}

static juce::String oscLetter (int o) { return juce::String::charToString ((juce::juce_wchar) ('A' + o)); }

//==============================================================================
OscPanel::OscPanel (UiContext& c, int o)
    : Panel ("", col::accent), Animated (c.hub, *this), ctx (c), osc (o),
      titleCaption ("OSC " + oscLetter (o), 12.5f, col::text, juce::Justification::centredLeft, true),
      engine (c, oscParam (o, PID::oscAEngine)), route (c, oscParam (o, PID::oscARoute)),
      warp1 (c, oscParam (o, PID::oscAWarpMode)), warp2 (c, oscParam (o, PID::oscAWarp2Mode)), warpSrc (c, oscParam (o, PID::oscAWarpSrc)),
      view (c, o),
      level (c, oscParam (o, PID::oscALevel), "Level"), pan (c, oscParam (o, PID::oscAPan), "Pan"),
      oct (c, oscParam (o, PID::oscAOctave), "Octave"), semi (c, oscParam (o, PID::oscASemi), "Semi"),
      fine (c, oscParam (o, PID::oscAFine), "Fine"), pos (c, oscParam (o, PID::oscAPos), "Position"),
      phase (c, oscParam (o, PID::oscAPhase), "Phase"), rand (c, oscParam (o, PID::oscARandPhase), "Rand"),
      warp1Amt (c, oscParam (o, PID::oscAWarpAmt), "Warp 1"), warp2Amt (c, oscParam (o, PID::oscAWarp2Amt), "Warp 2"),
      uni (c, oscParam (o, PID::oscAVoices), "Unison"), detune (c, oscParam (o, PID::oscADetune), "Detune"),
      blend (c, oscParam (o, PID::oscABlend), "Blend"), width (c, oscParam (o, PID::oscAWidth), "Width"),
      gSize (c, oscParam (o, PID::oscAGrainSize), "Grain Size"), gDens (c, oscParam (o, PID::oscAGrainDens), "Density"),
      gSpray (c, oscParam (o, PID::oscAGrainSpray), "Spray")
{
    setTooltip (help::forGroup ("Osc"));
    power.bind (c, oscParam (o, PID::oscAOn));
    keyTrack.bind (c, oscParam (o, PID::oscAKeyTrack));
    for (auto* child : std::initializer_list<juce::Component*> { &power, &titleCaption, &engine, &route, &warp1, &warp2, &warpSrc, &keyTrack,
                                                                  &prev, &next, &tableButton, &view, &level, &pan, &oct, &semi, &fine, &pos, &phase, &rand,
                                                                  &warp1Amt, &warp2Amt, &uni, &detune, &blend, &width, &gSize, &gDens, &gSpray })
        addAndMakeVisible (child);
    prev.onClick = [this] { stepTable (-1); };
    next.onClick = [this] { stepTable (1); };
    tableButton.onClick = [this] { showTableMenu(); };
    tableButton.setTooltip ("Choose a wavetable. Right side of the menu offers import, formula and export.");
    prev.setTooltip ("Previous table"); next.setTooltip ("Next table");
    route.setTooltip (help::tooltipFor (oscParam (o, PID::oscARoute)));
    keyTrack.setButtonText ("KEY");
    gSize.setVisible (false); gDens.setVisible (false); gSpray.setVisible (false);
}

juce::String OscPanel::currentTableLabel() const
{
    const int e = ctx.getInt (oscParam (osc, PID::oscAEngine));
    if (e == 0)
    {
        if (auto* t = ctx.proc.getWavetableSlot (osc).get()) return t->getName();
        return "(none)";
    }
    if (auto* s = ctx.proc.getSampleSlot (osc).get()) return s->name.isEmpty() ? juce::String ("Sample") : s->name;
    return "(no sample)";
}

void OscPanel::resized()
{
    auto r = getLocalBounds().reduced (8, 0);
    auto head = r.removeFromTop (28).withTrimmedTop (4);
    power.setBounds (head.removeFromLeft (20));
    head.removeFromLeft (6);
    keyTrack.setBounds (head.removeFromRight (40).reduced (0, 1));
    head.removeFromRight (4);
    route.setBounds (head.removeFromRight (80));
    head.removeFromRight (4);
    engine.setBounds (head.removeFromRight (86));
    titleCaption.setBounds (head);

    auto tr = r.removeFromTop (26).withTrimmedTop (2).withTrimmedBottom (2);
    prev.setBounds (tr.removeFromLeft (26)); next.setBounds (tr.removeFromRight (26));
    tableButton.setBounds (tr.reduced (4, 0));
    view.setBounds (r.removeFromTop (106).withTrimmedBottom (2));

    layoutRow (r.removeFromTop (62), { &level, &pan, &oct, &semi, &fine, &pos, &phase, &rand });
    auto wr = r.removeFromTop (26).withTrimmedTop (2).withTrimmedBottom (2);
    const int ww = (wr.getWidth() - 8) / 3;
    warp1.setBounds (wr.removeFromLeft (ww)); wr.removeFromLeft (4);
    warp2.setBounds (wr.removeFromLeft (ww)); wr.removeFromLeft (4);
    warpSrc.setBounds (wr);
    auto row2 = r.removeFromTop (62);
    layoutRow (row2, { &warp1Amt, &warp2Amt, &uni, &detune, &blend, &width });
    // granular knobs sit where detune/blend/width live
    gSize.setBounds (detune.getBounds()); gDens.setBounds (blend.getBounds()); gSpray.setBounds (width.getBounds());
}

void OscPanel::tick()
{
    const int e = ctx.getInt (oscParam (osc, PID::oscAEngine));
    const int w1 = ctx.getInt (oscParam (osc, PID::oscAWarpMode)), w2 = ctx.getInt (oscParam (osc, PID::oscAWarp2Mode));
    const bool needsSrc = (w1 >= 12 && w1 <= 14) || (w2 >= 12 && w2 <= 14);
    const bool on = ctx.getBool (oscParam (osc, PID::oscAOn));
    const int state = (e << 8) | (needsSrc ? 1 : 0) | (on ? 2 : 0);
    const int tv = ctx.proc.getWavetableSlot (osc).version.load(), sv = ctx.proc.getSampleSlot (osc).version.load();
    if (state != lastWarpState || e != lastEngine)
    {
        lastWarpState = state; lastEngine = e;
        const bool gran = e == 2;
        detune.setVisible (! gran); blend.setVisible (! gran); width.setVisible (! gran);
        gSize.setVisible (gran); gDens.setVisible (gran); gSpray.setVisible (gran);
        warpSrc.setEnabled (needsSrc);
        warpSrc.setAlpha (needsSrc ? 1.0f : 0.4f);
        const float a = on ? 1.0f : 0.55f;
        for (auto* k : { &level, &pan, &oct, &semi, &fine, &pos, &phase, &rand, &warp1Amt, &warp2Amt, &uni, &detune, &blend, &width, &gSize, &gDens, &gSpray })
            k->setDimmed (! on);
        view.setAlpha (a);
        lastTableVersion = -1;
    }
    if (tv != lastTableVersion || sv != lastSampleVersion)
    {
        lastTableVersion = tv; lastSampleVersion = sv;
        tableButton.setButtonText (currentTableLabel());
    }
}

void OscPanel::stepTable (int dir)
{
    const int e = ctx.getInt (oscParam (osc, PID::oscAEngine));
    if (e != 0) return;
    const int n = FactoryTables::getNames().size();
    int cur = -1;
    if (auto* t = ctx.proc.getWavetableSlot (osc).get()) cur = FactoryTables::indexOf (t->getName());
    cur = cur < 0 ? (dir > 0 ? 0 : n - 1) : (cur + dir + n) % n;
    ctx.proc.loadFactoryWavetable (osc, cur);
}

void OscPanel::showTableMenu()
{
    juce::PopupMenu m;
    const int e = ctx.getInt (oscParam (osc, PID::oscAEngine));
    if (e == 0)
    {
        const auto names = FactoryTables::getNames();
        const auto cats = FactoryTables::getCategories();
        std::vector<juce::String> order;
        std::map<juce::String, juce::PopupMenu> groups;
        juce::String current;
        if (auto* t = ctx.proc.getWavetableSlot (osc).get()) current = t->getName();
        for (int i = 0; i < names.size(); ++i)
        {
            const auto c = cats[i];
            if (groups.find (c) == groups.end()) order.push_back (c);
            groups[c].addItem (1000 + i, names[i], true, names[i] == current);
        }
        for (auto& c : order) m.addSubMenu (c, groups[c]);
        m.addSeparator();
        m.addItem (1, "Import .wav...");
        m.addItem (2, "Formula...");
        m.addItem (3, "Export .wav...", ctx.proc.getWavetableSlot (osc).get() != nullptr);
    }
    else
    {
        m.addItem (10, "Load sample...");
        m.addItem (11, "Built-in sample");
    }
    juce::Component::SafePointer<OscPanel> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&tableButton).withMinimumWidth (tableButton.getWidth()), [self] (int r)
    {
        if (self == nullptr || r == 0) return;
        auto& p = *self;
        if (r >= 1000) p.ctx.proc.loadFactoryWavetable (p.osc, r - 1000);
        else if (r == 1) p.importWavetable();
        else if (r == 2) { if (p.ctx.showModal) p.ctx.showModal (std::make_unique<FormulaDialog> (p.ctx, p.osc)); }
        else if (r == 3) p.exportWavetable();
        else if (r == 10) p.loadSample();
        else if (r == 11) p.ctx.proc.loadBuiltInSample (p.osc);
    });
}

void OscPanel::importWavetable()
{
    chooser = std::make_unique<juce::FileChooser> ("Import wavetable (.wav)", PresetManager::getUserWavetableFolder(), "*.wav;*.WAV;*.flac;*.aif;*.aiff");
    juce::Component::SafePointer<OscPanel> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self] (const juce::FileChooser& fc)
    {
        if (self == nullptr) return;
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        if (! self->ctx.proc.loadWavetableFile (self->osc, f) && self->ctx.explain)
            self->ctx.explain (&self->tableButton, "Import failed", "That file could not be read as a wavetable.");
    });
}

void OscPanel::exportWavetable()
{
    auto* t = ctx.proc.getWavetableSlot (osc).get();
    if (t == nullptr) return;
    auto def = PresetManager::getUserWavetableFolder().getChildFile (juce::File::createLegalFileName (t->getName()) + ".wav");
    chooser = std::make_unique<juce::FileChooser> ("Export wavetable", def, "*.wav");
    juce::Component::SafePointer<OscPanel> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [self] (const juce::FileChooser& fc)
    {
        if (self == nullptr) return;
        auto f = fc.getResult();
        if (f == juce::File()) return;
        if (f.getFileExtension().isEmpty()) f = f.withFileExtension (".wav");
        if (auto* wt = self->ctx.proc.getWavetableSlot (self->osc).get())
            if (! wt->exportToWav (f) && self->ctx.explain)
                self->ctx.explain (&self->tableButton, "Export failed", "The file could not be written.");
    });
}

void OscPanel::loadSample()
{
    chooser = std::make_unique<juce::FileChooser> ("Load sample", juce::File::getSpecialLocation (juce::File::userMusicDirectory), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
    juce::Component::SafePointer<OscPanel> self (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self] (const juce::FileChooser& fc)
    {
        if (self == nullptr) return;
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        if (! self->ctx.proc.loadSampleFile (self->osc, f) && self->ctx.explain)
            self->ctx.explain (&self->tableButton, "Load failed", "That file could not be read as audio.");
    });
}

//==============================================================================
SubPanel::SubPanel (UiContext& c)
    : Panel ("SUB", col::accent),
      shape (c, PID::subShape), route (c, PID::subRoute),
      oct (c, PID::subOctave, "Octave"), level (c, PID::subLevel, "Level"), pan (c, PID::subPan, "Pan")
{
    setTooltip (help::forGroup ("Sub"));
    power.bind (c, PID::subOn);
    for (auto* child : std::initializer_list<juce::Component*> { &power, &shape, &route, &oct, &level, &pan, &lShape, &lRoute }) addAndMakeVisible (child);
}

void SubPanel::resized()
{
    auto r = getLocalBounds().reduced (8, 0);
    auto head = r.removeFromTop (28).withTrimmedTop (4);
    power.setBounds (head.removeFromRight (20));
    auto row = r.removeFromTop (24).withTrimmedTop (1);
    lShape.setBounds (row.removeFromLeft (40)); shape.setBounds (row);
    r.removeFromTop (4);
    row = r.removeFromTop (24).withTrimmedTop (1);
    lRoute.setBounds (row.removeFromLeft (40)); route.setBounds (row);
    r.removeFromTop (6);
    layoutRow (r.removeFromTop (76), { &oct, &level, &pan });
}

NoisePanel::NoisePanel (UiContext& c)
    : Panel ("NOISE", col::accent),
      type (c, PID::noiseType), route (c, PID::noiseRoute),
      level (c, PID::noiseLevel, "Level"), pan (c, PID::noisePan, "Pan"), color (c, PID::noiseColor, "Colour")
{
    setTooltip (help::forGroup ("Noise"));
    power.bind (c, PID::noiseOn);
    key.bind (c, PID::noiseKey);
    for (auto* child : std::initializer_list<juce::Component*> { &power, &type, &route, &key, &level, &pan, &color, &lType, &lRoute }) addAndMakeVisible (child);
}

void NoisePanel::resized()
{
    auto r = getLocalBounds().reduced (8, 0);
    auto head = r.removeFromTop (28).withTrimmedTop (4);
    power.setBounds (head.removeFromRight (20));
    head.removeFromRight (6);
    key.setBounds (head.removeFromRight (40).reduced (0, 1));
    auto row = r.removeFromTop (24).withTrimmedTop (1);
    lType.setBounds (row.removeFromLeft (40)); type.setBounds (row);
    r.removeFromTop (4);
    row = r.removeFromTop (24).withTrimmedTop (1);
    lRoute.setBounds (row.removeFromLeft (40)); route.setBounds (row);
    r.removeFromTop (6);
    layoutRow (r.removeFromTop (76), { &level, &pan, &color });
}

//==============================================================================
FilterPanel::FilterPanel (UiContext& c, int fi)
    : Panel ("", col::accent), f (fi), type (c, filterParam (fi, PID::flt1Type)), view (c, fi),
      cutoff (c, filterParam (fi, PID::flt1Cutoff), "Cutoff"), res (c, filterParam (fi, PID::flt1Res), "Reso"),
      drive (c, filterParam (fi, PID::flt1Drive), "Drive"), morph (c, filterParam (fi, PID::flt1Var), "Morph"),
      key (c, filterParam (fi, PID::flt1Key), "Key Trk"), mix (c, filterParam (fi, PID::flt1Mix), "Mix"),
      pan (c, filterParam (fi, PID::flt1Pan), "Pan"), level (c, filterParam (fi, PID::flt1Level), "Level")
{
    setTitle ("FILTER " + juce::String (fi + 1));
    titleX = 34.0f;
    setTooltip (help::forGroup ("Filter 1"));
    power.bind (c, filterParam (fi, PID::flt1On));
    if (fi == 1)
    {
        routing = std::make_unique<ParamCombo> (c, PID::filterRouting);
        routing->setTooltip (help::forTopic ("routing"));
        addAndMakeVisible (*routing);
        addAndMakeVisible (routingCap);
    }
    for (auto* child : std::initializer_list<juce::Component*> { &power, &type, &view, &cutoff, &res, &drive, &morph, &key, &mix, &pan, &level }) addAndMakeVisible (child);
}

void FilterPanel::resized()
{
    auto r = getLocalBounds().reduced (8, 0);
    auto head = r.removeFromTop (28).withTrimmedTop (3).withTrimmedBottom (1);
    power.setBounds (head.removeFromLeft (20));
    type.setBounds (head.removeFromRight (112));
    if (routing)
    {
        head.removeFromRight (10);
        routing->setBounds (head.removeFromRight (84));
        routingCap.setBounds (head.removeFromRight (60));
    }
    view.setBounds (r.removeFromTop (86).withTrimmedBottom (2));
    layoutRow (r.removeFromTop (66), { &cutoff, &res, &drive, &morph, &key, &mix, &pan, &level });
}

//==============================================================================
ModStrip::ModStrip (UiContext& c) : Panel ("", col::accent), Animated (c.hub, *this), ctx (c)
{
    setTooltip (help::forTopic ("sources"));
    for (int i = 0; i < 13; ++i)
    {
        const ModSource s = i < 4 ? (ModSource) ((int) ModSource::Env1 + i) : (i < 12 ? (ModSource) ((int) ModSource::Lfo1 + i - 4) : ModSource::Macro1);
        auto chip = std::make_unique<SourceChip> (c, s, i == 12 ? juce::String ("MACROS") : juce::String());
        if (i == 12) chip->setTooltip ("Eight macro knobs. Drag the handles above each macro onto a knob to assign it.");
        chip->onClick = [this, i] { selectTab (i); };
        addAndMakeVisible (*chip);
        tabChips.push_back (std::move (chip));
    }
    for (auto s : { ModSource::Velocity, ModSource::Note, ModSource::ModWheel, ModSource::PitchBend, ModSource::Aftertouch,
                    ModSource::Slide, ModSource::Random, ModSource::Alternate, ModSource::Expression, ModSource::Sustain,
                    ModSource::Random2, ModSource::Random3, ModSource::Lift, ModSource::Gate, ModSource::VoiceAge, ModSource::Wander })
    {
        auto chip = std::make_unique<SourceChip> (c, s);
        addAndMakeVisible (*chip);
        perfChips.push_back (std::move (chip));
    }
    perfCap.setVisible (false);

    for (int e = 0; e < kNumEnvs; ++e)
    {
        auto& g = envs[(size_t) e];
        g.view = std::make_unique<EnvView> (c, e);
        addChildComponent (*g.view);
        const PID bases[8] = { PID::env1Attack, PID::env1Hold, PID::env1Decay, PID::env1Sustain, PID::env1Release, PID::env1ACurve, PID::env1DCurve, PID::env1RCurve };
        const char* names[8] = { "Attack", "Hold", "Decay", "Sustain", "Release", "A Curve", "D Curve", "R Curve" };
        for (int k = 0; k < 8; ++k)
        {
            auto kn = std::make_unique<ModKnob> (c, envParam (e, bases[k]), names[k]);
            if (k >= 5) kn->setAccent (col::textDim.brighter (0.2f));
            addChildComponent (*kn);
            g.knobs.push_back (std::move (kn));
        }
    }
    for (int l = 0; l < kNumLfos; ++l)
    {
        auto& g = lfos[(size_t) l];
        g.view = std::make_unique<LfoView> (c, l);
        addChildComponent (*g.view);
        const PID bases[5] = { PID::lfo1Rate, PID::lfo1Delay, PID::lfo1Rise, PID::lfo1Phase, PID::lfo1Smooth };
        const char* names[5] = { "Rate", "Delay", "Rise", "Phase", "Smooth" };
        for (int k = 0; k < 5; ++k)
        {
            auto kn = std::make_unique<ModKnob> (c, lfoParam (l, bases[k]), names[k]);
            kn->setAccent (modSourceColour ((ModSource) ((int) ModSource::Lfo1 + l)));
            addChildComponent (*kn);
            g.knobs.push_back (std::move (kn));
        }
        g.sync = std::make_unique<Pill> ("SYNC", Pill::Style::Text, col::accent);
        g.sync->bind (c, lfoParam (l, PID::lfo1Sync));
        g.mode = std::make_unique<ParamCombo> (c, lfoParam (l, PID::lfo1Mode));
        g.div = std::make_unique<ParamCombo> (c, lfoParam (l, PID::lfo1Div));
        g.presets = std::make_unique<juce::TextButton> ("Shapes");
        g.presets->setTooltip ("Replace the shape with a preset (sine, triangle, saw, square, steps, gate...).");
        g.presets->onClick = [this, l] { juce::PopupMenu m; const auto shapeNames = LfoShape::presetNames();
            for (int i = 0; i < shapeNames.size(); ++i) m.addItem (i + 1, shapeNames[i]);
            juce::Component::SafePointer<ModStrip> self (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (lfos[(size_t) l].presets.get()), [self, l] (int r)
            { if (self != nullptr && r > 0) self->lfos[(size_t) l].view->applyPreset (r - 1); }); };
        g.grid = std::make_unique<juce::ComboBox>();
        g.grid->addItem ("Grid off", 1);
        for (int d : { 1, 2, 4, 8, 16, 32 }) g.grid->addItem ("Grid 1/" + juce::String (d), 100 + d);
        g.grid->setSelectedId (108, juce::dontSendNotification);
        g.grid->setTooltip ("Grid used for snapping points in the LFO editor. Hold Alt while dragging to bypass snapping.");
        g.grid->onChange = [this, l] { const int id = lfos[(size_t) l].grid->getSelectedId(); lfos[(size_t) l].view->setGrid (id == 1 ? 0 : id - 100); };
        g.modeCap = std::make_unique<Caption> ("TRIGGER", 9.5f, col::textFaint, juce::Justification::centredLeft);
        g.rateCap = std::make_unique<Caption> ("RATE", 11.0f, col::textDim);
        for (juce::Component* child : std::initializer_list<juce::Component*> { g.sync.get(), g.mode.get(), g.div.get(), g.presets.get(), g.grid.get(), g.modeCap.get(), g.rateCap.get() })
            addChildComponent (child);
    }
    for (int m = 0; m < kNumMacros; ++m)
    {
        auto kn = std::make_unique<ModKnob> (c, PID::macro1 + m, " ");
        kn->setAccent (modSourceColour (ModSource::Macro1));
        addChildComponent (*kn);
        macroKnobs.push_back (std::move (kn));
        auto chip = std::make_unique<SourceChip> (c, (ModSource) ((int) ModSource::Macro1 + m), "MACRO " + juce::String (m + 1));
        addChildComponent (*chip);
        macroChips.push_back (std::move (chip));
        auto lab = std::make_unique<juce::Label>();
        lab->setEditable (false, true, false);
        lab->setJustificationType (juce::Justification::centred);
        lab->setFont (uiFont (12.0f, true));
        lab->setColour (juce::Label::textColourId, col::text);
        lab->setColour (juce::Label::backgroundWhenEditingColourId, col::field);
        lab->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        lab->setTooltip ("Double-click to rename this macro.");
        lab->onTextChange = [this, m] { ctx.proc.setMacroName (m, macroNames[(size_t) m]->getText()); };
        addChildComponent (*lab);
        macroNames.push_back (std::move (lab));
    }
    growlButton = std::make_unique<juce::TextButton> ("GROWL");
    growlButton->setTooltip ("Growl macros: pick a macro and a style, and Tessera wires it to spectral warps, filter, drive and LFO speed for bass growls and screeches.");
    growlButton->onClick = [this]
    {
        juce::PopupMenu menu;
        menu.addSectionHeader ("Assign a growl style to a macro");
        for (int m = 0; m < kNumMacros; ++m)
        {
            juce::PopupMenu sub;
            for (int s = 0; s < growl::numStyles(); ++s)
                sub.addItem (1000 + m * 10 + s, juce::String (growl::style (s).name) + "  -  " + growl::style (s).description);
            menu.addSubMenu ("Macro " + juce::String (m + 1), sub);
        }
        juce::Component::SafePointer<ModStrip> self (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (growlButton.get()), [self] (int r)
        {
            if (self == nullptr || r < 1000) return;
            const int m = (r - 1000) / 10, s = (r - 1000) % 10;
            auto& proc = self->ctx.proc;
            const auto src = (ModSource) ((int) ModSource::Macro1 + m);
            growl::forEachRoute (s, 0, 0, [&] (PID dest, float amt) { proc.getModMatrix().addRoute (src, dest, amt); });
            // make the spectral warp audible: switch Osc A Warp 1 to the style's warp when it is off
            if ((int) proc.getParams().get (PID::oscAWarpMode) == 0)
                proc.setParameterPlain (PID::oscAWarpMode, (float) (int) growl::style (s).recommendedWarp);
            proc.setMacroName (m, growl::style (s).name);
        });
    };
    addChildComponent (*growlButton);
    selectTab (0);
}

void ModStrip::selectTab (int t)
{
    tab = t;
    for (int i = 0; i < 13; ++i) tabChips[(size_t) i]->setSelected (i == t);
    for (int e = 0; e < kNumEnvs; ++e)
    {
        const bool v = t == e;
        envs[(size_t) e].view->setVisible (v);
        for (auto& k : envs[(size_t) e].knobs) k->setVisible (v);
    }
    for (int l = 0; l < kNumLfos; ++l)
    {
        auto& g = lfos[(size_t) l];
        const bool v = t == 4 + l;
        g.view->setVisible (v);
        for (auto& k : g.knobs) k->setVisible (v);
        g.sync->setVisible (v); g.mode->setVisible (v); g.presets->setVisible (v); g.grid->setVisible (v);
        g.modeCap->setVisible (v);
        g.div->setVisible (false);
        lastSync[(size_t) l] = -1;
    }
    for (int m = 0; m < kNumMacros; ++m)
    {
        const bool v = t == 12;
        macroKnobs[(size_t) m]->setVisible (v); macroChips[(size_t) m]->setVisible (v); macroNames[(size_t) m]->setVisible (v);
        if (m == 0) growlButton->setVisible (v);
    }
    seenMacroNames = -1;
    resized();
    repaint();
}

void ModStrip::tick()
{
    if (tab >= 4 && tab < 12)
    {
        const int l = tab - 4;
        auto& g = lfos[(size_t) l];
        const int sync = ctx.getBool (lfoParam (l, PID::lfo1Sync)) ? 1 : 0;
        if (sync != lastSync[(size_t) l])
        {
            lastSync[(size_t) l] = sync;
            g.div->setVisible (sync == 1);
            g.knobs[0]->setVisible (sync == 0);
            g.rateCap->setVisible (sync == 1);
        }
    }
    if (tab == 12)
    {
        const int v = ctx.proc.macroNamesVersion.load();
        if (v != seenMacroNames)
        {
            seenMacroNames = v;
            for (int m = 0; m < kNumMacros; ++m)
                if (! macroNames[(size_t) m]->isBeingEdited())
                    macroNames[(size_t) m]->setText (ctx.proc.getMacroName (m), juce::dontSendNotification);
        }
    }
}

void ModStrip::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds().toFloat());
    g.setColour (col::edge);
    g.drawHorizontalLine (38, 8.0f, (float) getWidth() - 8.0f);
}

void ModStrip::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (36).reduced (8, 7);
    int x = top.getX();
    for (int i = 0; i < 13; ++i)
    {
        const int w = i == 12 ? 60 : 40;
        if (i == 4 || i == 12) x += 6;
        tabChips[(size_t) i]->setBounds (x, top.getY(), w, top.getHeight());
        x += w + 3;
    }
    // performance sources right-aligned
    int rx = top.getRight();
    for (int i = (int) perfChips.size() - 1; i >= 0; --i)
    {
        const int w = perfChips[(size_t) i]->source == ModSource::Slide ? 42 : 36;
        rx -= w;
        perfChips[(size_t) i]->setBounds (rx, top.getY(), w, top.getHeight());
        rx -= 2;
    }
    perfCap.setBounds (0, 0, 0, 0);   // no room for the caption with 16 performance sources; the chips explain themselves in tooltips

    auto body = r.reduced (8, 4).withTrimmedTop (4);   // y from 44
    auto envArea = body.removeFromLeft (560);
    for (auto& e : envs)
    {
        e.view->setBounds (envArea);
        auto kr = body.withTrimmedLeft (10);
        const int kw = juce::jmin (70, kr.getWidth() / 8);
        for (size_t k = 0; k < e.knobs.size(); ++k)
            e.knobs[k]->setBounds (kr.getX() + (int) k * kw, kr.getY() + 14, kw, juce::jmin (kr.getHeight() - 20, 92));
    }
    for (int l = 0; l < kNumLfos; ++l)
    {
        auto& g = lfos[(size_t) l];
        g.view->setBounds (envArea);
        auto kr = body.withTrimmedLeft (10);
        auto row = kr.removeFromTop (22);
        g.sync->setBounds (row.removeFromLeft (52)); row.removeFromLeft (6);
        g.modeCap->setBounds (row.removeFromLeft (50));
        g.mode->setBounds (row.removeFromLeft (96)); row.removeFromLeft (10);
        g.grid->setBounds (row.removeFromLeft (92)); row.removeFromLeft (10);
        g.presets->setBounds (row.removeFromLeft (76));
        kr.removeFromTop (6);
        const int kw = juce::jmin (84, kr.getWidth() / 5);
        kr.removeFromTop (4);
        for (size_t k = 0; k < g.knobs.size(); ++k)
            g.knobs[k]->setBounds (kr.getX() + (int) k * kw, kr.getY(), kw, juce::jmin (kr.getHeight(), 92));
        // sync division replaces the rate knob
        auto slot = juce::Rectangle<int> (kr.getX(), kr.getY(), kw, kr.getHeight());
        g.div->setBounds (slot.reduced (6, 0).withHeight (24).withY (slot.getY() + slot.getHeight() / 2 - 22));
        g.rateCap->setBounds (slot.withTrimmedTop (slot.getHeight() - 14));
    }
    // macros: 8 across the full width
    auto mr = r.reduced (8, 4).withTrimmedTop (4);
    growlButton->setBounds (mr.removeFromRight (56).withSizeKeepingCentre (52, 26).withY (mr.getY() + 22));
    const int cw = mr.getWidth() / 8;
    for (int m = 0; m < kNumMacros; ++m)
    {
        auto cell = juce::Rectangle<int> (mr.getX() + m * cw, mr.getY(), cw, mr.getHeight());
        macroChips[(size_t) m]->setBounds (cell.withSizeKeepingCentre (70, 18).withY (cell.getY()));
        macroKnobs[(size_t) m]->setBounds (cell.withTrimmedTop (22).withTrimmedBottom (22).withSizeKeepingCentre (92, juce::jmin (cell.getHeight() - 44, 100)));
        macroNames[(size_t) m]->setBounds (cell.withTrimmedTop (cell.getHeight() - 20).reduced (14, 0));
    }
}

//==============================================================================
SynthPage::SynthPage (UiContext& c)
    : ctx (c), oscA (c, 0), oscB (c, 1), oscC (c, 2), sub (c), noise (c), filter1 (c, 0), filter2 (c, 1), modStrip (c)
{
    for (auto* child : std::initializer_list<juce::Component*> { &oscA, &oscB, &oscC, &sub, &noise, &filter1, &filter2, &modStrip })
        addAndMakeVisible (child);
}

void SynthPage::selectModTab (int t) { modStrip.selectTab (t); }

void SynthPage::resized()
{
    auto r = getLocalBounds().reduced (8, 0).withTrimmedTop (4);
    const int g = 8;
    auto row1 = r.removeFromTop (318);
    const int ow = (row1.getWidth() - 2 * g) / 3;
    oscA.setBounds (row1.removeFromLeft (ow)); row1.removeFromLeft (g);
    oscB.setBounds (row1.removeFromLeft (ow)); row1.removeFromLeft (g);
    oscC.setBounds (row1);
    r.removeFromTop (g);
    auto row2 = r.removeFromTop (188);
    sub.setBounds (row2.removeFromLeft (200)); row2.removeFromLeft (g);
    noise.setBounds (row2.removeFromLeft (200)); row2.removeFromLeft (g);
    const int fw = (row2.getWidth() - g) / 2;
    filter1.setBounds (row2.removeFromLeft (fw)); row2.removeFromLeft (g);
    filter2.setBounds (row2);
    r.removeFromTop (g);
    modStrip.setBounds (r);
}

} // namespace tessera::ui
