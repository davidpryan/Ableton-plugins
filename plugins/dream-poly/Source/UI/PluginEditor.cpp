#include "PluginEditor.h"
#include <complex>

using namespace dpui;
namespace pid = dp::id;

namespace
{
    const juce::Colour cLfo (0xff4dd0c8), cDco (0xffffa36b), cVcf (0xffb48cff), cEnv (0xffff7eb6), cOut (0xff6bb6ff),
        cArp (0xff8be28b), cVoice (0xffffd166), cLearn (0xffff6b6b);
    constexpr int kCell = 64;
}

// ---------------------------------------------------------------------------------------------
LookAndFeel::LookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff12101c));
    setColour (juce::ComboBox::outlineColourId, panelEdge);
    setColour (juce::ComboBox::textColourId, textBright);
    setColour (juce::ComboBox::arrowColourId, textDim);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a1728));
    setColour (juce::PopupMenu::textColourId, textBright);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff4b3f7a));
    setColour (juce::Label::textColourId, textBright);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff25213a));
    setColour (juce::TooltipWindow::textColourId, textBright);
    setColour (juce::TooltipWindow::outlineColourId, panelEdge);
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff1a1728));
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0f0d18));
    setColour (juce::TextEditor::textColourId, textBright);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float th = juce::jmax (3.f, r * 0.13f), ang = a0 + pos * (a1 - a0);
    juce::Path track; track.addCentredArc (cx, cy, r - th * 0.5f, r - th * 0.5f, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th * 0.5f, r - th * 0.5f, 0, a0 + zero * (a1 - a0), ang, true);
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 1.6f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3558), cx, cy - ir, juce::Colour (0xff17141f), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawEllipse (cx - ir, cy - ir, ir * 2, ir * 2, 1.f);
    juce::Path p; p.addRoundedRectangle (-1.6f, -ir + 1.5f, 3.2f, ir * 0.5f, 1.4f);
    g.setColour (juce::Colours::white); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (col.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    const auto col = b.findColour (juce::TextButton::buttonOnColourId);
    g.setColour (on ? col.withAlpha (0.28f) : juce::Colour (0xff12101c).brighter (over ? 0.12f : 0.f).brighter (down ? 0.1f : 0.f));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (on ? col : panelEdge);
    g.drawRoundedRectangle (r, 5.f, 1.2f);
}

void LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
    g.setColour (b.getToggleState() ? b.findColour (juce::TextButton::buttonOnColourId).brighter (0.4f) : textBright);
    g.drawText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), juce::Justification::centred, true);
}

void LookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& cb)
{
    auto r = juce::Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (1.f);
    g.setColour (cb.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 5.f);
    g.setColour (cb.findColour (juce::ComboBox::outlineColourId)); g.drawRoundedRectangle (r, 5.f, 1.2f);
    juce::Path arrow; const float ax = (float) w - 13.f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour (textDim); g.fillPath (arrow);
}

void LookAndFeel::positionComboBoxText (juce::ComboBox& cb, juce::Label& l)
{
    l.setBounds (6, 1, cb.getWidth() - 24, cb.getHeight() - 2);
    l.setFont (getComboBoxFont (cb));
}

// ---------------------------------------------------------------------------------------------
EnvView::EnvView (juce::AudioProcessorValueTreeState& a, juce::StringArray i, juce::Colour c) : apvts (a), ids (std::move (i)), col (c) {}

void EnvView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.f);
    g.setColour (juce::Colour (0xff100e19)); g.fillRoundedRectangle (r, 5.f);
    g.setColour (panelEdge); g.drawRoundedRectangle (r, 5.f, 1.f);
    auto val = [this] (int i) { return apvts.getRawParameterValue (ids[i])->load(); };
    const float a = val (0), d = val (1), s = val (2), rel = val (3);
    auto sq = [] (float t) { return std::sqrt (t); };
    const float wa = sq (a), wd = sq (d), wr = sq (rel), hold = 0.6f;
    const float total = wa + wd + hold + wr;
    auto in = r.reduced (6.f, 6.f);
    auto X = [&] (float u) { return in.getX() + u / total * in.getWidth(); };
    auto Y = [&] (float v) { return in.getBottom() - v * in.getHeight(); };
    juce::Path p;
    p.startNewSubPath (X (0), Y (0));
    p.lineTo (X (wa), Y (1));
    for (int i = 1; i <= 12; ++i) { const float t = (float) i / 12.f; p.lineTo (X (wa + wd * t), Y (s + (1.f - s) * std::exp (-4.6f * t))); }
    p.lineTo (X (wa + wd + hold), Y (s));
    for (int i = 1; i <= 12; ++i) { const float t = (float) i / 12.f; p.lineTo (X (wa + wd + hold + wr * t), Y (s * std::exp (-4.6f * t))); }
    auto fill = p; fill.lineTo (X (total), Y (0)); fill.closeSubPath();
    g.setColour (col.withAlpha (0.18f)); g.fillPath (fill);
    g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.8f));
}

