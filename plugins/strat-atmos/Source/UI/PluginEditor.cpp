#include "UI/PluginEditor.h"

namespace sa::ui
{
namespace
{
constexpr int kW = 1320, kH = 770;

void fillCombo(juce::ComboBox& box, const ParamDef& d)
{
    int id = 1;
    for (const auto& c : d.choices) box.addItem(c, id++);
}

juce::String freqText(float f)
{
    return f >= 1000.0f ? juce::String(f / 1000.0f, 0) + "k" : juce::String((int) std::round(f));
}
} // namespace

// ---------------------------------------------------------------- controls
Knob::Knob(StratAtmosProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 15);
    slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible(slider);
    name.setText(label, juce::dontSendNotification);
    name.setJustificationType(juce::Justification::centred);
    name.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
    name.setColour(juce::Label::textColourId, colours::dim);
    name.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(name);
    att = std::make_unique<SliderAtt>(p.apvts, paramDefs()[(size_t) paramIndex].id, slider);
    slider.setDoubleClickReturnValue(true, paramDefs()[(size_t) paramIndex].def);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    name.setBounds(r.removeFromTop(14));
    slider.setBounds(r);
}

Toggle::Toggle(StratAtmosProcessor& p, int paramIndex, const juce::String& text, juce::Colour colour)
    : juce::TextButton(text)
{
    setClickingTogglesState(true);
    setColour(juce::TextButton::buttonOnColourId, colour);
    att = std::make_unique<ButtonAtt>(p.apvts, paramDefs()[(size_t) paramIndex].id, *this);
}

Choice::Choice(StratAtmosProcessor& p, int paramIndex)
{
    fillCombo(*this, paramDefs()[(size_t) paramIndex]);
    att = std::make_unique<ComboAtt>(p.apvts, paramDefs()[(size_t) paramIndex].id, *this);
}

// ---------------------------------------------------------------- cabinet response
void CabView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::bg);
    g.fillRoundedRectangle(r, 5.0f);
    const auto& freqs = sa::StratEngine::responseFreqs();
    const float lo = 40.0f, hi = 20000.0f;
    auto fx = [&](float f) { return r.getX() + r.getWidth() * std::log(f / lo) / std::log(hi / lo); };
    g.setFont(juce::Font(juce::FontOptions(9.0f)));
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        g.setColour(colours::outline);
        g.drawVerticalLine((int) fx(f), r.getY(), r.getBottom());
        g.setColour(colours::dim.withAlpha(0.7f));
        g.drawText(freqText(f), juce::Rectangle<float>(fx(f) + 2, r.getBottom() - 12, 30, 11), juce::Justification::left);
    }
    if (response.size() == freqs.size() && !response.empty())
    {
        float peak = -200;
        for (float v : response) peak = std::max(peak, v);
        auto fy = [&](float db) { return juce::jmap(juce::jlimit(-36.0f, 3.0f, db - peak), -36.0f, 3.0f, r.getBottom() - 2, r.getY() + 4); };
        juce::Path p;
        for (size_t i = 0; i < freqs.size(); ++i)
        {
            const float x = fx(freqs[i]), y = fy(response[i]);
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        juce::Path fill(p);
        fill.lineTo(r.getRight(), r.getBottom());
        fill.lineTo(r.getX(), r.getBottom());
        fill.closeSubPath();
        g.setColour(colours::cab.withAlpha(0.15f));
        g.fillPath(fill);
        g.setColour(colours::cab);
        g.strokePath(p, juce::PathStrokeType(1.6f));
    }
    if (caption.isNotEmpty())
    {
        g.setColour(colours::text.withAlpha(0.8f));
        g.setFont(juce::Font(juce::FontOptions(10.5f)));
        g.drawText(caption, r.reduced(6, 3), juce::Justification::topRight);
    }
}

// ---------------------------------------------------------------- tuner
void TunerView::setReading(const sa::TunerReading& r)
{
    if (r.valid) { reading = r; holdTicks = 12; }
    else if (--holdTicks <= 0) reading.valid = false;
    shownCents = reading.valid ? shownCents + 0.5f * (reading.cents - shownCents) : 0.0f;
    repaint();
}

