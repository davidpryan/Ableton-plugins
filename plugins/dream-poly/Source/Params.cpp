#include "Params.h"

namespace dp
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using API = juce::AudioParameterInt;
using APB = juce::AudioParameterBool;
using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

static juce::NormalisableRange<float> skewed (float lo, float hi, float centre)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}
static juce::String secText (float v, int) { return v < 1.f ? juce::String ((int) std::round (v * 1000.f)) + " ms" : juce::String (v, 2) + " s"; }
static juce::String pctText (float v, int) { return juce::String ((int) std::round (v * 100.f)) + "%"; }
static juce::String hzText (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 2) + " kHz" : juce::String (v, v < 100.f ? 1 : 0) + " Hz"; }

static void f (Layout& l, const char* id, const char* name, juce::NormalisableRange<float> r, float def,
               std::function<juce::String (float, int)> text = nullptr)
{
    l.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, name, r, def, juce::AudioParameterFloatAttributes().withStringFromValueFunction (text)));
}
static void c (Layout& l, const char* id, const char* name, juce::StringArray choices, int def)
{
    l.add (std::make_unique<APC> (juce::ParameterID { id, 1 }, name, choices, def));
}
static void b (Layout& l, const char* id, const char* name, bool def)
{
    l.add (std::make_unique<APB> (juce::ParameterID { id, 1 }, name, def));
}

