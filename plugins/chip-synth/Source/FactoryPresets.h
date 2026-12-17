#pragma once
// Factory presets: each lists only the values that differ from the parameter defaults.
// Values are in real units; choices are indices (see Params.h), switches are 0/1.
#include <utility>
#include <vector>

namespace cs
{
struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        { "Init", "Utility", {} },
        { "Init Arp", "Utility", { { "arpon", 1 }, { "arprate", 2 } } },

        // Leads
        { "Square Lead", "Lead", { { "voices", 0 }, { "duty", 0.5f }, { "sustain", 0.85f }, { "vibdepth", 18 }, { "authentic", 1 } } },
        { "Quarter Pulse Lead", "Lead", { { "voices", 0 }, { "duty", 0.25f }, { "sustain", 0.8f }, { "vibdepth", 14 }, { "glide", 40 } } },
        { "Thin Pulse Lead", "Lead", { { "voices", 0 }, { "duty", 0.125f }, { "decay", 400 }, { "sustain", 0.75f }, { "vibdepth", 22 }, { "vibdelay", 350 } } },
        { "Sweep PWM Lead", "Lead", { { "voices", 0 }, { "duty", 0.5f }, { "pwmdepth", 0.9f }, { "pwmrate", 1.6f }, { "sustain", 0.9f }, { "release", 140 } } },
        { "Boss Fight", "Lead", { { "voices", 0 }, { "duty", 0.25f }, { "pwmdepth", 0.35f }, { "pwmrate", 7 }, { "sub", 0.4f }, { "sustain", 0.9f },
                                  { "vibdepth", 28 }, { "vibdelay", 120 }, { "authentic", 1 } } },
        { "Portamento Hero", "Lead", { { "voices", 0 }, { "duty", 0.5f }, { "glide", 110 }, { "sustain", 0.9f }, { "vibdepth", 25 }, { "release", 180 } } },
        { "Dream Whistle", "Lead", { { "voices", 0 }, { "wave", 1 }, { "sustain", 1 }, { "vibdepth", 35 }, { "vibdelay", 300 }, { "attack", 12 }, { "release", 220 } } },
        { "Tri Lead", "Lead", { { "voices", 0 }, { "wave", 1 }, { "authentic", 1 }, { "sustain", 1 }, { "vibdepth", 15 }, { "tone", 6000 } } },

        // Bass
        { "Triangle Bass", "Bass", { { "voices", 0 }, { "wave", 1 }, { "authentic", 1 }, { "sustain", 1 }, { "tune", -12 }, { "release", 30 } } },
        { "Pulse Bass", "Bass", { { "voices", 0 }, { "duty", 0.25f }, { "tune", -12 }, { "decay", 220 }, { "sustain", 0.55f }, { "release", 40 } } },
        { "Octave Bounce", "Bass", { { "voices", 0 }, { "duty", 0.5f }, { "sub", 0.7f }, { "tune", -12 }, { "decay", 160 }, { "sustain", 0.4f }, { "slide", 12 }, { "slidetime", 60 } } },
        { "Gritty 4-Bit Bass", "Bass", { { "voices", 0 }, { "wave", 1 }, { "tune", -12 }, { "bits", 4 }, { "sustain", 1 }, { "crushhz", 14000 }, { "release", 25 } } },
        { "Slap Zap Bass", "Bass", { { "voices", 0 }, { "duty", 0.125f }, { "tune", -12 }, { "decay", 120 }, { "sustain", 0.3f }, { "slide", 7 }, { "slidetime", 40 } } },

