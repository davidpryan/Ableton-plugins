// Hum to MIDI - parameter ids and the parameter layout.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/HumEngine.h"

namespace ids {
#define HM_ID(name) inline constexpr const char* name = #name;
HM_ID(mode) HM_ID(range) HM_ID(inGain) HM_ID(gate)
HM_ID(key) HM_ID(scale) HM_ID(octave) HM_ID(transpose)
HM_ID(stability) HM_ID(minNote) HM_ID(release) HM_ID(retrigger) HM_ID(velSens)
HM_ID(bend) HM_ID(bendRange) HM_ID(cc) HM_ID(ccNum) HM_ID(chord) HM_ID(channel)
HM_ID(beatSens) HM_ID(kickNote) HM_ID(snareNote) HM_ID(hatNote) HM_ID(percNote) HM_ID(beatLen)
HM_ID(preview) HM_ID(previewWave) HM_ID(previewTone) HM_ID(previewGlide) HM_ID(previewLevel) HM_ID(dry)
HM_ID(midiThru)
#undef HM_ID
inline const char* beatNote(int cls)
{
    static const char* n[] = { kickNote, snareNote, hatNote, percNote };
    return n[juce::jlimit(0, 3, cls)];
}
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto choice = [&l](const char* id, const char* name, StringArray items, int def) {
        l.add(std::make_unique<AudioParameterChoice>(ParameterID { id, 1 }, name, items, def));
    };
    auto flt = [&l](const char* id, const char* name, float lo, float hi, float def, const char* unit = "", float skewMid = 0.f) {
        NormalisableRange<float> r(lo, hi);
        if (skewMid > 0.f) r.setSkewForCentre(skewMid);
        const String u(unit);
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withLabel(unit)
            .withStringFromValueFunction([u](float v, int) { return String(v, std::abs(v) < 10.f && u == "dB" ? 1 : 0) + " " + u; })
            .withValueFromStringFunction([](const String& t) { return t.getFloatValue(); })));
    };
    auto pct = [&l](const char* id, const char* name, float def) {
        l.add(std::make_unique<AudioParameterFloat>(ParameterID { id, 1 }, name, NormalisableRange<float>(0.f, 1.f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return String(roundToInt(v * 100.f)) + "%"; })));
    };
    auto integer = [&l](const char* id, const char* name, int lo, int hi, int def) {
        l.add(std::make_unique<AudioParameterInt>(ParameterID { id, 1 }, name, lo, hi, def));
    };
    auto toggle = [&l](const char* id, const char* name, bool def) {
        l.add(std::make_unique<AudioParameterBool>(ParameterID { id, 1 }, name, def));
    };
    auto noteParam = [&l](const char* id, const char* name, int def) {
        l.add(std::make_unique<AudioParameterInt>(ParameterID { id, 1 }, name, 0, 127, def, AudioParameterIntAttributes()
            .withStringFromValueFunction([](int v, int) { return String(hm::noteName(v)) + String(v / 12 - 1) + " (" + String(v) + ")"; })));
    };

    choice(ids::mode, "Mode", { "Pitch", "Beatbox", "Pitch + Beatbox" }, 0);
    choice(ids::range, "Voice range", { "Low voice", "Mid voice", "High voice / whistle" }, 1);
    flt(ids::inGain, "Input gain", -12.f, 24.f, 0.f, "dB");
    flt(ids::gate, "Gate", -70.f, -20.f, -48.f, "dB");
    choice(ids::key, "Key", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
    StringArray scales;
    for (int i = 0; i < (int) hm::Scale::NumScales; ++i) scales.add(hm::scaleName(i));
    choice(ids::scale, "Scale", scales, 0);
    integer(ids::octave, "Octave", -3, 3, 0);
    integer(ids::transpose, "Transpose", -12, 12, 0);
    pct(ids::stability, "Stability", 0.5f);
    flt(ids::minNote, "Min note", 15.f, 200.f, 45.f, "ms", 50.f);
    flt(ids::release, "Release", 20.f, 400.f, 60.f, "ms", 80.f);
    toggle(ids::retrigger, "Syllable retrigger", true);
    pct(ids::velSens, "Velocity", 0.7f);
    toggle(ids::bend, "Pitch bend", false);
    integer(ids::bendRange, "Bend range", 1, 24, 2);
    toggle(ids::cc, "Level to CC", false);
    integer(ids::ccNum, "CC number", 1, 119, 11);
    StringArray chords;
    for (int i = 0; i < (int) hm::ChordType::NumChords; ++i) chords.add(hm::chordName(i));
    choice(ids::chord, "Chord", chords, 0);
    integer(ids::channel, "MIDI channel", 1, 16, 1);
    pct(ids::beatSens, "Beatbox sensitivity", 0.6f);
    noteParam(ids::kickNote, "Kick note", 36);
    noteParam(ids::snareNote, "Snare note", 38);
    noteParam(ids::hatNote, "Hat note", 42);
    noteParam(ids::percNote, "Perc note", 39);
    flt(ids::beatLen, "Drum note length", 20.f, 500.f, 80.f, "ms", 100.f);
    toggle(ids::preview, "Preview synth", true);
    choice(ids::previewWave, "Preview wave", { "Saw", "Square", "Triangle", "Sine" }, 0);
    pct(ids::previewTone, "Preview tone", 0.45f);
    pct(ids::previewGlide, "Preview glide", 0.1f);
    pct(ids::previewLevel, "Preview level", 0.6f);
    pct(ids::dry, "Voice level", 0.0f);
    toggle(ids::midiThru, "MIDI thru", false);
    return l;
}