FilterView::FilterView (juce::AudioProcessorValueTreeState& a, juce::Colour c) : apvts (a), col (c) {}

void FilterView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.f);
    g.setColour (juce::Colour (0xff100e19)); g.fillRoundedRectangle (r, 5.f);
    g.setColour (panelEdge); g.drawRoundedRectangle (r, 5.f, 1.f);
    const float fc = apvts.getRawParameterValue (pid::cutoff)->load(), res = apvts.getRawParameterValue (pid::res)->load();
    const int hp = (int) apvts.getRawParameterValue (pid::hpf)->load();
    const int model = (int) apvts.getRawParameterValue (pid::filterModel)->load();
    const float morph = apvts.getRawParameterValue (pid::fMorph)->load();
    auto in = r.reduced (6.f, 6.f);
    juce::Path p;
    const int N = 120;
    for (int i = 0; i < N; ++i)
    {
        const float f = 20.f * std::pow (1000.f, (float) i / (float) (N - 1)); // 20 Hz .. 20 kHz
        const float w = f / fc;
        const std::complex<float> jw (0.f, w), one (1.f, 0.f);
        float mag = 1.f;
        switch (model)
        {
            case 0: { auto d = (one + jw) * (one + jw) * (one + jw) * (one + jw) + res * 4.1f; mag = (1.f + res * 0.5f) / std::abs (d); break; }
            case 1: { auto d = (one + jw) * (one + jw) * (one + jw) + res * 8.2f; mag = (1.f + res * 0.5f) / std::abs (d); break; }
            case 2: { auto d = (one + jw) * (one + jw) + res * 3.6f; mag = (1.f + res * 0.5f) / std::abs (d); break; }
            default:
            {
                const float kk = model == 4 ? std::max (0.02f, 2.f - 2.f * res) : 2.f - 2.f * res * 0.97f;
                auto d = jw * jw + kk * jw + one;
                const auto lp = one / d, bp = jw / d * std::min (kk, 1.f) * 1.4f, hpv = jw * jw / d;
                std::complex<float> m = lp;
                if (model == 3) m = morph < 0.5f ? lp + (bp - lp) * (morph * 2.f) : bp + (hpv - bp) * ((morph - 0.5f) * 2.f);
                mag = std::abs (m);
                break;
            }
        }
        if (hp == 2 || hp == 3)
        {
            const float f0 = hp == 2 ? 250.f : 700.f, x = f / f0;
            mag *= (x * x) / std::sqrt (1.f + x * x * x * x);
        }
        const float db = juce::Decibels::gainToDecibels (mag, -60.f);
        const float y = in.getBottom() - juce::jlimit (0.f, 1.f, (db + 48.f) / 66.f) * in.getHeight();
        const float x = in.getX() + (float) i / (float) (N - 1) * in.getWidth();
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    auto fill = p; fill.lineTo (in.getRight(), in.getBottom()); fill.lineTo (in.getX(), in.getBottom()); fill.closeSubPath();
    g.setColour (col.withAlpha (0.16f)); g.fillPath (fill);
    g.setColour (col); g.strokePath (p, juce::PathStrokeType (1.8f));
}

void ScopeView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.f);
    g.setColour (juce::Colour (0xff0b0a12)); g.fillRoundedRectangle (r, 6.f);
    g.setColour (panelEdge); g.drawRoundedRectangle (r, 6.f, 1.f);
    g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    // find a rising zero crossing for a stable trace
    const int size = DreamPolyProcessor::kScopeSize;
    const int wr = proc.scopeWrite.load();
    const int span = 512;
    int start = (wr - size + 1 + size) & (size - 1), best = start;
    for (int i = 0; i < size - span; ++i)
    {
        const float a = proc.scope[(size_t) ((start + i) & (size - 1))], b = proc.scope[(size_t) ((start + i + 1) & (size - 1))];
        if (a < 0.f && b >= 0.f) { best = start + i; break; }
    }
    juce::Path p;
    auto in = r.reduced (4.f, 6.f);
    for (int i = 0; i < span; ++i)
    {
        const float v = proc.scope[(size_t) ((best + i) & (size - 1))];
        const float x = in.getX() + (float) i / (float) (span - 1) * in.getWidth();
        const float y = in.getCentreY() - juce::jlimit (-1.f, 1.f, v) * in.getHeight() * 0.5f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (juce::Colour (0xff7de0ff).withAlpha (0.9f)); g.strokePath (p, juce::PathStrokeType (1.5f));
}

