#include "Presets.h"

// Parameter ids and choice indices (see PluginProcessor.cpp):
//   style: 0 Digital, 1 Tape, 2 BBD, 3 Analog      mode: 0 Stereo, 1 Ping-Pong, 2 Dual, 3 Rhythm, 4 Multi-Tap, 5 Space Echo, 6 Dub
//   wave 2: taps 2..8, tapspread/taptilt, head1..3 (0/1), spaceverb, shift (Hz), dubfreq, dubres, throw/throwonly (0/1), throwlen (ms), throwlevel (dB), throwfb
//   note:  0 1/32, 1 1/16T, 2 1/16, 3 1/16., 4 1/8T, 5 1/8, 6 1/8., 7 1/4T, 8 1/4, 9 1/4., 10 1/2T, 11 1/2, 12 1/2., 13 1 bar
//   pattern: 0 Triple, 1 Dotted, 2 Gallop, 3 Skip, 4 Hold-Up, 5 Bounce, 6 Waltz, 7 Cascade
//   gate bits g1..g16 are 0/1; gatetarget: 0 Send, 1 Wet
namespace echolab
{
namespace
{
std::vector<std::pair<const char*, float>> gatePattern (const char* bits, std::vector<std::pair<const char*, float>> v)
{
    static const char* ids[16] = { "g1", "g2", "g3", "g4", "g5", "g6", "g7", "g8", "g9", "g10", "g11", "g12", "g13", "g14", "g15", "g16" };
    for (int i = 0; i < 16 && bits[i]; ++i) v.push_back ({ ids[i], bits[i] == 'x' ? 1.f : 0.f });
    v.push_back ({ "gate", 1.f });
    return v;
}
}

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init", "Utility", { { "style", 0 }, { "sync", 0 }, { "time", 350 }, { "feedback", 0.35f }, { "mix", 0.3f }, { "lowcut", 40 }, { "highcut", 16000 }, { "drive", 0 }, { "age", 0 }, { "moddepth", 0 } } },

        // ---- Tape
        { "Tape Slapback", "Tape", { { "style", 1 }, { "sync", 0 }, { "time", 110 }, { "feedback", 0.12f }, { "mix", 0.28f }, { "drive", 0.35f }, { "age", 0.3f }, { "highcut", 7500 }, { "lowcut", 120 } } },
        { "Quarter Note Tape", "Tape", { { "style", 1 }, { "note", 8 }, { "feedback", 0.42f }, { "mix", 0.3f }, { "drive", 0.4f }, { "age", 0.4f }, { "highcut", 6500 }, { "lowcut", 150 } } },
        { "Dotted Eighth Tape", "Tape", { { "style", 1 }, { "note", 6 }, { "feedback", 0.5f }, { "mix", 0.32f }, { "drive", 0.45f }, { "age", 0.45f }, { "highcut", 6000 }, { "lowcut", 180 } } },
        { "Worn Out Reel", "Tape", { { "style", 1 }, { "note", 8 }, { "feedback", 0.6f }, { "mix", 0.35f }, { "drive", 0.6f }, { "age", 1.f }, { "moddepth", 0.5f }, { "highcut", 4500 }, { "lowcut", 220 } } },
        { "Dub Spring Tape", "Tape", { { "style", 1 }, { "note", 6 }, { "feedback", 0.72f }, { "mix", 0.4f }, { "drive", 0.55f }, { "age", 0.6f }, { "highcut", 3800 }, { "lowcut", 300 }, { "width", 0.6f } } },
        { "Tape Ping-Pong", "Tape", { { "style", 1 }, { "mode", 1 }, { "note", 8 }, { "feedback", 0.5f }, { "mix", 0.3f }, { "drive", 0.35f }, { "age", 0.35f }, { "highcut", 6500 }, { "lowcut", 160 } } },
        { "Tape Runaway", "Tape", { { "style", 1 }, { "note", 5 }, { "feedback", 1.02f }, { "mix", 0.4f }, { "drive", 0.7f }, { "age", 0.7f }, { "highcut", 3500 }, { "lowcut", 250 } } },