void TunerView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(colours::outline);
    g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
    auto noteArea = r.removeFromLeft(54);
    const bool inTune = reading.valid && std::abs(shownCents) < 4.0f;
    g.setColour(!reading.valid ? colours::dim : inTune ? colours::pedal : colours::text);
    g.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
    g.drawText(reading.valid ? juce::String(reading.noteName()) : juce::String("--"), noteArea, juce::Justification::centred);

    auto bar = r.reduced(6, 0);
    auto scale = bar.removeFromTop(bar.getHeight() * 0.62f).reduced(0, 6);
    g.setColour(colours::outline);
    for (int c = -50; c <= 50; c += 10)
    {
        const float x = juce::jmap((float) c, -50.0f, 50.0f, scale.getX(), scale.getRight());
        const float h = c == 0 ? scale.getHeight() : scale.getHeight() * 0.45f;
        g.fillRect(x - 0.5f, scale.getCentreY() - h * 0.5f, c == 0 ? 2.0f : 1.0f, h);
    }
    if (reading.valid)
    {
        const float x = juce::jmap(juce::jlimit(-50.0f, 50.0f, shownCents), -50.0f, 50.0f, scale.getX(), scale.getRight());
        g.setColour(inTune ? colours::pedal : colours::accent);
        g.fillRoundedRectangle(x - 2.5f, scale.getY(), 5.0f, scale.getHeight(), 2.0f);
    }
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(10.0f)));
    g.drawText(reading.valid ? juce::String(reading.hz, 1) + " Hz   " + (shownCents >= 0 ? "+" : "") + juce::String((int) std::lround(shownCents)) + " cents"
                             : juce::String("TUNER: play a single string"),
               bar, juce::Justification::centred);
}

// ---------------------------------------------------------------- meters
void Meter::push(float peak)
{
    level = std::max(peak, level * 0.86f);
    if (peak >= hold) { hold = peak; holdTicks = 45; }
    else if (--holdTicks < 0) hold *= 0.95f;
    repaint();
}

void Meter::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto lab = r.removeFromLeft(26);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText(label, lab, juce::Justification::centredLeft);
    r = r.reduced(0, 2);
    g.setColour(colours::panelHi);
    g.fillRoundedRectangle(r, 3.0f);
    auto toX = [&](float v)
    {
        const float db = juce::jlimit(-60.0f, 6.0f, gainToDb(v));
        return juce::jmap(db, -60.0f, 6.0f, r.getX(), r.getRight());
    };
    juce::ColourGradient grad(juce::Colour(0xff4fc9c0), r.getX(), 0, juce::Colour(0xffff4d4d), r.getRight(), 0, false);
    grad.addColour(0.78, juce::Colour(0xffe8b04a));
    g.setGradientFill(grad);
    g.fillRoundedRectangle(r.withRight(toX(level)), 3.0f);
    g.setColour(colours::text);
    g.fillRect(toX(hold) - 1.0f, r.getY(), 2.0f, r.getHeight());
    g.setColour(colours::outline);
    g.drawVerticalLine((int) toX(1.0f), r.getY(), r.getBottom());
}

void DriveGlow::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const auto c = r.getCentre();
    const float rad = std::min(r.getWidth(), r.getHeight()) * 0.5f - 2;
    const juce::Colour hot = juce::Colour(0xffff7a2a).interpolatedWith(juce::Colour(0xffffd27a), level * 0.6f);
    juce::ColourGradient grad(hot.withAlpha(0.25f + 0.7f * level), c.x, c.y, juce::Colours::transparentBlack, c.x + rad, c.y, true);
    g.setGradientFill(grad);
    g.fillEllipse(c.x - rad, c.y - rad, rad * 2, rad * 2);
    g.setColour(colours::outline);
    g.drawEllipse(c.x - rad * 0.55f, c.y - rad * 0.55f, rad * 1.1f, rad * 1.1f, 1.0f);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(9.5f, juce::Font::bold)));
    g.drawText("DRIVE", r.removeFromBottom(12), juce::Justification::centred);
}

