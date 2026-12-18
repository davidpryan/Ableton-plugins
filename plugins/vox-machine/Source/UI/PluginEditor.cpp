#include "PluginEditor.h"

using namespace vm;
using namespace vmui;

// ============================================================ look and feel

const juce::Colour VoxLookAndFeel::bg { 0xff121218 };
const juce::Colour VoxLookAndFeel::panel { 0xff1c1c26 };
const juce::Colour VoxLookAndFeel::panelEdge { 0xff2d2d3c };
const juce::Colour VoxLookAndFeel::text { 0xffe8e6f0 };
const juce::Colour VoxLookAndFeel::dim { 0xff8a879c };
const juce::Colour VoxLookAndFeel::accent { 0xffff4fa3 };  // magenta
const juce::Colour VoxLookAndFeel::accent2 { 0xff38d6e8 }; // cyan
const juce::Colour VoxLookAndFeel::warm { 0xffffb347 };

VoxLookAndFeel::VoxLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, bg);
    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff262633));
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, panelEdge);
    setColour (juce::ComboBox::arrowColourId, accent2);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1e1e29));
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (juce::PopupMenu::headerTextColourId, accent2);
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff262633));
    setColour (juce::TextButton::buttonOnColourId, accent);
    setColour (juce::TextButton::textColourOffId, dim);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
}

juce::Label* VoxLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (juce::Font (juce::FontOptions (11.5f)));
    l->setColour (juce::Label::textColourId, dim);
    l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}

void VoxLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const auto c = area.getCentre();
    const float angle = start + pos * (end - start);
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (start + end) * 0.5f : start;

    g.setColour (juce::Colour (0xff0d0d12));
    g.fillEllipse (c.x - r * 0.78f, c.y - r * 0.78f, r * 1.56f, r * 1.56f);

    juce::Path track;
    track.addCentredArc (c.x, c.y, r * 0.92f, r * 0.92f, 0, start, end, true);
    g.setColour (panelEdge);
    g.strokePath (track, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path val;
    val.addCentredArc (c.x, c.y, r * 0.92f, r * 0.92f, 0, juce::jmin (from, angle), juce::jmax (from, angle), true);
    juce::ColourGradient grad (accent2, c.x - r, c.y, accent, c.x + r, c.y, false);
    g.setGradientFill (grad);
    g.strokePath (val, juce::PathStrokeType (3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (juce::Colour (0xff2a2a37));
    g.fillEllipse (c.x - r * 0.62f, c.y - r * 0.62f, r * 1.24f, r * 1.24f);
    juce::Path tick;
    tick.addRoundedRectangle (-1.5f, -r * 0.6f, 3.0f, r * 0.32f, 1.5f);
    g.setColour (text);
    g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void VoxLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (accent, r.getX(), r.getY(), accent.darker (0.35f), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 6.0f);
    }
    else
    {
        g.setColour (juce::Colour (0xff262633).brighter (over ? 0.12f : 0.0f).darker (down ? 0.2f : 0.0f));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (r, 6.0f, 1.0f);
    }
}

void VoxLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? juce::Colours::white : text.withAlpha (0.8f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), juce::Justification::centred, 1);
}

void VoxLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().withSizeKeepingCentre (46.0f, 22.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? accent : juce::Colour (0xff2a2a37).brighter (over ? 0.1f : 0.0f));
    g.fillRoundedRectangle (r, 11.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (r, 11.0f, 1.0f);
    const float d = 16.0f;
    const float kx = on ? r.getRight() - d - 3.0f : r.getX() + 3.0f;
    g.setColour (on ? juce::Colours::white : dim);
    g.fillEllipse (kx, r.getCentreY() - d * 0.5f, d, d);
}

void VoxLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (r, 5.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (accent2);
    g.fillPath (arrow);
}

// ============================================================ spectrum view