        // Arps
        { "Classic Chord Arp", "Arp", { { "arpon", 1 }, { "arpmode", 0 }, { "arprate", 0 }, { "arphz", 30 }, { "duty", 0.25f }, { "authentic", 1 },
                                         { "sustain", 1 }, { "arpgate", 0.9f }, { "voices", 0 } } },
        { "Fast Triad Shimmer", "Arp", { { "arpon", 1 }, { "arpmode", 2 }, { "arprate", 0 }, { "arphz", 50 }, { "duty", 0.125f }, { "sustain", 1 }, { "arpgate", 1 },
                                          { "voices", 0 }, { "arpoct", 2 } } },
        { "Synced 16th Arp", "Arp", { { "arpon", 1 }, { "arpmode", 0 }, { "arprate", 2 }, { "arpoct", 2 }, { "duty", 0.25f }, { "decay", 140 }, { "sustain", 0.2f },
                                       { "arpgate", 0.6f }, { "voices", 1 } } },
        { "Down Cascade", "Arp", { { "arpon", 1 }, { "arpmode", 1 }, { "arprate", 2 }, { "arpoct", 3 }, { "wave", 1 }, { "sustain", 0.8f }, { "arpgate", 0.7f },
                                    { "voices", 1 }, { "release", 90 } } },
        { "Ping-Pong Arp", "Arp", { { "arpon", 1 }, { "arpmode", 2 }, { "arprate", 4 }, { "arpoct", 2 }, { "duty", 0.5f }, { "pwmdepth", 0.5f }, { "decay", 200 },
                                     { "sustain", 0.3f }, { "arpgate", 0.5f }, { "voices", 2 } } },
        { "Random Sparkle", "Arp", { { "arpon", 1 }, { "arpmode", 3 }, { "arprate", 2 }, { "arpoct", 3 }, { "duty", 0.125f }, { "decay", 100 }, { "sustain", 0 },
                                      { "arpgate", 0.5f }, { "voices", 2 } } },
        { "Played Order Run", "Arp", { { "arpon", 1 }, { "arpmode", 4 }, { "arprate", 3 }, { "arpoct", 1 }, { "duty", 0.25f }, { "sustain", 0.5f }, { "voices", 1 } } },
        { "Chord Stab Gate", "Arp", { { "arpon", 1 }, { "arpmode", 5 }, { "arprate", 4 }, { "duty", 0.5f }, { "decay", 120 }, { "sustain", 0 }, { "arpgate", 0.4f },
                                       { "voices", 3 } } },
        { "Bit Rain", "Arp", { { "arpon", 1 }, { "arpmode", 3 }, { "arprate", 0 }, { "arphz", 14 }, { "arpoct", 3 }, { "wave", 1 }, { "bits", 5 }, { "decay", 90 },
                                { "sustain", 0 }, { "arpgate", 0.8f }, { "voices", 2 } } },

        // Chords / pads
        { "Pulse Chords", "Chords", { { "voices", 3 }, { "duty", 0.5f }, { "attack", 8 }, { "sustain", 0.7f }, { "release", 120 }, { "tone", 7000 } } },
        { "Thin Organ", "Chords", { { "voices", 3 }, { "duty", 0.25f }, { "pwmdepth", 0.4f }, { "pwmrate", 5 }, { "sustain", 1 }, { "release", 100 } } },
        { "Lo-Fi Pad", "Chords", { { "voices", 3 }, { "wave", 1 }, { "attack", 250 }, { "sustain", 1 }, { "release", 600 }, { "bits", 6 }, { "tone", 4500 } } },
        { "Handheld Chime", "Chords", { { "voices", 3 }, { "duty", 0.125f }, { "decay", 900 }, { "sustain", 0 }, { "release", 300 }, { "vibdepth", 10 } } },

        // Drums and sound effects (play low notes; the pitch slide does the work)
        { "Chip Kick", "Drums", { { "voices", 0 }, { "wave", 1 }, { "slide", 24 }, { "slidetime", 90 }, { "decay", 220 }, { "sustain", 0 }, { "release", 30 }, { "tune", -12 } } },
        { "Noise Snare", "Drums", { { "voices", 1 }, { "wave", 2 }, { "decay", 150 }, { "sustain", 0 }, { "release", 30 }, { "slide", 6 }, { "slidetime", 40 } } },
        { "Closed Hat", "Drums", { { "voices", 1 }, { "wave", 3 }, { "decay", 45 }, { "sustain", 0 }, { "release", 10 }, { "tune", 24 } } },
        { "Open Hat", "Drums", { { "voices", 1 }, { "wave", 3 }, { "decay", 320 }, { "sustain", 0 }, { "release", 80 }, { "tune", 24 } } },
        { "Tom Drop", "Drums", { { "voices", 1 }, { "wave", 1 }, { "slide", 12 }, { "slidetime", 160 }, { "decay", 300 }, { "sustain", 0 } } },
        { "Laser Zap", "SFX", { { "voices", 0 }, { "duty", 0.25f }, { "slide", 24 }, { "slidetime", 180 }, { "decay", 260 }, { "sustain", 0 }, { "authentic", 1 } } },
        { "Power-Up", "SFX", { { "voices", 0 }, { "duty", 0.5f }, { "slide", -24 }, { "slidetime", 700 }, { "decay", 800 }, { "sustain", 0 }, { "vibdepth", 40 },
                               { "vibrate", 13 }, { "vibdelay", 0 } } },
        { "Coin", "SFX", { { "voices", 0 }, { "duty", 0.5f }, { "slide", 5 }, { "slidetime", 60 }, { "decay", 350 }, { "sustain", 0 }, { "tune", 12 } } },
        { "Explosion", "SFX", { { "voices", 0 }, { "wave", 2 }, { "slide", -12 }, { "slidetime", 1200 }, { "decay", 1400 }, { "sustain", 0 }, { "release", 300 },
                                { "bits", 5 }, { "crushhz", 12000 } } },
        { "Wind Gust", "SFX", { { "voices", 0 }, { "wave", 2 }, { "attack", 600 }, { "decay", 1500 }, { "sustain", 0.5f }, { "release", 900 }, { "tone", 2500 }, { "tune", 12 } } },
    };
    return p;
}
} // namespace cs
