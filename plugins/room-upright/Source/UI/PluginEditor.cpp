#include "UI/PluginEditor.h"

namespace ru::ui
{
namespace
{
const char* modelDescription(int m)
{
    switch (m)
    {
        case M_Upright: return "Modelled upright: wound bass strings, two-string unisons, hammer felt and a boxy wooden body.";
        case M_Felt: return "Felt between hammer and strings: soft, close and full of mechanical noise.";
        case M_Tine: return "Tine electric piano: struck tines, bell attack and a pickup that barks when you dig in.";
        case M_Reed: return "Reed electric piano: bright, nasal reeds that bite and break up when played hard.";
        case M_Clavi: return "Clavi: tangent-struck strings through a pickup, with the key-off thwack.";
        case M_Samples: return "Your own recorded instrument: load a folder of samples named by note and velocity.";
        default: return "";
    }
}
const char* modelShort(int m)
{
    static const char* n[] = { "UPRIGHT", "FELT", "TINE EP", "REED EP", "CLAVI", "SAMPLES" };
    return m >= 0 && m < kNumModels ? n[m] : "";
}
const char* hammerLabel(int m)
{
    switch (m)
    {
        case M_Tine: return "Bark";
        case M_Reed: return "Bite";
        case M_Clavi: return "Pickup";
        default: return "Hammer";
    }
}
} // namespace

//==============================================================================
Knob::Knob(RoomUprightProcessor& p, int paramIndex, const juce::String& label, const juce::String& tip)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 15);
    slider.setTooltip(tip);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(slider);
    name.setText(label, juce::dontSendNotification);
    name.setJustificationType(juce::Justification::centred);
    name.setFont(juce::Font(juce::FontOptions(12.0f)));
    name.setColour(juce::Label::textColourId, Colours::text);
    name.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(name);
    att = std::make_unique<SliderAtt>(p.apvts, paramDefs()[(size_t) paramIndex].id, slider);
    // double-click resets to the default, like the other OlAudio instruments
    if (auto* prm = p.param(paramIndex))
        slider.setDoubleClickReturnValue(true, prm->convertFrom0to1(prm->getDefaultValue()));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    name.setBounds(r.removeFromTop(16));
    const int size = juce::jmin(r.getWidth(), r.getHeight() - 18, 62);
    slider.setBounds(r.withHeight(juce::jmin(r.getHeight(), size + 18)));
}

ChoiceBox::ChoiceBox(RoomUprightProcessor& p, int paramIndex, const juce::String& label)
{
    const auto& d = paramDefs()[(size_t) paramIndex];
    for (size_t i = 0; i < d.choices.size(); ++i) box.addItem(d.choices[i], (int) i + 1);
    addAndMakeVisible(box);
    name.setText(label, juce::dontSendNotification);
    name.setJustificationType(juce::Justification::centred);
    name.setFont(juce::Font(juce::FontOptions(12.0f)));
    addAndMakeVisible(name);
    att = std::make_unique<ComboAtt>(p.apvts, d.id, box);
}

void ChoiceBox::resized()
{
    auto r = getLocalBounds();
    name.setBounds(r.removeFromTop(16));
    box.setBounds(r.withSizeKeepingCentre(juce::jmin(r.getWidth() - 4, 86), 24));
}

//==============================================================================
void Section::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    g.setColour(Colours::panel);
    g.fillRoundedRectangle(r, 8.0f);
    g.setColour(Colours::panelEdge);
    g.drawRoundedRectangle(r, 8.0f, 1.0f);
    g.setColour(Colours::accent);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText(title, r.removeFromTop(22).reduced(12, 0), juce::Justification::centredLeft);
}

void NamePlate::update()
{
    const int m = (int) proc.value(P_MODEL);
    const int v = proc.getActiveVoices();
    const bool s = proc.isSustainDown();
    const float l = proc.getOutputLevel();
    if (m != model || v != voices || s != sustain || std::abs(l - level) > 0.005f)
    {
        model = m; voices = v; sustain = s; level = l;
        repaint();
    }
}