void SpectrumView::tick()
{
    auto& e = proc.engine;
    count = juce::jlimit (1, VoxEngine::kDisplayBands, e.displayBandCount());
    for (int i = 0; i < count; ++i)
    {
        const float db = juce::jlimit (-72.0f, 0.0f, 20.0f * std::log10 (e.displayBand (i) + 1.0e-6f) + 6.0f);
        const float v = (db + 72.0f) / 72.0f;
        bars[(size_t) i] = v > bars[(size_t) i] ? v : bars[(size_t) i] * 0.8f + v * 0.2f;
        peaks[(size_t) i] = juce::jmax (bars[(size_t) i], peaks[(size_t) i] - 0.012f);
    }
    voice = e.voiceLevel();
    carrier = e.carrierLevel();
    out = e.outputLevel();
    tracked = e.trackedMidi();
    int notes[8];
    const int c = e.heldNotes (notes, 8);
    std::sort (notes, notes + c);
    juce::StringArray names;
    for (int i = 0; i < c; ++i) names.add (juce::MidiMessage::getMidiNoteName (notes[i], true, true, 3));
    notesText = names.joinIntoString ("  ");
    repaint();
}

void SpectrumView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff0b0b10));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (VoxLookAndFeel::panelEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);

    auto meters = r.removeFromRight (120.0f).reduced (14.0f, 16.0f);
    auto plot = r.reduced (16.0f, 14.0f);
    auto labelRow = plot.removeFromBottom (14.0f);

    // grid lines every 12 dB
    g.setColour (juce::Colour (0x10ffffff));
    for (int i = 1; i < 6; ++i)
    {
        const float y = plot.getY() + plot.getHeight() * (float) i / 6.0f;
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
    }

    const float bw = plot.getWidth() / (float) count;
    for (int i = 0; i < count; ++i)
    {
        const float h = plot.getHeight() * bars[(size_t) i];
        auto bar = juce::Rectangle<float> (plot.getX() + bw * (float) i + 1.5f, plot.getBottom() - h, juce::jmax (1.0f, bw - 3.0f), h);
        const float t = (float) i / (float) juce::jmax (1, count - 1);
        g.setGradientFill (juce::ColourGradient (VoxLookAndFeel::accent2.interpolatedWith (VoxLookAndFeel::accent, t), bar.getX(), plot.getBottom(),
                                                 VoxLookAndFeel::accent.interpolatedWith (VoxLookAndFeel::warm, t * 0.5f), bar.getX(), plot.getY(), false));
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        const float py = plot.getBottom() - plot.getHeight() * peaks[(size_t) i];
        g.fillRect (bar.getX(), py - 1.0f, bar.getWidth(), 2.0f);
    }

    g.setFont (juce::Font (juce::FontOptions (10.5f)));
    g.setColour (VoxLookAndFeel::dim);
    for (const auto& [hz, label] : { std::pair { 100.0f, "100" }, { 300.0f, "300" }, { 1000.0f, "1k" }, { 3000.0f, "3k" }, { 10000.0f, "10k" } })
    {
        // bands are log spaced from ~90 Hz to ~11 kHz
        const float t = std::log (hz / 90.0f) / std::log (11000.0f / 90.0f);
        g.drawText (label, juce::Rectangle<float> (plot.getX() + t * plot.getWidth() - 20.0f, labelRow.getY(), 40.0f, 14.0f), juce::Justification::centred);
    }

    // notes / tracked pitch
    g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
    juce::String top;
    if (tracked > 0.0f) top = "Voice " + juce::MidiMessage::getMidiNoteName (juce::roundToInt (tracked), true, true, 3) + "   ";
    top += notesText.isEmpty() ? juce::String ("no carrier notes") : notesText;
    g.setColour (notesText.isEmpty() ? VoxLookAndFeel::dim : VoxLookAndFeel::text);
    g.drawText (top, plot.withHeight (20.0f).translated (4.0f, 0), juce::Justification::left);

    // meters
    const char* names[3] = { "VOICE", "CARR", "OUT" };
    const float vals[3] = { voice, carrier, out };
    const float mw = meters.getWidth() / 3.0f;
    for (int m = 0; m < 3; ++m)
    {
        auto col = juce::Rectangle<float> (meters.getX() + mw * (float) m, meters.getY(), mw, meters.getHeight());
        auto label = col.removeFromBottom (14.0f);
        auto track = col.withSizeKeepingCentre (10.0f, col.getHeight());
        g.setColour (juce::Colour (0xff1d1d27));
        g.fillRoundedRectangle (track, 3.0f);
        const float db = m == 1 ? (vals[m] - 1.0f) * 60.0f : 20.0f * std::log10 (vals[m] + 1.0e-6f);
        const float v = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        auto fill = track.withTop (track.getBottom() - track.getHeight() * v);
        g.setColour (m == 1 ? VoxLookAndFeel::accent2 : (db > -1.0f ? VoxLookAndFeel::warm : VoxLookAndFeel::accent));
        g.fillRoundedRectangle (fill, 3.0f);
        g.setColour (VoxLookAndFeel::dim);
        g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold)));
        g.drawText (names[m], label, juce::Justification::centred);
    }
}