Layout createLayout()
{
    Layout l;
    c (l, id::mode, "Play Mode", { "Poly", "Unison", "Mono" }, 0);
    l.add (std::make_unique<API> (juce::ParameterID { id::voices, 1 }, "Voices", 1, 8, 6));
    f (l, id::uniDetune, "Unison Detune", { 0.f, 50.f }, 12.f, [] (float v, int) { return juce::String (v, 1) + " ct"; });
    f (l, id::spread, "Stereo Spread", { 0.f, 1.f }, 0.6f, pctText);
    f (l, id::glide, "Glide", skewed (0.f, 3.f, 0.3f), 0.f, secText);
    b (l, id::legato, "Mono Legato", true);
    l.add (std::make_unique<API> (juce::ParameterID { id::bend, 1 }, "Bend Range", 1, 12, 2));
    f (l, id::drift, "Analog Drift", { 0.f, 1.f }, 0.3f, pctText);

    c (l, id::range, "DCO Range", { "16'", "8'", "4'" }, 1);
    f (l, id::saw, "Saw", { 0.f, 1.f }, 0.8f, pctText);
    f (l, id::pulse, "Pulse", { 0.f, 1.f }, 0.f, pctText);
    f (l, id::sub, "Sub", { 0.f, 1.f }, 0.3f, pctText);
    f (l, id::noise, "Noise", { 0.f, 1.f }, 0.f, pctText);
    f (l, id::pw, "Pulse Width", { 0.05f, 0.95f }, 0.5f, [] (float v, int) { return juce::String ((int) std::round (v * 100.f)) + "%"; });
    f (l, id::pwm, "PWM Depth", { 0.f, 1.f }, 0.f, pctText);
    f (l, id::tune, "Tune", { -100.f, 100.f }, 0.f, [] (float v, int) { return juce::String (v, 1) + " ct"; });

    f (l, id::lfoRate, "LFO Rate", skewed (0.05f, 30.f, 3.f), 4.f, [] (float v, int) { return juce::String (v, v < 10.f ? 2 : 1) + " Hz"; });
    f (l, id::lfoDelay, "LFO Delay", skewed (0.f, 5.f, 0.6f), 0.f, secText);
    c (l, id::lfoWave, "LFO Wave", { "Triangle", "Sine", "Square", "S&H", "Ramp" }, 0);
    f (l, id::lfoPitch, "LFO > Pitch", skewed (0.f, 12.f, 1.f), 0.f, [] (float v, int) { return juce::String (v, 2) + " st"; });
    f (l, id::lfoFilter, "LFO > Filter", skewed (0.f, 4.f, 0.8f), 0.f, [] (float v, int) { return juce::String (v, 2) + " oct"; });
    f (l, id::lfoAmp, "LFO > Amp", { 0.f, 1.f }, 0.f, pctText);

    c (l, id::hpf, "HPF", { "Boost", "Flat", "250 Hz", "700 Hz" }, 1);
    f (l, id::cutoff, "Cutoff", skewed (20.f, 20000.f, 1000.f), 4000.f, hzText);
    f (l, id::res, "Resonance", { 0.f, 1.f }, 0.2f, pctText);
    f (l, id::fenv, "Env Amount", { -1.f, 1.f }, 0.3f, [] (float v, int) { return juce::String ((int) std::round (v * 100.f)) + "%"; });
    f (l, id::key, "Key Follow", { 0.f, 1.f }, 0.5f, pctText);
    f (l, id::velF, "Vel > Filter", { 0.f, 1.f }, 0.3f, pctText);
    f (l, id::drive, "Drive", { 0.f, 1.f }, 0.2f, pctText);

    f (l, id::fA, "Filter Attack", skewed (0.001f, 5.f, 0.25f), 0.01f, secText);
    f (l, id::fD, "Filter Decay", skewed (0.002f, 10.f, 0.6f), 0.4f, secText);
    f (l, id::fS, "Filter Sustain", { 0.f, 1.f }, 0.4f, pctText);
    f (l, id::fR, "Filter Release", skewed (0.002f, 10.f, 0.6f), 0.3f, secText);
    c (l, id::vca, "VCA", { "Env", "Gate" }, 0);
    f (l, id::aA, "Amp Attack", skewed (0.001f, 5.f, 0.25f), 0.01f, secText);
    f (l, id::aD, "Amp Decay", skewed (0.002f, 10.f, 0.6f), 0.4f, secText);
    f (l, id::aS, "Amp Sustain", { 0.f, 1.f }, 0.8f, pctText);
    f (l, id::aR, "Amp Release", skewed (0.002f, 10.f, 0.6f), 0.3f, secText);
    f (l, id::velA, "Vel > Amp", { 0.f, 1.f }, 0.5f, pctText);

    c (l, id::chorus, "Chorus", { "Off", "I", "II", "I+II" }, 1);
    f (l, id::chorusMix, "Chorus Mix", { 0.f, 1.f }, 0.5f, pctText);

    b (l, id::arpOn, "Arp On", false);
    b (l, id::arpHold, "Arp Hold", false);
    c (l, id::arpMode, "Arp Mode", { "Up", "Down", "Up/Down", "Random", "As Played", "Chord" }, 0);
    c (l, id::arpRate, "Arp Rate", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3);
    l.add (std::make_unique<API> (juce::ParameterID { id::arpOct, 1 }, "Arp Octaves", 1, 4, 1));
    f (l, id::arpGate, "Arp Gate", { 0.05f, 1.f }, 0.6f, pctText);
    f (l, id::arpSwing, "Arp Swing", { 0.f, 0.6f }, 0.f, [] (float v, int) { return juce::String ((int) std::round (v / 0.6f * 100.f)) + "%"; });

    f (l, id::volume, "Volume", { -30.f, 6.f }, -3.f, [] (float v, int) { return juce::String (v, 1) + " dB"; });

    c (l, id::oscModel, "Osc Model", { "DCO", "VCO", "Sync", "Digital FM" }, 0);
    f (l, id::oscShape, "Osc Shape", { 0.f, 1.f }, 0.f, pctText);
    c (l, id::filterModel, "Filter Model", { "Ladder 24", "Diode 18", "OTA 12", "SVF 12", "MS-20" }, 0);
    f (l, id::fMorph, "SVF Morph", { 0.f, 1.f }, 0.f, [] (float v, int) { return v < 0.17f ? juce::String ("LP") : (v > 0.83f ? juce::String ("HP") : (v > 0.4f && v < 0.6f ? juce::String ("BP") : juce::String ((int) std::round (v * 100.f)) + "%")); });
    c (l, id::os, "Oversampling", { "1x", "2x", "4x" }, 1);
    b (l, id::mpe, "MPE", false);
    l.add (std::make_unique<API> (juce::ParameterID { id::mpeBend, 1 }, "MPE Bend Range", 1, 96, 48));
    f (l, id::mpePress, "MPE Pressure", { 0.f, 4.f }, 1.f, [] (float v, int) { return juce::String (v, 2) + " oct"; });
    f (l, id::mpeSlide, "MPE Slide", { 0.f, 4.f }, 1.5f, [] (float v, int) { return juce::String (v, 2) + " oct"; });

    // 1.1 classic voice models
    c (l, id::vModel, "Voice Model", { "Dream", "Jupiter", "Prophet", "OB", "CS" }, 0);
    c (l, id::osc2Wave, "Osc 2 Wave", { "Saw", "Pulse", "Triangle", "Sine", "Noise" }, 0);
    f (l, id::osc2Level, "Osc 2 Level", { 0.f, 1.f }, 0.6f, pctText);
    l.add (std::make_unique<API> (juce::ParameterID { id::osc2Semi, 1 }, "Osc 2 Semi", -24, 24, 0));
    f (l, id::osc2Fine, "Osc 2 Fine", { -50.f, 50.f }, 7.f, [] (float v, int) { return juce::String (v, 1) + " ct"; });
    b (l, id::osc1Sync, "Osc Sync", false);
    f (l, id::xmod, "Cross Mod", { 0.f, 1.f }, 0.f, pctText);
    f (l, id::modEnv, "Env > Osc 1", { -1.f, 1.f }, 0.f, [] (float v, int) { return juce::String (v * 24.f, 1) + " st"; });
    f (l, id::vChar, "Model Character", { 0.f, 1.f }, 0.5f, pctText);
    f (l, id::touch, "Touch", { 0.f, 1.f }, 0.5f, pctText);
    f (l, id::vintage, "Vintage", { 0.f, 1.f }, 0.3f, pctText);
    return l;
}