// ---------------------------------------------------------------------------------------------
DreamPolyEditor::DreamPolyEditor (DreamPolyProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      fEnvView (p.apvts, { pid::fA, pid::fD, pid::fS, pid::fR }, cEnv),
      aEnvView (p.apvts, { pid::aA, pid::aD, pid::aS, pid::aR }, cEnv),
      filterView (p.apvts, cVcf), scopeView (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&laf);

    title.setText ("DREAM POLY", juce::dontSendNotification);
    title.setFont (juce::FontOptions (24.f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, juce::Colour (0xffc9b6ff));
    subtitle.setText ("analog-style polyphonic synthesizer", juce::dontSendNotification);
    subtitle.setFont (juce::FontOptions (12.f));
    subtitle.setColour (juce::Label::textColourId, textDim);
    addAndMakeVisible (title); addAndMakeVisible (subtitle);

    // LFO
    addCombo (pid::lfoWave, "LFO waveform.");
    addKnob (pid::lfoRate, "RATE", "LFO speed.", cLfo);
    addKnob (pid::lfoDelay, "DELAY", "Fade-in time of the LFO after each key press.", cLfo);
    addKnob (pid::lfoPitch, "PITCH", "LFO depth on pitch (vibrato). The mod wheel adds more.", cLfo);
    addKnob (pid::lfoFilter, "FILTER", "LFO depth on filter cutoff, in octaves.", cLfo);
    addKnob (pid::lfoAmp, "AMP", "LFO depth on volume (tremolo).", cLfo);
    // DCO
    addCombo (pid::range, "Octave range of the oscillator: 16', 8' or 4'.");
    addKnob (pid::saw, "SAW", "Sawtooth level.", cDco);
    addKnob (pid::pulse, "PULSE", "Pulse/square level.", cDco);
    addKnob (pid::sub, "SUB", "Square one octave below.", cDco);
    addKnob (pid::noise, "NOISE", "White noise level.", cDco);
    addKnob (pid::pw, "PW", "Pulse width.", cDco);
    addKnob (pid::pwm, "PWM", "LFO modulation of the pulse width.", cDco);
    addKnob (pid::tune, "TUNE", "Fine tune in cents.", cDco);
    addCombo (pid::oscModel, "Oscillator model: DCO (Juno), VCO (analog curve + triangle), Sync (hard sync) or Digital FM.");
    addKnob (pid::oscShape, "SHAPE", "Model control. DCO: second detuned saw. VCO: triangle. Sync: slave ratio. Digital FM: FM depth.", cDco);
    // VCF
    addKnob (pid::cutoff, "CUTOFF", "Low-pass filter cutoff (24 dB/oct).", cVcf);
    addKnob (pid::res, "RES", "Resonance. Turn it all the way up and the filter self-oscillates.", cVcf);
    addKnob (pid::fenv, "ENV", "How much the filter envelope opens (or closes, if negative) the filter.", cVcf);
    addKnob (pid::key, "KEY", "Keyboard tracking of the cutoff.", cVcf);
    addKnob (pid::velF, "VEL", "Velocity opens the filter.", cVcf);
    addKnob (pid::drive, "DRIVE", "Filter input saturation.", cVcf);
    addCombo (pid::filterModel, "Filter model: 24 dB ladder, 18 dB diode ladder, 12 dB OTA, state-variable, or MS-20 style.");
    addKnob (pid::fMorph, "MORPH", "State-variable filter only: morph low-pass to band-pass to high-pass.", cVcf);
    // envelopes
    addKnob (pid::fA, "ATTACK", "Filter envelope attack.", cEnv);
    addKnob (pid::fD, "DECAY", "Filter envelope decay.", cEnv);
    addKnob (pid::fS, "SUSTAIN", "Filter envelope sustain.", cEnv);
    addKnob (pid::fR, "RELEASE", "Filter envelope release.", cEnv);
    addKnob (pid::aA, "ATTACK", "Amp envelope attack.", cEnv);
    addKnob (pid::aD, "DECAY", "Amp envelope decay.", cEnv);
    addKnob (pid::aS, "SUSTAIN", "Amp envelope sustain.", cEnv);
    addKnob (pid::aR, "RELEASE", "Amp envelope release.", cEnv);
    addKnob (pid::velA, "VEL", "Velocity sensitivity of the volume.", cEnv);
    addCombo (pid::vca, "VCA: follow the envelope, or a simple gate.");
    // output
    addCombo (pid::hpf, "High-pass filter: Boost adds bass, Flat is off, 250/700 Hz thin the sound.");
    addCombo (pid::chorus, "BBD-style stereo chorus. I and II are the slow modes; I+II is the fast shallow one.");
    addKnob (pid::chorusMix, "MIX", "Chorus amount.", cOut);
    addKnob (pid::volume, "VOLUME", "Master volume.", cOut);
    // arp
    addToggle (pid::arpOn, "ARP", "Arpeggiator on/off. Syncs to the host tempo.", cArp);
    addToggle (pid::arpHold, "HOLD", "Latch the held notes.", cArp);
    addCombo (pid::arpMode, "Arpeggiator pattern.");
    addCombo (pid::arpRate, "Arpeggiator step length.");
    addKnob (pid::arpOct, "OCT", "Octave range of the arpeggio.", cArp);
    addKnob (pid::arpGate, "GATE", "Note length within each step.", cArp);
    addKnob (pid::arpSwing, "SWING", "Delays every second step.", cArp);
    // voices
    addCombo (pid::mode, "Poly: chords. Unison: stacked detuned voices on one note. Mono: single voice.");
    addToggle (pid::legato, "LEGATO", "Mono/Unison: don't retrigger envelopes when playing legato.", cVoice);
    addKnob (pid::voices, "VOICES", "Number of voices (1-8).", cVoice);
    addKnob (pid::uniDetune, "DETUNE", "Unison detune spread.", cVoice);
    addKnob (pid::spread, "SPREAD", "Unison stereo spread.", cVoice);
    addKnob (pid::glide, "GLIDE", "Portamento time.", cVoice);
    addKnob (pid::drift, "DRIFT", "Analog instability: slow random pitch drift per voice.", cVoice);
    addKnob (pid::bend, "BEND", "Pitch bend range in semitones.", cVoice);
    // mpe / quality
    addToggle (pid::mpe, "MPE", "MPE: per-note pitch bend, pressure and slide (CC74) from an MPE controller. Poly mode only.", cOut);
    addCombo (pid::os, "Oversampling of the oscillator and filter. Higher is cleaner, costs more CPU.");
    addKnob (pid::mpeBend, "BEND", "MPE per-note pitch bend range in semitones (MPE default is 48).", cOut);
    addKnob (pid::mpePress, "PRESS", "MPE pressure opens the filter by this many octaves.", cOut);
    addKnob (pid::mpeSlide, "SLIDE", "MPE slide (CC74) moves the cutoff by this many octaves around the centre.", cOut);

    for (auto* v : { &fEnvView, &aEnvView })
        addAndMakeVisible (*v);
    addAndMakeVisible (filterView);
    addAndMakeVisible (scopeView);

    // preset bar
    for (auto* b : { &presetButton, &prevBtn, &nextBtn, &saveBtn, &deleteBtn, &learnBtn, &clearCcBtn })
    {
        b->setColour (juce::TextButton::buttonOnColourId, cLearn);
        addAndMakeVisible (*b);
    }
    presetButton.setColour (juce::TextButton::buttonOnColourId, cVcf);
    presetButton.onClick = [this] { showPresetMenu(); };
    presetButton.setTooltip ("Choose a preset.");
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    saveBtn.onClick = [this] { promptSave(); };
    saveBtn.setTooltip ("Save the current sound as a user preset.");
    deleteBtn.setTooltip ("Delete the current user preset.");
    deleteBtn.onClick = [this]
    {
        if (proc.listUserPresets().contains (proc.currentPresetName)) { proc.deleteUserPreset (proc.currentPresetName); refreshPresetText(); }
    };
    learnBtn.setClickingTogglesState (true);
    learnBtn.setTooltip ("MIDI learn: switch on, click a knob, then move a hardware knob or fader. Right-click a knob to unmap it.");
    learnBtn.onClick = [this] { if (! learnBtn.getToggleState()) proc.learnIndex.store (-1); };
    clearCcBtn.setTooltip ("Remove all MIDI CC mappings.");
    clearCcBtn.onClick = [this] { proc.clearCcMap(); };
    learnStatus.setFont (juce::FontOptions (12.f));
    learnStatus.setColour (juce::Label::textColourId, textDim);
    addAndMakeVisible (learnStatus);

    keyboard.setKeyWidth (24.f);
    keyboard.setAvailableRange (24, 108);
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, cVcf.withAlpha (0.7f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, cVcf.withAlpha (0.3f));
    keyboard.setLowestVisibleKey (36);
    addAndMakeVisible (keyboard);

    refreshPresetText();
    setSize (1480, 614);
    startTimerHz (25);
}

DreamPolyEditor::~DreamPolyEditor()
{
    stopTimer();
    proc.learnIndex.store (-1);
    setLookAndFeel (nullptr);
}

int DreamPolyEditor::paramIndexOf (const juce::String& id) const
{
    auto& ps = proc.getParameters();
    for (int i = 0; i < ps.size(); ++i)
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (ps[i]))
            if (p->paramID == id) return i;
    return -1;
}