// ============================================================ editor

namespace
{
const char* hintFor (const juce::String& id)
{
    static const std::pair<const char*, const char*> hints[] = {
        { "mode", "Vocoder: classic band vocoder. Talkbox: the carrier is shaped by your mouth's resonances (LPC). Choir: talkbox plus choir vowels, stacks and ensemble." },
        { "carrier", "Where the notes come from: MIDI into this plug-in, a synth that follows your sung pitch, or a track in the sidechain input." },
        { "wave", "Carrier waveform. Buzz is the brightest and most talkbox-like; Hybrid sits between saw and square." },
        { "voices", "Unison oscillators per note, spread across the stereo field. More voices = thicker, choir-like." },
        { "detune", "Spread of the unison voices in cents." },
        { "octave", "Transposes the carrier synth in octaves." },
        { "glide", "Portamento time between notes." },
        { "attack", "Carrier note fade-in." },
        { "release", "Carrier note fade-out after you let go." },
        { "noise", "Adds breath noise to the carrier, so consonants come through clearer." },
        { "key", "Follow voice: the key your sung pitch is snapped to." },
        { "scale", "Follow voice: the scale your sung pitch is snapped to. Chromatic = nearest semitone." },
        { "chord", "Follow voice: chord built on the sung note (diatonic in the chosen scale)." },
        { "bands", "Vocoder bands. Fewer = retro and robotic, more = clearer words." },
        { "formant", "Shifts the vocal resonances down (bigger, darker) or up (smaller, brighter) without changing pitch." },
        { "envattack", "Vocoder: how fast bands open. Short is crisp, long is smeared." },
        { "envrelease", "Vocoder: how fast bands close. Longer gives a pad-like tail." },
        { "emphasis", "Vocoder: tilts the bands brighter for intelligibility." },
        { "bandwidth", "Vocoder: narrow bands are resonant and synthetic, wide bands are smoother." },
        { "sibilance", "Passes your S, T and K sounds through so words stay intelligible." },
        { "vowel", "Choir: the sung vowel, morphing A - E - I - O - U." },
        { "vowelmix", "Choir: blends the fixed choir vowel with the vowel shapes of your own voice." },
        { "hold", "Choir: keeps singing the vowel when you stop, so held MIDI notes become a choir pad." },
        { "stack", "Adds octave or fifth layers to every carrier note." },
        { "stacklevel", "Level of the stacked layers." },
        { "vibrato", "Per-voice vibrato and pitch drift, like real singers." },
        { "ensemble", "Three-phase ensemble chorus for width and shimmer." },
        { "width", "Stereo width of the processed voice: 0 is mono, 50% natural, 100% extra wide." },
        { "freeze", "Holds the current vowel shape: keep playing notes and the frozen voice sings them." },
        { "dry", "Mixes in your unprocessed voice." },
        { "output", "Output level." },
    };
    for (const auto& [k, v] : hints)
        if (id == k) return v;
    return "";
}
} // namespace

juce::Component* VoxMachineEditor::Control::main() const
{
    if (slider) return slider.get();
    if (combo) return combo.get();
    return toggle.get();
}

