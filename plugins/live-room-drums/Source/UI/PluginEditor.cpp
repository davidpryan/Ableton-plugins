#include "PluginEditor.h"

namespace lrd::ui
{
namespace
{
const juce::Colour kAccent { 0xffffb347 };
const juce::Colour kRoom { 0xff6fc3ff };
const juce::Colour kGroove { 0xff8fe388 };

juce::Colour drumColour(int d)
{
    static const juce::Colour c[kNumDrums] = {
        juce::Colour(0xffff8a3d), juce::Colour(0xffffcf4a), juce::Colour(0xffe86a8a), juce::Colour(0xffd36ae8),
        juce::Colour(0xffa57cff), juce::Colour(0xff3fd5c2), juce::Colour(0xff6fc3ff), juce::Colour(0xff8fe388) };
    return c[d & 7];
}

void drawSection(juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    g.setColour(colours::panel);
    g.fillRoundedRectangle(r.toFloat(), 8.0f);
    g.setColour(colours::outline);
    g.drawRoundedRectangle(r.toFloat().reduced(0.5f), 8.0f, 1.0f);
    if (title.isNotEmpty())
    {
        g.setColour(colours::dim);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(title, r.reduced(12, 6).removeFromTop(14), juce::Justification::centredLeft);
    }
}

// articulations offered for each drum: (button label, MIDI note)
std::vector<std::pair<juce::String, int>> articulations(int drum)
{
    switch (drum)
    {
        case D_SNARE: return { { "Centre", 38 }, { "Rimshot", 40 }, { "Side Stick", 37 } };
        case D_HAT: return { { "Closed", 42 }, { "Pedal", 44 }, { "Open", 46 } };
        case D_RIDE: return { { "Bow", 51 }, { "Bell", 53 } };
        case D_KICK: return { { "Kick", 36 } };
        case D_TOM1: return { { "Tom 1", 48 } };
        case D_TOM2: return { { "Tom 2", 45 } };
        case D_TOM3: return { { "Floor", 43 } };
        default: return { { "Crash", 49 } };
    }
}
} // namespace

// ---------------------------------------------------------------- Knob
Knob::Knob(LiveRoomDrumsProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour) : proc(p)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 15);
    slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
    addAndMakeVisible(slider);
    name.setJustificationType(juce::Justification::centred);
    name.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    name.setColour(juce::Label::textColourId, colours::text);
    name.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(name);
    rebind(paramIndex, label);
}

void Knob::rebind(int paramIndex, const juce::String& label)
{
    att.reset();
    att = std::make_unique<SliderAtt>(proc.apvts, paramDefs()[(size_t) paramIndex].id, slider);
    name.setText(label, juce::dontSendNotification);
    slider.setDoubleClickReturnValue(true, paramDefs()[(size_t) paramIndex].def);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    name.setBounds(r.removeFromTop(15));
    slider.setBounds(r);
}

// ---------------------------------------------------------------- KitView
juce::Rectangle<float> KitView::drumBounds(int d) const
{
    // positions on a unit canvas (drummer's view: hats left, floor tom right)
    struct P { float x, y, r; };
    static const P p[kNumDrums] = {
        { 0.50f, 0.70f, 0.150f }, // kick
        { 0.33f, 0.55f, 0.095f }, // snare
        { 0.41f, 0.31f, 0.080f }, // tom 1
        { 0.59f, 0.31f, 0.088f }, // tom 2
        { 0.72f, 0.60f, 0.110f }, // floor tom
        { 0.16f, 0.48f, 0.090f }, // hats
        { 0.20f, 0.18f, 0.120f }, // crash
        { 0.84f, 0.25f, 0.135f }  // ride
    };
    auto b = getLocalBounds().toFloat().reduced(10);
    const float s = std::min(b.getWidth(), b.getHeight() * 1.45f);
    const float w = s, h = s / 1.45f;
    const float ox = b.getCentreX() - w * 0.5f, oy = b.getCentreY() - h * 0.5f;
    bool flip = proc.value(G_PERSPECTIVE) > 0.5f;
    const float x = flip ? 1.0f - p[d].x : p[d].x;
    const float r = p[d].r * w * 0.62f;
    return { ox + x * w - r, oy + p[d].y * h - r, r * 2, r * 2 };
}

