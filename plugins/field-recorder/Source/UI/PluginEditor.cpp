#include "PluginEditor.h"

using namespace fr;

static const juce::Colour bgTop (0xff10161c), bgBot (0xff1b232b), ink (0xffe8eef2), dim (0xff8a99a5);
static const juce::Colour cRain (0xff6ec6ff), cStreet (0xffffb561), cRoom (0xffb4e07c), cCrowd (0xffff8fb1), cMaster (0xffd9e2e8);

void FrLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (3.f, r * 0.13f);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.1f));
    g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.2f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff35424d), cx, cy - ir, juce::Colour (0xff161d23), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (ink); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (col.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void FrLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.f);
    g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (r, 5.f);
    g.setColour (b.findColour (juce::ComboBox::outlineColourId)); g.drawRoundedRectangle (r, 5.f, 1.f);
    juce::Path arrow; arrow.addTriangle ((float) w - 16.f, (float) h * 0.4f, (float) w - 8.f, (float) h * 0.4f, (float) w - 12.f, (float) h * 0.62f);
    g.setColour (dim); g.fillPath (arrow);
}

FieldRecorderEditor::FieldRecorderEditor (FieldRecorderProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    const struct { int idx; const char* title; const char* tip; } defs[] = {
        { p_rain, "LEVEL", "Level of the rain bed." },
        { p_rainIntensity, "INTENSITY", "From a few drops to a downpour." },
        { p_rainDistance, "DISTANCE", "Moves the rain away: darker and quieter." },
        { p_thunder, "THUNDER", "How often distant thunder rolls through." },
        { p_street, "LEVEL", "Level of the street bed." },
        { p_trafficDensity, "TRAFFIC", "Number of cars passing, with tyre noise, engine and doppler." },
        { p_trafficDistance, "DISTANCE", "Street heard from further away." },
        { p_horns, "HORNS", "How often a car horn sounds." },
        { p_room, "LEVEL", "Level of the room tone." },
        { p_hum, "HUM", "Mains hum and its harmonics (fridge, lights, transformers)." },
        { p_aircon, "AIR CON", "Breathing air-conditioning or ventilation noise." },
        { p_creaks, "CREAKS", "Random creaks and ticks from the building." },
        { p_crowd, "LEVEL", "Level of the crowd." },
        { p_crowdDensity, "SIZE", "How many people are talking, from a few to a packed room." },
        { p_crowdDistance, "DISTANCE", "Crowd heard from further away." },
        { p_crowdPitch, "VOICES", "Low voices to high voices (children)." },
        { p_crowdSwell, "SWELL", "Slow swells in crowd volume, like a cheer rolling through." },
        { p_movement, "MOVEMENT", "Slow gusts in the overall level so the bed never sits still." },
        { p_space, "SPACE", "Adds a room around the whole bed." },
        { p_muffle, "MUFFLE", "Hear the outdoor layers through a wall or window. Room tone stays inside." },
        { p_tone, "TONE", "Tilts the balance between low and high frequencies." },
        { p_width, "WIDTH", "Stereo width." },
        { p_lowcut, "LOW CUT", "High-pass filter." },
        { p_highcut, "HIGH CUT", "Low-pass filter." },
        { p_seed, "SEED", "Each seed is a different, repeatable take of the random events." },
        { p_output, "OUTPUT", "Output gain in dB." },
    };
    for (auto& d : defs) addKnob (d.idx, d.title, d.tip);
    addChoice (p_rainSurface); addChoice (p_humFreq);

    panels = { { "RAIN", cRain, 0, {}, { p_rain, p_rainIntensity, p_rainDistance, p_thunder }, p_rainSurface },
               { "STREET", cStreet, 1, {}, { p_street, p_trafficDensity, p_trafficDistance, p_horns }, -1 },
               { "ROOM TONE", cRoom, 2, {}, { p_room, p_hum, p_aircon, p_creaks }, p_humFreq },
               { "CROWD", cCrowd, 3, {}, { p_crowd, p_crowdDensity, p_crowdDistance, p_crowdPitch, p_crowdSwell }, -1 } };

    for (auto& pn : panels) for (int idx : pn.knobs) knobs[idx].s.setColour (juce::Slider::rotarySliderFillColourId, pn.colour);
    for (int idx : { p_movement, p_space, p_muffle, p_tone, p_width, p_lowcut, p_highcut, p_seed, p_output })
        knobs[idx].s.setColour (juce::Slider::rotarySliderFillColourId, cMaster);

    presetButton.setTooltip ("Choose a preset");
    presetButton.onClick = [this] { showPresetMenu(); };
    prevButton.onClick = [this] { stepPreset (-1); };
    nextButton.onClick = [this] { stepPreset (1); };
    saveButton.onClick = [this] { askSavePreset(); };
    diceButton.setTooltip ("Pick a new random seed: same scene, a different take");
    diceButton.onClick = [this]
    {
        if (auto* q = proc.apvts.getParameter ("seed"))
            q->setValueNotifyingHost (q->convertTo0to1 ((float) (1 + juce::Random::getSystemRandom().nextInt (9999))));
    };
    for (auto* b : { &presetButton, &prevButton, &nextButton, &saveButton, &diceButton }) addAndMakeVisible (b);
    updatePresetLabel();

    setResizable (true, true);
    setResizeLimits (760, 520, 1520, 1040);
    getConstrainer()->setFixedAspectRatio (940.0 / 640.0);
    setSize (940, 640);
    startTimerHz (30);
}