VoxMachineEditor::Control& VoxMachineEditor::addControl (const juce::String& id)
{
    auto c = std::make_unique<Control>();
    c->id = id;
    const auto& t = paramTable();
    const ParamInfo* info = nullptr;
    for (const auto& p : t)
        if (id == p.id) info = &p;
    jassert (info != nullptr);

    c->label = std::make_unique<juce::Label> (juce::String(), juce::String (id == "hold" ? "Hold" : info->name).toUpperCase());
    c->label->setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
    c->label->setColour (juce::Label::textColourId, VoxLookAndFeel::dim);
    c->label->setJustificationType (juce::Justification::centred);
    c->label->setMinimumHorizontalScale (0.6f);
    c->label->setInterceptsMouseClicks (false, false);
    content.addAndMakeVisible (*c->label);

    if (info->type == PType::Choice)
    {
        c->combo = std::make_unique<juce::ComboBox>();
        for (int i = 0; i < info->numChoices; ++i) c->combo->addItem (info->choices[i], i + 1);
        c->cAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, *c->combo);
        content.addAndMakeVisible (*c->combo);
    }
    else if (info->type == PType::Bool)
    {
        c->toggle = std::make_unique<juce::ToggleButton>();
        c->bAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, *c->toggle);
        content.addAndMakeVisible (*c->toggle);
    }
    else
    {
        c->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
        c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 16);
        c->slider->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        c->sAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, *c->slider);
        if (info->type == PType::Float) c->slider->setDoubleClickReturnValue (true, info->def);
        content.addAndMakeVisible (*c->slider);
    }
    c->main()->getProperties().set ("hint", hintFor (id));
    c->main()->addMouseListener (this, true);
    controls.push_back (std::move (c));
    return *controls.back();
}

VoxMachineEditor::Control* VoxMachineEditor::find (const juce::String& id)
{
    for (auto& c : controls)
        if (c->id == id) return c.get();
    return nullptr;
}

VoxMachineEditor::VoxMachineEditor (VoxMachineProcessor& p)
    : AudioProcessorEditor (p), proc (p), spectrum (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.setSize (kW, kH);
    content.addAndMakeVisible (spectrum);

    panels = {
        { "CARRIER SYNTH", { "wave", "voices", "detune", "octave", "glide", "attack", "release", "noise" }, {} },
        { "VOICE", { "bands", "formant", "envattack", "envrelease", "emphasis", "bandwidth", "sibilance", "freeze" }, {} },
        { "CHOIR + STACK", { "vowel", "vowelmix", "hold", "stack", "stacklevel", "vibrato", "ensemble", "" }, {} },
        { "FOLLOW + OUTPUT", { "key", "scale", "chord", "", "width", "dry", "output", "" }, {} },
    };
    for (auto& pn : panels)
        for (auto& id : pn.ids)
            if (id.isNotEmpty()) addControl (id);

    // mode and carrier selectors are segmented buttons bound to the choice parameters
    for (int i = 0; i < 3; ++i)
    {
        auto setup = [this] (juce::TextButton& b, const char* name, const char* paramId, int index) {
            b.setButtonText (name);
            b.setClickingTogglesState (false);
            b.onClick = [this, paramId, index] { setChoice (paramId, index); };
            b.getProperties().set ("hint", hintFor (paramId));
            b.addMouseListener (this, false);
            content.addAndMakeVisible (b);
        };
        setup (modeButtons[(size_t) i], kModeNames[i], "mode", i);
        setup (carrierButtons[(size_t) i], kCarrierNames[i], "carrier", i);
    }

    buildPresetMenu();
    presetBox.onChange = [this] {
        const int id = presetBox.getSelectedId();
        if (id > 0 && id - 1 != proc.currentPreset.load()) proc.applyFactoryPreset (id - 1);
    };
    prevPreset.onClick = [this] { proc.applyFactoryPreset ((proc.currentPreset.load() + proc.getNumPrograms() - 1) % proc.getNumPrograms()); };
    nextPreset.onClick = [this] { proc.applyFactoryPreset ((proc.currentPreset.load() + 1) % proc.getNumPrograms()); };
    content.addAndMakeVisible (presetBox);
    content.addAndMakeVisible (prevPreset);
    content.addAndMakeVisible (nextPreset);

    keyboard.setAvailableRange (36, 84);
    keyboard.setLowestVisibleKey (36);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, VoxLookAndFeel::accent.withAlpha (0.7f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, VoxLookAndFeel::accent2.withAlpha (0.3f));
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9d6e4));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1a1a22));
    keyboard.setWantsKeyboardFocus (false);
    keyboard.getProperties().set ("hint", "Click to play the carrier synth while you sing (MIDI synth carrier).");
    keyboard.addMouseListener (this, true);
    keyState.addListener (this);
    content.addAndMakeVisible (keyboard);

    setResizable (true, true);
    setResizeLimits (kW * 7 / 10, kH * 7 / 10, kW * 2, kH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kW / (double) kH);
    setSize (kW, kH);
    sendLookAndFeelChange(); // children were constructed before they could see our look and feel
    for (auto& c : controls)
        if (c->slider) c->slider->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    layoutContent();
    timerCallback();
    startTimerHz (30);
}