// ---------------------------------------------------------------- editor
StratAtmosEditor::StratAtmosEditor(StratAtmosProcessor& p) : AudioProcessorEditor(&p), proc(p)
{
    setLookAndFeel(&lnf);

    auto knob = [this](int param, const juce::String& label, juce::Colour c, const juce::String& tip = {})
    {
        knobs.push_back(std::make_unique<Knob>(proc, param, label, c));
        knobMap[param] = knobs.back().get();
        if (tip.isNotEmpty()) knobs.back()->slider.setTooltip(tip);
        addAndMakeVisible(*knobs.back());
    };
    auto toggle = [this](int param, const juce::String& text, juce::Colour c, const juce::String& tip = {})
    {
        toggles.push_back(std::make_unique<Toggle>(proc, param, text, c));
        toggleMap[param] = toggles.back().get();
        if (tip.isNotEmpty()) toggles.back()->setTooltip(tip);
        addAndMakeVisible(*toggles.back());
    };
    auto choice = [this](int param, const juce::String& tip = {})
    {
        choices.push_back(std::make_unique<Choice>(proc, param));
        choiceMap[param] = choices.back().get();
        if (tip.isNotEmpty()) choices.back()->setTooltip(tip);
        addAndMakeVisible(*choices.back());
    };

    // header
    addAndMakeVisible(presetBox);
    presetBox.setTextWhenNothingSelected("Preset");
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        if (id < 1000) proc.applyFactoryPreset(id - 1);
        else if (id - 1000 < userFiles.size()) proc.loadUserPreset(userFiles[id - 1000]);
    };
    for (auto* b : { &prevButton, &nextButton, &saveButton, &loadButton }) addAndMakeVisible(*b);
    prevButton.onClick = [this] { stepPreset(-1); };
    nextButton.onClick = [this] { stepPreset(1); };
    saveButton.onClick = [this] { savePreset(); };
    loadButton.onClick = [this] { importPreset(); };
    addAndMakeVisible(tuner);
    toggle(P_TUNER_MUTE, "MUTE", juce::Colour(0xffff6a5a), "Mutes the output while you tune");
    inMeter.label = "IN";
    outMeter.label = "OUT";
    addAndMakeVisible(inMeter);
    addAndMakeVisible(outMeter);
    knob(P_OUTPUT, "OUTPUT", colours::accent);

    // input, gate, pedal
    knob(P_INPUT, "INPUT", colours::pedal, "Input gain into the pedal and amp. Single coils like a little more, humbuckers a little less.");
    toggle(P_GATE_ON, "GATE", colours::pedal, "Noise gate at the start of the chain, before the gain stages");
    knob(P_GATE_THRESH, "THRESHOLD", colours::pedal);
    choice(P_PEDAL_TYPE, "Drive pedal in front of the amp (before the pedalboard)");
    knob(P_PEDAL_DRIVE, "DRIVE", colours::pedal);
    knob(P_PEDAL_TONE, "TONE", colours::pedal);
    knob(P_PEDAL_LEVEL, "LEVEL", colours::pedal);

    // pedalboard (1.1)
    choice(P_BOARD_ORDER, "Order of the three pedals. Fuzz into overdrive is smoother; overdrive into fuzz is wilder.");
    toggle(P_FUZZ_ON, "FUZZ", colours::fuzz);
    choice(P_FUZZ_MODEL, "Muff: four-stage sustainer with scooped mids.  Face: germanium fuzz that cleans up when you play softly.  Octave: adds an octave up.");
    knob(P_FUZZ_SUSTAIN, "SUSTAIN", colours::fuzz);
    knob(P_FUZZ_TONE, "TONE", colours::fuzz);
    knob(P_FUZZ_VOLUME, "VOLUME", colours::fuzz);
    toggle(P_OD_ON, "OVERDRIVE", colours::od);
    choice(P_OD_MODEL, "Screamer: mid-hump overdrive.  Klone: transparent, keeps your clean tone underneath.  Tight Boost: clean boost whose Tone moves a low cut, for tightening high gain.");
    knob(P_OD_DRIVE, "DRIVE", colours::od);
    knob(P_OD_TONE, "TONE", colours::od);
    knob(P_OD_LEVEL, "LEVEL", colours::od);
    toggle(P_PCHO_ON, "CHORUS", colours::stompChorus);
    choice(P_PCHO_MODEL, "Bucket-brigade chorus in front of the amp. Vibrato bends the pitch instead of doubling it.");
    knob(P_PCHO_RATE, "RATE", colours::stompChorus);
    knob(P_PCHO_DEPTH, "DEPTH", colours::stompChorus);
    knob(P_PCHO_TONE, "TONE", colours::stompChorus, "Darker (old bucket brigade) to brighter");

    // amp
    addAndMakeVisible(ampBox);
    {
        const auto& names = allAmpModelNames();
        ampBox.addSectionHeading("Classic");
        for (int i = 0; i < kNumAmpModels; ++i) ampBox.addItem(names[(size_t) i], i + 1);
        ampBox.addSectionHeading("High Gain");
        for (int i = kNumAmpModels; i < kNumAllAmpModels; ++i) ampBox.addItem(names[(size_t) i], i + 1);
    }
    ampBox.setTooltip("Classic: Clean, Chime, Blues, Crunch, Lead, Heavy, Bass.  High Gain: US Modern (loose, huge, scooped), Hot Rod (aggressive upper mids), "
                      "German (thick and smooth), Djent (ultra tight), Brit Mod (modded British crunch-lead).");
    ampBox.onChange = [this]
    {
        const int id = ampBox.getSelectedId();
        if (id <= 0) return;
        const int m = id - 1;
        if (m < kNumAmpModels)
        {
            proc.setValue(P_AMP_HG, 0);
            proc.setValue(P_AMP_MODEL, (float) m);
        }
        else proc.setValue(P_AMP_HG, (float) (m - kNumAmpModels + 1));
    };
    toggle(P_AMP_BRIGHT, "BRIGHT", colours::amp, "Bright cap on the gain control: more sparkle at low gain");
    knob(P_AMP_GAIN, "GAIN", colours::amp, "Preamp gain");
    knob(P_AMP_BASS, "BASS", colours::amp);
    knob(P_AMP_MID, "MIDDLE", colours::amp);
    knob(P_AMP_TREBLE, "TREBLE", colours::amp);
    knob(P_AMP_PRESENCE, "PRESENCE", colours::amp, "Upper-mid and treble lift in the power amp");
    knob(P_AMP_MASTER, "MASTER", colours::amp, "How hard the power amp is pushed");
    knob(P_AMP_SAG, "SAG", colours::amp, "Power-supply sag: the amp compresses and blooms when you hit it hard");
    knob(P_AMP_DEPTH, "DEPTH", colours::amp, "Power-amp resonance: the low-end thump of a closed cabinet. 5 is the model's own.");
    knob(P_AMP_TIGHT, "TIGHT", colours::amp, "Cuts lows before the preamp (40 to 420 Hz) so palm mutes stay tight at high gain");
    addAndMakeVisible(glow);

    // cabinet
    choice(P_CAB_TYPE, "Speaker cabinet. Off sends the amp straight out (to use your own cabinet plug-in).");
    addAndMakeVisible(loadIRButton);
    loadIRButton.setTooltip("Load your own cabinet impulse response (WAV or AIFF, up to 1 second)");
    loadIRButton.onClick = [this] { loadIR(); };
    addAndMakeVisible(cabView);
    knob(P_CAB_MIC, "MIC POSITION", colours::cab, "0% = centre of the speaker (bright), 100% = cone edge (dark)");
    knob(P_CAB_DISTANCE, "DISTANCE", colours::cab, "Moves the mic back: less bass boost, more floor and room");
    knob(P_CAB_LOWCUT, "LOW CUT", colours::cab);
    knob(P_CAB_HIGHCUT, "HIGH CUT", colours::cab);

    // ambience
    toggle(P_TREM_ON, "TREMOLO", colours::fx);
    knob(P_TREM_RATE, "RATE", colours::fx);
    knob(P_TREM_DEPTH, "DEPTH", colours::fx);
    toggle(P_CHORUS_ON, "CHORUS", colours::fx);
    knob(P_CHORUS_RATE, "RATE", colours::fx);
    knob(P_CHORUS_DEPTH, "DEPTH", colours::fx);
    knob(P_CHORUS_MIX, "MIX", colours::fx);
    toggle(P_DELAY_ON, "DELAY", colours::verb);
    knob(P_DELAY_TIME, "TIME", colours::verb);
    choice(P_DELAY_SYNC, "Lock the delay time to the song tempo");
    knob(P_DELAY_FEEDBACK, "FEEDBACK", colours::verb);
    knob(P_DELAY_TONE, "TONE", colours::verb, "Darkens each repeat");
    knob(P_DELAY_MOD, "MOD", colours::verb, "Tape-style wobble on the repeats");
    toggle(P_DELAY_PINGPONG, "PING-PONG", colours::verb);
    knob(P_DELAY_MIX, "MIX", colours::verb);
    toggle(P_REVERB_ON, "REVERB", colours::verb);
    knob(P_REVERB_DECAY, "DECAY", colours::verb);
    knob(P_REVERB_SIZE, "SIZE", colours::verb);
    knob(P_REVERB_PREDELAY, "PRE-DELAY", colours::verb);
    knob(P_REVERB_TONE, "TONE", colours::verb);
    knob(P_REVERB_MIX, "MIX", colours::verb);

    // shoegaze wall (1.1)
    toggle(P_WALL_ON, "WALL", colours::wall, "Shoegaze wall: detuned doubles into a huge wash, with glide, reverse and shimmer");
    knob(P_WALL_MIX, "MIX", colours::wall);
    knob(P_WALL_DECAY, "DECAY", colours::wall, "Length of the wash");
    knob(P_WALL_TONE, "TONE", colours::wall, "Dark to bright wash");
    knob(P_WALL_DETUNE, "DETUNE", colours::wall, "Four doubles drifting slightly out of tune with each other");
    knob(P_WALL_GLIDE, "GLIDE", colours::wall, "Slow whammy-bar pitch bend on the wash (the dry guitar stays in tune)");
    knob(P_WALL_REVERSE, "REVERSE", colours::wall, "Blend in the wash played backwards, so it swells up into each note");
    knob(P_WALL_SHIMMER, "SHIMMER", colours::wall, "Octave-up shimmer that builds in the wash");
    knob(P_WALL_SWELL, "SWELL", colours::wall, "Volume swell on every note, hiding the pick attack. 0 = off");

    proc.addChangeListener(this);
    refreshPresetBox();
    setSize(kW, kH);
    startTimerHz(30);
}