void KitView::tick()
{
    bool changed = false;
    for (int d = 0; d < kNumDrums; ++d)
    {
        const float h = proc.getKit().hit[(size_t) d].exchange(0.0f);
        float g = std::max(glow[(size_t) d] * 0.86f, h);
        if (g < 0.01f) g = 0;
        if (std::abs(g - glow[(size_t) d]) > 1.0e-4f) { glow[(size_t) d] = g; changed = true; }
    }
    if (changed) repaint();
}

void KitView::paint(juce::Graphics& g)
{
    // rug
    auto rug = getLocalBounds().toFloat().reduced(18, 14);
    g.setColour(juce::Colour(0xff1f1a1c));
    g.fillRoundedRectangle(rug, 18.0f);
    g.setColour(juce::Colour(0xff2b2326));
    g.drawRoundedRectangle(rug, 18.0f, 2.0f);

    // draw cymbals last so they sit "above" the drums
    const int order[kNumDrums] = { D_KICK, D_TOM3, D_SNARE, D_TOM1, D_TOM2, D_HAT, D_RIDE, D_CRASH };
    for (int d : order)
    {
        auto b = drumBounds(d);
        const auto col = drumColour(d);
        const float gl = glow[(size_t) d];
        const bool metal = d >= D_HAT;
        if (gl > 0)
        {
            g.setColour(col.withAlpha(0.35f * gl));
            g.fillEllipse(b.expanded(10.0f * gl));
        }
        if (metal)
        {
            juce::ColourGradient cg(juce::Colour(0xffd9b55a).withMultipliedBrightness(0.8f + 0.4f * gl), b.getCentreX(), b.getCentreY(),
                                    juce::Colour(0xff7a6230), b.getRight(), b.getBottom(), true);
            g.setGradientFill(cg);
            g.fillEllipse(b);
            g.setColour(juce::Colour(0x30000000));
            for (float k = 0.3f; k < 1.0f; k += 0.17f) g.drawEllipse(b.reduced(b.getWidth() * 0.5f * (1.0f - k)), 1.0f);
            g.setColour(juce::Colour(0xffe8d08a));
            g.fillEllipse(b.withSizeKeepingCentre(b.getWidth() * 0.16f, b.getHeight() * 0.16f));
        }
        else
        {
            g.setColour(col.darker(0.6f));
            g.fillEllipse(b);
            g.setColour(juce::Colour(0xffeeeae2).withMultipliedBrightness(0.82f + 0.18f * gl));
            g.fillEllipse(b.reduced(b.getWidth() * 0.07f));
            g.setColour(juce::Colour(0x18000000));
            g.fillEllipse(b.withSizeKeepingCentre(b.getWidth() * 0.35f, b.getHeight() * 0.35f));
        }
        g.setColour(d == selected ? kAccent : colours::outline.brighter(0.3f));
        g.drawEllipse(b, d == selected ? 2.5f : 1.2f);
        g.setColour(metal ? juce::Colour(0xff2a2010) : juce::Colour(0xff3a3530));
        g.setFont(juce::Font(juce::FontOptions(std::max(10.0f, b.getWidth() * 0.13f), juce::Font::bold)));
        static const char* shortNames[kNumDrums] = { "KICK", "SNARE", "TOM 1", "TOM 2", "FLOOR", "HATS", "CRASH", "RIDE" };
        g.drawText(shortNames[d], b.toNearestInt(), juce::Justification::centred);
    }
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText(proc.value(G_PERSPECTIVE) > 0.5f ? "Audience view" : "Drummer's view", getLocalBounds().reduced(26, 18), juce::Justification::bottomLeft);
    g.drawText("Click to play. The centre hits harder.", getLocalBounds().reduced(26, 18), juce::Justification::bottomRight);
}

void KitView::mouseDown(const juce::MouseEvent& e)
{
    const int order[kNumDrums] = { D_CRASH, D_RIDE, D_HAT, D_TOM2, D_TOM1, D_SNARE, D_TOM3, D_KICK };
    for (int d : order)
    {
        auto b = drumBounds(d);
        const auto c = b.getCentre();
        const float dist = c.getDistanceFrom(e.position) / (b.getWidth() * 0.5f);
        if (dist <= 1.0f)
        {
            selected = d;
            if (onSelect) onSelect(d);
            const float vel = juce::jlimit(0.15f, 1.0f, 1.05f - 0.7f * dist);
            proc.triggerFromUi(articulationFor ? articulationFor(d) : noteForArt(d), vel);
            repaint();
            return;
        }
    }
}