        // ---- BBD
        { "Bucket Brigade", "BBD", { { "style", 2 }, { "note", 5 }, { "feedback", 0.4f }, { "mix", 0.3f }, { "drive", 0.3f }, { "age", 0.3f }, { "moddepth", 0.35f }, { "modrate", 0.45f } } },
        { "Murky Chorus Echo", "BBD", { { "style", 2 }, { "sync", 0 }, { "time", 190 }, { "feedback", 0.45f }, { "mix", 0.32f }, { "drive", 0.35f }, { "age", 0.5f }, { "moddepth", 0.7f }, { "modrate", 0.8f } } },
        { "Analog Dream", "BBD", { { "style", 2 }, { "mode", 1 }, { "note", 6 }, { "feedback", 0.55f }, { "mix", 0.35f }, { "age", 0.45f }, { "moddepth", 0.5f }, { "modrate", 0.35f }, { "highcut", 5000 } } },
        { "Dark Matter", "BBD", { { "style", 2 }, { "note", 8 }, { "feedback", 0.68f }, { "mix", 0.4f }, { "drive", 0.45f }, { "age", 0.9f }, { "moddepth", 0.4f }, { "highcut", 3000 }, { "lowcut", 200 } } },
        { "Short Warble", "BBD", { { "style", 2 }, { "sync", 0 }, { "time", 70 }, { "feedback", 0.3f }, { "mix", 0.4f }, { "age", 0.4f }, { "moddepth", 0.9f }, { "modrate", 2.2f } } },

        // ---- Analog / Digital
        { "Warm Analog Eighth", "Analog", { { "style", 3 }, { "note", 5 }, { "feedback", 0.38f }, { "mix", 0.28f }, { "drive", 0.4f }, { "age", 0.3f }, { "highcut", 7000 } } },
        { "Smooth Triplet", "Analog", { { "style", 3 }, { "note", 4 }, { "feedback", 0.45f }, { "mix", 0.3f }, { "drive", 0.35f }, { "age", 0.25f }, { "moddepth", 0.2f } } },
        { "Analog Wide Dual", "Analog", { { "style", 3 }, { "mode", 2 }, { "note", 5 }, { "ratio", 1.5f }, { "feedback", 0.42f }, { "mix", 0.3f }, { "drive", 0.3f }, { "width", 1.f } } },
        { "Clean Digital 1/4", "Digital", { { "style", 0 }, { "note", 8 }, { "feedback", 0.35f }, { "mix", 0.25f }, { "highcut", 12000 }, { "lowcut", 80 } } },
        { "Clean Ping-Pong", "Digital", { { "style", 0 }, { "mode", 1 }, { "note", 5 }, { "feedback", 0.5f }, { "mix", 0.28f }, { "highcut", 10000 }, { "lowcut", 120 } } },
        { "Haas Widener", "Digital", { { "style", 0 }, { "mode", 2 }, { "sync", 0 }, { "time", 18 }, { "ratio", 1.6f }, { "feedback", 0.f }, { "mix", 0.5f }, { "lowcut", 100 } } },
        { "Ducked Throw", "Digital", { { "style", 0 }, { "note", 8 }, { "feedback", 0.55f }, { "mix", 0.45f }, { "duck", 0.85f }, { "duckrel", 220 }, { "highcut", 9000 }, { "lowcut", 200 } } },