StratAtmosEditor::~StratAtmosEditor()
{
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

Knob* StratAtmosEditor::knobFor(int param) const { auto it = knobMap.find(param); return it == knobMap.end() ? nullptr : it->second; }
Toggle* StratAtmosEditor::toggleFor(int param) const { auto it = toggleMap.find(param); return it == toggleMap.end() ? nullptr : it->second; }
Choice* StratAtmosEditor::choiceFor(int param) const { auto it = choiceMap.find(param); return it == choiceMap.end() ? nullptr : it->second; }

void StratAtmosEditor::refreshPresetBox()
{
    presetBox.clear(juce::dontSendNotification);
    const auto& fp = factoryPresets();
    juce::String lastCat;
    for (size_t i = 0; i < fp.size(); ++i)
    {
        if (fp[i].category != lastCat.toStdString()) { presetBox.addSectionHeading(fp[i].category); lastCat = fp[i].category; }
        presetBox.addItem(fp[i].name, (int) i + 1);
    }
    userFiles = proc.userPresetFiles();
    if (!userFiles.isEmpty())
    {
        presetBox.addSectionHeading("User");
        for (int i = 0; i < userFiles.size(); ++i) presetBox.addItem(userFiles[i].getFileNameWithoutExtension(), 1000 + i);
    }
    presetBox.setText(proc.getPresetName(), juce::dontSendNotification);
}

void StratAtmosEditor::stepPreset(int delta)
{
    const int n = proc.getNumPrograms();
    proc.applyFactoryPreset(((proc.getCurrentProgram() + delta) % n + n) % n);
}

void StratAtmosEditor::savePreset()
{
    auto dir = StratAtmosProcessor::userPresetDirectory();
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Save preset", dir.getChildFile(proc.getPresetName() + ".sapreset"), "*.sapreset");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f == juce::File()) return;
                             proc.saveUserPreset(f.withFileExtension("sapreset"));
                             refreshPresetBox();
                         });
}

