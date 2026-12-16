#include "Presets.h"

namespace lmpresets
{
const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init - Transparent", "Utility", { { "style", 0.f }, { "gain", 0.f }, { "ceiling", -1.f }, { "release", 200.f }, { "oversample", 2.f } } },
        { "Meters Only (limiter off)", "Utility", { { "limiter", 0.f }, { "gain", 0.f }, { "ceiling", 0.f } } },
        { "Meters Only - Input Source", "Utility", { { "limiter", 0.f }, { "gain", 0.f }, { "ceiling", 0.f }, { "source", 1.f } } },
        { "Unity Gain Compare", "Utility", { { "gain", 6.f }, { "unity", 1.f }, { "style", 0.f }, { "ceiling", -1.f } } },
        { "Delta - Hear What It Removes", "Utility", { { "gain", 6.f }, { "delta", 1.f }, { "style", 3.f }, { "ceiling", -1.f } } },
        { "Final Safety Ceiling -0.3", "Utility", { { "gain", 0.f }, { "ceiling", -0.3f }, { "style", 6.f }, { "lookahead", 3.f }, { "release", 250.f }, { "oversample", 3.f } } },
        { "Streaming Master (Spotify -14)", "Mastering", { { "gain", 4.5f }, { "ceiling", -1.f }, { "style", 0.f }, { "release", 220.f }, { "oversample", 3.f }, { "target", 0.f } } },
        { "Streaming Master (Apple -16)", "Mastering", { { "gain", 2.5f }, { "ceiling", -1.f }, { "style", 0.f }, { "release", 250.f }, { "oversample", 3.f }, { "target", 1.f } } },
        { "YouTube Master", "Mastering", { { "gain", 4.5f }, { "ceiling", -1.f }, { "style", 3.f }, { "release", 180.f }, { "oversample", 3.f }, { "target", 2.f } } },
        { "Gentle Master", "Mastering", { { "gain", 2.f }, { "ceiling", -1.f }, { "style", 2.f }, { "release", 400.f }, { "lookahead", 3.f }, { "oversample", 3.f } } },
        { "Open Master", "Mastering", { { "gain", 3.f }, { "ceiling", -1.f }, { "style", 0.f }, { "release", 350.f }, { "lookahead", 4.f }, { "attack", 100.f }, { "oversample", 4.f } } },
        { "Loud Pop Master", "Mastering", { { "gain", 8.f }, { "ceiling", -0.5f }, { "style", 7.f }, { "release", 90.f }, { "oversample", 3.f }, { "target", 7.f } } },
        { "Loud Club Master", "Mastering", { { "gain", 11.f }, { "ceiling", -0.3f }, { "style", 4.f }, { "release", 55.f }, { "lookahead", 1.5f }, { "oversample", 3.f }, { "target", 7.f } } },
        { "Hip-Hop Slam", "Mastering", { { "gain", 9.f }, { "ceiling", -0.4f }, { "style", 1.f }, { "release", 70.f }, { "lookahead", 1.2f }, { "attack", 60.f }, { "oversample", 3.f } } },
        { "EDM Pressure", "Mastering", { { "gain", 10.f }, { "ceiling", -0.3f }, { "style", 7.f }, { "release", 60.f }, { "lookahead", 2.f }, { "oversample", 3.f } } },
        { "Acoustic and Folk", "Mastering", { { "gain", 2.5f }, { "ceiling", -1.f }, { "style", 2.f }, { "release", 450.f }, { "lookahead", 4.f }, { "oversample", 3.f } } },
        { "Jazz and Classical Safe", "Mastering", { { "gain", 1.f }, { "ceiling", -1.f }, { "style", 6.f }, { "release", 600.f }, { "lookahead", 5.f }, { "oversample", 4.f } } },
        { "Lo-Fi Warm Master", "Mastering", { { "gain", 6.f }, { "ceiling", -1.f }, { "style", 5.f }, { "release", 300.f }, { "oversample", 2.f } } },
        { "Wide Mid/Side Master", "Mastering", { { "gain", 5.f }, { "ceiling", -1.f }, { "style", 0.f }, { "release", 200.f }, { "midside", 1.f }, { "linkt", 60.f }, { "linkr", 80.f }, { "oversample", 3.f } } },
        { "CD Master (16-bit dither)", "Mastering", { { "gain", 6.f }, { "ceiling", -0.3f }, { "style", 3.f }, { "release", 150.f }, { "oversample", 3.f }, { "dither", 1.f }, { "dithershape", 2.f }, { "target", 7.f } } },
        { "24-bit Delivery", "Mastering", { { "gain", 4.f }, { "ceiling", -1.f }, { "style", 0.f }, { "release", 220.f }, { "oversample", 3.f }, { "dither", 5.f }, { "dithershape", 0.f } } },
        { "Mastering - Weighted Dither", "Mastering", { { "gain", 4.f }, { "ceiling", -0.5f }, { "style", 3.f }, { "oversample", 3.f }, { "dither", 1.f }, { "dithershape", 3.f } } },
        { "EBU R128 Broadcast", "Broadcast", { { "gain", 0.f }, { "ceiling", -1.f }, { "style", 6.f }, { "release", 400.f }, { "lookahead", 5.f }, { "oversample", 3.f }, { "target", 8.f } } },
        { "ATSC A/85 US TV", "Broadcast", { { "gain", 0.f }, { "ceiling", -2.f }, { "style", 6.f }, { "release", 400.f }, { "lookahead", 5.f }, { "oversample", 3.f }, { "target", 9.f } } },
        { "Podcast Voice -16", "Broadcast", { { "gain", 7.f }, { "ceiling", -1.f }, { "style", 0.f }, { "release", 200.f }, { "target", 10.f } } },
        { "Radio Loud", "Broadcast", { { "gain", 9.f }, { "ceiling", -1.f }, { "style", 4.f }, { "release", 80.f }, { "oversample", 3.f } } },
        { "Mix Bus Safety", "Mix Bus", { { "gain", 0.f }, { "ceiling", -0.5f }, { "style", 6.f }, { "release", 250.f }, { "lookahead", 3.f }, { "oversample", 2.f } } },
        { "Mix Bus Glue", "Mix Bus", { { "gain", 3.f }, { "ceiling", -1.f }, { "style", 5.f }, { "release", 320.f }, { "lookahead", 3.f }, { "linkt", 90.f }, { "oversample", 2.f } } },
        { "Mix Bus Punch", "Mix Bus", { { "gain", 3.5f }, { "ceiling", -1.f }, { "style", 1.f }, { "release", 120.f }, { "lookahead", 2.f }, { "attack", 70.f } } },
        { "Mix Bus Loud Preview", "Mix Bus", { { "gain", 6.f }, { "ceiling", -1.f }, { "style", 7.f }, { "release", 100.f }, { "oversample", 2.f } } },
        { "Drum Bus Limiter", "Drums", { { "gain", 6.f }, { "ceiling", -1.f }, { "style", 1.f }, { "release", 40.f }, { "lookahead", 1.f }, { "attack", 40.f }, { "autorelease", 0.f }, { "oversample", 2.f } } },
        { "Kick Tamer", "Drums", { { "gain", 8.f }, { "ceiling", -2.f }, { "style", 1.f }, { "release", 22.f }, { "lookahead", 0.5f }, { "attack", 30.f }, { "autorelease", 0.f } } },
        { "Snare Snap", "Drums", { { "gain", 5.f }, { "ceiling", -1.5f }, { "style", 7.f }, { "release", 35.f }, { "lookahead", 0.8f }, { "attack", 50.f } } },
        { "Drum Room Squash", "Drums", { { "gain", 14.f }, { "ceiling", -3.f }, { "style", 4.f }, { "release", 45.f }, { "lookahead", 1.f }, { "linkt", 100.f } } },
        { "Vocal Peak Catch", "Vocals", { { "gain", 4.f }, { "ceiling", -2.f }, { "style", 0.f }, { "release", 120.f }, { "lookahead", 2.5f }, { "oversample", 2.f } } },
        { "Lead Vocal Control", "Vocals", { { "gain", 6.f }, { "ceiling", -3.f }, { "style", 2.f }, { "release", 250.f }, { "lookahead", 3.f } } },
        { "Rap Vocal Forward", "Vocals", { { "gain", 8.f }, { "ceiling", -2.f }, { "style", 7.f }, { "release", 80.f }, { "lookahead", 2.f } } },
        { "Bass Guitar Limiter", "Instruments", { { "gain", 6.f }, { "ceiling", -2.f }, { "style", 2.f }, { "release", 250.f }, { "lookahead", 4.f } } },
        { "808 Control", "Instruments", { { "gain", 7.f }, { "ceiling", -1.5f }, { "style", 6.f }, { "release", 300.f }, { "lookahead", 5.f }, { "oversample", 3.f } } },
        { "Synth Lead Leveler", "Instruments", { { "gain", 5.f }, { "ceiling", -2.f }, { "style", 3.f }, { "release", 150.f } } },
        { "Piano and Keys", "Instruments", { { "gain", 3.f }, { "ceiling", -2.f }, { "style", 0.f }, { "release", 300.f }, { "lookahead", 4.f } } },
        { "Hard Squash", "Creative", { { "gain", 20.f }, { "ceiling", -1.f }, { "style", 4.f }, { "release", 15.f }, { "lookahead", 0.6f }, { "autorelease", 0.f }, { "attack", 20.f } } },
        { "Slow Pump", "Creative", { { "gain", 14.f }, { "ceiling", -1.f }, { "style", 2.f }, { "release", 500.f }, { "lookahead", 2.f }, { "autorelease", 0.f }, { "linkt", 100.f }, { "linkr", 100.f } } },
        { "Stereo Breathing", "Creative", { { "gain", 12.f }, { "ceiling", -1.f }, { "style", 5.f }, { "release", 380.f }, { "lookahead", 3.f }, { "linkt", 0.f }, { "linkr", 0.f } } },
        { "Mid/Side Push", "Creative", { { "gain", 10.f }, { "ceiling", -1.f }, { "style", 7.f }, { "release", 100.f }, { "midside", 1.f }, { "linkt", 40.f }, { "linkr", 40.f } } },
        { "Sample Crusher Ceiling", "Creative", { { "gain", 18.f }, { "ceiling", -6.f }, { "style", 4.f }, { "release", 25.f }, { "lookahead", 0.3f }, { "oversample", 0.f }, { "truepeak", 0.f } } },
    };
    return p;
}
}