        // ---- Rhythm echoes
        { "Triple Taps", "Rhythm", { { "style", 3 }, { "mode", 3 }, { "pattern", 0 }, { "note", 5 }, { "feedback", 0.35f }, { "mix", 0.35f }, { "drive", 0.25f }, { "highcut", 8000 } } },
        { "Dotted Roll", "Rhythm", { { "style", 1 }, { "mode", 3 }, { "pattern", 1 }, { "note", 5 }, { "feedback", 0.4f }, { "mix", 0.35f }, { "drive", 0.3f }, { "age", 0.3f } } },
        { "Gallop", "Rhythm", { { "style", 3 }, { "mode", 3 }, { "pattern", 2 }, { "note", 8 }, { "feedback", 0.3f }, { "mix", 0.38f } } },
        { "Skipping Stone", "Rhythm", { { "style", 0 }, { "mode", 3 }, { "pattern", 3 }, { "note", 6 }, { "feedback", 0.35f }, { "mix", 0.33f }, { "highcut", 9000 } } },
        { "Hold Up", "Rhythm", { { "style", 2 }, { "mode", 3 }, { "pattern", 4 }, { "note", 5 }, { "feedback", 0.45f }, { "mix", 0.35f }, { "age", 0.4f } } },
        { "Bouncing Ball", "Rhythm", { { "style", 3 }, { "mode", 3 }, { "pattern", 5 }, { "note", 8 }, { "feedback", 0.4f }, { "mix", 0.35f } } },
        { "Waltz Echo", "Rhythm", { { "style", 1 }, { "mode", 3 }, { "pattern", 6 }, { "note", 8 }, { "feedback", 0.32f }, { "mix", 0.32f }, { "age", 0.4f } } },
        { "Cascade", "Rhythm", { { "style", 0 }, { "mode", 3 }, { "pattern", 7 }, { "note", 8 }, { "feedback", 0.5f }, { "mix", 0.4f }, { "highcut", 10000 } } },

        // ---- Pitch and glitch
        { "Octave Up Ladder", "Pitch", { { "style", 0 }, { "note", 8 }, { "pitch", 12 }, { "feedback", 0.62f }, { "mix", 0.35f }, { "highcut", 9000 }, { "lowcut", 150 } } },
        { "Octave Down Abyss", "Pitch", { { "style", 3 }, { "note", 8 }, { "pitch", -12 }, { "feedback", 0.65f }, { "mix", 0.4f }, { "highcut", 5000 }, { "drive", 0.3f } } },
        { "Fifth Spiral", "Pitch", { { "style", 3 }, { "mode", 1 }, { "note", 6 }, { "pitch", 7 }, { "feedback", 0.6f }, { "mix", 0.35f }, { "highcut", 8000 } } },
        { "Slow Descend", "Pitch", { { "style", 1 }, { "note", 8 }, { "pitch", -2 }, { "feedback", 0.7f }, { "mix", 0.38f }, { "age", 0.5f }, { "highcut", 6000 } } },
        { "Shimmer Echo", "Pitch", { { "style", 0 }, { "mode", 1 }, { "note", 6 }, { "pitch", 12 }, { "feedback", 0.7f }, { "mix", 0.4f }, { "highcut", 12000 }, { "lowcut", 250 }, { "moddepth", 0.3f } } },
        { "Reverse Echo", "Pitch", { { "style", 3 }, { "note", 8 }, { "reverse", 1 }, { "feedback", 0.35f }, { "mix", 0.4f }, { "highcut", 8000 } } },
        { "Backwards Ping-Pong", "Pitch", { { "style", 1 }, { "mode", 1 }, { "note", 6 }, { "reverse", 1 }, { "feedback", 0.5f }, { "mix", 0.4f }, { "age", 0.3f } } },
        { "Random Intervals", "Glitch", { { "style", 0 }, { "note", 5 }, { "random", 0.7f }, { "feedback", 0.6f }, { "mix", 0.4f }, { "highcut", 9000 }, { "lowcut", 200 } } },
        { "Stutter Garden", "Glitch", { { "style", 0 }, { "note", 8 }, { "glitch", 0.7f }, { "feedback", 0.6f }, { "mix", 0.4f }, { "highcut", 10000 } } },
        { "Pitch Glitch Machine", "Glitch", { { "style", 2 }, { "note", 6 }, { "random", 0.6f }, { "glitch", 0.6f }, { "feedback", 0.65f }, { "mix", 0.45f }, { "age", 0.5f } } },
        { "Broken Cassette", "Glitch", { { "style", 1 }, { "note", 8 }, { "pitch", -1 }, { "glitch", 0.35f }, { "random", 0.2f }, { "feedback", 0.62f }, { "mix", 0.4f }, { "age", 1.f }, { "moddepth", 0.6f } } },