VoxMachineEditor::~VoxMachineEditor()
{
    stopTimer();
    keyState.removeListener (this);
    setLookAndFeel (nullptr);
}

void VoxMachineEditor::buildPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    const auto& ps = factoryPresets();
    juce::String bank;
    for (size_t i = 0; i < ps.size(); ++i)
    {
        if (ps[i].bank != bank.toStdString())
        {
            bank = ps[i].bank;
            presetBox.addSectionHeading (bank);
        }
        presetBox.addItem (ps[i].name, (int) i + 1);
    }
}

void VoxMachineEditor::setChoice (const char* id, int index)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) index));
        prm->endChangeGesture();
    }
}

void VoxMachineEditor::handleNoteOn (juce::MidiKeyboardState*, int, int note, float) { proc.previewNote (note, true); }
void VoxMachineEditor::handleNoteOff (juce::MidiKeyboardState*, int, int note, float) { proc.previewNote (note, false); }

void VoxMachineEditor::mouseEnter (const juce::MouseEvent& e)
{
    for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
    {
        const auto h = c->getProperties()["hint"].toString();
        if (h.isNotEmpty()) { hint = h; repaint(); return; }
    }
}

void VoxMachineEditor::mouseExit (const juce::MouseEvent&)
{
    hint.clear();
    repaint();
}

void VoxMachineEditor::updateRelevance()
{
    const int mode = (int) proc.apvts.getRawParameterValue ("mode")->load();
    const int carrier = (int) proc.apvts.getRawParameterValue ("carrier")->load();
    for (int i = 0; i < 3; ++i)
    {
        modeButtons[(size_t) i].setToggleState (i == mode, juce::dontSendNotification);
        carrierButtons[(size_t) i].setToggleState (i == carrier, juce::dontSendNotification);
    }
    auto relevant = [&] (const juce::String& id) {
        if (id == "bands" || id == "bandwidth" || id == "emphasis" || id == "envattack" || id == "envrelease") return mode == ModeVocoder;
        if (id == "vowel" || id == "vowelmix" || id == "hold") return mode == ModeChoir;
        if (id == "key" || id == "scale" || id == "chord") return carrier == CarrierFollow;
        if (id == "wave" || id == "voices" || id == "detune" || id == "octave" || id == "glide" || id == "attack" || id == "release"
            || id == "noise" || id == "stack" || id == "stacklevel" || id == "vibrato")
            return carrier != CarrierSidechain;
        return true;
    };
    for (auto& c : controls)
    {
        const float a = relevant (c->id) ? 1.0f : 0.35f;
        c->main()->setAlpha (a);
        c->label->setAlpha (a);
    }
    keyboard.setAlpha (carrier == CarrierMidi ? 1.0f : 0.35f);

    static const char* help[3] = {
        "Play notes: set a MIDI track's MIDI To to this track (Vox Machine), or click the keys below, and sing.",
        "No MIDI needed: the carrier follows your sung pitch, snapped to Key and Scale, with the chosen Chord.",
        "Pick a synth track in Vox Machine's sidechain input (the arrow at the top of the device); it becomes the carrier.",
    };
    const juce::String h = help[juce::jlimit (0, 2, carrier)];
    if (h != carrierHelp) { carrierHelp = h; repaint(); }
}

void VoxMachineEditor::timerCallback()
{
    spectrum.tick();
    updateRelevance();
    const int cur = proc.currentPreset.load();
    if (cur != shownPreset)
    {
        shownPreset = cur;
        presetBox.setSelectedId (cur + 1, juce::dontSendNotification);
    }
}