DreamPolyEditor::Knob* DreamPolyEditor::addKnob (const char* id, const char* titleText, const char* tip, juce::Colour col)
{
    auto k = std::make_unique<Knob>();
    k->pid = id; k->title = titleText; k->paramIndex = paramIndexOf (id);
    k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k->s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k->s.setColour (juce::Slider::rotarySliderFillColourId, col);
    k->s.setTooltip (tip);
    auto* par = proc.apvts.getParameter (id);
    k->s.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
    k->name.setText (titleText, juce::dontSendNotification);
    k->name.setJustificationType (juce::Justification::centred);
    k->name.setFont (juce::FontOptions (11.f, juce::Font::bold));
    k->name.setColour (juce::Label::textColourId, textDim);
    k->name.setInterceptsMouseClicks (false, false);
    k->value.setJustificationType (juce::Justification::centred);
    k->value.setFont (juce::FontOptions (11.f));
    k->value.setColour (juce::Label::textColourId, col);
    k->value.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (k->s); addAndMakeVisible (k->name); addAndMakeVisible (k->value);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->s);
    k->value.setText (par->getCurrentValueAsText(), juce::dontSendNotification);
    k->s.addMouseListener (this, false);
    auto* raw = k.get();
    knobs[id] = std::move (k);
    return raw;
}