        // ---- Gated
        { "Gated Throw 16ths", "Gated", gatePattern ("x..x..x...x..x..", { { "style", 0 }, { "note", 5 }, { "feedback", 0.5f }, { "mix", 0.45f }, { "highcut", 10000 } }) },
        { "Stutter Gate", "Gated", gatePattern ("xx..xx..xx..xx..", { { "style", 3 }, { "note", 6 }, { "feedback", 0.55f }, { "mix", 0.45f }, { "gaterel", 25 } }) },
        { "Offbeat Wet Gate", "Gated", gatePattern ("..x...x...x...x.", { { "style", 1 }, { "note", 5 }, { "feedback", 0.55f }, { "mix", 0.5f }, { "gatetarget", 1 } }) },
        { "Trance Gate", "Gated", gatePattern ("xxxxxxxxxxxxxxxx", { { "style", 0 }, { "note", 5 }, { "feedback", 0.6f }, { "mix", 0.5f }, { "gatetarget", 1 }, { "gatedepth", 1 }, { "gateatk", 1 }, { "gaterel", 40 } }) },
        { "Rhythmic Throw", "Gated", gatePattern ("x...x.x.x...x.x.", { { "style", 3 }, { "mode", 1 }, { "note", 6 }, { "feedback", 0.6f }, { "mix", 0.5f }, { "gatedepth", 1 } }) },

        // ---- Vocal / artist styles
        { "Grimes Vocal Throw", "Vocal", gatePattern ("x..x..x...x...x.", { { "style", 3 }, { "mode", 1 }, { "note", 6 }, { "feedback", 0.55f }, { "mix", 0.42f }, { "highcut", 9000 }, { "lowcut", 250 }, { "duck", 0.5f } }) },
        { "Oxis Halo Echo", "Vocal", { { "style", 0 }, { "mode", 1 }, { "note", 6 }, { "feedback", 0.62f }, { "mix", 0.38f }, { "pitch", 12 }, { "highcut", 11000 }, { "lowcut", 300 }, { "duck", 0.6f }, { "duckrel", 300 }, { "moddepth", 0.3f } } },
        { "Purity Ring Chop Echo", "Vocal", { { "style", 3 }, { "mode", 3 }, { "pattern", 3 }, { "note", 5 }, { "feedback", 0.4f }, { "mix", 0.4f }, { "drive", 0.25f }, { "highcut", 9500 }, { "duck", 0.4f } } },
        { "Burial Rain Delay", "Vocal", { { "style", 2 }, { "note", 8 }, { "feedback", 0.62f }, { "mix", 0.35f }, { "age", 0.8f }, { "drive", 0.4f }, { "highcut", 3800 }, { "lowcut", 220 }, { "moddepth", 0.4f }, { "glitch", 0.15f } } },
        { "Samia Intimate Slap", "Vocal", { { "style", 1 }, { "sync", 0 }, { "time", 95 }, { "feedback", 0.1f }, { "mix", 0.22f }, { "drive", 0.25f }, { "age", 0.25f }, { "highcut", 7000 }, { "lowcut", 200 } } },
        { "Vocal Ducking Quarter", "Vocal", { { "style", 3 }, { "note", 8 }, { "feedback", 0.45f }, { "mix", 0.35f }, { "duck", 0.9f }, { "duckrel", 260 }, { "highcut", 8500 }, { "lowcut", 220 } } },

