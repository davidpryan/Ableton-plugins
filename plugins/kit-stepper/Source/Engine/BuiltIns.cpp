#include "BuiltIns.h"
#include "Voice.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ks
{
namespace
{
constexpr float kRate = 48000.0f;

struct Recipe
{
    const char* name;
    int model;          // -1: shaker, -2: brush noise
    float tune, decayMs, punch, sweepMs, tone, click, noise, drive;
};

const Recipe recipes[kNumBuiltIns] = {
    { "Deep Kick",   dsl::M_KICK,     -1,  520, .55f, 45,  -.2f, .25f, .05f, .10f },
    { "Punch Kick",  dsl::M_KICK909,   0,  330, .75f, 30,   .1f, .55f, .15f, .25f },
    { "Boom Kick",   dsl::M_KICK808,  -2, 1100, .45f, 40,  -.1f, .20f, .00f, .05f },
    { "Grit Kick",   dsl::M_KICK,      2,  260, .80f, 25,   .2f, .60f, .25f, .65f },
    { "Tight Snare", dsl::M_SNARE909,  1,  200, .60f, 25,   .15f,.50f, .55f, .15f },
    { "Round Snare", dsl::M_SNARE808, -1,  260, .50f, 30,  -.1f, .30f, .50f, .05f },
    { "Fat Snare",   dsl::M_SNARE909, -4,  330, .70f, 35,  -.25f,.45f, .65f, .35f },
    { "Hand Clap",   dsl::M_CLAP,      0,  280, .50f, 40,   .0f, .20f, .50f, .10f },
    { "Rim Tick",    dsl::M_RIM,       0,   60, .60f, 10,   .1f, .50f, .10f, .15f },
    { "Closed Hat",  dsl::M_HAT,       0,   55, .60f, 10,   .15f,.30f, .30f, .00f },
    { "Open Hat",    dsl::M_HAT,       0,  480, .40f, 10,   .15f,.25f, .30f, .00f },
    { "Low Tom",     dsl::M_TOM,      -5,  480, .50f, 60,  -.1f, .30f, .10f, .10f },
    { "Mid Tom",     dsl::M_TOM,       0,  390, .50f, 55,   .0f, .30f, .10f, .10f },
    { "High Tom",    dsl::M_TOM,       6,  310, .55f, 45,   .1f, .35f, .10f, .10f },
    { "Cowbell",     dsl::M_COWBELL,   0,  240, .50f, 20,   .0f, .20f, .00f, .15f },
    { "Wood Block",  dsl::M_CLAVE,    -3,   90, .50f, 10,   .0f, .30f, .00f, .00f },
    { "Log Drum",    dsl::M_LOGDRUM,   0,  600, .60f, 50,   .0f, .30f, .00f, .25f },
    { "Wash Cymbal", dsl::M_HAT,      -7, 2400, .30f, 10,   .35f,.15f, .55f, .00f },
    { "Shaker",      -1,               0,  110, 0, 0, 0, 0, 0, 0 },
    { "Brush Sweep", -2,               0,  360, 0, 0, 0, 0, 0, 0 },
};

// Band-limited noise gestures the drum voice has no model for.
void renderNoise(const Recipe& r, std::vector<float>& out)
{
    const int n = (int) (r.decayMs * 0.001f * kRate * 1.3f);
    out.assign((size_t) n, 0.0f);
    dsl::Svf hp, lp;
    const bool shaker = r.model == -1;
    hp.set(shaker ? 4200.0f : 900.0f, 0.7f, kRate);
    lp.set(shaker ? 11000.0f : 5200.0f, 0.8f, kRate);
    uint32_t rng = 0x1234567u;
    for (int i = 0; i < n; ++i)
    {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        hp.process((float) (int32_t) rng * (1.0f / 2147483648.0f));
        lp.process(hp.hp);
        const float t = (float) i / kRate;
        const float attack = shaker ? std::min(1.0f, t / 0.018f) : std::min(1.0f, t / 0.07f);
        const float decay = std::exp(-t / (r.decayMs * 0.001f * 0.22f));
        out[(size_t) i] = lp.lp * attack * decay;
    }
}
} // namespace

const char* builtInName(int index)
{
    return recipes[std::clamp(index, 0, kNumBuiltIns - 1)].name;
}

SamplePtr renderBuiltIn(int index)
{
    const auto& r = recipes[std::clamp(index, 0, kNumBuiltIns - 1)];
    auto s = std::make_shared<Sample>();
    s->sampleRate = kRate;
    auto& out = s->left;

    if (r.model < 0)
        renderNoise(r, out);
    else
    {
        dsl::VoiceSettings v;
        v.model = r.model; v.tune = r.tune; v.decayMs = r.decayMs; v.punch = r.punch;
        v.sweepMs = r.sweepMs; v.tone = r.tone; v.click = r.click; v.noise = r.noise; v.drive = r.drive;
        dsl::Voice voice;
        voice.start(v, kRate, 1.0f, 1.0f, 0.0f, 0.0f);
        float block[256];
        const int maxLen = (int) (kRate * 5.0f);
        while (voice.active() && (int) out.size() < maxLen)
        {
            std::fill(block, block + 256, 0.0f);
            voice.render(block, 256);
            out.insert(out.end(), block, block + 256);
        }
    }

    // Level-match: every sound peaks at -3 dB, with a short fade at the very end.
    float peak = 0.0f;
    for (auto& x : out)
    {
        if (! std::isfinite(x)) x = 0.0f;
        peak = std::max(peak, std::abs(x));
    }
    if (peak > 0.0f)
        for (auto& x : out) x *= 0.707f / peak;
    const int fade = std::min((int) out.size(), 256);
    for (int i = 0; i < fade; ++i)
        out[out.size() - 1 - (size_t) i] *= (float) i / (float) fade;
    return s;
}
} // namespace ks
