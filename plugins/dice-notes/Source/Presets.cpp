#include "Presets.h"
#include "Params.h"
#include <utility>
#include <vector>

namespace {
struct Preset {
    const char* name;
    std::vector<std::pair<const char*, float>> values;   // parameter ID and plain value, over the defaults
};

const std::vector<Preset>& presets() {
    static const std::vector<Preset> list {
    { "Loaded Dice", {  } },
    { "Gentle Human", { { "pitchChance", 0.f }, { "velChance", 1.f }, { "velRange", 12.f }, { "timeChance", 1.f }, { "timeMs", 14.f } } },
    { "Loose Drummer", { { "pitchChance", 0.f }, { "velChance", 1.f }, { "velRange", 22.f }, { "timeChance", 0.7f }, { "timeMs", 28.f }, { "playChance", 0.94f }, { "chordAsOne", 0.f } } },
    { "Thin The Hats", { { "pitchChance", 0.f }, { "playChance", 0.7f }, { "velRange", 30.f }, { "velChance", 0.8f } } },
    { "Sparse Echoes", { { "playChance", 0.45f }, { "pitchChance", 0.2f }, { "octaveChance", 0.3f }, { "octaveDir", 1.f } } },
    { "Octave Sparks", { { "pitchChance", 0.f }, { "octaveChance", 0.3f }, { "octaveDir", 1.f }, { "velChance", 0.4f } } },
    { "Bass Drops", { { "pitchChance", 0.f }, { "octaveChance", 0.2f }, { "octaveDir", 2.f }, { "velChance", 0.3f } } },
    { "Wandering Melody", { { "pitchChance", 0.4f }, { "pitchRange", 4.f }, { "scale", 1.f } } },
    { "Minor Detour", { { "pitchChance", 0.5f }, { "pitchRange", 7.f }, { "key", 9.f }, { "scale", 2.f }, { "snapAll", 1.f } } },
    { "Pentatonic Rain", { { "pitchChance", 1.f }, { "pitchMode", 1.f }, { "pitchLow", 60.f }, { "pitchHigh", 84.f }, { "scale", 10.f }, { "velChance", 1.f }, { "velMode", 1.f }, { "velLow", 45.f }, { "velHigh", 105.f }, { "chordAsOne", 0.f } } },
    { "Blues Roulette", { { "pitchChance", 0.45f }, { "pitchRange", 5.f }, { "key", 4.f }, { "scale", 12.f }, { "velRange", 28.f } } },
    { "Dorian Drift", { { "pitchChance", 0.3f }, { "pitchRange", 3.f }, { "key", 2.f }, { "scale", 3.f }, { "lenChance", 0.4f }, { "lenMode", 2.f }, { "lenA", 5.f } } },
    { "Atonal Storm", { { "pitchChance", 1.f }, { "pitchRange", 24.f }, { "scale", 0.f }, { "velChance", 1.f }, { "velRange", 60.f }, { "octaveChance", 0.3f }, { "chordAsOne", 0.f } } },
    { "One Note Morse", { { "pitchChance", 1.f }, { "pitchMode", 2.f }, { "pitchNote", 69.f }, { "scale", 0.f }, { "playChance", 0.65f }, { "lenChance", 1.f }, { "lenA", 1.f }, { "lenB", 5.f } } },
    { "Staccato Flicker", { { "pitchChance", 0.f }, { "lenChance", 0.8f }, { "lenMode", 1.f }, { "lenA", 0.f }, { "lenB", 3.f } } },
    { "Long Tails", { { "pitchChance", 0.f }, { "lenChance", 0.5f }, { "lenMode", 2.f }, { "lenA", 9.f } } },
    { "Tight Pulse", { { "pitchChance", 0.f }, { "velChance", 0.f }, { "lenChance", 1.f }, { "lenMode", 0.f }, { "lenA", 3.f } } },
    { "Clip The Holds", { { "pitchChance", 0.f }, { "lenChance", 1.f }, { "lenMode", 3.f }, { "lenA", 5.f } } },
    { "Accent Coin", { { "pitchChance", 0.f }, { "velChance", 0.3f }, { "velMode", 2.f }, { "velValue", 127.f } } },
    { "Three In Four", { { "pitchChance", 0.f }, { "condOn", 1.f }, { "condLength", 4.f }, { "cond4", 0.f } } },
    { "Every Fifth Falls", { { "pitchChance", 0.2f }, { "condOn", 1.f }, { "condLength", 5.f }, { "cond5", 0.f }, { "condReset", 2.f } } },
    { "Locked Variation", { { "repeatMode", 1.f }, { "seed", 427.f }, { "pitchChance", 0.35f }, { "velChance", 0.7f }, { "octaveChance", 0.15f } } },
    { "Same Riff Twice", { { "repeatMode", 2.f }, { "seed", 1138.f }, { "pitchChance", 0.5f }, { "pitchRange", 7.f }, { "playChance", 0.85f }, { "scale", 11.f }, { "key", 9.f } } },
    { "All Together Now", { { "syncChance", 1.f }, { "pitchChance", 0.25f }, { "velChance", 0.25f }, { "octaveChance", 0.25f }, { "lenChance", 0.25f }, { "velRange", 40.f }, { "lenA", 1.f }, { "lenB", 3.f } } },
    };
    return list;
}

bool isRouting(const juce::String& id) {
    for (auto* r : { ids::diceOn, ids::midiOut, ids::outChannel, ids::rejectChannel, ids::exportBars,
                     ids::synthOn, ids::synthVol, ids::synthWave, ids::synthTone, ids::synthDecay })
        if (id == r) return true;
    return false;
}
}

int factory::size() { return (int) presets().size(); }
juce::String factory::name(int i) { return i >= 0 && i < size() ? presets()[(size_t) i].name : ""; }

void factory::load(juce::AudioProcessorValueTreeState& s, int index) {
    if (index < 0 || index >= size()) return;
    for (auto* p : s.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            if (isRouting(r->getParameterID())) continue;
            float v = r->getDefaultValue();
            for (const auto& [id, plain] : presets()[(size_t) index].values)
                if (r->getParameterID() == id) v = r->convertTo0to1(plain);
            r->setValueNotifyingHost(v);
        }
}