juce::String characterText (int model, float v)
{
    switch (model)
    {
        case 1: return juce::String (juce::roundToInt (12.f + 12.f * v)) + " dB";
        case 2:
        {
            if (v < 0.1f) return "Freq A";
            if (v > 0.9f) return "Filter";
            if (std::abs (v - 0.5f) < 0.06f) return "PW A";
            return v < 0.5f ? "Freq+PW" : "PW+Filt";
        }
        case 3:
        {
            const float m = v * 3.f;
            if (m < 0.2f) return "LP";
            if (std::abs (m - 1.f) < 0.2f) return "Notch";
            if (std::abs (m - 2.f) < 0.2f) return "BP";
            if (m > 2.8f) return "HP";
            return m < 1.f ? "LP>Notch" : (m < 2.f ? "Notch>BP" : "BP>HP");
        }
        case 4:
        {
            const float hz = 20.f * std::exp2 (v * 7.f);
            return juce::String (juce::roundToInt (hz)) + " Hz";
        }
        default: return juce::String (juce::roundToInt (v * 100.f)) + "%";
    }
}

void Raw::attach (juce::AudioProcessorValueTreeState& a)
{
    auto g = [&a] (const char* i) { return a.getRawParameterValue (i); };
    mode = g (id::mode); voices = g (id::voices); uniDetune = g (id::uniDetune); spread = g (id::spread); glide = g (id::glide);
    legato = g (id::legato); bend = g (id::bend); drift = g (id::drift); range = g (id::range); saw = g (id::saw); pulse = g (id::pulse);
    sub = g (id::sub); noise = g (id::noise); pw = g (id::pw); pwm = g (id::pwm); tune = g (id::tune); lfoRate = g (id::lfoRate);
    lfoDelay = g (id::lfoDelay); lfoWave = g (id::lfoWave); lfoPitch = g (id::lfoPitch); lfoFilter = g (id::lfoFilter); lfoAmp = g (id::lfoAmp);
    hpf = g (id::hpf); cutoff = g (id::cutoff); res = g (id::res); fenv = g (id::fenv); key = g (id::key); velF = g (id::velF); drive = g (id::drive);
    fA = g (id::fA); fD = g (id::fD); fS = g (id::fS); fR = g (id::fR); aA = g (id::aA); aD = g (id::aD); aS = g (id::aS); aR = g (id::aR);
    vca = g (id::vca); velA = g (id::velA); chorus = g (id::chorus); chorusMix = g (id::chorusMix); arpOn = g (id::arpOn); arpHold = g (id::arpHold);
    arpMode = g (id::arpMode); arpRate = g (id::arpRate); arpOct = g (id::arpOct); arpGate = g (id::arpGate); arpSwing = g (id::arpSwing); volume = g (id::volume);
    oscModel = g (id::oscModel); oscShape = g (id::oscShape); filterModel = g (id::filterModel); fMorph = g (id::fMorph); os = g (id::os);
    mpe = g (id::mpe); mpeBend = g (id::mpeBend); mpePress = g (id::mpePress); mpeSlide = g (id::mpeSlide);
    vModel = g (id::vModel); osc2Wave = g (id::osc2Wave); osc2Level = g (id::osc2Level); osc2Semi = g (id::osc2Semi); osc2Fine = g (id::osc2Fine);
    osc1Sync = g (id::osc1Sync); xmod = g (id::xmod); modEnv = g (id::modEnv); vChar = g (id::vChar); touch = g (id::touch); vintage = g (id::vintage);
}

