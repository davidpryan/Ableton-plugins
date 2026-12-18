#include "UI/PluginEditor.h"

namespace ps::ui
{
namespace
{
const char* modelDescription(int m)
{
    switch (m)
    {
        case M_MusicBox: return "Steel comb teeth plucked by pins: cantilever modes, a wooden box, and a second detuned tooth for shimmer.";
        case M_Kalimba: return "Thumb-plucked steel tines on a resonant box, with the bright tine overtone and an optional buzzer.";
        case M_Harp: return "Plucked strings: a tuned waveguide per string, finger or nail, gut through to stiff wire.";
        case M_Marimba: return "Rosewood bars tuned 1:4:10, struck by yarn or rubber mallets over tuned resonator tubes.";
        case M_Tanpura: return "Long drone strings over a curved jawari bridge that keeps the sound buzzing. Turn on Drone to play it.";
        default: return "";
    }
}
const char* modelShort(int m)
{
    static const char* n[] = { "MUSIC BOX", "KALIMBA", "HARP", "MARIMBA", "TANPURA" };
    return m >= 0 && m < kNumModels ? n[m] : "";
}
const char* characterLabel(int m)
{
    static const char* n[] = { "Shimmer", "Buzz", "Wire", "Resonator", "Jawari" };
    return m >= 0 && m < kNumModels ? n[m] : "Character";
}
const char* characterTip(int m)
{
    switch (m)
    {
        case M_MusicBox: return "Shimmer: a second, slightly detuned tooth per note, so notes beat like a double comb";
        case M_Kalimba: return "Buzz: a loose buzzer touching the tines (bottle caps, beads), rattling on loud notes";
        case M_Harp: return "Wire: gut strings to stiff wire strings: brighter, longer, partials stretched sharp";
        case M_Marimba: return "Resonator: tuned tubes under the bars that sustain and fatten the fundamental";
        case M_Tanpura: return "Jawari: how much the string buzzes on the curved bridge";
        default: return "";
    }
}
const char* hardnessLabel(int m)
{
    static const char* n[] = { "Pin", "Thumb", "Pluck", "Mallet", "Pluck" };
    return m >= 0 && m < kNumModels ? n[m] : "Hardness";
}
juce::String noteName(int n) { return juce::MidiMessage::getMidiNoteName(n, true, true, 3); }
} // namespace

//==============================================================================
Knob::Knob(PhysicalStringsProcessor& p, int paramIndex, const juce::String& label, const juce::String& tip)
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
}

void Knob::resized()
{
    auto r = getLocalBounds();
    name.setBounds(r.removeFromTop(16));
    const int size = juce::jmin(r.getWidth(), r.getHeight() - 18, 62);
    slider.setBounds(r.withHeight(juce::jmin(r.getHeight(), size + 18)));
}

ChoiceBox::ChoiceBox(PhysicalStringsProcessor& p, int paramIndex, const juce::String& label)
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

//==============================================================================
void InstrumentView::tick()
{
    model = (int) proc.value(P_MODEL);
    voices = proc.getActiveVoices();
    drone = proc.isDroneRunning();
    droneRoot = proc.getDroneRoot();
    sustain = proc.isSustainDown();
    outLevel = proc.getOutputLevel();
    for (int i = 0; i < 128; ++i)
    {
        const float target = juce::jlimit(0.0f, 1.0f, std::sqrt(proc.getNoteLevel(i) * 3.0f));
        auto& l = levels[(size_t) i];
        l = target > l ? target : l * 0.86f + target * 0.14f;
    }
    phase += 0.9f;
    if (phase > 1000.0f) phase -= 1000.0f;
    repaint();
}

float InstrumentView::bandLevel(int lo, int hi) const
{
    float m = 0;
    for (int n = lo; n <= hi; ++n) m = std::max(m, noteLevel(n));
    return m;
}