void VoxMachineEditor::paint (juce::Graphics& g)
{
    g.fillAll (VoxLookAndFeel::bg);
    const float s = (float) getWidth() / (float) kW;
    g.addTransform (juce::AffineTransform::scale (s));

    // title
    g.setFont (juce::Font (juce::FontOptions (24.0f, juce::Font::bold)));
    g.setGradientFill (juce::ColourGradient (VoxLookAndFeel::accent2, 20, 0, VoxLookAndFeel::accent, 200, 0, false));
    g.drawText ("VOX MACHINE", 20, 12, 220, 32, juce::Justification::left);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.setColour (VoxLookAndFeel::dim);
    g.drawText ("vocoder / talkbox / choir", 22, 40, 220, 14, juce::Justification::left);

    g.setColour (VoxLookAndFeel::dim);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText (carrierHelp, 420, 64, kW - 440, 28, juce::Justification::centredLeft);

    for (const auto& pn : panels)
    {
        auto r = pn.bounds.toFloat();
        g.setColour (VoxLookAndFeel::panel);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (VoxLookAndFeel::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (VoxLookAndFeel::accent2.withAlpha (0.9f));
        g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
        g.drawText (pn.title, pn.bounds.withHeight (26).reduced (12, 0), juce::Justification::centredLeft);
    }

    // hint bar
    g.setColour (juce::Colour (0xff0d0d12));
    g.fillRect (0, kH - 26, kW, 26);
    g.setColour (hint.isEmpty() ? VoxLookAndFeel::dim.withAlpha (0.6f) : VoxLookAndFeel::text.withAlpha (0.85f));
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText (hint.isEmpty() ? juce::String ("Hover a control for help. Double-click a knob to reset it.") : hint,
                16, kH - 26, kW - 32, 26, juce::Justification::centredLeft);
}

void VoxMachineEditor::layoutContent()
{
    // top bar
    presetBox.setBounds (330, 14, 300, 28);
    prevPreset.setBounds (296, 14, 30, 28);
    nextPreset.setBounds (634, 14, 30, 28);
    for (int i = 0; i < 3; ++i) modeButtons[(size_t) i].setBounds (690 + i * 98, 14, 94, 28);
    for (int i = 0; i < 3; ++i) carrierButtons[(size_t) i].setBounds (20 + i * 128, 64, 122, 28);

    spectrum.setBounds (20, 102, kW - 40, 186);

    const int top = 300, ph = 260, gap = 10;
    const int pw = (kW - 40 - gap * 3) / 4;
    for (size_t p = 0; p < panels.size(); ++p)
    {
        auto& pn = panels[p];
        pn.bounds = { 20 + (int) p * (pw + gap), top, pw, ph };
        const int slotH = (ph - 30) / 2;
        for (int row = 0; row < 2; ++row)
        {
            // drop-downs get more room than knobs so their text fits
            float weights[4], sum = 0;
            for (int col = 0; col < 4; ++col)
            {
                const auto& id = pn.ids[(size_t) (row * 4 + col)];
                auto* c = id.isNotEmpty() ? find (id) : nullptr;
                weights[col] = (c != nullptr && c->combo) ? 1.7f : 1.0f;
                sum += weights[col];
            }
            float x = (float) pn.bounds.getX() + 6.0f;
            const float avail = (float) (pw - 12);
            for (int col = 0; col < 4; ++col)
            {
                const int w = (int) (avail * weights[col] / sum);
                const auto& id = pn.ids[(size_t) (row * 4 + col)];
                juce::Rectangle<int> slot ((int) x, pn.bounds.getY() + 28 + row * slotH, w, slotH);
                x += (float) w;
                if (id.isEmpty()) continue;
                auto* c = find (id);
                c->label->setBounds (slot.removeFromTop (18));
                if (c->slider) c->slider->setBounds (slot.withHeight (juce::jmin (slot.getHeight(), w + 18)).reduced (1, 2));
                else if (c->combo) c->combo->setBounds (slot.withSizeKeepingCentre (w - 6, 26).translated (0, -20));
                else c->toggle->setBounds (slot.withSizeKeepingCentre (w - 6, 30).translated (0, -20));
            }
        }
    }

    keyboard.setBounds (20, top + ph + 10, kW - 40, kH - 26 - (top + ph + 10) - 8);
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 29.0f); // 36..84 = 29 white keys
}

void VoxMachineEditor::resized()
{
    const float s = (float) getWidth() / (float) kW;
    content.setTransform (juce::AffineTransform::scale (s));
    content.setBounds (0, 0, kW, kH);
}