dream::Settings Raw::read() const
{
    dream::Settings s;
    s.mode = (int) mode->load(); s.voices = (int) voices->load(); s.unisonDetune = uniDetune->load(); s.stereoSpread = spread->load();
    s.glide = glide->load(); s.monoLegato = legato->load() > 0.5f; s.bendRange = bend->load(); s.drift = drift->load();
    s.range = (int) range->load(); s.saw = saw->load(); s.pulse = pulse->load(); s.sub = sub->load(); s.noise = noise->load();
    s.pulseWidth = pw->load(); s.pwmDepth = pwm->load(); s.tuneCents = tune->load();
    s.lfoRate = lfoRate->load(); s.lfoDelay = lfoDelay->load(); s.lfoWave = (int) lfoWave->load();
    s.lfoPitch = lfoPitch->load(); s.lfoFilter = lfoFilter->load(); s.lfoAmp = lfoAmp->load();
    s.hpf = (int) hpf->load();
    s.cutoff = cutoff->load(); s.resonance = res->load(); s.filterEnv = fenv->load(); s.keyTrack = key->load();
    s.velFilter = velF->load(); s.drive = drive->load();
    s.fA = fA->load(); s.fD = fD->load(); s.fS = fS->load(); s.fR = fR->load();
    s.gateMode = vca->load() > 0.5f;
    s.aA = aA->load(); s.aD = aD->load(); s.aS = aS->load(); s.aR = aR->load(); s.velAmp = velA->load();
    s.chorus = (int) chorus->load(); s.chorusMix = chorusMix->load();
    s.arpOn = arpOn->load() > 0.5f; s.arpHold = arpHold->load() > 0.5f; s.arpMode = (int) arpMode->load();
    s.arpRate = (int) arpRate->load(); s.arpOctaves = (int) arpOct->load(); s.arpGate = arpGate->load(); s.arpSwing = arpSwing->load();
    s.volume = std::pow (10.f, volume->load() / 20.f);
    s.oscModel = (int) oscModel->load(); s.oscShape = oscShape->load(); s.filterModel = (int) filterModel->load(); s.filterMorph = fMorph->load();
    s.oversample = (int) os->load(); s.mpe = mpe->load() > 0.5f; s.mpeBendRange = mpeBend->load(); s.mpePressure = mpePress->load(); s.mpeSlide = mpeSlide->load();
    s.voiceModel = (int) vModel->load(); s.osc2Wave = (int) osc2Wave->load(); s.osc2Level = osc2Level->load(); s.osc2Semi = osc2Semi->load();
    s.osc2Fine = osc2Fine->load(); s.osc1Sync = osc1Sync->load() > 0.5f; s.xmod = xmod->load(); s.modEnv = modEnv->load();
    s.modelChar = vChar->load(); s.touch = touch->load(); s.vintage = vintage->load();
    return s;
}
}