FieldRecorderEditor::~FieldRecorderEditor() { setLookAndFeel (nullptr); }

void FieldRecorderEditor::addKnob (int idx, const juce::String& title, const juce::String& tip)
{
    auto& k = knobs[idx];
    hasKnob[idx] = true;
    const juce::String id (paramTable()[idx].id);
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.s.setTooltip (tip);
    if (auto* par = proc.apvts.getParameter (id))
    {
        k.s.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
        k.s.onValueChange = [&k, par] { k.value.setText (par->getCurrentValueAsText(), juce::dontSendNotification); };
    }
    k.name.setText (title, juce::dontSendNotification); k.name.setJustificationType (juce::Justification::centred);
    k.name.setColour (juce::Label::textColourId, dim);
    k.value.setJustificationType (juce::Justification::centred); k.value.setColour (juce::Label::textColourId, ink);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    if (auto* par = proc.apvts.getParameter (id)) k.value.setText (par->getCurrentValueAsText(), juce::dontSendNotification);
}

void FieldRecorderEditor::addChoice (int idx)
{
    Choice& c = idx == p_rainSurface ? surface : humFreq;
    const juce::String id (paramTable()[idx].id);
    c.box.addItemList (juce::StringArray::fromTokens (paramTable()[idx].choices, "|", ""), 1);
    c.box.setTooltip (idx == p_rainSurface ? "What the rain is falling on" : "Mains frequency of your region");
    addAndMakeVisible (c.box);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
}

void FieldRecorderEditor::updatePresetLabel() { presetButton.setButtonText (proc.currentPresetName); }

void FieldRecorderEditor::showPresetMenu()
{
    juce::PopupMenu m;
    auto& all = fr::getFactoryPresets();
    juce::StringArray cats;
    for (auto& p : all) cats.addIfNotAlreadyThere (p.category);
    for (auto& c : cats)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) all.size(); ++i)
            if (c == all[(size_t) i].category) sub.addItem (1000 + i, all[(size_t) i].name, true, proc.currentPresetName == all[(size_t) i].name);
        m.addSubMenu (c, sub);
    }
    userList = proc.listUserPresets();
    if (userList.size() > 0)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < userList.size(); ++i) sub.addItem (5000 + i, userList[i]);
        m.addSeparator(); m.addSubMenu ("User", sub);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton), [this] (int r)
    {
        if (r >= 5000) { if (proc.loadUserPreset (userList[r - 5000])) updatePresetLabel(); }
        else if (r >= 1000) { proc.applyFactory (r - 1000); updatePresetLabel(); }
    });
}

void FieldRecorderEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory (((proc.currentPreset + d) % n + n) % n);
    updatePresetLabel();
}

void FieldRecorderEditor::askSavePreset()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your preset", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.currentPresetName);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
    {
        if (r == 1 && proc.saveUserPreset (w->getTextEditorContents ("name"))) updatePresetLabel();
    }), true);
}

void FieldRecorderEditor::timerCallback()
{
    for (int i = 0; i < 4; ++i)
    {
        const float db = juce::Decibels::gainToDecibels (proc.getEngine().layerLevel[i].load(), -80.f);
        const float t = juce::jlimit (0.f, 1.f, (db + 50.f) / 40.f);
        meters[i] += (t - meters[i]) * 0.5f;
    }
    master = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (proc.getEngine().masterLevel.load(), -80.f) + 40.f) / 40.f);
    updatePresetLabel();
    repaint();
}

void FieldRecorderEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bgTop, 0, 0, bgBot, 0, (float) getHeight(), false));
    g.fillAll();
    g.setColour (ink); g.setFont (juce::FontOptions (22.f, juce::Font::bold));
    const float u = (float) getWidth() / 940.f;
    g.drawText ("FIELD RECORDER", juce::Rectangle<int> ((int) (24 * u), (int) (14 * u), (int) (300 * u), (int) (32 * u)), juce::Justification::centredLeft);
    g.setColour (dim); g.setFont (juce::FontOptions (11.f * u));
    g.drawText ("rain  /  street  /  room tone  /  crowd", juce::Rectangle<int> ((int) (24 * u), (int) (42 * u), (int) (300 * u), (int) (16 * u)), juce::Justification::centredLeft);

    for (size_t i = 0; i < panels.size(); ++i)
    {
        auto& p = panels[i];
        auto a = p.area.toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.045f)); g.fillRoundedRectangle (a, 10.f * u);
        g.setColour (p.colour.withAlpha (0.55f)); g.drawRoundedRectangle (a, 10.f * u, 1.f);
        g.setColour (p.colour); g.setFont (juce::FontOptions (13.f * u, juce::Font::bold));
        g.drawText (p.title, juce::Rectangle<int> (p.area.getX() + (int) (14 * u), p.area.getY() + (int) (8 * u), (int) (150 * u), (int) (20 * u)), juce::Justification::centredLeft);
        // activity meter along the bottom of the panel
        auto m = juce::Rectangle<float> (a.getX() + 14 * u, a.getBottom() - 16 * u, a.getWidth() - 28 * u, 5.f * u);
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (m, 2.5f * u);
        g.setColour (p.colour); g.fillRoundedRectangle (m.withWidth (m.getWidth() * meters[p.levelIdx]), 2.5f * u);
    }
    g.setColour (juce::Colours::white.withAlpha (0.045f)); g.fillRoundedRectangle (masterArea.toFloat(), 10.f * u);
    g.setColour (cMaster.withAlpha (0.4f)); g.drawRoundedRectangle (masterArea.toFloat(), 10.f * u, 1.f);
    g.setColour (cMaster); g.setFont (juce::FontOptions (13.f * u, juce::Font::bold));
    g.drawText ("MASTER", juce::Rectangle<int> (masterArea.getX() + (int) (14 * u), masterArea.getY() + (int) (8 * u), (int) (150 * u), (int) (20 * u)), juce::Justification::centredLeft);
    auto m = juce::Rectangle<float> ((float) masterArea.getX() + 14 * u, (float) masterArea.getBottom() - 14 * u, (float) masterArea.getWidth() - 28 * u, 5.f * u);
    g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (m, 2.5f * u);
    g.setColour (master > 0.95f ? juce::Colours::red : cMaster); g.fillRoundedRectangle (m.withWidth (m.getWidth() * master), 2.5f * u);
}

void FieldRecorderEditor::resized()
{
    const float u = (float) getWidth() / 940.f;
    auto S = [u] (int v) { return (int) std::lround ((float) v * u); };
    presetButton.setBounds (S (350), S (14), S (260), S (30));
    prevButton.setBounds (S (316), S (14), S (30), S (30));
    nextButton.setBounds (S (614), S (14), S (30), S (30));
    saveButton.setBounds (S (654), S (14), S (70), S (30));
    diceButton.setBounds (S (734), S (14), S (100), S (30));

    const int top = S (66), gap = S (12), margin = S (20);
    const int panelW = (getWidth() - 2 * margin - 3 * gap) / 4, panelH = S (372);
    auto placeKnob = [this] (int idx, juce::Rectangle<int> r, int nameH, int valH)
    {
        auto& k = knobs[idx];
        k.name.setBounds (r.removeFromTop (nameH));
        k.value.setBounds (r.removeFromBottom (valH));
        k.s.setBounds (r);
        k.name.setFont (juce::FontOptions ((float) nameH * 0.62f)); k.value.setFont (juce::FontOptions ((float) valH * 0.7f));
    };
    for (size_t i = 0; i < panels.size(); ++i)
    {
        auto& p = panels[i];
        p.area = { margin + (int) i * (panelW + gap), top, panelW, panelH };
        auto r = p.area.reduced (S (10), 0).withTrimmedTop (S (30)).withTrimmedBottom (S (24));
        // big level knob on top, the rest in a 2-column grid below
        auto big = r.removeFromTop (S (124));
        placeKnob (p.knobs[0], big.withSizeKeepingCentre (S (110), big.getHeight()), S (16), S (16));
        const int others = (int) p.knobs.size() - 1;
        const int rows = (others + 1) / 2, cellH = S (92);
        for (int j = 0; j < others; ++j)
        {
            auto row = juce::Rectangle<int> (r.getX(), r.getY() + (j / 2) * cellH, r.getWidth(), cellH);
            const int cols = (j / 2 == rows - 1 && others % 2 == 1) ? 1 : 2;
            const int cw = r.getWidth() / 2;
            const int x = cols == 1 ? row.getCentreX() - cw / 2 : row.getX() + (j % 2) * cw;
            placeKnob (p.knobs[(size_t) j + 1], { x, row.getY(), cw, cellH }, S (14), S (14));
        }
        if (p.choice >= 0)
        {
            auto& c = p.choice == p_rainSurface ? surface : humFreq;
            c.box.setBounds (p.area.getRight() - S (96), p.area.getY() + S (7), S (86), S (22));
        }
    }
    masterArea = { margin, top + panelH + gap, getWidth() - 2 * margin, getHeight() - (top + panelH + gap) - S (16) };
    const int ids[] = { p_movement, p_space, p_muffle, p_tone, p_width, p_lowcut, p_highcut, p_seed, p_output };
    auto mr = masterArea.withTrimmedTop (S (28)).withTrimmedBottom (S (18)).reduced (S (8), 0);
    const int cw = mr.getWidth() / 9;
    for (int i = 0; i < 9; ++i) placeKnob (ids[i], { mr.getX() + i * cw, mr.getY(), cw, mr.getHeight() }, S (14), S (14));
}