DreamPolyEditor::Combo* DreamPolyEditor::addCombo (const char* id, const char* tip)
{
    auto c = std::make_unique<Combo>();
    auto* par = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
    c->cb.addItemList (par->choices, 1);
    c->cb.setTooltip (tip);
    addAndMakeVisible (c->cb);
    c->att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c->cb);
    auto* raw = c.get();
    combos[id] = std::move (c);
    return raw;
}

DreamPolyEditor::Toggle* DreamPolyEditor::addToggle (const char* id, const char* text, const char* tip, juce::Colour col)
{
    auto t = std::make_unique<Toggle>();
    t->b.setButtonText (text);
    t->b.setClickingTogglesState (true);
    t->b.setColour (juce::TextButton::buttonOnColourId, col);
    t->b.setTooltip (tip);
    addAndMakeVisible (t->b);
    t->att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t->b);
    auto* raw = t.get();
    toggles[id] = std::move (t);
    return raw;
}

// ---------------------------------------------------------------------------------------------
void DreamPolyEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bgTop, 0, 0, bgBottom, 0, (float) getHeight(), false));
    g.fillAll();
    for (auto& s : sections)
    {
        auto r = s.bounds.toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 8.f);
        g.setColour (panelEdge); g.drawRoundedRectangle (r, 8.f, 1.f);
        g.setColour (s.col.withAlpha (0.9f));
        g.fillRoundedRectangle (r.getX() + 8.f, r.getY() + 8.f, 3.f, 14.f, 1.5f);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.setColour (s.col);
        g.drawText (s.title, (int) r.getX() + 16, (int) r.getY() + 6, 150, 18, juce::Justification::centredLeft);
    }
    // meter + voices
    auto m = meterArea.toFloat();
    g.setColour (juce::Colour (0xff100e19)); g.fillRoundedRectangle (m, 3.f);
    const float lv = juce::jlimit (0.f, 1.f, level);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4dd0c8), m.getX(), 0, juce::Colour (0xffff6b6b), m.getRight(), 0, false));
    g.fillRoundedRectangle (m.withWidth (m.getWidth() * lv), 3.f);
    const int vc = proc.voiceCount.load();
    for (int i = 0; i < 8; ++i)
    {
        g.setColour (i < vc ? cVoice : juce::Colour (0xff2c2845));
        g.fillEllipse (m.getX() + (float) i * 14.f, m.getBottom() + 6.f, 8.f, 8.f);
    }
}

