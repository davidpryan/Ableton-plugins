#include "Presets.h"

// Parameter ids and choice indices (see PluginProcessor.cpp):
//   lN.target: 0 Volume, 1 Low-pass, 2 High-pass, 3 Band-pass, 4 Pan, 5 Width, 6 Crush, 7 Drive, 8 Wobble
//   lN.band: 0 Full, 1 Low, 2 Mid, 3 High        lN.trigger: 0 Sync, 1 Free, 2 Audio, 3 MIDI
//   lN.rate: 0 8 bars, 1 4 bars, 2 2 bars, 3 1 bar, 4 1/2D, 5 1/2, 6 1/2T, 7 1/4D, 8 1/4, 9 1/4T,
//            10 1/8D, 11 1/8, 12 1/8T, 13 1/16D, 14 1/16, 15 1/16T, 16 1/32
//   htSpeed: 0 1/2, 1 2/3, 2 1/3, 3 1/4    htCycle: 0 1 beat, 1 2 beats, 2 1 bar, 3 2 bars    htMode: 0 Tape, 1 Keep Pitch
//   glDiv: 0 1/4, 1 1/8, 2 1/8T, 3 1/16, 4 1/16T, 5 1/32    glLen: steps - 1    glRepeat: 0 1/8, 1 1/16, 2 1/32, 3 1/64, 4 1/128
//   sN (glitch steps): 0 Off, 1 Repeat, 2 Reverse, 3 Tape Stop, 4 Slow, 5 Octave Up, 6 Crush, 7 Gate, 8 Filter
namespace motionfx
{
namespace
{
// Shapes (x,y,curve;...). y = 1 is "no effect", y = 0 is the full effect.
const char* kDuck = "0,0,0.6;0.45,1,0;1,1,0";
const char* kHardDuck = "0,0,0;0.12,0,0.7;0.5,1,0;1,1,0";
const char* kSine = "0,0.5,0.5;0.25,1,-0.5;0.5,0.5,0.5;0.75,0,-0.5;1,0.5,0";
const char* kTri = "0,0,0;0.5,1,0;1,0,0";
const char* kSawDown = "0,1,0;1,0,0";
const char* kRise = "0,0,-0.7;1,1,0";
const char* kGate8 = "0,1,0;0.249,1,0;0.25,0,0;0.499,0,0;0.5,1,0;0.749,1,0;0.75,0,0;1,0,0";
const char* kGate332 = "0,1,0;0.25,1,0;0.25,0,0;0.375,0,0;0.375,1,0;0.625,1,0;0.625,0,0;0.75,0,0;0.75,1,0;0.95,1,0;0.95,0,0;1,0,0";
const char* kTrance = "0,1,0;0.2,1,0;0.2,0,0;0.25,0,0;0.25,1,0;0.45,1,0;0.45,0,0;0.5,0,0;0.5,1,0;0.575,1,0;0.575,0,0;0.625,0,0;0.625,1,0;0.7,1,0;0.7,0,0;0.75,0,0;0.75,1,0;0.95,1,0;0.95,0,0;1,0,0";
const char* kWobble = "0,0.5,0.6;0.125,1,-0.6;0.25,0.5,0.6;0.375,0,-0.6;0.5,0.5,0.6;0.625,1,-0.6;0.75,0.5,0.6;0.875,0,-0.6;1,0.5,0";
const char* kBounce = "0,1,0.7;0.25,0,-0.7;0.5,0.7,0.7;0.75,0.1,-0.7;1,1,0";
const char* kPulse = "0,1,0.8;0.15,0,0;1,0,0";
const char* kStairs = "0,0,0;0.249,0,0;0.25,0.33,0;0.499,0.33,0;0.5,0.66,0;0.749,0.66,0;0.75,1,0;1,1,0";
const char* kBreath = "0,1,-0.4;0.5,0.35,0.4;1,1,0";

using V = std::vector<std::pair<const char*, float>>;

// "r.d.." style glitch pattern: . Off, r Repeat, v Reverse, t Tape Stop, s Slow, o Octave Up, c Crush, g Gate, f Filter
V glitch (const char* pat, V v)
{
    static const char* ids[16] = { "s1", "s2", "s3", "s4", "s5", "s6", "s7", "s8", "s9", "s10", "s11", "s12", "s13", "s14", "s15", "s16" };
    int n = 0;
    for (; n < 16 && pat[n]; ++n)
    {
        float fx = 0.f;
        switch (pat[n])
        {
            case 'r': fx = 1; break; case 'v': fx = 2; break; case 't': fx = 3; break; case 's': fx = 4; break;
            case 'o': fx = 5; break; case 'c': fx = 6; break; case 'g': fx = 7; break; case 'f': fx = 8; break;
            default: fx = 0; break;
        }
        v.push_back ({ ids[n], fx });
    }
    v.push_back ({ "glOn", 1.f });
    v.push_back ({ "glLen", (float) (n - 1) });
    return v;
}
}

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init", "Utility", {}, {} },