        // ---- Multi-tap
        { "Eight Tap Staircase", "Multi-Tap", { { "style", 0 }, { "mode", 4 }, { "taps", 8 }, { "note", 3 }, { "taptilt", 0.6f }, { "feedback", 0.3f }, { "mix", 0.35f }, { "highcut", 10000 } } },
        { "Four Tap Fall", "Multi-Tap", { { "style", 3 }, { "mode", 4 }, { "taps", 4 }, { "note", 5 }, { "taptilt", 0.8f }, { "feedback", 0.35f }, { "mix", 0.35f }, { "drive", 0.3f } } },
        { "Rising Taps", "Multi-Tap", { { "style", 0 }, { "mode", 4 }, { "taps", 6 }, { "note", 3 }, { "taptilt", -0.8f }, { "feedback", 0.25f }, { "mix", 0.4f }, { "highcut", 9000 } } },
        { "Stretched Taps", "Multi-Tap", { { "style", 1 }, { "mode", 4 }, { "taps", 5 }, { "note", 3 }, { "tapspread", 1 }, { "taptilt", 0.4f }, { "feedback", 0.35f }, { "mix", 0.38f }, { "age", 0.4f } } },
        { "Dense Cloud Taps", "Multi-Tap", { { "style", 2 }, { "mode", 4 }, { "taps", 8 }, { "sync", 0 }, { "time", 45 }, { "tapspread", 0.6f }, { "taptilt", 0.5f }, { "feedback", 0.5f }, { "mix", 0.4f }, { "moddepth", 0.5f }, { "age", 0.4f } } },
        { "Triplet Taps Duck", "Multi-Tap", { { "style", 3 }, { "mode", 4 }, { "taps", 6 }, { "note", 4 }, { "taptilt", 0.5f }, { "feedback", 0.3f }, { "mix", 0.45f }, { "duck", 0.7f }, { "duckrel", 240 } } },

        // ---- Space echo (three heads, spring reverb, tape wobble)
        { "Space Echo 1+2", "Space Echo", { { "style", 1 }, { "mode", 5 }, { "note", 6 }, { "head1", 1 }, { "head2", 1 }, { "head3", 0 }, { "feedback", 0.45f }, { "mix", 0.35f }, { "drive", 0.5f }, { "age", 0.5f }, { "spaceverb", 0.3f }, { "highcut", 6500 }, { "lowcut", 140 } } },
        { "Space Echo 1+3", "Space Echo", { { "style", 1 }, { "mode", 5 }, { "note", 5 }, { "head1", 1 }, { "head2", 0 }, { "head3", 1 }, { "feedback", 0.5f }, { "mix", 0.35f }, { "drive", 0.5f }, { "age", 0.5f }, { "spaceverb", 0.3f }, { "highcut", 6000 } } },
        { "Space Echo 2+3", "Space Echo", { { "style", 1 }, { "mode", 5 }, { "note", 5 }, { "head1", 0 }, { "head2", 1 }, { "head3", 1 }, { "feedback", 0.5f }, { "mix", 0.38f }, { "drive", 0.5f }, { "age", 0.55f }, { "spaceverb", 0.35f }, { "highcut", 5500 } } },
        { "Space Echo All Heads", "Space Echo", { { "style", 1 }, { "mode", 5 }, { "note", 5 }, { "head1", 1 }, { "head2", 1 }, { "head3", 1 }, { "feedback", 0.55f }, { "mix", 0.4f }, { "drive", 0.55f }, { "age", 0.6f }, { "spaceverb", 0.4f }, { "highcut", 5000 } } },
        { "Space Echo Swell", "Space Echo", { { "style", 1 }, { "mode", 5 }, { "note", 6 }, { "head1", 1 }, { "head2", 1 }, { "head3", 1 }, { "feedback", 0.95f }, { "mix", 0.45f }, { "drive", 0.6f }, { "age", 0.7f }, { "spaceverb", 0.5f }, { "highcut", 3800 }, { "lowcut", 220 } } },
        { "Space Echo Spring Only", "Space Echo", { { "style", 1 }, { "mode", 5 }, { "sync", 0 }, { "time", 60 }, { "head1", 1 }, { "head2", 0 }, { "head3", 0 }, { "feedback", 0.15f }, { "mix", 0.4f }, { "age", 0.4f }, { "spaceverb", 1.f }, { "highcut", 5500 } } },
        { "Guitar Space Echo", "Space Echo", { { "style", 1 }, { "mode", 5 }, { "note", 6 }, { "head1", 1 }, { "head2", 1 }, { "head3", 0 }, { "feedback", 0.4f }, { "mix", 0.3f }, { "drive", 0.4f }, { "age", 0.4f }, { "spaceverb", 0.25f }, { "highcut", 7000 }, { "lowcut", 180 } } },

