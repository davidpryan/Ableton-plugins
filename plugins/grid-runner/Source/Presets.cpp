// Factory content, written for Grid Runner. Each pattern is three short strings:
//   notes: one token per step, "." = rest, a number = semitones above the root, "~" after it = tie,
//          "!" = accent, "," = soft
//   curve: one hex digit per step (0..f), repeated to fill the pattern
#include "Presets.h"
#include <cstdlib>
#include <sstream>

namespace gr {
namespace {

Pattern make(const char* notes, const char* curve, int rate = 4, bool smooth = false, int dir = 0) {
    Pattern p;
    p.rate = rate; p.smooth = smooth; p.direction = dir;
    std::istringstream in(notes);
    std::string tok;
    int i = 0;
    while (i < kMaxSteps && in >> tok) {
        auto& s = p.steps[(size_t) i];
        if (tok[0] != '.') {
            s.gate = true;
            s.pitch = (uint8_t) std::atoi(tok.c_str());
            s.vel = 94;
            for (char c : tok) {
                if (c == '~') s.tie = true;
                if (c == '!') s.vel = 122;
                if (c == ',') s.vel = 62;
            }
        }
        ++i;
    }
    p.length = i > 0 ? i : 16;
    const std::string c = curve;
    for (int k = 0; k < kMaxSteps && !c.empty(); ++k) {
        const char ch = c[(size_t) k % c.size()];
        const int v = ch >= 'a' ? ch - 'a' + 10 : ch - '0';
        p.curve[(size_t) k] = (float) v / 15.f;
    }
    return p;
}

// Bank A gets the written patterns in A1..A4 and derived fills in A5..A8.
FactoryPreset preset(const char* name, const char* cat, std::vector<std::pair<const char*, float>> params,
                     std::vector<Pattern> pats) {
    FactoryPreset f { name, cat, std::move(params), {} };
    for (size_t i = 0; i < pats.size() && i < 4; ++i) f.bank.p[i] = pats[i];
    const int n = (int) pats.size();
    for (int k = 0; k < 4 && n > 0; ++k) {
        Pattern q = pats[(size_t) (k % n)];
        if (k == 0) shiftSteps(q, 2);
        if (k == 1) transposePattern(q, 12);
        if (k == 2) alterPattern(q, (uint32_t) (name[0] * 31 + name[1]));
        if (k == 3) reversePattern(q);
        f.bank.p[(size_t) (4 + k)] = q;
    }
    return f;
}

} // namespace

const std::vector<FactoryPreset>& factoryPresets() {
    static const std::vector<FactoryPreset> all = {
        preset("Init", "Start", {}, { make("12 . . . 12 . . . 12 . . . 12 . . .", "0") }),

        preset("Night Shift", "Bass", { { "gate", 0.55f } }, {
            make("12! . 12, 24 . 12 . 15 12! . 12, 22 . 19 . 17", "8") ,
            make("12! . 12, 24 . 12 . 15 8! . 8, 20 . 10 . 22", "a"),
            make("12~ 24 . 12 . 15~ 17 . 12! . 24, . 22 . 19 .", "4579b9754", 4) }),
        preset("Rubber Floor", "Bass", { { "gate", 0.45f }, { "swing", 0.35f } }, {
            make("12! . . 12, . . 15 . 17 . . 12, . 10 . .", "6c48"),
            make("12! . . 12, . . 15 . 19 . 17 . 15 . 10 .", "6c48") }),
        preset("Low Orbit", "Bass", { { "gate", 0.9f }, { "root", 24.f } }, {
            make("12~ 12 . . 19 . 12 . 15~ 15 . . 10 . 14 .", "23456789abcdefed", 4, true),
            make("8~ 8 . . 15 . 8 . 10~ 10 . . 17 . 10 .", "fedcba9876543234", 4, true) }),
        preset("Octave Engine", "Bass", { { "gate", 0.4f } }, {
            make("12! 24, 12 24, 12! 24, 12 24, 15! 27, 15 27, 10! 22, 10 22,", "3579"),
            make("8! 20, 8 20, 8! 20, 8 20, 10! 22, 10 22, 7! 19, 11 23,", "3579") }),

        preset("Acid Ladder", "Acid", { { "gate", 0.5f }, { "accent", 0.f } }, {
            make("12! 12, 24~ 12 . 13! 12~ 15 . 12, 24! . 19~ 18 12 .", "46a3f7294d5b8e16", 4),
            make("12! . 12~ 24 13! . 12, 12~ 15~ 12 . 27! 24 . 22~ 19", "2f4d6b8a9c7e5f3a", 4),
            make("12 15~ 17~ 18~ 19! . 24 . 12 . 13~ 12 . 10! . 11", "f8c4a2e6", 4) }),
        preset("Squelch Stairs", "Acid", { { "gate", 0.55f }, { "swing", 0.15f } }, {
            make("12! 15 19 24~ 27! . 24, 19 14! 17 20 26~ 29! . 26, 20", "123456789abcdef8", 4),
            make("24! . 19~ 12 . 15 . 18~ 19! . 12, . 13~ 12 10 .", "c4e2", 4) }),
        preset("Wet Circuit", "Acid", { { "gate", 0.65f } }, {
            make("12~ 24~ 12 . 12! . 22 . 12~ 13 . 12 25! . 24~ 19", "9f1e3c5a", 4) }),

        preset("Glass Stairs", "Arps", { { "gate", 0.5f }, { "root", 48.f } }, {
            make("0 3 7 10 12 15 19 22 24 22 19 15 12 10 7 3", "89abcdef", 4, true),
            make("8 12 15 19 20 24 27 31 32 31 27 24 20 19 15 12", "fedcba98", 4, true),
            make("5 8 12 15 17 20 24 27 29 27 24 20 17 15 12 8", "68acea86", 4, true) }),
        preset("Triplet Fountain", "Arps", { { "gate", 0.6f }, { "root", 48.f } }, {
            make("0! 7 12 16 19 24 4! 11 16 19 23 28", "579bdf", 5),
            make("9! 16 21 24 28 33 5! 12 17 21 24 29", "579bdf", 5) }),
        preset("Three Against Four", "Arps", { { "gate", 0.45f }, { "root", 48.f } }, {
            make("12! 19 22 24 19 22 12! 19 22 24 19 22 15", "3f7b") }),
        preset("Pendulum", "Arps", { { "gate", 0.7f }, { "root", 48.f } }, {
            make("0! 2 3 7 8 12 14 15 19", "2468ace", 4, true, 2),
            make("24! 20 19 15 14 12 8 7 3", "eca8642", 4, true, 2) }),

        preset("Lead Signal", "Leads", { { "gate", 0.8f }, { "root", 48.f } }, {
            make("12!~ 12 15 . 19~ 19 . 17 15~ 15 . 12 14 . 10 . "
                 "12!~ 12 15 . 19~ 19 . 22 24~ 24~ 24 . 22 . 19 .", "0123456789abcdef", 4, true) }),
        preset("Call Sign", "Leads", { { "gate", 0.55f }, { "root", 48.f }, { "swing", 0.25f } }, {
            make("19! . 19 . 24~ 22 . . 19 . 17 . 15~ 17~ 19 .", "a"),
            make("15! . 15 . 20~ 19 . . 15 . 14 . 12~ 12~ 12 .", "6") }),
        preset("Paper Planes", "Leads", { { "gate", 0.75f }, { "root", 48.f } }, {
            make("7 . 12 14 . 16~ 19 . 21! . 19 16 . 14 12 .", "7", 2),
            make("9 . 12 16 . 17~ 21 . 24! . 21 19 . 16 14 .", "9", 2) }),

        preset("Slow Tide", "Ambient", { { "gate", 1.f }, { "root", 48.f }, { "release", 0.7f } }, {
            make("0~ 0~ 0~ 0 7~ 7~ 7~ 7 3~ 3~ 3~ 3 10~ 10~ 10~ 10", "02468acefeca8642", 2, true),
            make("8~ 8~ 8~ 8 3~ 3~ 3~ 3 5~ 5~ 5~ 5 7~ 7~ 7~ 7", "fca8642024689abc", 2, true) }),
        preset("Far Beacons", "Ambient", { { "gate", 0.9f }, { "root", 60.f }, { "release", 0.8f } }, {
            make("12 . . . . 7, . . . . 15 . . . . . 19, . . . . . 10", "8bda", 2, true, 0) }),
        preset("Coin Toss", "Ambient", { { "gate", 0.8f }, { "root", 48.f } }, {
            make("0 . 7 . 10 12 . 15 . 19 . 22 24 . 3 .", "5a2e7c", 2, false, 3) }),

        preset("Filter Painter", "Modulation", { { "mute", 1.f }, { "cc", 74.f } }, {
            make(". . . . . . . . . . . . . . . .", "f0f0c0c0a0a08888", 4),
            make(". . . . . . . . . . . . . . . .", "0123456789abcdef", 4, true),
            make(". . . . . . . . . . . . . . . .", "f8421000f8421000", 4, true),
            make(". . . . . . . . . . . . . . . .", "7bdfdb7342010248", 4, true) }),
        preset("Pump Curve", "Modulation", { { "mute", 1.f }, { "cc", 11.f } }, {
            make(". . . . . . . . . . . . . . . .", "05be", 4, true),
            make(". . . . . . . . . . . . . . . .", "f963", 4, true) }),
        preset("Stutter Gate", "Modulation", { { "mute", 1.f }, { "cc", 7.f } }, {
            make(". . . . . . . . . . . . . . . .", "f0f0ff00f0ffff00", 4),
            make(". . . . . . . . . . . . . . . . . . . . . . . . . . . . . . . .", "f0f0f0f0ff00ff00fff0fff0f0f0f0f0", 6) }),
    };
    return all;
}
} // namespace gr