        // ---- Ducking and pumping (sidechain-style)
        { "Pump 1/4", "Duck", { { "l1target", 0 }, { "l1rate", 8 } }, { kDuck } },
        { "Hard Duck 1/8", "Duck", { { "l1target", 0 }, { "l1rate", 11 } }, { kHardDuck } },
        { "Gentle Breath 1/2", "Duck", { { "l1target", 0 }, { "l1rate", 5 }, { "l1depth", 0.6f } }, { kBreath } },
        { "Kick-Triggered Duck", "Duck", { { "l1target", 0 }, { "l1trigger", 2 }, { "l1sync", 0 }, { "l1hz", 3.5f }, { "trig", -24.f } }, { kDuck } },
        { "MIDI-Triggered Duck", "Duck", { { "l1target", 0 }, { "l1trigger", 3 }, { "l1sync", 0 }, { "l1hz", 3.f } }, { kHardDuck } },
        { "Low-End Only Pump", "Duck", { { "l1target", 0 }, { "l1band", 1 }, { "l1rate", 8 }, { "xlo", 150.f } }, { kDuck } },

        // ---- Gates and chops
        { "Trance Gate", "Gate", { { "l1target", 0 }, { "l1rate", 3 }, { "smooth", 1.5f } }, { kTrance } },
        { "16th Chop", "Gate", { { "l1target", 0 }, { "l1rate", 8 }, { "smooth", 1.f } }, { kGate8 } },
        { "3-3-2 Stutter", "Gate", { { "l1target", 0 }, { "l1rate", 5 }, { "smooth", 1.5f }, { "l2on", 1 }, { "l2target", 2 }, { "l2rate", 1 }, { "l2depth", 0.7f } }, { kGate332, kRise } },

        // ---- Filter motion
        { "Filter Wobble 1/8", "Filter", { { "l1target", 1 }, { "l1rate", 11 }, { "l1depth", 0.8f }, { "l1res", 0.55f } }, { kSine } },
        { "Dubstep Wub 1/8T", "Filter", { { "l1target", 1 }, { "l1rate", 12 }, { "l1depth", 0.9f }, { "l1res", 0.7f }, { "l2on", 1 }, { "l2target", 7 }, { "l2rate", 12 }, { "l2depth", 0.4f } }, { kWobble, kWobble } },
        { "Slow Sweep Up 4 Bars", "Filter", { { "l1target", 2 }, { "l1rate", 1 }, { "l1depth", 0.8f }, { "l1res", 0.4f } }, { kRise } },
        { "Talking Band-pass", "Filter", { { "l1target", 3 }, { "l1rate", 7 }, { "l1depth", 0.85f }, { "l1res", 0.6f } }, { kBounce } },
        { "Mid-Band Wah", "Filter", { { "l1target", 3 }, { "l1band", 2 }, { "l1rate", 11 }, { "l1depth", 1.f }, { "l1res", 0.5f } }, { kTri } },