void DreamPolyEditor::placeKnobs (juce::Rectangle<int> area, std::initializer_list<const char*> ids)
{
    int x = area.getX();
    for (auto id : ids)
    {
        auto* k = knobs[id].get();
        k->s.setBounds (x + 4, area.getY(), kCell - 8, kCell - 8);
        k->name.setBounds (x, area.getY() + kCell - 8, kCell, 14);
        k->value.setBounds (x, area.getY() + kCell + 5, kCell, 14);
        x += kCell;
    }
}

void DreamPolyEditor::resized()
{
    sections.clear();
    auto area = getLocalBounds().reduced (12, 10);

    // header
    auto head = area.removeFromTop (46);
    title.setBounds (head.removeFromLeft (190).withHeight (30));
    subtitle.setBounds (title.getX() + 2, title.getBottom() - 4, 190, 16);
    auto bar = head.removeFromLeft (560).withTrimmedTop (4).withHeight (30);
    prevBtn.setBounds (bar.removeFromLeft (30)); bar.removeFromLeft (4);
    presetButton.setBounds (bar.removeFromLeft (300)); bar.removeFromLeft (4);
    nextBtn.setBounds (bar.removeFromLeft (30)); bar.removeFromLeft (10);
    saveBtn.setBounds (bar.removeFromLeft (60)); bar.removeFromLeft (4);
    deleteBtn.setBounds (bar.removeFromLeft (50));
    meterArea = juce::Rectangle<int> (getWidth() - 12 - 150, head.getY() + 8, 150, 8);
    area.removeFromTop (6);

    const int gap = 8, rowH = 150;
    auto section = [this] (juce::Rectangle<int> r, const char* t, juce::Colour c) { sections.push_back ({ t, c, r }); return r.reduced (10, 0).withTrimmedTop (30); };

    // row A: LFO | DCO | VCF
    {
        auto row = area.removeFromTop (rowH);
        auto lfo = row.removeFromLeft (5 * kCell + 20);
        auto c = section (lfo, "LFO", cLfo);
        combos[pid::lfoWave]->cb.setBounds (lfo.getRight() - 96, lfo.getY() + 6, 86, 20);
        placeKnobs (c, { pid::lfoRate, pid::lfoDelay, pid::lfoPitch, pid::lfoFilter, pid::lfoAmp });
        row.removeFromLeft (gap);
        auto dco = row.removeFromLeft (8 * kCell + 20);
        c = section (dco, "OSCILLATOR", cDco);
        combos[pid::oscModel]->cb.setBounds (dco.getRight() - 170, dco.getY() + 6, 98, 20);
        combos[pid::range]->cb.setBounds (dco.getRight() - 66, dco.getY() + 6, 56, 20);
        placeKnobs (c, { pid::saw, pid::pulse, pid::sub, pid::noise, pid::pw, pid::pwm, pid::tune, pid::oscShape });
        row.removeFromLeft (gap);
        auto vcf = row;
        c = section (vcf, "FILTER", cVcf);
        combos[pid::filterModel]->cb.setBounds (vcf.getRight() - 110, vcf.getY() + 6, 100, 20);
        placeKnobs (c, { pid::cutoff, pid::res, pid::fenv, pid::key, pid::velF, pid::drive, pid::fMorph });
    }
    area.removeFromTop (gap);
    // row B: filter env | amp env | chorus/out | arp
    {
        auto row = area.removeFromTop (rowH);
        auto fe = row.removeFromLeft (4 * kCell + 20);
        auto c = section (fe, "FILTER ENV", cEnv);
        placeKnobs (c.withTrimmedTop (0), { pid::fA, pid::fD, pid::fS, pid::fR });
        fEnvView.setBounds (fe.getX() + 10, fe.getY() + 30 + kCell + 22, fe.getWidth() - 20, fe.getHeight() - 30 - kCell - 28);
        row.removeFromLeft (gap);
        auto ae = row.removeFromLeft (5 * kCell + 20);
        c = section (ae, "AMP ENV", cEnv);
        placeKnobs (c, { pid::aA, pid::aD, pid::aS, pid::aR, pid::velA });
        combos[pid::vca]->cb.setBounds (ae.getRight() - 70, ae.getY() + 6, 60, 20);
        aEnvView.setBounds (ae.getX() + 10, ae.getY() + 30 + kCell + 22, ae.getWidth() - 20, ae.getHeight() - 30 - kCell - 28);
        row.removeFromLeft (gap);
        auto fx = row.removeFromLeft (2 * kCell + 20 + 40);
        c = section (fx, "CHORUS / OUT", cOut);
        placeKnobs (c, { pid::chorusMix, pid::volume });
        combos[pid::chorus]->cb.setBounds (fx.getX() + 12, fx.getY() + 30 + kCell + 24, 70, 22);
        combos[pid::hpf]->cb.setBounds (fx.getX() + 12 + 76, fx.getY() + 30 + kCell + 24, 80, 22);
        row.removeFromLeft (gap);
        auto arp = row;
        c = section (arp, "ARPEGGIATOR", cArp);
        auto top = juce::Rectangle<int> (arp.getX() + 10, arp.getY() + 6, arp.getWidth() - 20, 22);
        auto tr = top.withTrimmedLeft (104);
        toggles[pid::arpOn]->b.setBounds (tr.removeFromLeft (52)); tr.removeFromLeft (4);
        toggles[pid::arpHold]->b.setBounds (tr.removeFromLeft (52)); tr.removeFromLeft (4);
        combos[pid::arpMode]->cb.setBounds (tr.removeFromLeft (92)); tr.removeFromLeft (4);
        combos[pid::arpRate]->cb.setBounds (tr.removeFromLeft (62));
        placeKnobs (c, { pid::arpOct, pid::arpGate, pid::arpSwing });
    }
    area.removeFromTop (gap);
    // row C: voices | midi learn | scope
    {
        auto row = area.removeFromTop (rowH - 20);
        auto vo = row.removeFromLeft (6 * kCell + 20);
        auto c = section (vo, "VOICES", cVoice);
        combos[pid::mode]->cb.setBounds (vo.getRight() - 214, vo.getY() + 6, 78, 20);
        toggles[pid::legato]->b.setBounds (vo.getRight() - 130, vo.getY() + 6, 70, 20);
        placeKnobs (c, { pid::voices, pid::uniDetune, pid::spread, pid::glide, pid::drift, pid::bend });
        row.removeFromLeft (gap);
        auto ml = row.removeFromLeft (250);
        c = section (ml, "MIDI MAP", cLearn);
        learnBtn.setBounds (c.getX(), c.getY() + 2, 104, 26);
        clearCcBtn.setBounds (c.getX() + 112, c.getY() + 2, 96, 26);
        learnStatus.setBounds (c.getX() - 2, c.getY() + 34, ml.getWidth() - 16, 36);
        row.removeFromLeft (gap);
        auto mp = row.removeFromLeft (3 * kCell + 20);
        c = section (mp, "MPE / OS", cOut);
        toggles[pid::mpe]->b.setBounds (mp.getRight() - 120, mp.getY() + 6, 48, 20);
        combos[pid::os]->cb.setBounds (mp.getRight() - 66, mp.getY() + 6, 56, 20);
        placeKnobs (c, { pid::mpeBend, pid::mpePress, pid::mpeSlide });
        row.removeFromLeft (gap);
        auto fl = row.removeFromLeft (250);
        c = section (fl, "FILTER RESPONSE", cVcf);
        filterView.setBounds (fl.reduced (10, 0).withTrimmedTop (30).withTrimmedBottom (10));
        row.removeFromLeft (gap);
        c = section (row, "SCOPE", cOut);
        scopeView.setBounds (row.reduced (10, 0).withTrimmedTop (30).withTrimmedBottom (10));
    }
    area.removeFromTop (gap);
    keyboard.setBounds (area.removeFromTop (80).reduced (0, 0));
}