// ---------------------------------------------------------------- Meter
void Meter::push(float l, float r)
{
    levelL = std::max(l, levelL * 0.85f);
    levelR = std::max(r, levelR * 0.85f);
    const float m = std::max(l, r);
    if (m >= hold) { hold = m; holdTicks = 40; }
    else if (--holdTicks < 0) hold *= 0.95f;
    repaint();
}

void Meter::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(colours::bg);
    g.fillRoundedRectangle(r, 3.0f);
    auto toY = [&](float lvl)
    {
        const float db = juce::jlimit(-60.0f, 6.0f, gainToDb(lvl));
        return (db + 60.0f) / 66.0f;
    };
    const float w = (r.getWidth() - 3.0f) * 0.5f;
    for (int c = 0; c < 2; ++c)
    {
        const float v = toY(c == 0 ? levelL : levelR);
        auto bar = juce::Rectangle<float>(r.getX() + 1 + (float) c * (w + 1), r.getBottom() - v * r.getHeight(), w, v * r.getHeight());
        g.setColour(v > 60.0f / 66.0f ? juce::Colours::red : kGroove);
        g.fillRect(bar);
    }
    g.setColour(colours::text);
    g.fillRect(r.getX(), r.getBottom() - toY(hold) * r.getHeight(), r.getWidth(), 1.5f);
}

// ---------------------------------------------------------------- ChannelStrip
ChannelStrip::ChannelStrip(LiveRoomDrumsProcessor& p, int d) : drum(d)
{
    fader.setSliderStyle(juce::Slider::LinearVertical);
    fader.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 14);
    fader.setColour(juce::Slider::trackColourId, drumColour(d));
    fader.setColour(juce::Slider::thumbColourId, colours::text);
    fader.setColour(juce::Slider::backgroundColourId, colours::bg);
    addAndMakeVisible(fader);
    faderAtt = std::make_unique<SliderAtt>(p.apvts, paramDefs()[(size_t) drumParam(d, P_LEVEL)].id, fader);
    fader.setDoubleClickReturnValue(true, paramDefs()[(size_t) drumParam(d, P_LEVEL)].def);
    mute.setClickingTogglesState(true);
    solo.setClickingTogglesState(true);
    mute.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffe05555));
    solo.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffffd24a));
    addAndMakeVisible(mute);
    addAndMakeVisible(solo);
    muteAtt = std::make_unique<ButtonAtt>(p.apvts, paramDefs()[(size_t) drumParam(d, P_MUTE)].id, mute);
    soloAtt = std::make_unique<ButtonAtt>(p.apvts, paramDefs()[(size_t) drumParam(d, P_SOLO)].id, solo);
}

void ChannelStrip::resized()
{
    auto r = getLocalBounds().reduced(3);
    r.removeFromTop(18);
    auto b = r.removeFromBottom(20);
    mute.setBounds(b.removeFromLeft(b.getWidth() / 2).reduced(1, 0));
    solo.setBounds(b.reduced(1, 0));
    r.removeFromBottom(3);
    r.removeFromLeft(6);
    fader.setBounds(r);
}

void ChannelStrip::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(1);
    g.setColour(selected ? colours::panelHi.brighter(0.08f) : colours::panelHi);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(selected ? kAccent : colours::outline);
    g.drawRoundedRectangle(r, 5.0f, selected ? 1.5f : 1.0f);
    g.setColour(drumColour(drum));
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawFittedText(juce::String(drumNames()[(size_t) drum]), getLocalBounds().removeFromTop(20).reduced(3, 0), juce::Justification::centred, 1);
    // activity bar
    const float h = (r.getHeight() - 48.0f) * activity;
    g.setColour(drumColour(drum).withAlpha(0.8f));
    g.fillRoundedRectangle(r.getX() + 4, r.getBottom() - 28 - h, 3.0f, h, 1.5f);
}

// ---------------------------------------------------------------- DragMidi
void DragMidi::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(1);
    g.setColour(dragging ? kGroove.withAlpha(0.3f) : colours::panelHi);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(kGroove.withAlpha(0.8f));
    juce::Path outline, dash;
    outline.addRoundedRectangle(r, 5.0f);
    const float dashes[2] = { 4.0f, 3.0f };
    juce::PathStrokeType(1.2f).createDashedStroke(dash, outline, dashes, 2);
    g.fillPath(dash);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(11.5f, juce::Font::bold)));
    g.drawFittedText("DRAG MIDI", getLocalBounds(), juce::Justification::centred, 1);
}