void InstrumentView::paint(juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced(1.0f);
    juce::ColourGradient bgGrad(Colours::panel.brighter(0.06f), r.getX(), r.getY(), Colours::bg.darker(0.3f), r.getX(), r.getBottom(), false);
    g.setGradientFill(bgGrad);
    g.fillRoundedRectangle(r, 10.0f);
    g.setColour(Colours::panelEdge);
    g.drawRoundedRectangle(r, 10.0f, 1.0f);

    auto art = r.reduced(150, 12).withTrimmedBottom(34);
    switch (model)
    {
        case M_MusicBox: drawMusicBox(g, art); break;
        case M_Kalimba: drawKalimba(g, art); break;
        case M_Harp: drawHarp(g, art); break;
        case M_Marimba: drawMarimba(g, art); break;
        default: drawTanpura(g, art); break;
    }
    drawInfo(g, r);
}

void InstrumentView::drawInfo(juce::Graphics& g, juce::Rectangle<float> r)
{
    const int m = juce::jlimit(0, kNumModels - 1, model);
    g.setColour(Colours::ivory);
    g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(), 22.0f, juce::Font::bold)));
    g.drawText(modelNames()[(size_t) m], r.withWidth(150).withHeight(40).translated(16, 12), juce::Justification::centredLeft);
    g.setColour(Colours::textDim);
    g.setFont(juce::Font(juce::FontOptions(12.0f)));
    g.drawFittedText(modelDescription(m), r.removeFromBottom(32).reduced(24, 4).toNearestInt(), juce::Justification::centred, 2);

    // left: drone and pedal lamps
    auto left = juce::Rectangle<float>(r.getX() + 16, r.getY() + 64, 120, 80);
    auto lamp = [&](float y, bool on, const juce::String& label)
    {
        g.setColour(on ? Colours::glow : Colours::panelEdge);
        g.fillEllipse(left.getX(), y, 11, 11);
        g.setColour(on ? Colours::ivory : Colours::textDim);
        g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        g.drawText(label, juce::Rectangle<float>(left.getX() + 18, y - 3, 120, 17), juce::Justification::centredLeft);
    };
    const bool droneArmed = proc.value(P_DRONE) > 0.5f;
    lamp(left.getY(), drone, drone ? "DRONE  Sa " + noteName(droneRoot) : droneArmed ? "DRONE  hold a key" : "DRONE  off");
    lamp(left.getY() + 24, sustain, "SUSTAIN");

    // right: voices and level
    auto right = juce::Rectangle<float>(r.getRight() - 136, r.getY() + 64, 120, 80);
    g.setColour(Colours::textDim);
    g.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
    g.drawText(juce::String(voices) + " VOICES", right.withHeight(16), juce::Justification::centredRight);
    auto meter = juce::Rectangle<float>(right.getRight() - 90, right.getY() + 24, 90, 7);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(meter, 3);
    const float db = juce::Decibels::gainToDecibels(outLevel, -60.0f);
    const float frac = juce::jlimit(0.0f, 1.0f, (db + 60.0f) / 60.0f);
    g.setColour(db > -1.0f ? juce::Colour(0xffe05a4a) : Colours::accent);
    g.fillRoundedRectangle(meter.withWidth(meter.getWidth() * frac), 3);
}

void InstrumentView::drawMusicBox(juce::Graphics& g, juce::Rectangle<float> a)
{
    // brass comb along the top, teeth hanging down, long (low) on the left
    const int lo = 48, hi = 96, n = hi - lo + 1;
    auto base = a.removeFromTop(22);
    juce::ColourGradient brass(Colours::brass.brighter(0.2f), base.getX(), base.getY(), Colours::accentDim, base.getX(), base.getBottom(), false);
    g.setGradientFill(brass);
    g.fillRoundedRectangle(base, 4);
    const float tw = a.getWidth() / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const int note = lo + i;
        const float lvl = noteLevel(note);
        const float len = a.getHeight() * (0.95f - 0.55f * (float) i / (float) (n - 1));
        const float x = a.getX() + (float) i * tw + tw * 0.18f;
        const float wob = lvl * 2.5f * std::sin(phase * (0.6f + 0.02f * (float) i));
        juce::Path tooth;
        tooth.addRoundedRectangle(x + wob, a.getY(), tw * 0.64f, len, 1.5f);
        g.setColour(Colours::steel.interpolatedWith(Colours::glow, lvl).withAlpha(0.55f + 0.45f * lvl));
        g.fillPath(tooth);
        if (lvl > 0.05f)
        {
            g.setColour(Colours::glow.withAlpha(0.35f * lvl));
            g.fillRoundedRectangle(x - 2 + wob, a.getY() + len - 6, tw * 0.64f + 4, 8, 3);
        }
    }
    // the pinned cylinder below the teeth
    auto cyl = juce::Rectangle<float>(a.getX(), a.getBottom() - 10, a.getWidth(), 10);
    g.setColour(Colours::brass.withAlpha(0.5f));
    g.fillRoundedRectangle(cyl, 5);
    for (int i = 0; i < 60; ++i)
    {
        const float px = cyl.getX() + std::fmod((float) i * 37.0f + phase * 0.6f, cyl.getWidth());
        g.setColour(Colours::ivory.withAlpha(0.6f));
        g.fillEllipse(px, cyl.getY() + 3 + (float) ((i * 7) % 3), 2.2f, 2.2f);
    }
}

