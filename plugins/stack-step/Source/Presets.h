// Stack Step - factory riffs. All original, written in scale degrees so they follow their key.
#pragma once

struct FactoryPreset {
    const char* name;
    const char* category;
    int root, scale, rate, swing /* percent */, direction;
    const char* riff;       // variation A, see ss::parseRiff
    const char* answer;     // variation B (nullptr: derived from A)
};

int numFactoryPresets();
const FactoryPreset& factoryPreset(int index);
