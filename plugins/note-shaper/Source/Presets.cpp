#include "Presets.h"
#include "Params.h"

namespace {
struct Preset {
    const char* name;
    const char* settings;   // "id=value" pairs over the defaults, in real parameter values
};

// order: 0 sieve>shape, 1 shape>sieve, 2 shape sieved only.  pitchMode: 0 shift, 1 fixed.  velMode: 0 add, 1 fixed, 2 scale.
// lengthMode: 0 at least, 1 at most, 2 exactly.  length: 0 pulse, 3 1/32, 5 1/16, 8 1/8, 10 1/4, 11 1/2, 13 1/1.
// priority: 0 first, 1 low, 2 high, 3 last.  holdMode: 0 everything, 1 latch, 2 chord.
const Preset presets[] = {
    { "Open Road",            "" },
    { "Octave Below",         "octave=-1" },
    { "Octave Above",         "octave=1" },
    { "Fifth Up",             "semitones=7" },
    { "Feather Touch",        "velOn=1 velMode=2 velScale=60 curve2=44 curve3=76 curve4=102" },
    { "Heavy Hands",          "velOn=1 curve2=20 curve3=44 curve4=82" },
    { "Light Keys Lift",      "velOn=1 curve1=20 curve2=62 curve3=92 curve4=112 velFloor=30" },
    { "One Level",            "velOn=1 velMode=1 velFixed=96" },
    { "Safe Window",          "velOn=1 velFloor=55 velCeiling=105" },
    { "Upside Down Dynamics", "velOn=1 curve1=127 curve2=96 curve3=64 curve4=32 curve5=1" },
    { "Staccato Snips",       "lengthOn=1 lengthMode=2 length=3" },
    { "Even Sixteenths",      "lengthOn=1 lengthMode=2 length=5" },
    { "No Short Stabs",       "lengthOn=1 lengthMode=0 length=10" },
    { "Drum Tight",           "lengthOn=1 lengthMode=1 length=5" },
    { "Mono Lead",            "polyOn=1 voices=1 priority=3" },
    { "Bass From The Bottom", "polyOn=1 voices=1 priority=1 octave=-1" },
    { "Top Line Only",        "polyOn=1 voices=1 priority=2" },
    { "Four Voice Synth",     "polyOn=1 voices=4 priority=3" },
    { "Left Hand Drop",       "order=2 pitchSieve=1 lowNote=0 highNote=59 octave=-1" },
    { "Right Hand Sparkle",   "order=2 pitchSieve=1 lowNote=72 highNote=127 octave=1" },
    { "Ghost Note Catcher",   "velSieve=1 lowVel=24" },
    { "Hard Hits Jump",       "order=2 velSieve=1 lowVel=100 octave=1" },
    { "Chord Keeper",         "holdOn=1 holdMode=2" },
    { "Latch Board",          "holdOn=1 holdMode=1" },
    { "One Drum Pad",         "pitchMode=1 fixedNote=36 velOn=1 velMode=1 velFixed=112 lengthOn=1 lengthMode=2 length=3" },
    { "Lazy Pocket",          "nudgeOn=1 nudgeMs=28" },
};
constexpr int kNum = (int) (sizeof(presets) / sizeof(presets[0]));

// routing and monitoring controls a preset leaves as the player set them
bool isRouting(const juce::String& id) {
    for (auto* r : { ids::outChannel, ids::spillChannel, ids::synthOn, ids::synthVol, ids::synthWave, ids::synthTone, ids::synthDecay })
        if (id == r) return true;
    return false;
}
}

int factory::size() { return kNum; }
juce::String factory::name(int i) { return i >= 0 && i < kNum ? presets[i].name : ""; }

void factory::load(juce::AudioProcessorValueTreeState& s, int index) {
    if (index < 0 || index >= kNum) return;
    juce::StringPairArray values;
    for (const auto& pair : juce::StringArray::fromTokens(presets[index].settings, " ", ""))
        values.set(pair.upToFirstOccurrenceOf("=", false, false), pair.fromFirstOccurrenceOf("=", false, false));

    for (auto* base : s.processor.getParameters()) {
        auto* p = dynamic_cast<juce::RangedAudioParameter*>(base);
        if (p == nullptr || isRouting(p->getParameterID())) continue;
        const auto id = p->getParameterID();
        p->setValueNotifyingHost(values.containsKey(id) ? p->convertTo0to1(values[id].getFloatValue())
                                                        : p->getDefaultValue());
    }
}
