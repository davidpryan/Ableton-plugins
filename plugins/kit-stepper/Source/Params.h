// Parameter IDs shared by the processor, presets and editor.
#pragma once
#include <juce_core/juce_core.h>

namespace ids
{
inline juce::String ch(int channel, const char* suffix) { return "c" + juce::String(channel + 1) + "_" + suffix; }

constexpr const char* sound = "sound";
constexpr const char* level = "level";
constexpr const char* pan = "pan";
constexpr const char* pitch = "pitch";
constexpr const char* length = "length";
constexpr const char* vel = "vel";
constexpr const char* tone = "tone";
constexpr const char* start = "start";
constexpr const char* gate = "gate";
constexpr const char* choke = "choke";
constexpr const char* mute = "mute";
constexpr const char* solo = "solo";
constexpr const char* note = "note";

constexpr const char* pattern = "pattern";
constexpr const char* swing = "swing";
constexpr const char* flam = "flam";
constexpr const char* seqOn = "seqon";
constexpr const char* run = "run";
constexpr const char* midiOut = "midiout";
constexpr const char* midiCh = "midich";
constexpr const char* master = "master";

constexpr const char* bankProp = "bank";
inline juce::String sampleProp(int channel) { return "sample" + juce::String(channel + 1); }
} // namespace ids