        // ---- Space and texture
        { "Auto-Pan Drift", "Space", { { "l1target", 4 }, { "l1rate", 3 }, { "l1depth", 0.8f }, { "l2on", 1 }, { "l2target", 5 }, { "l2rate", 2 }, { "l2depth", 0.6f } }, { kSine, kTri } },
        { "Tape Warble", "Texture", { { "l1target", 8 }, { "l1trigger", 1 }, { "l1sync", 0 }, { "l1hz", 0.7f }, { "l1depth", 0.3f }, { "l2on", 1 }, { "l2target", 1 }, { "l2rate", 2 }, { "l2depth", 0.35f } }, { kSine, kSine } },
        { "Lo-Fi Breathing", "Texture", { { "l1target", 6 }, { "l1rate", 2 }, { "l1depth", 0.6f }, { "l2on", 1 }, { "l2target", 1 }, { "l2rate", 3 }, { "l2depth", 0.5f } }, { kSine, kSawDown } },
        { "Burial Sway", "Texture", { { "l1target", 0 }, { "l1rate", 2 }, { "l1depth", 0.3f }, { "l2on", 1 }, { "l2target", 1 }, { "l2rate", 1 }, { "l2depth", 0.55f }, { "l3on", 1 }, { "l3target", 8 }, { "l3trigger", 1 }, { "l3sync", 0 }, { "l3hz", 0.35f }, { "l3depth", 0.2f } }, { kWobble, kSine, kSine } },
        { "Drive Swells", "Texture", { { "l1target", 7 }, { "l1rate", 5 }, { "l1depth", 0.7f } }, { kPulse } },
        { "Stair-Step Crush", "Texture", { { "l1target", 6 }, { "l1rate", 3 }, { "l1depth", 0.9f } }, { kStairs } },

        // ---- Half-time
        { "Half-Time Tape", "Half-Time", { { "l1on", 0 }, { "htOn", 1 }, { "htSpeed", 0 }, { "htCycle", 2 }, { "htTone", 11000.f } }, {} },
        { "Half-Time Keep Pitch", "Half-Time", { { "l1on", 0 }, { "htOn", 1 }, { "htMode", 1 }, { "htCycle", 3 } }, {} },
        { "Quarter-Speed Wash", "Half-Time", { { "htOn", 1 }, { "htSpeed", 3 }, { "htCycle", 3 }, { "htTone", 5000.f }, { "l1target", 1 }, { "l1rate", 2 }, { "l1depth", 0.5f } }, { kSine } },
        { "Half-Time Blend", "Half-Time", { { "l1on", 0 }, { "htOn", 1 }, { "htMix", 0.5f }, { "htCycle", 1 }, { "htTone", 8000.f } }, {} },
        { "Tape Stop (press button)", "Half-Time", { { "l1on", 0 }, { "tapeTime", 900.f } }, {} },

        // ---- Glitch
        { "Glitch Fills", "Glitch", glitch ("............rrvt", { { "l1on", 0 }, { "glRepeat", 2 } }), {} },
        { "Stutter Build", "Glitch", glitch ("r.r.rrrrrrrrrrrr", { { "l1on", 0 }, { "glRepeat", 3 }, { "glDiv", 3 } }), {} },
        { "Reverse Tails", "Glitch", glitch ("...v...v...v..vv", { { "l1on", 0 } }), {} },
        { "Glitch Chaos", "Glitch", glitch ("rvtsocgfrvtsocgf", { { "l1on", 0 }, { "glChance", 0.55f }, { "glVar", 0.4f } }), {} },
        { "Crushed Gates", "Glitch", glitch ("cgcgcg..cgcgcgff", { { "l1on", 0 }, { "glCrush", 0.8f } }), {} },
        { "Octave Sparkle", "Glitch", glitch ("..o...o...o.o.oo", { { "l1on", 0 }, { "glRepeat", 2 }, { "glMix", 0.8f } }), {} },
        { "Grimes Glitch Pop", "Glitch", glitch ("....r...v...rrt.", { { "l1target", 0 }, { "l1rate", 8 }, { "l1depth", 0.6f }, { "glChance", 0.8f } }), { kDuck } },