void DragMidi::mouseDrag(const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6) return;
    const auto f = proc.writeGrooveMidi((int) proc.value(G_GROOVE), 4);
    if (!f.existsAsFile()) return;
    dragging = true;
    repaint();
    juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this, [this] { dragging = false; repaint(); });
}

// ---------------------------------------------------------------- Editor
LiveRoomDrumsEditor::LiveRoomDrumsEditor(LiveRoomDrumsProcessor& p)
    : AudioProcessorEditor(&p), proc(p), kitView(p), dragMidi(p)
{
    setLookAndFeel(&lnf);
    for (int d = 0; d < kNumDrums; ++d) artChoice[(size_t) d] = 0;

    // header
    addAndMakeVisible(presetBox);
    presetBox.setTooltip("Kits");
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        const int nf = (int) factoryPresets().size();
        if (id >= 1 && id <= nf) proc.applyFactoryPreset(id - 1);
        else if (id > nf && id - nf - 1 < userFiles.size()) proc.loadUserPreset(userFiles[id - nf - 1]);
    };
    for (auto* b : { &prevButton, &nextButton, &saveButton, &loadButton }) addAndMakeVisible(*b);
    prevButton.onClick = [this] { stepPreset(-1); };
    nextButton.onClick = [this] { stepPreset(1); };
    saveButton.onClick = [this] { savePreset(); };
    loadButton.onClick = [this] { importPreset(); };
    addAndMakeVisible(outMeter);

    // kit
    addAndMakeVisible(kitView);
    kitView.onSelect = [this](int d) { selectDrum(d); };
    kitView.articulationFor = [this](int d) { return articulationNote(d); };

    // selected drum
    drumTitle.setFont(juce::Font(juce::FontOptions(20.0f, juce::Font::bold)));
    addAndMakeVisible(drumTitle);
    sampleLabel.setFont(juce::Font(juce::FontOptions(11.5f)));
    sampleLabel.setColour(juce::Label::textColourId, colours::dim);
    addAndMakeVisible(sampleLabel);
    for (auto* b : { &drumMute, &drumSolo }) { b->setClickingTogglesState(true); addAndMakeVisible(*b); }
    drumMute.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffe05555));
    drumSolo.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffffd24a));
    addAndMakeVisible(sampleLoad);
    addAndMakeVisible(sampleClear);
    sampleLoad.setTooltip("Replace this drum with your own one-shot (WAV, AIFF, FLAC). Tune, decay and tone still apply.");
    sampleClear.setTooltip("Go back to the built-in modelled drum");
    sampleLoad.onClick = [this] { loadSampleForSelected(); };
    sampleClear.onClick = [this] { proc.clearSample(selected); refreshDrumPanel(); };
    static const char* knobNames[] = { "Level", "Pan", "Tune", "Decay", "Tone", "", "Comp", "Bleed", "OH Send", "Room Send" };
    for (int k = 0; k < kNumDrumParams - 2; ++k)
    {
        drumKnobs[(size_t) k] = std::make_unique<Knob>(proc, drumParam(selected, k), knobNames[k], kAccent);
        addAndMakeVisible(*drumKnobs[(size_t) k]);
    }
    drumKnobs[P_BLEED]->setTooltip("How much of the rest of the kit leaks into this drum's close mic");
    drumKnobs[P_OH]->setTooltip("How loud this drum is in the overhead pair");
    drumKnobs[P_ROOM]->setTooltip("How loud this drum is in the room mics");
    drumKnobs[P_COMP]->setTooltip("One-knob compressor on this drum's close mic");

    // mixer
    for (int d = 0; d < kNumDrums; ++d)
    {
        strips[(size_t) d] = std::make_unique<ChannelStrip>(proc, d);
        strips[(size_t) d]->onSelect = [this, d] { selectDrum(d); };
        addAndMakeVisible(*strips[(size_t) d]);
    }

    // mics and master
    close = std::make_unique<Knob>(proc, G_CLOSE, "Close", kAccent);
    oh = std::make_unique<Knob>(proc, G_OH, "Overheads", kAccent);
    room = std::make_unique<Knob>(proc, G_ROOM, "Room", kRoom);
    roomSize = std::make_unique<Knob>(proc, G_ROOM_SIZE, "Room Size", kRoom);
    roomCrush = std::make_unique<Knob>(proc, G_ROOM_COMP, "Room Crush", kRoom);
    roomTone = std::make_unique<Knob>(proc, G_ROOM_TONE, "Room Tone", kRoom);
    ohWidth = std::make_unique<Knob>(proc, G_OH_WIDTH, "OH Width", kAccent);
    bleed = std::make_unique<Knob>(proc, G_BLEED, "Mic Bleed", kAccent);
    glue = std::make_unique<Knob>(proc, G_GLUE, "Kit Glue", colours::text);
    output = std::make_unique<Knob>(proc, G_OUTPUT, "Output", colours::text);
    for (auto* k : { close.get(), oh.get(), room.get(), roomSize.get(), roomCrush.get(), roomTone.get(), ohWidth.get(), bleed.get(), glue.get(), output.get() })
        addAndMakeVisible(*k);
    roomCrush->setTooltip("Heavy compression on the room mics only: the classic smashed-room drum sound");
    glue->setTooltip("Bus compressor on the main mix");

    // groove
    for (int i = 0; i < (int) grooves().size(); ++i)
    {
        const auto& gr = grooves()[(size_t) i];
        grooveBox.addItem(i == 0 ? juce::String("Off") : juce::String(gr.name) + "  (" + gr.style + ")", i + 1);
    }
    addAndMakeVisible(grooveBox);
    grooveAtt = std::make_unique<ComboAtt>(proc.apvts, "groove", grooveBox);
    playButton.setClickingTogglesState(true);
    playButton.setColour(juce::TextButton::buttonOnColourId, kGroove);
    playButton.setTooltip("Play the groove in time with Live's transport");
    addAndMakeVisible(playButton);
    playAtt = std::make_unique<ButtonAtt>(proc.apvts, "grooveplay", playButton);
    grooveVel = std::make_unique<Knob>(proc, G_GROOVE_VEL, "Velocity", kGroove);
    grooveSwing = std::make_unique<Knob>(proc, G_GROOVE_SWING, "Swing", kGroove);
    addAndMakeVisible(*grooveVel);
    addAndMakeVisible(*grooveSwing);
    dragMidi.setTooltip("Drag onto a MIDI track in Live to get four bars of this groove as a clip");
    addAndMakeVisible(dragMidi);

    // performance
    humVel = std::make_unique<Knob>(proc, G_HUM_VEL, "Human Vel", colours::text);
    humTime = std::make_unique<Knob>(proc, G_HUM_TIME, "Human Time", colours::text);
    velCurve = std::make_unique<Knob>(proc, G_VEL_CURVE, "Vel Curve", colours::text);
    for (auto* k : { humVel.get(), humTime.get(), velCurve.get() }) addAndMakeVisible(*k);
    perspectiveBox.addItemList({ "Drummer", "Audience" }, 1);
    addAndMakeVisible(perspectiveBox);
    perspectiveAtt = std::make_unique<ComboAtt>(proc.apvts, "perspective", perspectiveBox);
    for (auto* b : { &sepOuts, &hatCc }) { b->setClickingTogglesState(true); addAndMakeVisible(*b); }
    sepOuts.setTooltip("Send Kick, Snare, Toms, Cymbals, Overheads and Room to their own outputs (turn the outputs on in Live first)");
    hatCc.setTooltip("Use a hi-hat pedal (MIDI CC4) to open and close the hats");
    sepOutsAtt = std::make_unique<ButtonAtt>(proc.apvts, "sepouts", sepOuts);
    hatCcAtt = std::make_unique<ButtonAtt>(proc.apvts, "hatcc", hatCc);

    proc.addChangeListener(this);
    sendLookAndFeelChange(); // sliders made before they had a parent rebuild their text boxes with our look
    refreshPresetBox();
    selectDrum(D_SNARE);
    setSize(1180, 760);
    startTimerHz(30);
}