void StratAtmosEditor::importPreset()
{
    chooser = std::make_unique<juce::FileChooser>("Load preset", StratAtmosProcessor::userPresetDirectory(), "*.sapreset");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile()) proc.loadUserPreset(f);
                             refreshPresetBox();
                         });
}

void StratAtmosEditor::loadIR()
{
    chooser = std::make_unique<juce::FileChooser>("Load cabinet impulse response",
                                                  juce::File::getSpecialLocation(juce::File::userHomeDirectory), "*.wav;*.aif;*.aiff");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (!f.existsAsFile()) return;
                             juce::String err;
                             if (!proc.loadImpulseResponse(f, err))
                                 juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Strat Atmos", err);
                         });
}

void StratAtmosEditor::timerCallback()
{
    auto& e = proc.getEngine();
    inMeter.push(e.inputPeak());
    outMeter.push(e.outputPeak());
    glow.push(e.ampDrive());
    if (++tunerTick % 3 == 0) tuner.setReading(proc.readTuner());

    // cabinet display
    cabView.setResponse(proc.getCabinetResponse());
    const int cab = (int) std::lround(proc.value(P_CAB_TYPE));
    const bool builtIn = cab > C_Off && cab < C_User;
    juce::String cap = cab == C_User ? (proc.hasUserIR() ? proc.getUserIRName() : juce::String("no IR loaded: click Load IR")) : cab == C_Off ? juce::String("bypassed (DI)") : juce::String();
    if (cap != cabView.caption) { cabView.caption = cap; cabView.repaint(); }
    knobFor(P_CAB_MIC)->setEnabled(builtIn);
    knobFor(P_CAB_DISTANCE)->setEnabled(builtIn);

    // section enables
    const bool pedalOn = (int) std::lround(proc.value(P_PEDAL_TYPE)) != PD_Off;
    for (int pid : { P_PEDAL_DRIVE, P_PEDAL_TONE, P_PEDAL_LEVEL }) knobFor(pid)->setEnabled(pedalOn);
    knobFor(P_GATE_THRESH)->setEnabled(proc.value(P_GATE_ON) > 0.5f);
    for (int pid : { P_TREM_RATE, P_TREM_DEPTH }) knobFor(pid)->setEnabled(proc.value(P_TREM_ON) > 0.5f);
    for (int pid : { P_CHORUS_RATE, P_CHORUS_DEPTH, P_CHORUS_MIX }) knobFor(pid)->setEnabled(proc.value(P_CHORUS_ON) > 0.5f);
    const bool delayOn = proc.value(P_DELAY_ON) > 0.5f;
    for (int pid : { P_DELAY_FEEDBACK, P_DELAY_TONE, P_DELAY_MOD, P_DELAY_MIX }) knobFor(pid)->setEnabled(delayOn);
    knobFor(P_DELAY_TIME)->setEnabled(delayOn && (int) std::lround(proc.value(P_DELAY_SYNC)) == 0);
    for (int pid : { P_REVERB_DECAY, P_REVERB_SIZE, P_REVERB_PREDELAY, P_REVERB_TONE, P_REVERB_MIX }) knobFor(pid)->setEnabled(proc.value(P_REVERB_ON) > 0.5f);

    // 1.1
    const bool fuzzOn = proc.value(P_FUZZ_ON) > 0.5f, odOn = proc.value(P_OD_ON) > 0.5f, choOn = proc.value(P_PCHO_ON) > 0.5f;
    for (int pid : { P_FUZZ_SUSTAIN, P_FUZZ_TONE, P_FUZZ_VOLUME }) knobFor(pid)->setEnabled(fuzzOn);
    for (int pid : { P_OD_DRIVE, P_OD_TONE, P_OD_LEVEL }) knobFor(pid)->setEnabled(odOn);
    for (int pid : { P_PCHO_RATE, P_PCHO_DEPTH, P_PCHO_TONE }) knobFor(pid)->setEnabled(choOn);
    choiceFor(P_BOARD_ORDER)->setEnabled((int) fuzzOn + (int) odOn + (int) choOn >= 2);
    for (int pid : { P_WALL_MIX, P_WALL_DECAY, P_WALL_TONE, P_WALL_DETUNE, P_WALL_GLIDE, P_WALL_REVERSE, P_WALL_SHIMMER, P_WALL_SWELL })
        knobFor(pid)->setEnabled(proc.value(P_WALL_ON) > 0.5f);
    syncAmpBox();
}