void NamePlate::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    juce::ColourGradient grad(Colours::wood.brighter(0.15f), r.getX(), r.getY(), Colours::wood.darker(0.5f), r.getX(), r.getBottom(), false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(r, 10.0f);
    // wood grain
    juce::Random rnd(7);
    for (int i = 0; i < 28; ++i)
    {
        const float y = r.getY() + rnd.nextFloat() * r.getHeight();
        juce::Path p;
        p.startNewSubPath(r.getX(), y);
        for (float x = r.getX(); x <= r.getRight(); x += 40)
            p.lineTo(x, y + std::sin(x * 0.01f + (float) i) * 3.0f);
        g.setColour(juce::Colours::black.withAlpha(0.06f + 0.05f * rnd.nextFloat()));
        g.strokePath(p, juce::PathStrokeType(1.0f));
    }
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.drawRoundedRectangle(r, 10.0f, 1.5f);

    // brass name plate
    auto plateR = r.withSizeKeepingCentre(juce::jmin(420.0f, r.getWidth() - 220), 64.0f).translated(0, -26);
    juce::ColourGradient brass(juce::Colour(0xffe9c987), plateR.getX(), plateR.getY(), juce::Colour(0xff9c7536), plateR.getX(), plateR.getBottom(), false);
    g.setGradientFill(brass);
    g.fillRoundedRectangle(plateR, 6.0f);
    g.setColour(juce::Colour(0xff5e4320));
    g.drawRoundedRectangle(plateR.reduced(3), 4.0f, 1.0f);
    const int m = juce::jlimit(0, kNumModels - 1, model < 0 ? 0 : model);
    g.setColour(juce::Colour(0xff2b1d0e));
    g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(), 30.0f, juce::Font::bold)));
    g.drawText(modelNames()[(size_t) m], plateR, juce::Justification::centred);

    g.setColour(Colours::ivory.withAlpha(0.85f));
    g.setFont(juce::Font(juce::FontOptions(13.0f)));
    g.drawFittedText(modelDescription(m), r.withTrimmedTop(plateR.getBottom() - r.getY() + 6).withHeight(36).reduced(30, 0).toNearestInt(),
                     juce::Justification::centredTop, 2);

    // left: pedal lamp; right: voices and level
    auto left = r.withWidth(110).reduced(14, 0);
    g.setColour(sustain ? Colours::accent : Colours::panelEdge);
    g.fillEllipse(left.getCentreX() - 7, r.getCentreY() - 22, 14, 14);
    g.setColour(Colours::ivory.withAlpha(0.8f));
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText("SUSTAIN", left.withY(r.getCentreY() - 4).withHeight(16), juce::Justification::centred);

    auto right = r.withTrimmedLeft(r.getWidth() - 110).reduced(14, 0);
    g.drawText(juce::String(juce::jmax(0, voices)) + " VOICES", right.withY(r.getCentreY() - 4).withHeight(16), juce::Justification::centred);
    auto meter = juce::Rectangle<float>(right.getCentreX() - 40, r.getCentreY() - 20, 80, 8);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(meter, 3);
    const float db = juce::Decibels::gainToDecibels(level, -60.0f);
    const float frac = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);
    g.setColour(db > -1.0f ? juce::Colour(0xffe05a4a) : Colours::accent);
    g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * frac), 3);
}