LiveRoomDrumsEditor::~LiveRoomDrumsEditor()
{
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

int LiveRoomDrumsEditor::articulationNote(int drum) const
{
    const auto arts = articulations(drum);
    const int i = juce::jlimit(0, (int) arts.size() - 1, artChoice[(size_t) drum]);
    return arts[(size_t) i].second;
}

void LiveRoomDrumsEditor::selectDrum(int d)
{
    selected = juce::jlimit(0, kNumDrums - 1, d);
    kitView.selected = selected;
    kitView.repaint();
    for (int k = 0; k < kNumDrums; ++k) strips[(size_t) k]->setSelected(k == selected);
    for (int k = 0; k < kNumDrumParams - 2; ++k)
    {
        const juce::String label = k == P_CHAR ? juce::String(drumCharNames()[(size_t) selected]) : drumKnobs[(size_t) k]->name.getText();
        drumKnobs[(size_t) k]->rebind(drumParam(selected, k), label);
        drumKnobs[(size_t) k]->slider.setColour(juce::Slider::rotarySliderFillColourId, drumColour(selected));
    }
    drumMuteAtt.reset(); drumSoloAtt.reset();
    drumMuteAtt = std::make_unique<ButtonAtt>(proc.apvts, paramDefs()[(size_t) drumParam(selected, P_MUTE)].id, drumMute);
    drumSoloAtt = std::make_unique<ButtonAtt>(proc.apvts, paramDefs()[(size_t) drumParam(selected, P_SOLO)].id, drumSolo);

    artButtons.clear();
    const auto arts = articulations(selected);
    for (int i = 0; i < (int) arts.size(); ++i)
    {
        auto* b = artButtons.add(new juce::TextButton(arts[(size_t) i].first));
        b->setClickingTogglesState(false);
        b->setToggleState(i == artChoice[(size_t) selected], juce::dontSendNotification);
        b->setColour(juce::TextButton::buttonOnColourId, drumColour(selected));
        b->setTooltip("Click to choose what the pad plays, and hear it");
        b->onClick = [this, i]
        {
            artChoice[(size_t) selected] = i;
            for (int k = 0; k < artButtons.size(); ++k) artButtons[k]->setToggleState(k == i, juce::dontSendNotification);
            proc.triggerFromUi(articulationNote(selected), 0.85f);
        };
        addAndMakeVisible(b);
    }
    refreshDrumPanel();
    layoutArticulations();
}

void LiveRoomDrumsEditor::refreshDrumPanel()
{
    drumTitle.setText(juce::String(drumNames()[(size_t) selected]), juce::dontSendNotification);
    drumTitle.setColour(juce::Label::textColourId, drumColour(selected));
    const auto s = proc.sampleName(selected);
    sampleLabel.setText(s.isEmpty() ? "Source: modelled drum" : "Source: sample \"" + s + "\"", juce::dontSendNotification);
    sampleClear.setEnabled(s.isNotEmpty());
}

void LiveRoomDrumsEditor::loadSampleForSelected()
{
    const int drum = selected;
    chooser = std::make_unique<juce::FileChooser>("Load a one-shot for " + juce::String(drumNames()[(size_t) drum]), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, drum](const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f.existsAsFile() && !proc.loadSample(drum, f))
            juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Live Room Drums", "Couldn't read that audio file.");
        refreshDrumPanel();
    });
}