void StratAtmosEditor::syncAmpBox()
{
    const int m = effectiveAmpModel((int) std::lround(proc.value(P_AMP_MODEL)), (int) std::lround(proc.value(P_AMP_HG)));
    if (ampBox.getSelectedId() != m + 1) ampBox.setSelectedId(m + 1, juce::dontSendNotification);
}

void StratAtmosEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::bg);
    // subtle tolex texture
    juce::Random rnd(7);
    g.setColour(juce::Colours::white.withAlpha(0.018f));
    for (int i = 0; i < 1400; ++i) g.fillRect(rnd.nextInt(kW), rnd.nextInt(kH), 1, 1);

    auto head = getLocalBounds().removeFromTop(58).reduced(16, 9);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(23.0f, juce::Font::bold)));
    g.drawText("STRAT ATMOS", head.removeFromTop(26).withWidth(260), juce::Justification::centredLeft);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText("guitar amp, pedalboard, cabinet and ambience", head.withWidth(260), juce::Justification::centredLeft);

    for (const auto& s : sections)
    {
        auto r = s.bounds.toFloat();
        g.setColour(s.stomp ? colours::stomp : colours::panel);
        g.fillRoundedRectangle(r, s.stomp ? 6.0f : 7.0f);
        g.setColour(s.stomp ? s.colour.withAlpha(0.35f) : colours::outline);
        g.drawRoundedRectangle(r.reduced(0.5f), s.stomp ? 6.0f : 7.0f, 1.0f);
        if (s.stomp) continue; // the pedal's on/off switch is its title
        g.setColour(s.colour);
        g.fillRoundedRectangle(r.getX() + 10, r.getY() + 9, 3, 14, 1.5f);
        g.setColour(colours::text);
        g.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
        g.drawText(s.title, juce::Rectangle<float>(r.getX() + 19, r.getY() + 6, r.getWidth() - 30, 20), juce::Justification::centredLeft);
    }

    // signal-flow arrows
    g.setColour(colours::dim.withAlpha(0.6f));
    for (const auto& [a, b] : arrows)
    {
        const float x = (a.getRight() + b.getX()) * 0.5f, y = (float) a.getY() + 16;
        juce::Path arrow;
        arrow.addTriangle(x - 3, y - 4, x - 3, y + 4, x + 3, y);
        g.fillPath(arrow);
    }
}

