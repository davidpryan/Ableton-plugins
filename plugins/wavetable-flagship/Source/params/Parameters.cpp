#include "Parameters.h"

namespace tessera
{

namespace Choices
{
    const juce::StringArray OscEngines { "Wavetable", "Sample", "Granular" };
    const juce::StringArray WarpModes { "Off", "Sync", "Window Sync", "Bend +", "Bend -", "Bend +/-", "PWM", "Asym",
                                        "Flip", "Mirror", "Squeeze", "Quantize", "FM", "AM", "Ring Mod", "Phase Dist",
                                        "Harm Stretch", "Harm Shift", "Spec Smear", "Spec Dark", "Spec Bright", "Spec Comb",
                                        "Odd Harmonics", "Even Harmonics", "Phase Scatter", "Spec Fold" };
    const juce::StringArray WarpSources { "Osc A", "Osc B", "Osc C", "Sub", "Noise" };
    const juce::StringArray FilterRoutes { "Filter 1", "Filter 2", "Both", "Direct" };
    const juce::StringArray SubShapes { "Sine", "Triangle", "Saw", "Square", "Pulse", "Rounded" };
    const juce::StringArray NoiseTypes { "White", "Pink", "Brown", "Blue", "Crackle", "Digital", "Vinyl", "Wind" };
    const juce::StringArray FilterTypes { "LP 12", "LP 24", "HP 12", "HP 24", "BP 12", "BP 24", "Notch", "Peak",
                                          "Ladder LP", "Ladder HP", "Diode LP", "Morph", "Formant", "Comb +",
                                          "Comb -", "Phaser", "Dirty LP", "Dirty HP" };
    const juce::StringArray FilterRouting { "Serial", "Parallel" };
    const juce::StringArray SyncDivisions { "1/64", "1/32T", "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D",
                                            "1/4T", "1/4", "1/4D", "1/2T", "1/2", "1/2D", "1 bar", "2 bars",
                                            "4 bars", "8 bars", "16 bars", "32 bars" };
    const juce::StringArray LfoModes { "Retrigger", "Free", "Envelope" };
    const juce::StringArray Qualities { "Eco", "Standard", "High" };
    const juce::StringArray ArpModes { "Up", "Down", "Up/Down", "Down/Up", "Converge", "Random", "As Played", "Chord" };
    const juce::StringArray ArpVelModes { "As Played", "Full", "Accent" };
    const juce::StringArray DistModes { "Tube", "Soft Clip", "Hard Clip", "Diode", "Linear Fold", "Sine Fold",
                                        "Asymmetric", "Rectify", "Downsample", "Bit Crush" };
    const juce::StringArray CompModes { "Single", "Multiband" };
    const juce::StringArray DelayModes { "Stereo", "Ping-Pong", "Mono" };
}

double syncDivisionInBeats (int i) noexcept
{
    static constexpr double beats[] = { 1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 1.0 / 4, 3.0 / 8, 1.0 / 3, 1.0 / 2, 3.0 / 4,
                                        2.0 / 3, 1.0, 1.5, 4.0 / 3, 2.0, 3.0, 4.0, 8.0, 16.0, 32.0, 64.0, 128.0 };
    return beats[juce::jlimit (0, (int) std::size (beats) - 1, i)];
}

const std::array<ParamSpec, kNumParams>& paramSpecs()
{
    using K = ParamKind;
    static const juce::StringArray* None = nullptr;
    juce::ignoreUnused (None);
    static const std::array<ParamSpec, kNumParams> specs = {{
#define X(e, id, name, kind, mn, mx, def, centre, choices, unit, group) \
        ParamSpec { PID::e, id, name, K::kind, (float) (mn), (float) (mx), (float) (def), (float) (centre), TESSERA_CHOICES_##choices, unit, group },
#define TESSERA_CHOICES_None nullptr
#define TESSERA_CHOICES_OscEngines &Choices::OscEngines
#define TESSERA_CHOICES_WarpModes &Choices::WarpModes
#define TESSERA_CHOICES_WarpSources &Choices::WarpSources
#define TESSERA_CHOICES_FilterRoutes &Choices::FilterRoutes
#define TESSERA_CHOICES_SubShapes &Choices::SubShapes
#define TESSERA_CHOICES_NoiseTypes &Choices::NoiseTypes
#define TESSERA_CHOICES_FilterTypes &Choices::FilterTypes
#define TESSERA_CHOICES_FilterRouting &Choices::FilterRouting
#define TESSERA_CHOICES_SyncDivisions &Choices::SyncDivisions
#define TESSERA_CHOICES_LfoModes &Choices::LfoModes
#define TESSERA_CHOICES_Qualities &Choices::Qualities
#define TESSERA_CHOICES_ArpModes &Choices::ArpModes
#define TESSERA_CHOICES_ArpVelModes &Choices::ArpVelModes
#define TESSERA_CHOICES_DistModes &Choices::DistModes
#define TESSERA_CHOICES_CompModes &Choices::CompModes
#define TESSERA_CHOICES_DelayModes &Choices::DelayModes
#include "ParamList.def"
#undef X
    }};
    return specs;
}

bool isModulatable (PID p) noexcept
{
    const auto& s = spec (p);
    if (s.kind == ParamKind::Bool || s.kind == ParamKind::Choice)
        return false;
    switch (p)
    {
        case PID::polyphony: case PID::bendUp: case PID::bendDown: case PID::arpOctaves: case PID::arpSteps:
        case PID::macro1: case PID::macro2: case PID::macro3: case PID::macro4:
        case PID::macro5: case PID::macro6: case PID::macro7: case PID::macro8:
            return false;
        default: break;
    }
    // unison voice count is structural, not modulatable
    for (int o = 0; o < kNumOscs; ++o)
        if (p == oscParam (o, PID::oscAVoices))
            return false;
    return true;
}

bool isPerVoice (PID p) noexcept
{
    const int i = idx (p);
    return i < idx (PID::macro1) || p == PID::portaTime || p == PID::velToAmp;
}

static juce::NormalisableRange<float> makeRange (const ParamSpec& s)
{
    switch (s.kind)
    {
        case ParamKind::Bool:   return { 0.0f, 1.0f, 1.0f };
        case ParamKind::Int:    return { s.minValue, s.maxValue, 1.0f };
        case ParamKind::Choice: return { 0.0f, (float) (s.choices->size() - 1), 1.0f };
        case ParamKind::Float:
        default:
        {
            juce::NormalisableRange<float> r { s.minValue, s.maxValue };
            if (s.skewCentre > s.minValue && s.skewCentre < s.maxValue)
                r.setSkewForCentre (s.skewCentre);
            return r;
        }
    }
}

static juce::String formatValue (const ParamSpec& s, float v)
{
    const juce::String unit (s.unit);
    if (unit == "Hz")  return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (v, v < 10.0f ? 2 : 0) + " Hz";
    if (unit == "s")   return v < 1.0f ? juce::String (v * 1000.0f, v < 0.01f ? 1 : 0) + " ms" : juce::String (v, 2) + " s";
    if (unit == "ms")  return juce::String (v, v < 10.0f ? 1 : 0) + " ms";
    if (unit == "dB")  return v <= -47.9f && s.minValue <= -48.0f ? juce::String ("-inf dB") : juce::String (v, 1) + " dB";
    if (unit == "ct")  return juce::String (v, 0) + " ct";
    if (unit == ":1")  return juce::String (v, 1) + ":1";
    if (unit.isNotEmpty()) return juce::String (v, 2) + " " + unit;
    if (s.minValue < 0.0f && s.maxValue <= 1.0f && s.maxValue > 0.0f)
        return juce::String (juce::roundToInt (v * 100.0f)) + "%";
    if (s.minValue >= 0.0f && s.maxValue <= 1.0f)
        return juce::String (juce::roundToInt (v * 100.0f)) + "%";
    return juce::String (v, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    std::map<juce::String, std::unique_ptr<juce::AudioProcessorParameterGroup>> groups;
    std::vector<juce::String> order;

    for (const auto& s : paramSpecs())
    {
        const juce::String group (s.group);
        if (groups.find (group) == groups.end())
        {
            groups[group] = std::make_unique<juce::AudioProcessorParameterGroup> (group.removeCharacters (" ").toLowerCase(), group, " | ");
            order.push_back (group);
        }

        const juce::ParameterID pid { s.id, 1 };
        std::unique_ptr<juce::RangedAudioParameter> param;

        switch (s.kind)
        {
            case ParamKind::Bool:
                param = std::make_unique<juce::AudioParameterBool> (pid, s.name, s.defaultValue >= 0.5f);
                break;
            case ParamKind::Choice:
                param = std::make_unique<juce::AudioParameterChoice> (pid, s.name, *s.choices, (int) s.defaultValue);
                break;
            case ParamKind::Int:
                param = std::make_unique<juce::AudioParameterInt> (pid, s.name, (int) s.minValue, (int) s.maxValue, (int) s.defaultValue,
                    juce::AudioParameterIntAttributes().withLabel (s.unit));
                break;
            case ParamKind::Float:
            default:
            {
                const auto* sp = &s;
                param = std::make_unique<juce::AudioParameterFloat> (pid, s.name, makeRange (s), s.defaultValue,
                    juce::AudioParameterFloatAttributes()
                        .withStringFromValueFunction ([sp] (float v, int) { return formatValue (*sp, v); })
                        .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); }));
                break;
            }
        }
        groups[group]->addChild (std::move (param));
    }

    for (auto& g : order)
        layout.add (std::move (groups[g]));
    return layout;
}

void ParamCache::attach (juce::AudioProcessorValueTreeState& state)
{
    for (const auto& s : paramSpecs())
    {
        const auto i = (size_t) idx (s.pid);
        raw[i] = state.getRawParameterValue (s.id);
        params[i] = state.getParameter (s.id);
        jassert (raw[i] != nullptr && params[i] != nullptr);
        ranges[i] = params[i]->getNormalisableRange();
    }
}

} // namespace tessera