void InstrumentView::drawKalimba(juce::Graphics& g, juce::Rectangle<float> a)
{
    // wooden board with tines in a V: the longest (lowest) in the middle, alternating outwards
    auto board = a.withSizeKeepingCentre(juce::jmin(a.getWidth(), 420.0f), a.getHeight());
    juce::ColourGradient wood(Colours::wood.brighter(0.25f), board.getX(), board.getY(), Colours::wood.darker(0.4f), board.getX(), board.getBottom(), false);
    g.setGradientFill(wood);
    g.fillRoundedRectangle(board, 14);
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.fillEllipse(board.getCentreX() - 18, board.getBottom() - 46, 36, 36); // sound hole
    const int tines = 17;
    const float bridgeY = board.getBottom() - 58;
    g.setColour(Colours::steel.withAlpha(0.7f));
    g.fillRect(board.getX() + 20, bridgeY, board.getWidth() - 40, 4.0f);
    const float tw = (board.getWidth() - 40) / (float) tines;
    for (int t = 0; t < tines; ++t)
    {
        // V layout: rank 0 in the centre, then right, left, right...
        const int rank = t == 0 ? 0 : (t + 1) / 2;
        const int side = t == 0 ? 0 : (t % 2 ? 1 : -1);
        const int slot = tines / 2 + side * rank;
        // pitch rises tine by tine, alternating sides like a real kalimba
        const int noteLo = 48 + t * 3, noteHi = noteLo + 2;
        const float lvl = bandLevel(noteLo, noteHi);
        const float len = (bridgeY - board.getY() - 12) * (1.0f - 0.55f * (float) t / (float) (tines - 1));
        const float x = board.getX() + 20 + (float) slot * tw + tw * 0.25f;
        const float wob = lvl * 2.0f * std::sin(phase * (0.7f + 0.05f * (float) rank));
        g.setColour(Colours::steel.interpolatedWith(Colours::glow, lvl));
        g.fillRoundedRectangle(x + wob, bridgeY - len, tw * 0.5f, len + 26, 2.5f);
        if (lvl > 0.05f)
        {
            g.setColour(Colours::glow.withAlpha(0.3f * lvl));
            g.fillEllipse(x + wob - 6, bridgeY - len - 8, tw * 0.5f + 12, 18);
        }
    }
}