//==============================================================================
RoomUprightEditor::RoomUprightEditor(RoomUprightProcessor& p)
    : AudioProcessorEditor(p), proc(p), plate(p),
      keyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel(&lnf);

    addAndMakeVisible(presetBox);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        if (id <= proc.getNumPrograms()) proc.applyFactoryPreset(id - 1);
        else
        {
            const int u = id - 1000;
            if (u >= 0 && u < userFiles.size()) proc.loadUserPreset(userFiles[u]);
        }
    };
    for (auto* b : { &prevButton, &nextButton, &saveButton, &loadButton }) addAndMakeVisible(*b);
    prevButton.onClick = [this] { stepPreset(-1); };
    nextButton.onClick = [this] { stepPreset(1); };
    saveButton.onClick = [this] { savePreset(); };
    loadButton.onClick = [this] { importPreset(); };
    saveButton.setTooltip("Save the current sound as a user preset");
    loadButton.setTooltip("Load a user preset file");

    for (int m = 0; m < kNumModels; ++m)
    {
        auto& b = modelButtons[(size_t) m];
        b.setButtonText(modelShort(m));
        b.setClickingTogglesState(false);
        b.setTooltip(modelDescription(m));
        b.onClick = [this, m]
        {
            if (auto* prm = proc.param(P_MODEL))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost(prm->convertTo0to1((float) m));
                prm->endChangeGesture();
            }
        };
        addAndMakeVisible(b);
    }

    addAndMakeVisible(plate); // behind the sample controls that sit on it
    addAndMakeVisible(folderButton);
    addAndMakeVisible(clearButton);
    folderButton.onClick = [this] { chooseSampleFolder(); };
    clearButton.onClick = [this] { proc.clearSamples(); };
    folderButton.setTooltip("Pick a folder of WAV, AIFF or FLAC files named like C4_v1.wav, F#2_mf.wav or rel_A3.wav");
    sampleStatus.setFont(juce::Font(juce::FontOptions(12.0f)));
    sampleStatus.setColour(juce::Label::textColourId, Colours::textDim);
    addAndMakeVisible(sampleStatus);

    for (auto* s : { &hammerSec, &mechSec, &micSec, &elecSec }) addAndMakeVisible(*s);

    auto mk = [this](std::unique_ptr<Knob>& k, juce::Component& parent, int idx, const char* label, const char* tip)
    {
        k = std::make_unique<Knob>(proc, idx, label, tip);
        parent.addAndMakeVisible(*k);
    };
    mk(hammer, hammerSec, P_HAMMER, "Hammer", "Piano: hammer hardness. Tine: pickup bark. Reed: bite. Clavi: pickup position");
    mk(felt, hammerSec, P_FELT, "Felt", "Felt strip between hammers and strings: darker, softer, noisier");
    mk(dynamics, hammerSec, P_DYNAMICS, "Dynamics", "Loudness range between soft and hard playing");
    mk(velcurve, hammerSec, P_VELCURVE, "Vel Curve", "Positive: louder at light touch. Negative: needs harder playing");
    mk(decay, hammerSec, P_DECAY, "Sustain", "How long notes ring with the key held");
    mk(release, hammerSec, P_RELEASE, "Release", "How quickly the dampers stop a note after key up");
    mk(mechanics, mechSec, P_MECHANICS, "Mechanics", "Hammer thumps, key and damper noise");
    mk(pedalnoise, mechSec, P_PEDALNOISE, "Pedal Noise", "Sustain pedal sound when pressed and released");
    mk(resonance, mechSec, P_RESONANCE, "Resonance", "Open strings ringing in sympathy when the sustain pedal is down");
    mk(detune, mechSec, P_DETUNE, "Unison", "Detuning between the strings of one note: more is an older, honky piano");
    mk(stretch, mechSec, P_STRETCH, "Stretch", "Stretch tuning: bass slightly flat, treble slightly sharp, like a tuned piano");
    mk(tune, mechSec, P_TUNE, "Tune", "Master tuning in cents");
    mk(mic, micSec, P_MIC, "Mic Blend", "Close mics (left) to room mics (right)");
    mk(roomsize, micSec, P_ROOMSIZE, "Room Size", "Size of the room around the instrument");
    mk(width, micSec, P_WIDTH, "Width", "Stereo width");
    mk(tone, micSec, P_TONE, "Tone", "Darker to brighter");
    mk(level, micSec, P_LEVEL, "Level", "Output level");
    mk(drive, elecSec, P_DRIVE, "Drive", "Amp drive: warm break-up, best on the electric pianos");
    mk(tremrate, elecSec, P_TREMRATE, "Trem Rate", "Tremolo or autopan speed");
    mk(tremdepth, elecSec, P_TREMDEPTH, "Trem Depth", "Tremolo or autopan amount");
    mk(phaser, elecSec, P_PHASER, "Phaser", "Slow four-stage phaser");
    tremmode = std::make_unique<ChoiceBox>(proc, P_TREMMODE, "Trem Mode");
    poly = std::make_unique<ChoiceBox>(proc, P_POLY, "Voices");
    elecSec.addAndMakeVisible(*tremmode);
    micSec.addAndMakeVisible(*poly);

    keyboard.setAvailableRange(21, 108);
    keyboard.setLowestVisibleKey(21);
    keyboard.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, Colours::accent.withAlpha(0.8f));
    keyboard.setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, Colours::accent.withAlpha(0.3f));
    keyboard.setColour(juce::MidiKeyboardComponent::whiteNoteColourId, Colours::ivory);
    keyboard.setColour(juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour(0xff17110e));
    keyboard.setColour(juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour(0xff8a7c66));
    keyboard.setColour(juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha(0.3f));
    keyboard.setOctaveForMiddleC(3); // Ableton's naming: C3 = MIDI 60
    addAndMakeVisible(keyboard);

    proc.addChangeListener(this);
    refreshPresetBox();
    setSize(1000, 680);
    updateForModel();
    startTimerHz(20);
}