void LiveRoomDrumsEditor::refreshPresetBox()
{
    presetBox.clear(juce::dontSendNotification);
    const auto& f = factoryPresets();
    juce::String lastCat;
    int idToSelect = 0;
    for (int i = 0; i < (int) f.size(); ++i)
    {
        if (f[(size_t) i].category != lastCat.toStdString())
        {
            lastCat = f[(size_t) i].category;
            presetBox.addSectionHeading(lastCat);
        }
        presetBox.addItem(f[(size_t) i].name, i + 1);
        if (proc.getPresetName() == juce::String(f[(size_t) i].name)) idToSelect = i + 1;
    }
    userFiles = proc.userPresetFiles();
    if (!userFiles.isEmpty())
    {
        presetBox.addSectionHeading("User");
        for (int i = 0; i < userFiles.size(); ++i)
        {
            presetBox.addItem(userFiles[i].getFileNameWithoutExtension(), (int) f.size() + 1 + i);
            if (proc.getPresetName() == userFiles[i].getFileNameWithoutExtension()) idToSelect = (int) f.size() + 1 + i;
        }
    }
    if (idToSelect > 0) presetBox.setSelectedId(idToSelect, juce::dontSendNotification);
    else presetBox.setText(proc.getPresetName(), juce::dontSendNotification);
}

void LiveRoomDrumsEditor::stepPreset(int delta)
{
    const int total = presetBox.getNumItems();
    if (total == 0) return;
    int idx = presetBox.getSelectedItemIndex();
    idx = (idx + delta + total) % total;
    presetBox.setSelectedItemIndex(idx, juce::sendNotification);
}

void LiveRoomDrumsEditor::savePreset()
{
    auto dir = LiveRoomDrumsProcessor::userPresetDirectory();
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Save kit", dir.getChildFile(proc.getPresetName() + ".lrdkit"), "*.lrdkit");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this](const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        proc.saveUserPreset(f.withFileExtension("lrdkit"));
        refreshPresetBox();
    });
}