void InstrumentView::drawHarp(juce::Graphics& g, juce::Rectangle<float> a)
{
    // frame: pillar on the left, curved neck on top, soundboard on the diagonal
    const int lo = 36, hi = 96, n = hi - lo + 1;
    const float left = a.getX() + 10, right = a.getRight() - 10;
    juce::Path neck;
    neck.startNewSubPath(left, a.getY() + 6);
    neck.cubicTo(left + (right - left) * 0.35f, a.getY() - 4, left + (right - left) * 0.6f, a.getY() + 40, right, a.getBottom() - 34);
    juce::Path board;
    board.startNewSubPath(left, a.getBottom());
    board.lineTo(right, a.getBottom() - 30);
    g.setColour(Colours::wood.brighter(0.3f));
    g.strokePath(neck, juce::PathStrokeType(7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.strokePath(board, juce::PathStrokeType(9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.fillRoundedRectangle(left - 8, a.getY(), 9, a.getHeight(), 4);

    const float sw = (right - left - 16) / (float) n;
    for (int i = 0; i < n; ++i)
    {
        const int note = lo + i;
        const float x = left + 12 + ((float) i + 0.5f) * sw;
        const float t = (x - left) / (right - left);
        // top follows the neck curve (approximate), bottom follows the soundboard
        const float top = a.getY() + 6 + (a.getBottom() - 34 - a.getY() - 6) * std::pow(t, 1.6f) + 6;
        const float bottom = a.getBottom() - 30 * t - 4;
        if (bottom - top < 6) continue;
        const float lvl = noteLevel(note);
        const int pc = note % 12;
        juce::Colour c = pc == 0 ? Colours::stringRed : pc == 5 ? Colours::stringBlue : Colours::ivory.withAlpha(0.75f);
        c = c.interpolatedWith(Colours::glow, lvl * 0.8f);
        const float bow = lvl * 3.0f * std::sin(phase * (0.9f + 0.03f * (float) i));
        juce::Path s;
        s.startNewSubPath(x, top);
        s.quadraticTo(x + bow, 0.5f * (top + bottom), x, bottom);
        g.setColour(c);
        g.strokePath(s, juce::PathStrokeType(note < 48 ? 1.8f : 1.2f));
    }
}

void InstrumentView::drawMarimba(juce::Graphics& g, juce::Rectangle<float> a)
{
    // two rows of bars like a keyboard: naturals in front, accidentals behind; tubes beneath
    const int lo = 48, hi = 96;
    int naturals = 0;
    for (int n = lo; n <= hi; ++n) if (!juce::MidiMessage::isMidiNoteBlack(n)) ++naturals;
    const float bw = a.getWidth() / (float) naturals;
    int idx = 0;
    for (int pass = 0; pass < 2; ++pass)
    {
        idx = 0;
        for (int n = lo; n <= hi; ++n)
        {
            const bool black = juce::MidiMessage::isMidiNoteBlack(n);
            if (!black) ++idx;
            if (black != (pass == 0)) continue;
            const float t = (float) (n - lo) / (float) (hi - lo);
            const float len = a.getHeight() * (0.58f - 0.26f * t);
            const float x = a.getX() + (float) idx * bw - (black ? bw * 0.5f : bw) + bw * 0.08f;
            const float y = black ? a.getY() : a.getY() + a.getHeight() * 0.36f;
            const float lvl = noteLevel(n);
            // tube
            g.setColour(Colours::steel.withAlpha(0.18f + 0.3f * lvl));
            g.fillRect(x + bw * 0.25f, y + len, bw * 0.34f, (a.getBottom() - y - len) * (black ? 0.35f : 1.0f));
            // bar
            const float jump = lvl * 1.5f * std::sin(phase * (0.8f + 0.02f * (float) n));
            juce::ColourGradient rose(juce::Colour(0xff9a5a3a).interpolatedWith(Colours::glow, lvl * 0.7f), x, y,
                                      juce::Colour(0xff5c2f1c).interpolatedWith(Colours::glow, lvl * 0.4f), x, y + len, false);
            g.setGradientFill(rose);
            g.fillRoundedRectangle(x, y + jump, bw * 0.84f, len, 2.5f);
            g.setColour(juce::Colours::black.withAlpha(0.35f));
            g.drawRoundedRectangle(x, y + jump, bw * 0.84f, len, 2.5f, 1.0f);
        }
    }
}

void InstrumentView::drawTanpura(juce::Graphics& g, juce::Rectangle<float> a)
{
    // gourd on the left, long neck to the right, four strings along it
    auto gourd = juce::Rectangle<float>(a.getX(), a.getCentreY() - a.getHeight() * 0.48f, a.getHeight() * 0.96f, a.getHeight() * 0.96f);
    juce::ColourGradient gg(juce::Colour(0xffb07a43), gourd.getCentreX() - 20, gourd.getY(), juce::Colour(0xff5d3a1d), gourd.getRight(), gourd.getBottom(), true);
    g.setGradientFill(gg);
    g.fillEllipse(gourd);
    auto neck = juce::Rectangle<float>(gourd.getCentreX(), a.getCentreY() - 16, a.getRight() - gourd.getCentreX(), 32);
    g.setColour(Colours::wood.brighter(0.2f));
    g.fillRoundedRectangle(neck, 6);
    // bridge (jawari) on the gourd
    const float bridgeX = gourd.getCentreX() - gourd.getWidth() * 0.12f;
    g.setColour(Colours::ivory.withAlpha(0.85f));
    g.fillRoundedRectangle(bridgeX - 5, a.getCentreY() - 22, 10, 44, 3);

    int notes[4] = { -1, -1, -1, -1 };
    if (droneRoot >= 0)
    {
        notes[0] = droneRoot + droneFirstString((int) proc.value(P_DRONETUNING));
        notes[1] = notes[2] = droneRoot;
        notes[3] = droneRoot - 12;
    }
    for (int k = 0; k < 4; ++k)
    {
        const float y = a.getCentreY() - 12 + (float) k * 8;
        float lvl = notes[k] >= 0 ? noteLevel(notes[k]) : bandLevel(24 + k * 24, 47 + k * 24);
        if (notes[k] < 0 && k == 0) lvl = std::max(lvl, bandLevel(0, 23));
        const float amp = lvl * 2.6f * std::sin(phase * (0.5f + 0.13f * (float) k));
        juce::Path s;
        s.startNewSubPath(bridgeX, y);
        s.quadraticTo(0.5f * (bridgeX + a.getRight()), y + amp, a.getRight() - 4, y);
        g.setColour(Colours::steel.interpolatedWith(Colours::glow, lvl).withAlpha(0.7f + 0.3f * lvl));
        g.strokePath(s, juce::PathStrokeType(k == 3 ? 2.0f : 1.4f));
        if (lvl > 0.05f)
        {
            // the buzz at the bridge
            g.setColour(Colours::glow.withAlpha(0.45f * lvl));
            g.fillEllipse(bridgeX - 9, y - 4, 18, 8);
        }
    }
}

//==============================================================================
PhysicalStringsEditor::PhysicalStringsEditor(PhysicalStringsProcessor& p)
    : AudioProcessorEditor(p), proc(p), view(p),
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
        b.setTooltip(modelDescription(m));
        b.onClick = [this, m] { proc.setParam(P_MODEL, (float) m); };
        addAndMakeVisible(b);
    }

    addAndMakeVisible(view);
    for (auto* s : { &exciterSec, &resonatorSec, &droneSec, &spaceSec }) addAndMakeVisible(*s);

    auto mk = [this](std::unique_ptr<Knob>& k, juce::Component& parent, int idx, const char* label, const char* tip)
    {
        k = std::make_unique<Knob>(proc, idx, label, tip);
        parent.addAndMakeVisible(*k);
    };
    mk(hardness, exciterSec, P_HARDNESS, "Hardness", "Soft to hard: felt or yarn to rubber, finger pad to nail. Harder is brighter");
    mk(position, exciterSec, P_POSITION, "Position", "Where the tine, bar or string is struck or plucked: changes which overtones speak");
    mk(noise, exciterSec, P_NOISE, "Contact", "Contact noise: pin click, thumb, finger or mallet sound");
    mk(velsens, exciterSec, P_VELSENS, "Velocity", "How much playing harder gets louder and brighter");
    mk(release, exciterSec, P_RELEASE, "Release", "How fast key up damps the note. All the way up: Ring, the note rings out like the real instrument");
    poly = std::make_unique<ChoiceBox>(proc, P_POLY, "Voices");
    exciterSec.addAndMakeVisible(*poly);

    mk(decay, resonatorSec, P_DECAY, "Decay", "How long notes ring");
    mk(damping, resonatorSec, P_DAMPING, "Damping", "How fast the upper overtones die away: low is glassy, high is woody and soft");
    mk(character, resonatorSec, P_CHARACTER, "Character", "");
    mk(body, resonatorSec, P_BODY, "Body", "Resonance of the box, frame, gourd or soundboard");
    mk(tune, resonatorSec, P_TUNE, "Tune", "Master tuning in cents");
    mk(drift, resonatorSec, P_DRIFT, "Drift", "Slow pitch wobble: an old music-box motor or a worn tape");

    droneButton.setClickingTogglesState(true);
    droneButton.setTooltip("Drone: hold a key and the four strings are plucked in a cycle, tanpura style. The lowest held key is Sa");
    droneSec.addAndMakeVisible(droneButton);
    droneAtt = std::make_unique<ButtonAtt>(proc.apvts, paramDefs()[P_DRONE].id, droneButton);
    mk(droneRate, droneSec, P_DRONERATE, "Cycle", "Seconds for one round of the four strings");
    droneTuning = std::make_unique<ChoiceBox>(proc, P_DRONETUNING, "First String");
    droneSec.addAndMakeVisible(*droneTuning);
    droneHint.setText("Strings: first, Sa, Sa, low Sa. Pa suits most ragas; Ma for ragas without Pa; Ni for a few.", juce::dontSendNotification);
    droneHint.setFont(juce::Font(juce::FontOptions(11.5f)));
    droneHint.setColour(juce::Label::textColourId, Colours::textDim);
    droneHint.setJustificationType(juce::Justification::centredLeft);
    droneSec.addAndMakeVisible(droneHint);

    mk(reverb, spaceSec, P_REVERB, "Reverb", "Amount of room");
    mk(roomsize, spaceSec, P_ROOMSIZE, "Room Size", "A small wooden room up to a hall");
    mk(width, spaceSec, P_WIDTH, "Width", "Stereo width");
    mk(spread, spaceSec, P_SPREAD, "Spread", "Low notes to the left, high to the right, like sitting at the instrument");
    mk(tone, spaceSec, P_TONE, "Tone", "Darker to brighter");
    mk(level, spaceSec, P_LEVEL, "Level", "Output level");

    keyboard.setAvailableRange(24, 108);
    keyboard.setLowestVisibleKey(36);
    keyboard.setColour(juce::MidiKeyboardComponent::keyDownOverlayColourId, Colours::accent.withAlpha(0.8f));
    keyboard.setColour(juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, Colours::accent.withAlpha(0.3f));
    keyboard.setColour(juce::MidiKeyboardComponent::whiteNoteColourId, Colours::ivory);
    keyboard.setColour(juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour(0xff10131a));
    keyboard.setColour(juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour(0xff7c8292));
    keyboard.setColour(juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha(0.3f));
    keyboard.setOctaveForMiddleC(3); // Ableton's naming: C3 = MIDI 60
    addAndMakeVisible(keyboard);

    proc.addChangeListener(this);
    refreshPresetBox();
    setSize(1000, 700);
    updateForModel();
    startTimerHz(30);
}

PhysicalStringsEditor::~PhysicalStringsEditor()
{
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void PhysicalStringsEditor::paint(juce::Graphics& g)
{
    g.fillAll(Colours::bg);
    auto top = getLocalBounds().removeFromTop(52);
    g.setColour(Colours::panel.darker(0.2f));
    g.fillRect(top);
    g.setColour(Colours::panelEdge);
    g.drawHorizontalLine(52, 0, (float) getWidth());
    g.setColour(Colours::ivory);
    g.setFont(juce::Font(juce::FontOptions(juce::Font::getDefaultSerifFontName(), 24.0f, juce::Font::bold)));
    g.drawText("Physical Strings", top.withTrimmedLeft(18).withWidth(240), juce::Justification::centredLeft);
    g.setColour(Colours::textDim);
    g.setFont(juce::Font(juce::FontOptions(11.0f)));
    g.drawText("OLAUDIO  MODELS", top.withTrimmedLeft(222).withWidth(120), juce::Justification::centredLeft);
}

void PhysicalStringsEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop(52).reduced(12, 12);
    loadButton.setBounds(top.removeFromRight(56));
    top.removeFromRight(6);
    saveButton.setBounds(top.removeFromRight(56));
    top.removeFromRight(10);
    nextButton.setBounds(top.removeFromRight(28));
    top.removeFromRight(4);
    presetBox.setBounds(top.removeFromRight(260));
    top.removeFromRight(4);
    prevButton.setBounds(top.removeFromRight(28));

    r.reduce(12, 8);
    auto tabs = r.removeFromTop(32);
    const int tw = (tabs.getWidth() - (kNumModels - 1) * 6) / kNumModels;
    for (int m = 0; m < kNumModels; ++m)
    {
        modelButtons[(size_t) m].setBounds(tabs.removeFromLeft(tw));
        tabs.removeFromLeft(6);
    }
    r.removeFromTop(8);
    view.setBounds(r.removeFromTop(196));
    r.removeFromTop(8);
    auto keys = r.removeFromBottom(90);
    keyboard.setBounds(keys);
    keyboard.setKeyWidth((float) keys.getWidth() / 43.0f);
    r.removeFromBottom(8);

    const int gap = 8;
    const int sw = (r.getWidth() - 3 * gap) / 4;
    Section* secs[] = { &exciterSec, &resonatorSec, &droneSec, &spaceSec };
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
    layout(exciterSec, { hardness.get(), position.get(), noise.get(), velsens.get(), release.get(), poly.get() });
    layout(resonatorSec, { decay.get(), damping.get(), character.get(), body.get(), tune.get(), drift.get() });
    layout(spaceSec, { reverb.get(), roomsize.get(), width.get(), spread.get(), tone.get(), level.get() });

    auto d = droneSec.getLocalBounds().reduced(10, 4).withTrimmedTop(22);
    auto row = d.removeFromTop(d.getHeight() / 2);
    const int col = row.getWidth() / 3;
    droneButton.setBounds(row.removeFromLeft(col).withSizeKeepingCentre(col - 8, 34));
    droneRate->setBounds(row.removeFromLeft(col));
    droneTuning->setBounds(row);
    droneHint.setBounds(d.reduced(2, 6));
}

void PhysicalStringsEditor::updateForModel()
{
    const int m = juce::jlimit(0, kNumModels - 1, (int) proc.value(P_MODEL));
    for (int i = 0; i < kNumModels; ++i) modelButtons[(size_t) i].setToggleState(i == m, juce::dontSendNotification);
    character->setLabel(characterLabel(m));
    character->slider.setTooltip(characterTip(m));
    hardness->setLabel(hardnessLabel(m));
    shownModel = m;
}

void PhysicalStringsEditor::timerCallback()
{
    if ((int) proc.value(P_MODEL) != shownModel) updateForModel();
    view.tick();
}

void PhysicalStringsEditor::refreshPresetBox()
{
    presetBox.clear(juce::dontSendNotification);
    const auto& presets = factoryPresets();
    juce::String lastCat;
    for (int i = 0; i < (int) presets.size(); ++i)
    {
        const juce::String cat = presets[(size_t) i].category;
        if (cat != lastCat) { presetBox.addSectionHeading(cat); lastCat = cat; }
        presetBox.addItem(presets[(size_t) i].name, i + 1);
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

void PhysicalStringsEditor::stepPreset(int delta)
{
    const int n = proc.getNumPrograms();
    proc.applyFactoryPreset(((proc.getCurrentProgram() + delta) % n + n) % n);
}

void PhysicalStringsEditor::savePreset()
{
    const auto dir = PhysicalStringsProcessor::userPresetDirectory();
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser>("Save preset", dir.getChildFile(proc.getPresetName() + ".pspreset"), "*.pspreset");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f == juce::File()) return;
                             proc.saveUserPreset(f.withFileExtension(".pspreset"));
                             refreshPresetBox();
                         });
}

void PhysicalStringsEditor::importPreset()
{
    chooser = std::make_unique<juce::FileChooser>("Load preset", PhysicalStringsProcessor::userPresetDirectory(), "*.pspreset");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [this](const juce::FileChooser& fc)
                         {
                             auto f = fc.getResult();
                             if (f.existsAsFile()) proc.loadUserPreset(f);
                         });
}
} // namespace ps::ui