RoomUprightEditor::~RoomUprightEditor()
{
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void RoomUprightEditor::paint(juce::Graphics& g)
{
    g.fillAll(Colours::bg);
    auto top = getLocalBounds().removeFromTop(52);
    g.setColour(Colours::panel.darker(0.2f));
    g.fillRect(top);
    g.setColour(Colours::panelEdge);
    g.drawHorizontalLine(52, 0, (float) getWidth());
    g.setColour(Colours::ivory);
    g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(), 24.0f, juce::Font::bold)));
    g.drawText("Room Upright", top.withTrimmedLeft(18).withWidth(220), juce::Justification::centredLeft);
    g.setColour(Colours::textDim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText("OLAUDIO  KEYS", top.withTrimmedLeft(190).withWidth(110), juce::Justification::centredLeft);
}

void RoomUprightEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop(52).reduced(12, 12);
    loadButton.setBounds(top.removeFromRight(56));
    top.removeFromRight(6);
    saveButton.setBounds(top.removeFromRight(56));
    top.removeFromRight(10);
    nextButton.setBounds(top.removeFromRight(28));
    top.removeFromRight(4);
    auto presetArea = top.removeFromRight(260);
    presetBox.setBounds(presetArea);
    top.removeFromRight(4);
    prevButton.setBounds(top.removeFromRight(28));

    r.reduce(12, 8);
    auto tabs = r.removeFromTop(32);
    const int tw = (tabs.getWidth() - 5 * 6) / kNumModels;
    for (int m = 0; m < kNumModels; ++m)
    {
        modelButtons[(size_t) m].setBounds(tabs.removeFromLeft(tw));
        tabs.removeFromLeft(6);
    }
    r.removeFromTop(8);
    auto plateArea = r.removeFromTop(172);
    plate.setBounds(plateArea);
    // sample controls sit on the plate's lower edge
    auto sampleRow = plateArea.reduced(130, 10).removeFromBottom(26);
    folderButton.setBounds(sampleRow.removeFromLeft(170));
    sampleRow.removeFromLeft(6);
    clearButton.setBounds(sampleRow.removeFromLeft(60));
    sampleRow.removeFromLeft(10);
    sampleStatus.setBounds(sampleRow);

    r.removeFromTop(8);
    auto keys = r.removeFromBottom(96);
    keyboard.setBounds(keys);
    keyboard.setKeyWidth((float) keys.getWidth() / 52.0f);
    r.removeFromBottom(8);

    const int gap = 8;
    const int sw = (r.getWidth() - 3 * gap) / 4;
    Section* secs[] = { &hammerSec, &mechSec, &micSec, &elecSec };
    for (int i = 0; i < 4; ++i)
    {
        secs[i]->setBounds(r.removeFromLeft(sw));
        r.removeFromLeft(gap);
    }

    auto layout = [](Section& s, std::initializer_list<juce::Component*> items)
    {
        auto a = s.getLocalBounds().reduced(6, 4).withTrimmedTop(20);
        const int rowH = a.getHeight() / 2;
        const int colW = a.getWidth() / 3;
        int i = 0;
        for (auto* c : items)
        {
            if (c != nullptr) c->setBounds(a.getX() + (i % 3) * colW, a.getY() + (i / 3) * rowH, colW, rowH);
            ++i;
        }
    };
    layout(hammerSec, { hammer.get(), felt.get(), dynamics.get(), velcurve.get(), decay.get(), release.get() });
    layout(mechSec, { mechanics.get(), pedalnoise.get(), resonance.get(), detune.get(), stretch.get(), tune.get() });
    layout(micSec, { mic.get(), roomsize.get(), width.get(), tone.get(), level.get(), poly.get() });
    layout(elecSec, { drive.get(), tremrate.get(), tremdepth.get(), tremmode.get(), phaser.get(), nullptr });
}

