#include "Presets.h"
#include <cstring>

namespace pp {
namespace {
int setNamed(const char* name) {
    const auto& all = chordSets();
    for (int i = 0; i < (int) all.size(); ++i) if (std::strcmp(all[(size_t) i].name, name) == 0) return i;
    return 0;
}
// Timeline as "pad:length" pairs (pads 1..16, lengths in sixteenths); "-:length" is a rest.
struct Spec {
    const char* name; const char* category; const char* set;
    int root;                                                  // -1: the set's own key
    const char* line;
    int shuffle, lead, spread, addRoot, humanVel, humanTime;
};
void write(Pattern& p, const Spec& s) {
    const int set = setNamed(s.set);
    loadSet(p, set, s.root < 0 ? chordSets()[(size_t) set].defaultRoot : s.root);
    int at = 0;
    for (const char* c = s.line; *c != 0;) {
        int pad = 0, len = 0;
        if (*c == '-') { pad = -1; ++c; }
        else while (*c >= '0' && *c <= '9') pad = pad * 10 + (*c++ - '0');
        if (*c == ':') ++c;
        while (*c >= '0' && *c <= '9') len = len * 10 + (*c++ - '0');
        while (*c == ' ') ++c;
        if (len <= 0) break;
        if (pad > 0) addEvent(p, at, len, pad - 1);
        at += len;
    }
    p.s.bars = std::max(1, (at + kBarSteps - 1) / kBarSteps);
    p.s.snap = 2;
    p.s.shuffle = s.shuffle; p.s.lead = s.lead; p.s.spread = s.spread; p.s.addRoot = s.addRoot;
    p.s.humanVel = s.humanVel; p.s.humanTime = s.humanTime;
}
}

const std::vector<FactoryPreset>& factoryPresets() {
    static const std::vector<FactoryPreset> presets = [] {
        const std::vector<Spec> specs = {
            { "Porch Light", "Pop", "Front Porch", -1, "1:16 2:16 3:16 4:16", 50, 1, 0, 0, 0, 0 },
            { "Skyline", "Pop", "Skyline Chorus", -1, "1:16 8:16 3:16 4:16 1:16 8:16 4:16 2:16", 50, 1, 0, 0, 12, 8 },
            { "Old Photograph", "Pop", "Bittersweet Radio", -1, "1:16 2:16 3:16 4:16 1:16 2:16 9:16 7:16", 50, 1, 0, 0, 10, 10 },
            { "Sunday Walk-Up", "Soul & Gospel", "Sunday Service", -1, "2:8 3:8 4:16 5:8 6:8 1:16", 58, 1, 0, 0, 18, 15 },
            { "Last Stop", "Soul & Gospel", "Late Bus Home", -1, "1:14 2:2 3:12 6:4 4:16 7:8 8:8", 60, 1, 0, 0, 20, 20 },
            { "Booth Nine", "Soul & Gospel", "Velvet Booth", -1, "1:16 2:16 7:8 8:8 1:16", 57, 1, 0, 0, 15, 12 },
            { "Two Five One", "Jazz", "Blue Lamp", -1, "2:16 3:16 1:32 2:16 7:16 1:16 4:8 7:8", 62, 1, 0, 0, 20, 18 },
            { "Smoky Turnaround", "Jazz", "Smoke Ring Minor", -1, "1:16 5:16 2:16 3:16", 62, 1, 0, 0, 18, 15 },
            { "Window Seat", "Lo-fi", "Rain on Glass", -1, "1:16 2:16 3:16 4:6 -:2 4:8", 63, 1, 1, 0, 30, 45 },
            { "Side B", "Lo-fi", "Tape Dusk", -1, "1:12 2:4 3:16 6:16 5:8 9:8", 61, 1, 0, 0, 30, 40 },
            { "Neon Pulse", "Electronic", "Neon Crosswalk", -1, "1:6 1:6 2:4 3:6 3:6 4:4", 50, 1, 0, 0, 0, 0 },
            { "Stab Factory", "Electronic", "Warehouse Stabs", -1, "1:2 -:4 1:2 -:2 1:2 -:4 2:2 -:4 2:2 -:2 3:4 -:2", 54, 1, 0, 0, 10, 0 },
            { "Hands Up", "Electronic", "Festival Lift", -1, "4:12 4:4 1:12 1:4 2:12 2:4 3:12 3:4", 50, 1, 3, 2, 0, 0 },
            { "Far Ridge", "Cinematic", "Long Horizon", -1, "1:32 2:32 3:32 4:32", 50, 1, 0, 2, 8, 20 },
            { "Homestead", "Cinematic", "Wide Valley", -1, "1:16 5:16 2:16 1:16", 50, 1, 3, 0, 6, 10 },
            { "Weightless", "Cinematic", "Cold Orbit", -1, "1:32 2:32 1:32 3:32", 50, 1, 0, 0, 10, 30 },
            { "Night Drive", "Modal", "Dorian Drive", -1, "1:12 2:4 1:12 2:4 4:16 6:8 7:8", 50, 1, 0, 0, 10, 6 },
            { "Lifted", "Modal", "Lydian Air", -1, "1:16 2:16 1:16 4:8 3:8", 50, 1, 0, 0, 12, 14 },
            { "Desert Bloom", "Modal", "Phrygian Dust", -1, "1:24 2:8 3:16 2:16", 50, 1, 0, 0, 10, 8 },
            { "Twelve Bar", "Blues & Rock", "Twelve Bar Kit", -1,
              "1:16 2:16 1:16 1:16 2:16 2:16 1:16 1:16 3:16 2:16 1:16 3:16", 66, 1, 0, 0, 18, 12 },
            { "Loud Room", "Blues & Rock", "Garage Fifths", -1, "1:6 1:2 -:2 2:6 3:6 3:2 -:2 6:6", 50, 0, 0, 1, 8, 0 },
            { "Slack Tide", "Folk & Country", "Harbour Folk", -1, "1:16 2:16 4:16 3:16", 54, 1, 0, 0, 15, 20 },
            { "Drifting", "Ambient", "Slow Ferry", -1, "1:32 2:32 3:32 6:32", 50, 1, 3, 0, 10, 40 },
            { "Blank Page", "Utility", "Empty", -1, "", 50, 0, 0, 0, 0, 0 },
        };
        std::vector<FactoryPreset> out;
        for (const auto& s : specs) {
            FactoryPreset f { s.name, s.category, {}, {} };
            for (int i = 0; i < kPatterns; ++i) write(f.bank[(size_t) i], s);
            // Pattern 1 holds the progression; 2 the same pads in a brighter or darker key; the rest wait for you.
            changeRoot(f.bank[1], (f.bank[0].s.setRoot + 5) % 12);
            for (int i = 2; i < kPatterns; ++i) f.bank[(size_t) i].numEvents = 0;
            out.push_back(f);
        }
        return out;
    }();
    return presets;
}
} // namespace pp