        // ---- Frequency-shift echo
        { "Shift Up 30 Hz", "Freq Shift", { { "style", 0 }, { "note", 8 }, { "shift", 30 }, { "feedback", 0.6f }, { "mix", 0.4f }, { "highcut", 9000 }, { "lowcut", 150 } } },
        { "Shift Down 40 Hz", "Freq Shift", { { "style", 3 }, { "note", 8 }, { "shift", -40 }, { "feedback", 0.62f }, { "mix", 0.4f }, { "highcut", 7000 } } },
        { "Metallic Spiral", "Freq Shift", { { "style", 0 }, { "mode", 1 }, { "note", 6 }, { "shift", 120 }, { "feedback", 0.7f }, { "mix", 0.4f }, { "highcut", 10000 }, { "lowcut", 200 } } },
        { "Dissonant Drain", "Freq Shift", { { "style", 2 }, { "note", 8 }, { "shift", -220 }, { "feedback", 0.7f }, { "mix", 0.42f }, { "age", 0.5f }, { "highcut", 5500 } } },
        { "Barber Pole Echo", "Freq Shift", { { "style", 0 }, { "mode", 1 }, { "note", 5 }, { "shift", 7 }, { "feedback", 0.82f }, { "mix", 0.4f }, { "highcut", 9500 }, { "moddepth", 0.25f } } },
        { "Shifted Multi-Tap", "Freq Shift", { { "style", 3 }, { "mode", 4 }, { "taps", 5 }, { "note", 3 }, { "taptilt", 0.4f }, { "shift", 60 }, { "feedback", 0.55f }, { "mix", 0.4f } } },

        // ---- Dub
        { "Dub Siren Echo", "Dub", { { "style", 1 }, { "mode", 6 }, { "note", 6 }, { "feedback", 0.8f }, { "mix", 0.4f }, { "dubfreq", 1400 }, { "dubres", 0.55f }, { "drive", 0.5f }, { "age", 0.6f }, { "lowcut", 200 } } },
        { "Dub Skank Delay", "Dub", { { "style", 1 }, { "mode", 6 }, { "note", 6 }, { "feedback", 0.65f }, { "mix", 0.35f }, { "dubfreq", 2200 }, { "dubres", 0.3f }, { "drive", 0.45f }, { "age", 0.5f }, { "lowcut", 260 } } },
        { "Dub Dark Tunnel", "Dub", { { "style", 2 }, { "mode", 6 }, { "note", 8 }, { "feedback", 0.85f }, { "mix", 0.42f }, { "dubfreq", 500 }, { "dubres", 0.6f }, { "drive", 0.5f }, { "age", 0.8f } } },
        { "Dub Resonant Feedback", "Dub", { { "style", 3 }, { "mode", 6 }, { "note", 5 }, { "feedback", 0.95f }, { "mix", 0.4f }, { "dubfreq", 1000 }, { "dubres", 0.85f }, { "lowcut", 250 }, { "duck", 0.4f } } },
        { "Dub Throw Snare", "Dub", { { "style", 1 }, { "mode", 6 }, { "note", 6 }, { "feedback", 0.75f }, { "mix", 0.5f }, { "dubfreq", 1800 }, { "dubres", 0.45f }, { "throwonly", 1 }, { "throwlen", 250 }, { "throwlevel", 3 }, { "throwfb", 0.85f }, { "age", 0.5f } } },
        { "Dub Tape Sweep", "Dub", { { "style", 1 }, { "mode", 6 }, { "note", 8 }, { "feedback", 0.7f }, { "mix", 0.38f }, { "dubfreq", 700 }, { "dubres", 0.5f }, { "age", 0.7f }, { "moddepth", 0.45f }, { "drive", 0.55f } } },