void LiveRoomDrumsEditor::importPreset()
{
    chooser = std::make_unique<juce::FileChooser>("Load kit", LiveRoomDrumsProcessor::userPresetDirectory(), "*.lrdkit");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this](const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f.existsAsFile()) proc.loadUserPreset(f);
        refreshPresetBox();
    });
}

void LiveRoomDrumsEditor::timerCallback()
{
    auto& kit = proc.getKit();
    kitView.tick();
    for (int d = 0; d < kNumDrums; ++d) strips[(size_t) d]->setActivity(0);
    outMeter.push(kit.mainPeakL.exchange(0.0f), kit.mainPeakR.exchange(0.0f));
    // per-stem activity for the strips (shared stems light every drum in them)
    for (int k = 0; k < kNumStems; ++k) stemLevel[(size_t) k] = std::max(kit.stemPeak[(size_t) k].load(), stemLevel[(size_t) k] * 0.8f);
    for (int d = 0; d < kNumDrums; ++d)
    {
        const float lvl = stemLevel[(size_t) stemOf(d)];
        strips[(size_t) d]->setActivity(juce::jlimit(0.0f, 1.0f, (gainToDb(lvl) + 48.0f) / 48.0f));
    }
    const int step = kit.grooveStep.load();
    if (step != grooveStep) { grooveStep = step; repaint(stepArea); }
    const bool flip = proc.value(G_PERSPECTIVE) > 0.5f;
    if (flip != lastFlip) { lastFlip = flip; kitView.repaint(); }
}

void LiveRoomDrumsEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::bg);
    // header
    auto top = getLocalBounds().removeFromTop(52).reduced(16, 0);
    g.setColour(colours::text);
    g.setFont(juce::Font(juce::FontOptions(22.0f, juce::Font::bold)));
    g.drawText("LIVE ROOM DRUMS", top, juce::Justification::centredLeft);
    g.setColour(colours::dim);
    g.setFont(juce::Font(juce::FontOptions(11.5f)));
    g.drawText("multi-mic acoustic kit", top.withTrimmedLeft(212), juce::Justification::centredLeft);

    drawSection(g, kitArea, "");
    drawSection(g, drumArea, "");
    drawSection(g, mixArea, "CLOSE MICS");
    drawSection(g, micArea, "MIC MIX AND ROOM");
    drawSection(g, grooveArea, "GROOVES");
    drawSection(g, perfArea, "PLAYING");

    // groove step lights
    const int gi = (int) proc.value(G_GROOVE);
    if (gi > 0 && gi < (int) grooves().size())
    {
        const auto& gr = grooves()[(size_t) gi];
        const int steps = gr.numSteps();
        const float w = (float) stepArea.getWidth() / (float) std::max(1, steps);
        for (int s = 0; s < steps; ++s)
        {
            float vel = 0;
            for (const auto& l : gr.lines) vel = std::max(vel, grooveVelocity(l.pattern[(size_t) s]));
            auto r = juce::Rectangle<float>((float) stepArea.getX() + (float) s * w + 1.0f, (float) stepArea.getY(), w - 2.0f, (float) stepArea.getHeight());
            const bool beat = s % gr.stepsPerBeat == 0;
            g.setColour(s == grooveStep ? kGroove : (beat ? colours::outline.brighter(0.25f) : colours::outline));
            g.fillRoundedRectangle(r, 2.0f);
            if (vel > 0 && s != grooveStep)
            {
                g.setColour(kGroove.withAlpha(0.25f + 0.5f * vel));
                g.fillRoundedRectangle(r.withTrimmedTop(r.getHeight() * (1.0f - vel)), 2.0f);
            }
        }
    }
    else
    {
        g.setColour(colours::dim);
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawText("Pick a groove, press PLAY and start Live's transport, or drag the MIDI into a clip.", stepArea, juce::Justification::centredLeft);
    }
}

void LiveRoomDrumsEditor::layoutArticulations()
{
    auto r = drumArea.reduced(14).removeFromTop(64).removeFromBottom(26);
    r.removeFromLeft(0);
    for (auto* b : artButtons)
    {
        b->setBounds(r.removeFromLeft(96).reduced(2, 0));
    }
}

