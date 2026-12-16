#pragma once
// Parameter table shared by the engine, the host wrapper, the presets and the tests.
// kind: 0 float, 1 choice (choices separated by '|'), 2 integer.
// Order matters: the first 8 appear first in Live's Configure mode and on Push.
#include <cstddef>

namespace fr
{
struct ParamDef
{
    const char* id;
    const char* name;
    float minV, maxV, defV;
    float skew;          // 1 = linear; < 1 gives more resolution at the low end
    int kind;
    const char* unit;    // "%" values are stored 0..1 and shown as percent
    const char* choices;
};

// clang-format off
#define FR_PARAM_LIST(X) \
    X(rain,          "Rain",             0.f,    1.f,    0.70f, 1.f,   0, "%",  "") \
    X(street,        "Street",           0.f,    1.f,    0.00f, 1.f,   0, "%",  "") \
    X(room,          "Room Tone",        0.f,    1.f,    0.00f, 1.f,   0, "%",  "") \
    X(crowd,         "Crowd",            0.f,    1.f,    0.00f, 1.f,   0, "%",  "") \
    X(movement,      "Movement",         0.f,    1.f,    0.30f, 1.f,   0, "%",  "") \
    X(space,         "Space",            0.f,    1.f,    0.15f, 1.f,   0, "%",  "") \
    X(muffle,        "Muffle",           0.f,    1.f,    0.00f, 1.f,   0, "%",  "") \
    X(output,        "Output",         -24.f,   12.f,    0.00f, 1.f,   0, "dB", "") \
    X(rainIntensity, "Rain Intensity",   0.f,    1.f,    0.50f, 1.f,   0, "%",  "") \
    X(rainSurface,   "Rain Surface",     0.f,    3.f,    0.00f, 1.f,   1, "",   "Window|Roof|Leaves|Puddle") \
    X(rainDistance,  "Rain Distance",    0.f,    1.f,    0.20f, 1.f,   0, "%",  "") \
    X(thunder,       "Thunder",          0.f,    1.f,    0.00f, 1.f,   0, "%",  "") \
    X(trafficDensity,"Traffic",          0.f,    1.f,    0.50f, 1.f,   0, "%",  "") \
    X(trafficDistance,"Street Distance", 0.f,    1.f,    0.40f, 1.f,   0, "%",  "") \
    X(horns,         "Horns",            0.f,    1.f,    0.20f, 1.f,   0, "%",  "") \
    X(humFreq,       "Mains Hum",        0.f,    1.f,    0.00f, 1.f,   1, "",   "50 Hz|60 Hz") \
    X(hum,           "Hum",              0.f,    1.f,    0.50f, 1.f,   0, "%",  "") \
    X(aircon,        "Air Con",          0.f,    1.f,    0.40f, 1.f,   0, "%",  "") \
    X(creaks,        "Creaks",           0.f,    1.f,    0.20f, 1.f,   0, "%",  "") \
    X(crowdDensity,  "Crowd Size",       0.f,    1.f,    0.50f, 1.f,   0, "%",  "") \
    X(crowdDistance, "Crowd Distance",   0.f,    1.f,    0.40f, 1.f,   0, "%",  "") \
    X(crowdPitch,    "Crowd Voices",     0.f,    1.f,    0.50f, 1.f,   0, "%",  "") \
    X(crowdSwell,    "Crowd Swell",      0.f,    1.f,    0.30f, 1.f,   0, "%",  "") \
    X(tone,          "Tone",            -1.f,    1.f,    0.00f, 1.f,   0, "%",  "") \
    X(width,         "Width",            0.f,    1.5f,   1.00f, 1.f,   0, "%",  "") \
    X(lowcut,        "Low Cut",         20.f,  500.f,   20.00f, 0.4f,  0, "Hz", "") \
    X(highcut,       "High Cut",      2000.f, 20000.f, 20000.00f, 0.4f, 0, "Hz", "") \
    X(seed,          "Seed",             1.f, 9999.f,    1.00f, 1.f,   2, "",   "")
// clang-format on

enum ParamIndex
{
#define FR_X(id, name, mn, mx, df, sk, kd, un, ch) p_##id,
    FR_PARAM_LIST (FR_X)
#undef FR_X
    kNumParams
};

inline const ParamDef* paramTable()
{
    static const ParamDef t[] = {
#define FR_X(id, name, mn, mx, df, sk, kd, un, ch) { #id, name, mn, mx, df, sk, kd, un, ch },
        FR_PARAM_LIST (FR_X)
#undef FR_X
    };
    return t;
}

inline int findParam (const char* id)
{
    const ParamDef* t = paramTable();
    for (int i = 0; i < kNumParams; ++i)
    {
        const char* a = t[i].id; const char* b = id;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == 0 && *b == 0) return i;
    }
    return -1;
}
} // namespace fr