        // ---- Vocal throws (press Throw, or automate it, to send the last word out)
        { "Throw the Last Word", "Throws", { { "style", 3 }, { "mode", 1 }, { "note", 6 }, { "throwonly", 1 }, { "throwlen", 600 }, { "throwlevel", 3 }, { "throwfb", 0.6f }, { "feedback", 0.3f }, { "mix", 0.5f }, { "highcut", 9000 }, { "lowcut", 250 } } },
        { "Quarter Note Throw", "Throws", { { "style", 1 }, { "note", 8 }, { "throwonly", 1 }, { "throwlen", 900 }, { "throwlevel", 3 }, { "throwfb", 0.65f }, { "feedback", 0.35f }, { "mix", 0.5f }, { "age", 0.4f }, { "highcut", 7500 }, { "lowcut", 250 } } },
        { "Long Ambient Throw", "Throws", { { "style", 2 }, { "mode", 1 }, { "note", 9 }, { "throwonly", 1 }, { "throwlen", 1600 }, { "throwlevel", 4 }, { "throwfb", 0.78f }, { "feedback", 0.5f }, { "mix", 0.5f }, { "age", 0.5f }, { "highcut", 5000 }, { "lowcut", 300 }, { "moddepth", 0.4f } } },
        { "Octave Halo Throw", "Throws", { { "style", 0 }, { "mode", 1 }, { "note", 6 }, { "pitch", 12 }, { "throwonly", 1 }, { "throwlen", 700 }, { "throwlevel", 3 }, { "throwfb", 0.7f }, { "feedback", 0.4f }, { "mix", 0.45f }, { "highcut", 11000 }, { "lowcut", 350 }, { "duck", 0.5f } } },
        { "Shifted Vocal Throw", "Throws", { { "style", 0 }, { "mode", 1 }, { "note", 6 }, { "shift", 35 }, { "throwonly", 1 }, { "throwlen", 700 }, { "throwlevel", 2 }, { "throwfb", 0.7f }, { "feedback", 0.4f }, { "mix", 0.45f }, { "highcut", 9500 }, { "lowcut", 300 } } },
        { "Multi-Tap Throw", "Throws", { { "style", 3 }, { "mode", 4 }, { "taps", 6 }, { "note", 3 }, { "taptilt", 0.5f }, { "throwonly", 1 }, { "throwlen", 500 }, { "throwlevel", 4 }, { "throwfb", 0.5f }, { "feedback", 0.2f }, { "mix", 0.5f }, { "lowcut", 250 } } },
        { "Boost on Press", "Throws", { { "style", 3 }, { "note", 6 }, { "throwlen", 800 }, { "throwlevel", 5 }, { "throwfb", 0.7f }, { "feedback", 0.25f }, { "mix", 0.4f }, { "duck", 0.7f }, { "duckrel", 300 }, { "lowcut", 220 } } },

        // ---- Ambient
        { "Endless Tape Freeze", "Ambient", { { "style", 1 }, { "note", 11 }, { "feedback", 0.8f }, { "mix", 0.5f }, { "age", 0.5f }, { "moddepth", 0.5f }, { "highcut", 5000 }, { "width", 1.f } } },
        { "Floating Ping-Pong", "Ambient", { { "style", 2 }, { "mode", 1 }, { "note", 9 }, { "feedback", 0.75f }, { "mix", 0.45f }, { "age", 0.5f }, { "moddepth", 0.5f }, { "highcut", 4200 }, { "pitch", 7 } } },
    };
    return p;
}
}