void RoomUprightEditor::updateForModel()
{
    const int m = (int) proc.value(P_MODEL);
    for (int i = 0; i < kNumModels; ++i) modelButtons[(size_t) i].setToggleState(i == m, juce::dontSendNotification);
    hammer->setLabel(hammerLabel(m));
    const bool piano = m == M_Upright || m == M_Felt || m == M_Samples;
    felt->slider.setEnabled(piano);
    felt->name.setAlpha(piano ? 1.0f : 0.4f);
    hammer->slider.setEnabled(m != M_Samples);
    hammer->name.setAlpha(m != M_Samples ? 1.0f : 0.4f);
    detune->slider.setEnabled(m == M_Upright || m == M_Felt);
    detune->name.setAlpha(m == M_Upright || m == M_Felt ? 1.0f : 0.4f);
    const bool samples = m == M_Samples;
    folderButton.setVisible(samples);
    clearButton.setVisible(samples);
    sampleStatus.setVisible(samples);
    shownModel = m;
}

void RoomUprightEditor::timerCallback()
{
    if ((int) proc.value(P_MODEL) != shownModel) updateForModel();
    plate.update();
    if (sampleStatus.isVisible())
    {
        const auto s = proc.getSampleLoader().getStatus();
        if (sampleStatus.getText() != s) sampleStatus.setText(s, juce::dontSendNotification);
    }
}

void RoomUprightEditor::refreshPresetBox()
{
    presetBox.clear(juce::dontSendNotification);
    const auto& ps = factoryPresets();
    juce::String lastCat;
    for (int i = 0; i < (int) ps.size(); ++i)
    {
        const juce::String cat = ps[(size_t) i].category;
        if (cat != lastCat) { presetBox.addSectionHeading(cat); lastCat = cat; }
        presetBox.addItem(ps[(size_t) i].name, i + 1);
    }
    userFiles = proc.userPresetFiles();
    if (!userFiles.isEmpty())
    {
        presetBox.addSectionHeading("User");
        for (int i = 0; i < userFiles.size(); ++i) presetBox.addItem(userFiles[i].getFileNameWithoutExtension(), 1000 + i);
    }
    const auto name = proc.getPresetName();
    int found = 0;
    for (int i = 0; i < presetBox.getNumItems(); ++i)
        if (presetBox.getItemText(i) == name) { found = presetBox.getItemId(i); break; }
    if (found > 0) presetBox.setSelectedId(found, juce::dontSendNotification);
    else presetBox.setText(name, juce::dontSendNotification);
    updateForModel();
}

void RoomUprightEditor::stepPreset(int delta)
{
    const int n = proc.getNumPrograms();
    proc.applyFactoryPreset(((proc.getCurrentProgram() + delta) % n + n) % n);
}

void RoomUprightEditor::savePreset()
{
    const auto dir = RoomUprightProcessor::userPresetDirectory();
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Save preset", dir.getChildFile(proc.getPresetName() + ".rupreset"), "*.rupreset");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f == juce::File()) return;
                             proc.saveUserPreset(f.withFileExtension(".rupreset"));
                             refreshPresetBox();
                         });
}

void RoomUprightEditor::importPreset()
{
    chooser = std::make_unique<juce::FileChooser>("Load preset", RoomUprightProcessor::userPresetDirectory(), "*.rupreset");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile()) proc.loadUserPreset(f);
                         });
}

void RoomUprightEditor::chooseSampleFolder()
{
    auto start = proc.getSampleLoader().getFolder();
    if (start == juce::File()) start = juce::File::getSpecialLocation(juce::File::userMusicDirectory);
    chooser = std::make_unique<juce::FileChooser>("Choose a folder of samples", start);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f.isDirectory()) proc.loadSampleFolder(f);
                         });
}
} // namespace ru::ui
