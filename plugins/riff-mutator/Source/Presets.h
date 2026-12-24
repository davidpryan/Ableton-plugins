// Riff Mutator - factory riffs with matching mutation settings. All original.
#pragma once
#include "Engine/MutatorEngine.h"

struct FactoryPreset {
    const char* name;
    const char* category;
    int root, scale, rate, shuffle;
    // rhythm, pitch, octave, order, density, length, accent (percent)
    int amount[7];
    // one token per step: scale degrees (comma for chords), "." rest, "~" hold; ' up an octave,
    // _ down an octave, ! loud, ? soft
    const char* riff;
};

int numFactoryPresets();
const FactoryPreset& factoryPreset(int index);
rm::Pattern makePattern(const FactoryPreset&);