void StratAtmosEditor::resized()
{
    sections.clear();
    const int m = 8;

    // header
    auto head = getLocalBounds().removeFromTop(58).reduced(m, 9);
    head.removeFromLeft(292);
    auto outK = head.removeFromRight(56);
    knobFor(P_OUTPUT)->setBounds(outK.withTrimmedTop(-6).withTrimmedBottom(-6));
    knobFor(P_OUTPUT)->slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    head.removeFromRight(6);
    auto meters = head.removeFromRight(120);
    inMeter.setBounds(meters.removeFromTop(meters.getHeight() / 2).reduced(0, 2));
    outMeter.setBounds(meters.reduced(0, 2));
    head.removeFromRight(12);
    auto tun = head.removeFromRight(226);
    toggleFor(P_TUNER_MUTE)->setBounds(tun.removeFromRight(46).reduced(0, 6));
    tun.removeFromRight(4);
    tuner.setBounds(tun);
    head.removeFromRight(12);
    prevButton.setBounds(head.removeFromLeft(24).reduced(0, 6));
    head.removeFromLeft(3);
    auto presetArea = head;
    loadButton.setBounds(presetArea.removeFromRight(44).reduced(0, 6));
    presetArea.removeFromRight(4);
    saveButton.setBounds(presetArea.removeFromRight(44).reduced(0, 6));
    presetArea.removeFromRight(4);
    nextButton.setBounds(presetArea.removeFromRight(24).reduced(0, 6));
    presetArea.removeFromRight(3);
    presetBox.setBounds(presetArea.reduced(0, 6));

    auto body = getLocalBounds().withTrimmedTop(58).reduced(m, 0).withTrimmedBottom(m);
    auto row1 = body.removeFromTop(196);
    body.removeFromTop(m);
    auto row2 = body.removeFromTop(262);
    body.removeFromTop(m);
    auto row3 = body;
    arrows.clear();

    auto knobRow = [](juce::Rectangle<int> r, std::initializer_list<Knob*> ks)
    {
        const int w = r.getWidth() / (int) ks.size();
        for (auto* k : ks) if (k != nullptr) k->setBounds(r.removeFromLeft(w).reduced(2, 0));
    };
    auto content = [](juce::Rectangle<int> s) { return s.reduced(10, 0).withTrimmedTop(32).withTrimmedBottom(8); };

    // ---- row 1: input, drive pedal, pedalboard
    auto inS = row1.removeFromLeft(196);
    row1.removeFromLeft(m);
    auto driveS = row1.removeFromLeft(236);
    row1.removeFromLeft(m);
    auto boardS = row1;
    sections.push_back({ "INPUT", colours::pedal, inS });
    sections.push_back({ "DRIVE", colours::pedal, driveS });
    sections.push_back({ "PEDALBOARD", colours::fuzz, boardS });
    arrows.push_back({ inS, driveS });
    arrows.push_back({ driveS, boardS });
    {
        auto c = content(inS);
        auto r1 = c.removeFromTop(96);
        knobRow(r1, { knobFor(P_INPUT), knobFor(P_GATE_THRESH) });
        c.removeFromTop(10);
        toggleFor(P_GATE_ON)->setBounds(c.removeFromTop(24).withSizeKeepingCentre(80, 24));
    }
    {
        auto hdr = driveS.withHeight(32).reduced(10, 5);
        choiceFor(P_PEDAL_TYPE)->setBounds(hdr.removeFromRight(124));
        auto c = content(driveS);
        c.removeFromTop(18);
        knobRow(c.removeFromTop(96), { knobFor(P_PEDAL_DRIVE), knobFor(P_PEDAL_TONE), knobFor(P_PEDAL_LEVEL) });
    }
    {
        auto hdr = boardS.withHeight(32).reduced(10, 5);
        choiceFor(P_BOARD_ORDER)->setBounds(hdr.removeFromRight(170));
        auto c = boardS.reduced(10, 0).withTrimmedTop(34).withTrimmedBottom(10);
        const int gap = 10, w = (c.getWidth() - 2 * gap) / 3;
        struct Stomp { int onP, modelP, k1, k2, k3; juce::Colour col; };
        const Stomp stomps[] = { { P_FUZZ_ON, P_FUZZ_MODEL, P_FUZZ_SUSTAIN, P_FUZZ_TONE, P_FUZZ_VOLUME, colours::fuzz },
                                 { P_OD_ON, P_OD_MODEL, P_OD_DRIVE, P_OD_TONE, P_OD_LEVEL, colours::od },
                                 { P_PCHO_ON, P_PCHO_MODEL, P_PCHO_RATE, P_PCHO_DEPTH, P_PCHO_TONE, colours::stompChorus } };
        for (int i = 0; i < 3; ++i)
        {
            auto box = c.removeFromLeft(w);
            if (i < 2) c.removeFromLeft(gap);
            sections.push_back({ "", stomps[i].col, box, true });
            auto in = box.reduced(8, 7);
            auto top = in.removeFromTop(24);
            toggleFor(stomps[i].onP)->setBounds(top.removeFromLeft(96));
            top.removeFromLeft(8);
            choiceFor(stomps[i].modelP)->setBounds(top);
            in.removeFromTop(8);
            knobRow(in.removeFromTop(96), { knobFor(stomps[i].k1), knobFor(stomps[i].k2), knobFor(stomps[i].k3) });
        }
    }

    // ---- row 2: amp, cabinet
    auto ampS = row2.removeFromLeft(700);
    row2.removeFromLeft(m);
    auto cabS = row2;
    sections.push_back({ "AMP", colours::amp, ampS });
    sections.push_back({ "CABINET", colours::cab, cabS });
    arrows.push_back({ ampS, cabS });
    {
        auto hdr = ampS.withHeight(32).reduced(10, 5);
        toggleFor(P_AMP_BRIGHT)->setBounds(hdr.removeFromRight(70));
        hdr.removeFromRight(8);
        ampBox.setBounds(hdr.removeFromRight(170));
        auto c = content(ampS);
        knobRow(c.removeFromTop(108), { knobFor(P_AMP_GAIN), knobFor(P_AMP_BASS), knobFor(P_AMP_MID), knobFor(P_AMP_TREBLE), knobFor(P_AMP_PRESENCE) });
        c.removeFromTop(6);
        auto r2 = c.removeFromTop(104);
        glow.setBounds(r2.removeFromRight(r2.getWidth() / 5).reduced(16, 6));
        knobRow(r2, { knobFor(P_AMP_MASTER), knobFor(P_AMP_SAG), knobFor(P_AMP_DEPTH), knobFor(P_AMP_TIGHT) });
    }
    {
        auto hdr = cabS.withHeight(32).reduced(10, 5);
        loadIRButton.setBounds(hdr.removeFromRight(84));
        hdr.removeFromRight(8);
        choiceFor(P_CAB_TYPE)->setBounds(hdr.removeFromRight(190));
        auto c = content(cabS);
        cabView.setBounds(c.removeFromTop(108));
        c.removeFromTop(8);
        knobRow(c.removeFromTop(100), { knobFor(P_CAB_MIC), knobFor(P_CAB_DISTANCE), knobFor(P_CAB_LOWCUT), knobFor(P_CAB_HIGHCUT) });
    }

    // ---- row 3: tremolo, chorus, delay, wall, reverb (in signal order)
    auto tremS = row3.removeFromLeft(130);
    row3.removeFromLeft(m);
    auto chorusS = row3.removeFromLeft(204);
    row3.removeFromLeft(m);
    auto delayS = row3.removeFromLeft(296);
    row3.removeFromLeft(m);
    auto wallS = row3.removeFromLeft(368);
    row3.removeFromLeft(m);
    auto verbS = row3;
    sections.push_back({ "", colours::fx, tremS });
    sections.push_back({ "", colours::fx, chorusS });
    sections.push_back({ "", colours::verb, delayS });
    sections.push_back({ "", colours::wall, wallS });
    sections.push_back({ "", colours::verb, verbS });
    auto headerToggle = [](juce::Rectangle<int> s, Toggle* t) { t->setBounds(s.getX() + 18, s.getY() + 6, 92, 22); };
    headerToggle(tremS, toggleFor(P_TREM_ON));
    headerToggle(chorusS, toggleFor(P_CHORUS_ON));
    headerToggle(delayS, toggleFor(P_DELAY_ON));
    headerToggle(wallS, toggleFor(P_WALL_ON));
    headerToggle(verbS, toggleFor(P_REVERB_ON));

    const int kh = 92;
    {
        auto c = content(tremS);
        knobFor(P_TREM_RATE)->setBounds(c.removeFromTop(kh).reduced(14, 0));
        c.removeFromTop(4);
        knobFor(P_TREM_DEPTH)->setBounds(c.removeFromTop(kh).reduced(14, 0));
    }
    {
        auto c = content(chorusS);
        knobRow(c.removeFromTop(kh), { knobFor(P_CHORUS_RATE), knobFor(P_CHORUS_DEPTH) });
        c.removeFromTop(4);
        auto r2 = c.removeFromTop(kh);
        knobFor(P_CHORUS_MIX)->setBounds(r2.withSizeKeepingCentre(r2.getWidth() / 2, kh).reduced(2, 0));
    }
    {
        auto hdr = delayS.withHeight(32).reduced(10, 5);
        toggleFor(P_DELAY_PINGPONG)->setBounds(hdr.removeFromRight(84));
        hdr.removeFromRight(6);
        choiceFor(P_DELAY_SYNC)->setBounds(hdr.removeFromRight(72));
        toggleFor(P_DELAY_ON)->setBounds(delayS.getX() + 18, delayS.getY() + 6, 76, 22);
        auto c = content(delayS);
        knobRow(c.removeFromTop(kh), { knobFor(P_DELAY_TIME), knobFor(P_DELAY_FEEDBACK), knobFor(P_DELAY_MIX) });
        c.removeFromTop(4);
        auto r2 = c.removeFromTop(kh);
        knobRow(r2.withTrimmedLeft(r2.getWidth() / 6).withTrimmedRight(r2.getWidth() / 6), { knobFor(P_DELAY_TONE), knobFor(P_DELAY_MOD) });
    }
    {
        auto c = content(wallS);
        knobRow(c.removeFromTop(kh), { knobFor(P_WALL_MIX), knobFor(P_WALL_DECAY), knobFor(P_WALL_TONE), knobFor(P_WALL_SWELL) });
        c.removeFromTop(4);
        knobRow(c.removeFromTop(kh), { knobFor(P_WALL_DETUNE), knobFor(P_WALL_GLIDE), knobFor(P_WALL_REVERSE), knobFor(P_WALL_SHIMMER) });
    }
    {
        auto c = content(verbS);
        knobRow(c.removeFromTop(kh), { knobFor(P_REVERB_DECAY), knobFor(P_REVERB_SIZE), knobFor(P_REVERB_MIX) });
        c.removeFromTop(4);
        auto r2 = c.removeFromTop(kh);
        knobRow(r2.withTrimmedLeft(r2.getWidth() / 6).withTrimmedRight(r2.getWidth() / 6), { knobFor(P_REVERB_PREDELAY), knobFor(P_REVERB_TONE) });
    }
}
} // namespace sa::ui