// ---------------------------------------------------------------------------------------------
void DreamPolyEditor::mouseDown (const juce::MouseEvent& e)
{
    if (! learnBtn.getToggleState()) return;
    for (auto& kv : knobs)
        if (e.eventComponent == &kv.second->s)
        {
            if (e.mods.isPopupMenu())
            {
                const int cc = proc.ccForParameter (kv.second->paramIndex);
                if (cc >= 0) proc.ccMap[(size_t) cc].store (-1);
            }
            else
                proc.learnIndex.store (kv.second->paramIndex);
            return;
        }
}

void DreamPolyEditor::timerCallback()
{
    level = std::max (proc.outLevel.load(), level * 0.85f);
    for (auto& kv : knobs)
    {
        auto& k = *kv.second;
        if (auto* par = proc.apvts.getParameter (k.pid))
        {
            const auto t = par->getCurrentValueAsText();
            if (k.value.getText() != t) k.value.setText (t, juce::dontSendNotification);
        }
        const int cc = proc.ccForParameter (k.paramIndex);
        const bool waiting = proc.learnIndex.load() == k.paramIndex && k.paramIndex >= 0;
        const juce::String want = waiting ? k.title + " ..." : (cc >= 0 ? k.title + " CC" + juce::String (cc) : k.title);
        if (k.name.getText() != want) k.name.setText (want, juce::dontSendNotification);
        k.name.setColour (juce::Label::textColourId, waiting ? cLearn : (cc >= 0 ? cLearn.withAlpha (0.85f) : textDim));
    }
    if (learnBtn.getToggleState())
    {
        const int li = proc.learnIndex.load();
        learnStatus.setText (li >= 0 ? "Move a controller on your keyboard..."
                                      : (proc.lastLearnedCc.load() >= 0 ? "Mapped CC " + juce::String (proc.lastLearnedCc.load()) + ". Click another knob."
                                                                         : "Click a knob, then move a hardware control. Right-click a knob to unmap it."),
                             juce::dontSendNotification);
    }
    else learnStatus.setText ("Mapped CCs are shown next to the knob names. CC1 is the mod wheel.", juce::dontSendNotification);
    if (lastPresetShown != proc.currentPresetName) refreshPresetText();
    filterView.repaint(); fEnvView.repaint(); aEnvView.repaint(); scopeView.repaint();
    repaint (meterArea.expanded (2, 20));
}