void LiveRoomDrumsEditor::resized()
{
    auto r = getLocalBounds().reduced(12);
    auto header = r.removeFromTop(40);
    outMeter.setBounds(header.removeFromRight(24).reduced(0, 4));
    header.removeFromRight(10);
    loadButton.setBounds(header.removeFromRight(56).reduced(0, 6));
    header.removeFromRight(4);
    saveButton.setBounds(header.removeFromRight(56).reduced(0, 6));
    header.removeFromRight(8);
    nextButton.setBounds(header.removeFromRight(30).reduced(0, 6));
    presetBox.setBounds(header.removeFromRight(240).reduced(2, 6));
    prevButton.setBounds(header.removeFromRight(30).reduced(0, 6));
    r.removeFromTop(6);

    auto row1 = r.removeFromTop(330);
    kitArea = row1.removeFromLeft(560);
    row1.removeFromLeft(8);
    drumArea = row1;
    kitView.setBounds(kitArea.reduced(4));

    {
        auto d = drumArea.reduced(14);
        auto titleRow = d.removeFromTop(30);
        drumTitle.setBounds(titleRow.removeFromLeft(180));
        drumSolo.setBounds(titleRow.removeFromRight(60).reduced(0, 3));
        titleRow.removeFromRight(6);
        drumMute.setBounds(titleRow.removeFromRight(60).reduced(0, 3));
        layoutArticulations();
        d.removeFromTop(38);
        auto sampleRow = d.removeFromBottom(26);
        sampleClear.setBounds(sampleRow.removeFromRight(90).reduced(0, 1));
        sampleRow.removeFromRight(6);
        sampleLoad.setBounds(sampleRow.removeFromRight(110).reduced(0, 1));
        sampleLabel.setBounds(sampleRow);
        d.removeFromBottom(6);
        const int kw = d.getWidth() / 5, kh = d.getHeight() / 2;
        for (int k = 0; k < kNumDrumParams - 2; ++k)
            drumKnobs[(size_t) k]->setBounds(d.getX() + (k % 5) * kw, d.getY() + (k / 5) * kh, kw, kh);
    }
    r.removeFromTop(8);

    auto row2 = r.removeFromTop(212);
    mixArea = row2.removeFromLeft(560);
    row2.removeFromLeft(8);
    micArea = row2;
    {
        auto m = mixArea.reduced(10);
        m.removeFromTop(16);
        const int w = m.getWidth() / kNumDrums;
        for (int d = 0; d < kNumDrums; ++d) strips[(size_t) d]->setBounds(m.getX() + d * w, m.getY(), w - 4, m.getHeight());
    }
    {
        auto m = micArea.reduced(12);
        m.removeFromTop(16);
        Knob* ks[] = { close.get(), oh.get(), room.get(), roomSize.get(), roomCrush.get(), roomTone.get(), ohWidth.get(), bleed.get(), glue.get(), output.get() };
        const int kw = m.getWidth() / 5, kh = m.getHeight() / 2;
        for (int k = 0; k < 10; ++k) ks[k]->setBounds(m.getX() + (k % 5) * kw, m.getY() + (k / 5) * kh, kw, kh);
    }
    r.removeFromTop(8);

    auto row3 = r;
    grooveArea = row3.removeFromLeft(700);
    row3.removeFromLeft(8);
    perfArea = row3;
    {
        auto g = grooveArea.reduced(12);
        g.removeFromTop(16);
        stepArea = g.removeFromBottom(22);
        g.removeFromBottom(8);
        auto left = g.removeFromLeft(300);
        grooveBox.setBounds(left.removeFromTop(28).reduced(0, 1));
        left.removeFromTop(8);
        auto btns = left.removeFromTop(32);
        playButton.setBounds(btns.removeFromLeft(140).reduced(0, 1));
        btns.removeFromLeft(10);
        dragMidi.setBounds(btns.reduced(0, 1));
        g.removeFromLeft(16);
        grooveVel->setBounds(g.removeFromLeft(80));
        grooveSwing->setBounds(g.removeFromLeft(80));
    }
    {
        auto p = perfArea.reduced(12);
        p.removeFromTop(16);
        auto right = p.removeFromRight(150);
        perspectiveBox.setBounds(right.removeFromTop(26).reduced(0, 1));
        right.removeFromTop(6);
        sepOuts.setBounds(right.removeFromTop(26).reduced(0, 1));
        right.removeFromTop(6);
        hatCc.setBounds(right.removeFromTop(26).reduced(0, 1));
        const int kw = p.getWidth() / 3;
        humVel->setBounds(p.removeFromLeft(kw));
        humTime->setBounds(p.removeFromLeft(kw));
        velCurve->setBounds(p);
    }
}
} // namespace lrd::ui