        // ---- Tremolo and auto-pan (wave 2). tremShape/panShape: 0 Sine, 1 Triangle, 2 Square, 3 Ramp Up, 4 Ramp Down, 5 Random
        { "Tremolo Classic", "Tremolo/Pan", { { "l1on", 0 }, { "tremOn", 1 }, { "tremSync", 0 }, { "tremHz", 5.5f }, { "tremDepth", 0.65f } }, {} },
        { "Tremolo 1/8 Sync", "Tremolo/Pan", { { "l1on", 0 }, { "tremOn", 1 }, { "tremShape", 1 }, { "tremRate", 11 }, { "tremDepth", 0.8f } }, {} },
        { "Hard Chop 1/16", "Tremolo/Pan", { { "l1on", 0 }, { "tremOn", 1 }, { "tremShape", 2 }, { "tremRate", 14 }, { "tremDepth", 1.f } }, {} },
        { "Stereo Shimmer", "Tremolo/Pan", { { "l1on", 0 }, { "tremOn", 1 }, { "tremSync", 0 }, { "tremHz", 3.f }, { "tremDepth", 0.7f }, { "tremStereo", 1.f } }, {} },
        { "Auto-Pan 1 Bar", "Tremolo/Pan", { { "l1on", 0 }, { "panOn", 1 }, { "panRate", 3 }, { "panDepth", 0.8f } }, {} },
        { "Ping-Pong 1/4", "Tremolo/Pan", { { "l1on", 0 }, { "panOn", 1 }, { "panShape", 2 }, { "panRate", 8 }, { "panDepth", 1.f } }, {} },
        { "Drifting Pan", "Tremolo/Pan", { { "l1on", 0 }, { "panOn", 1 }, { "panShape", 5 }, { "panRate", 5 }, { "panDepth", 0.7f }, { "tremOn", 1 }, { "tremSync", 0 }, { "tremHz", 0.4f }, { "tremDepth", 0.25f } }, {} },

        // ---- Stutter edit. Press Stutter (or play a note with Stutter on MIDI Notes on) to loop the last slice.
        { "Stutter 1/16", "Stutter", { { "l1on", 0 }, { "stRate", 3 } }, {} },
        { "Stutter Roll", "Stutter", { { "l1on", 0 }, { "stRate", 1 }, { "stAccel", 0.7f }, { "stDecay", 0.2f } }, {} },
        { "Gated Stutter 1/32", "Stutter", { { "l1on", 0 }, { "stRate", 5 }, { "stGate", 0.5f } }, {} },
        { "Reverse Stutter Fade", "Stutter", { { "l1on", 0 }, { "stRate", 2 }, { "stReverse", 1 }, { "stDecay", 0.8f } }, {} },
        { "MIDI Stutter Keys", "Stutter", { { "l1on", 0 }, { "stMidi", 1 }, { "stRate", 4 }, { "stGate", 0.8f } }, {} },

        // ---- Macro morph. Drag the pad: bottom-left clean, top-left pulse, top-right chop, bottom-right wreck.
        { "Morph Pad Performance", "Morph", { { "l1target", 0 }, { "l1rate", 11 }, { "tremRate", 11 }, { "tremShape", 1 }, { "panRate", 3 }, { "mpOn", 1 }, { "mpX", 0.35f }, { "mpY", 0.5f },
            { "glDiv", 3 }, { "glRepeat", 2 }, { "htCycle", 2 }, { "s13", 1 }, { "s14", 1 }, { "s15", 2 }, { "s16", 3 }, { "s8", 7 }, { "s4", 5 } }, { kGate8 } },
        { "Morph Tremolo Swell", "Morph", { { "l1on", 0 }, { "tremRate", 14 }, { "tremShape", 2 }, { "mpOn", 1 }, { "mpX", 0.f }, { "mpY", 0.6f } }, {} },

        // ---- Glitch randomizer starting points (hit Randomize to re-roll)
        { "Random Glitch Sparse", "Glitch", glitch ("r...v...r...t...", { { "l1on", 0 }, { "rnDensity", 0.3f }, { "rnVariety", 0.5f } }), {} },
        { "Random Glitch Dense", "Glitch", glitch ("rvtsocgfrvtsocgf", { { "l1on", 0 }, { "rnDensity", 0.85f }, { "rnVariety", 1.f }, { "glChance", 0.8f } }), {} },
    };
    return p;
}
}