void DreamPolyEditor::refreshPresetText()
{
    lastPresetShown = proc.currentPresetName;
    presetButton.setButtonText (proc.currentPresetName);
    deleteBtn.setEnabled (proc.listUserPresets().contains (proc.currentPresetName));
}

void DreamPolyEditor::applyFactory (int index)
{
    proc.setCurrentProgram (index);
    refreshPresetText();
}

void DreamPolyEditor::showPresetMenu()
{
    juce::PopupMenu menu;
    auto& bank = dp::factoryPresets();
    juce::StringArray cats;
    for (auto& p : bank) cats.addIfNotAlreadyThere (p.category);
    for (auto& c : cats)
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < bank.size(); ++i)
            if (juce::String (bank[i].category) == c)
                sub.addItem (1 + (int) i, bank[i].name, true, proc.getCurrentProgram() == (int) i && proc.currentPresetName == bank[i].name);
        menu.addSubMenu (c, sub);
    }
    auto user = proc.listUserPresets();
    menu.addSeparator();
    if (user.isEmpty())
        menu.addItem (-1, "User presets (none saved yet)", false);
    else
    {
        juce::PopupMenu sub;
        for (int i = 0; i < user.size(); ++i) sub.addItem (1000 + i, user[i], true, user[i] == proc.currentPresetName);
        menu.addSubMenu ("User", sub);
    }
    juce::Component::SafePointer<DreamPolyEditor> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton).withMinimumWidth (presetButton.getWidth()),
        [safe, user] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r >= 1000) { safe->proc.loadUserPreset (user[r - 1000]); safe->refreshPresetText(); }
            else safe->applyFactory (r - 1);
        });
}

void DreamPolyEditor::stepPreset (int dir)
{
    auto user = proc.listUserPresets();
    const int nf = (int) dp::factoryPresets().size();
    int idx = user.indexOf (proc.currentPresetName);
    int cur = idx >= 0 ? nf + idx : proc.getCurrentProgram();
    const int total = nf + user.size();
    cur = (cur + dir + total) % total;
    if (cur >= nf) { proc.loadUserPreset (user[cur - nf]); refreshPresetText(); }
    else applyFactory (cur);
}

void DreamPolyEditor::promptSave()
{
    auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("n", proc.currentPresetName);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<DreamPolyEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r == 1 && safe != nullptr)
        {
            safe->proc.saveUserPreset (w->getTextEditorContents ("n"));
            safe->refreshPresetText();
        }
    }), true);
}
