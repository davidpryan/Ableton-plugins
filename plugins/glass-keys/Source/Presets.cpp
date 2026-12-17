#include "Presets.h"

namespace gk
{
namespace
{
struct B
{
    Patch p;
    explicit B (int algo, float bright = 0.5f, float glass = 0.f, float decay = 0.5f)
    {
        p.g (Algo) = (float) algo; p.g (Bright) = bright; p.g (Glass) = glass; p.g (Decay) = decay;
        for (int i = 0; i < kNumOps; ++i) { p.op (i, OLevel) = 0.f; p.op (i, OS) = 0.f; }
    }
    // ratio may be fractional: coarse snaps to the nearest table entry and Fine holds the rest.
    B& op (int i, float level, float ratio, float a, float d, float s, float r, int wave = 0, float vel = 0.5f, float key = 0.f)
    {
        int best = 0;
        for (int k = 0; k < kNumRatios; ++k) if (std::fabs (ratioTable()[k] - ratio) < std::fabs (ratioTable()[best] - ratio)) best = k;
        p.op (i, OLevel) = level; p.op (i, OCoarse) = (float) best;
        p.op (i, OFine) = std::max (-1.f, std::min (1.f, ratio - ratioTable()[best]));
        p.op (i, OA) = a; p.op (i, OD) = d; p.op (i, OS) = s; p.op (i, OR_) = r;
        p.op (i, OWave) = (float) wave; p.op (i, OVel) = vel; p.op (i, OKey) = key;
        return *this;
    }
    B& fb (float x) { p.g (Feedback) = x; return *this; }
    B& click (float x) { p.g (Click) = x; return *this; }
    B& filt (int type, float cut, float res, float env = 0.f, float key = 0.3f, float fd = 0.5f)
    { p.g (FltType) = (float) type; p.g (FltCut) = cut; p.g (FltRes) = res; p.g (FltEnv) = env; p.g (FltKey) = key; p.g (FltD) = fd; p.g (FltS) = 0.f; return *this; }
    B& lfo (float rate, int shape, float pitch, float fm, float filt, float amp, float fade = 0.f)
    { p.g (LfoRate) = rate; p.g (LfoShape) = (float) shape; p.g (LfoPitch) = pitch; p.g (LfoFm) = fm; p.g (LfoFilt) = filt; p.g (LfoAmp) = amp; p.g (LfoFade) = fade; return *this; }
    B& amOp (int i, float amount) { p.op (i, OAm) = amount; return *this; }
    B& mono (float glide) { p.g (Mono) = 1.f; p.g (Glide) = glide; return *this; }
    B& fx (float chorus, float delay, float dTime, float dFb, float rev, float size = 0.6f, float damp = 0.5f)
    {
        p.g (ChorusMix) = chorus; p.g (DelayMix) = delay; p.g (DelayTime) = dTime; p.g (DelayFb) = dFb;
        p.g (RevMix) = rev; p.g (RevSize) = size; p.g (RevDamp) = damp; return *this;
    }
    B& pitchEnv (float st, float time) { p.g (PEnvAmt) = st; p.g (PEnvTime) = time; return *this; }
    B& spread (float x) { p.g (Spread) = x; return *this; }
    B& master (float db) { p.g (Master) = db; return *this; }
};

void add (std::vector<Preset>& v, const char* cat, const char* name, const B& b) { v.push_back ({ name, cat, b.p }); }
} // namespace

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> presets = []
    {
        std::vector<Preset> v;
        // Algorithms (0-based): 0 Stack, 1 Twin Mod, 2 Bypass, 3 Fork, 4 Triple, 5 Duo, 6 Pair+2, 7 Chain+1, 8 Fan, 9 Organ, 10 Cascade

        // ---------------- Bells ----------------
        add (v, "Bells", "Glass Bell", B (5, 0.55f, 0.3f, 0.6f)
            .op (0, 0.95f, 1.f, 0.001f, 3.5f, 0.f, 1.5f).op (1, 0.55f, 3.5f, 0.001f, 1.2f, 0.f, 0.8f)
            .op (2, 0.5f, 2.f, 0.001f, 2.5f, 0.f, 1.5f).op (3, 0.35f, 5.19f, 0.001f, 0.7f, 0.f, 0.5f)
            .click (0.08f).fx (0.1f, 0.15f, 0.375f, 0.3f, 0.35f, 0.7f));
        add (v, "Bells", "Crystal Chime", B (5, 0.65f, 0.5f, 0.7f)
            .op (0, 0.9f, 1.f, 0.001f, 4.5f, 0.f, 2.f).op (1, 0.5f, 4.f, 0.001f, 1.5f, 0.f, 1.f)
            .op (2, 0.45f, 3.f, 0.001f, 3.f, 0.f, 1.5f).op (3, 0.3f, 7.1f, 0.001f, 1.f, 0.f, 0.6f)
            .fx (0.15f, 0.2f, 0.42f, 0.4f, 0.5f, 0.8f, 0.4f).spread (0.5f));
        add (v, "Bells", "Temple Bell", B (1, 0.5f, 0.6f, 0.75f)
            .op (0, 1.f, 1.f, 0.001f, 6.f, 0.f, 3.f).op (1, 0.6f, 1.41f, 0.001f, 3.f, 0.f, 2.f)
            .op (2, 0.5f, 2.76f, 0.001f, 2.f, 0.f, 1.f).op (3, 0.35f, 5.4f, 0.001f, 1.f, 0.f, 0.8f)
            .fb (0.15f).click (0.05f).fx (0.f, 0.1f, 0.5f, 0.35f, 0.45f, 0.85f, 0.6f));
        add (v, "Bells", "Music Box", B (5, 0.6f, 0.15f, 0.4f)
            .op (0, 0.85f, 2.f, 0.001f, 1.2f, 0.f, 0.6f, 0, 0.6f).op (1, 0.4f, 5.f, 0.001f, 0.25f, 0.f, 0.2f)
            .op (2, 0.5f, 4.f, 0.001f, 0.8f, 0.f, 0.5f).op (3, 0.25f, 9.f, 0.001f, 0.15f, 0.f, 0.1f)
            .click (0.12f).fx (0.f, 0.2f, 0.28f, 0.3f, 0.3f, 0.5f, 0.6f));
        add (v, "Bells", "Tubular", B (0, 0.5f, 0.35f, 0.65f)
            .op (0, 1.f, 1.f, 0.001f, 4.f, 0.f, 1.5f).op (1, 0.5f, 3.5f, 0.001f, 1.5f, 0.f, 0.8f)
            .op (2, 0.3f, 1.f, 0.001f, 0.8f, 0.f, 0.4f).op (3, 0.2f, 2.f, 0.001f, 0.4f, 0.f, 0.3f)
            .fb (0.1f).click (0.15f).fx (0.1f, 0.f, 0.3f, 0.3f, 0.4f, 0.7f));
        add (v, "Bells", "Frozen Lake", B (4, 0.45f, 0.8f, 0.9f)
            .op (0, 1.f, 1.f, 0.015f, 7.f, 0.f, 4.f).op (1, 0.3f, 2.01f, 0.01f, 5.f, 0.f, 3.f)
            .op (2, 0.25f, 3.02f, 0.01f, 4.f, 0.f, 3.f).op (3, 0.2f, 4.04f, 0.01f, 3.f, 0.f, 2.f)
            .fx (0.5f, 0.25f, 0.45f, 0.5f, 0.65f, 0.9f, 0.5f).spread (0.7f));
        add (v, "Bells", "Singing Bowl", B (5, 0.4f, 0.55f, 0.9f)
            .op (0, 1.f, 1.f, 0.01f, 9.f, 0.f, 4.f).op (1, 0.15f, 2.71f, 0.01f, 6.f, 0.f, 3.f)
            .op (2, 0.45f, 2.f, 0.02f, 7.f, 0.f, 3.f).op (3, 0.1f, 1.f, 0.05f, 5.f, 0.f, 3.f)
            .amOp (0, 0.35f).lfo (5.2f, 0, 0.f, 0.f, 0.f, 0.f).fx (0.2f, 0.f, 0.3f, 0.3f, 0.55f, 0.85f, 0.5f));
        add (v, "Bells", "Electric Bell", B (0, 0.6f, 0.2f, 0.55f)
            .op (0, 1.f, 1.f, 0.001f, 3.f, 0.f, 1.f).op (1, 0.55f, 14.f, 0.001f, 0.35f, 0.f, 0.3f)
            .op (2, 0.4f, 1.f, 0.001f, 1.f, 0.f, 0.5f).op (3, 0.3f, 3.f, 0.001f, 0.6f, 0.f, 0.3f)
            .click (0.1f).fx (0.15f, 0.1f, 0.33f, 0.3f, 0.3f));

        // ---------------- Plucks ----------------
        add (v, "Plucks", "Glass Pluck", B (0, 0.6f, 0.1f, 0.4f)
            .op (0, 1.f, 1.f, 0.001f, 0.45f, 0.f, 0.2f).op (1, 0.6f, 2.f, 0.001f, 0.18f, 0.f, 0.12f)
            .op (2, 0.35f, 1.f, 0.001f, 0.12f, 0.f, 0.1f).op (3, 0.25f, 3.f, 0.001f, 0.08f, 0.f, 0.08f)
            .click (0.15f).fx (0.15f, 0.2f, 0.33f, 0.35f, 0.3f));
        add (v, "Plucks", "Kalimba", B (5, 0.55f, 0.1f, 0.4f)
            .op (0, 1.f, 1.f, 0.001f, 1.f, 0.f, 0.4f).op (1, 0.45f, 5.f, 0.001f, 0.15f, 0.f, 0.1f)
            .op (2, 0.4f, 2.f, 0.001f, 0.5f, 0.f, 0.3f).op (3, 0.2f, 7.f, 0.001f, 0.08f, 0.f, 0.08f)
            .click (0.2f).fx (0.f, 0.15f, 0.375f, 0.3f, 0.25f, 0.5f, 0.6f)
            .pitchEnv (1.f, 0.02f));
        add (v, "Plucks", "Harp Pluck", B (2, 0.5f, 0.f, 0.55f)
            .op (0, 1.f, 1.f, 0.001f, 1.6f, 0.f, 0.5f).op (1, 0.45f, 2.f, 0.001f, 0.4f, 0.f, 0.2f)
            .op (2, 0.2f, 1.f, 0.001f, 0.2f, 0.f, 0.2f).op (3, 0.25f, 3.f, 0.001f, 0.1f, 0.f, 0.1f)
            .click (0.12f).fx (0.1f, 0.1f, 0.4f, 0.3f, 0.4f, 0.65f).spread (0.6f));
        add (v, "Plucks", "Pizzicato FM", B (0, 0.5f, 0.f, 0.35f)
            .op (0, 1.f, 1.f, 0.001f, 0.3f, 0.f, 0.1f).op (1, 0.7f, 1.f, 0.001f, 0.1f, 0.f, 0.08f)
            .op (2, 0.2f, 2.f, 0.001f, 0.06f, 0.f, 0.05f).op (3, 0.f, 1.f, 0.001f, 0.1f, 0.f, 0.1f)
            .fb (0.2f).click (0.2f).fx (0.f, 0.f, 0.3f, 0.3f, 0.2f, 0.4f)
            .pitchEnv (7.f, 0.04f));
        add (v, "Plucks", "Koto", B (3, 0.6f, 0.25f, 0.5f)
            .op (0, 1.f, 1.f, 0.001f, 1.f, 0.f, 0.3f).op (1, 0.4f, 2.f, 0.001f, 0.3f, 0.f, 0.2f)
            .op (2, 0.35f, 3.f, 0.001f, 0.25f, 0.f, 0.15f).op (3, 0.3f, 1.01f, 0.001f, 0.5f, 0.f, 0.2f)
            .fb (0.25f).click (0.25f).filt (1, 9000.f, 0.15f, 0.2f).fx (0.f, 0.1f, 0.3f, 0.3f, 0.35f));
        add (v, "Plucks", "Crystal Pluck", B (5, 0.75f, 0.4f, 0.4f)
            .op (0, 0.9f, 2.f, 0.001f, 0.7f, 0.f, 0.3f).op (1, 0.5f, 3.f, 0.001f, 0.2f, 0.f, 0.15f)
            .op (2, 0.5f, 3.f, 0.001f, 0.45f, 0.f, 0.2f).op (3, 0.4f, 8.f, 0.001f, 0.1f, 0.f, 0.1f)
            .click (0.1f).fx (0.2f, 0.25f, 0.28f, 0.4f, 0.4f, 0.7f).spread (0.6f));
        add (v, "Plucks", "Soft Pluck", B (0, 0.35f, 0.f, 0.5f)
            .op (0, 1.f, 1.f, 0.002f, 0.6f, 0.f, 0.3f).op (1, 0.35f, 1.f, 0.002f, 0.2f, 0.f, 0.15f)
            .op (2, 0.f, 1.f, 0.002f, 0.2f, 0.f, 0.15f).op (3, 0.f, 1.f, 0.002f, 0.2f, 0.f, 0.15f)
            .filt (1, 5000.f, 0.1f, 0.15f).fx (0.2f, 0.f, 0.3f, 0.3f, 0.35f));
        add (v, "Plucks", "Bell Pluck", B (5, 0.6f, 0.2f, 0.45f)
            .op (0, 1.f, 1.f, 0.001f, 0.8f, 0.f, 0.3f).op (1, 0.5f, 3.5f, 0.001f, 0.2f, 0.f, 0.15f)
            .op (2, 0.4f, 2.f, 0.001f, 0.4f, 0.f, 0.2f).op (3, 0.3f, 5.19f, 0.001f, 0.1f, 0.f, 0.1f)
            .click (0.1f).fx (0.1f, 0.2f, 0.375f, 0.35f, 0.3f));

        // ---------------- Keys ----------------
        add (v, "Keys", "FM Electric Piano", B (5, 0.5f, 0.f, 0.55f)
            .op (0, 1.f, 1.f, 0.001f, 2.4f, 0.1f, 0.35f, 0, 0.7f, 0.1f).op (1, 0.32f, 14.f, 0.001f, 0.14f, 0.f, 0.1f, 0, 0.8f)
            .op (2, 0.7f, 1.f, 0.001f, 1.8f, 0.05f, 0.3f, 0, 0.6f, 0.1f).op (3, 0.45f, 1.f, 0.001f, 1.2f, 0.f, 0.3f, 0, 0.8f)
            .fb (0.1f).click (0.06f).fx (0.4f, 0.f, 0.3f, 0.3f, 0.18f).spread (0.4f));
        add (v, "Keys", "Warm Tines", B (5, 0.38f, 0.f, 0.6f)
            .op (0, 1.f, 1.f, 0.002f, 2.6f, 0.15f, 0.4f, 0, 0.6f).op (1, 0.2f, 14.f, 0.001f, 0.12f, 0.f, 0.1f)
            .op (2, 0.6f, 1.f, 0.002f, 2.f, 0.1f, 0.35f).op (3, 0.35f, 1.f, 0.002f, 1.5f, 0.f, 0.3f)
            .filt (1, 6000.f, 0.1f, 0.1f).fx (0.5f, 0.f, 0.3f, 0.3f, 0.2f).lfo (4.5f, 0, 0.f, 0.f, 0.f, 0.15f));
        add (v, "Keys", "Marimba", B (0, 0.5f, 0.f, 0.45f)
            .op (0, 1.f, 1.f, 0.001f, 0.9f, 0.f, 0.15f, 0, 0.6f, 0.15f).op (1, 0.35f, 4.f, 0.001f, 0.08f, 0.f, 0.05f)
            .op (2, 0.f, 1.f, 0.001f, 0.2f, 0.f, 0.1f).op (3, 0.f, 1.f, 0.001f, 0.2f, 0.f, 0.1f)
            .click (0.2f).fx (0.f, 0.f, 0.3f, 0.3f, 0.2f, 0.4f));
        add (v, "Keys", "Vibraphone", B (5, 0.45f, 0.1f, 0.65f)
            .op (0, 1.f, 1.f, 0.001f, 3.2f, 0.f, 1.2f).op (1, 0.3f, 4.f, 0.001f, 1.8f, 0.f, 0.6f)
            .op (2, 0.25f, 2.f, 0.001f, 1.5f, 0.f, 0.6f).op (3, 0.1f, 3.f, 0.001f, 0.8f, 0.f, 0.4f)
            .amOp (0, 0.5f).amOp (2, 0.5f).lfo (5.f, 0, 0.f, 0.f, 0.f, 0.f).fx (0.1f, 0.f, 0.3f, 0.3f, 0.3f, 0.6f));
        add (v, "Keys", "Clav", B (2, 0.6f, 0.f, 0.35f)
            .op (0, 1.f, 1.f, 0.001f, 0.35f, 0.f, 0.08f, 6, 0.8f).op (1, 0.4f, 2.f, 0.001f, 0.1f, 0.f, 0.06f, 0, 0.8f)
            .op (2, 0.3f, 1.f, 0.001f, 0.15f, 0.f, 0.06f).op (3, 0.35f, 3.f, 0.001f, 0.05f, 0.f, 0.05f)
            .click (0.15f).filt (3, 300.f, 0.2f, 0.f, 0.2f).fx (0.f, 0.f, 0.3f, 0.3f, 0.12f, 0.3f)
            .pitchEnv (2.f, 0.02f));
        add (v, "Keys", "Celesta", B (5, 0.55f, 0.1f, 0.45f)
            .op (0, 1.f, 2.f, 0.001f, 1.4f, 0.f, 0.5f).op (1, 0.35f, 5.f, 0.001f, 0.2f, 0.f, 0.15f)
            .op (2, 0.5f, 4.f, 0.001f, 0.8f, 0.f, 0.3f).op (3, 0.2f, 6.f, 0.001f, 0.12f, 0.f, 0.1f)
            .click (0.1f).fx (0.2f, 0.f, 0.3f, 0.3f, 0.35f, 0.6f));
        add (v, "Keys", "Toy Piano", B (1, 0.7f, 0.5f, 0.35f)
            .op (0, 1.f, 1.f, 0.001f, 0.5f, 0.f, 0.1f, 5, 0.7f).op (1, 0.5f, 3.f, 0.001f, 0.15f, 0.f, 0.1f)
            .op (2, 0.3f, 5.f, 0.001f, 0.1f, 0.f, 0.1f).op (3, 0.2f, 7.f, 0.001f, 0.1f, 0.f, 0.1f)
            .click (0.3f).fx (0.f, 0.f, 0.3f, 0.3f, 0.2f, 0.4f)
            .pitchEnv (2.f, 0.03f));
        add (v, "Keys", "Mellow Rhodes", B (5, 0.3f, 0.f, 0.65f)
            .op (0, 1.f, 1.f, 0.002f, 3.f, 0.2f, 0.4f, 0, 0.6f).op (1, 0.15f, 14.f, 0.001f, 0.1f, 0.f, 0.1f)
            .op (2, 0.5f, 1.f, 0.002f, 2.4f, 0.15f, 0.4f).op (3, 0.25f, 1.f, 0.002f, 1.5f, 0.f, 0.3f)
            .filt (1, 4500.f, 0.05f, 0.1f).fx (0.55f, 0.f, 0.3f, 0.3f, 0.25f, 0.6f, 0.6f).lfo (3.5f, 0, 0.f, 0.f, 0.f, 0.25f));

        // ---------------- Pads ----------------
        add (v, "Pads", "Glass Pad", B (4, 0.45f, 0.35f, 0.6f)
            .op (0, 1.f, 1.f, 0.45f, 1.5f, 0.8f, 1.8f).op (1, 0.22f, 2.01f, 0.5f, 1.f, 0.5f, 1.5f)
            .op (2, 0.2f, 1.005f, 0.5f, 1.f, 0.5f, 1.5f).op (3, 0.1f, 3.f, 0.6f, 1.f, 0.4f, 1.5f)
            .fx (0.6f, 0.f, 0.4f, 0.3f, 0.55f, 0.85f, 0.5f).spread (0.7f));
        add (v, "Pads", "Ice Choir", B (8, 0.4f, 0.2f, 0.7f)
            .op (0, 0.9f, 1.f, 0.6f, 2.f, 0.9f, 2.2f).op (1, 0.6f, 2.f, 0.7f, 2.f, 0.8f, 2.2f)
            .op (2, 0.4f, 3.f, 0.8f, 2.f, 0.8f, 2.2f).op (3, 0.25f, 1.f, 0.7f, 2.f, 0.7f, 2.2f)
            .fb (0.1f).lfo (0.4f, 0, 0.05f, 0.25f, 0.f, 0.f, 1.f).filt (1, 7000.f, 0.1f, 0.f).fx (0.6f, 0.f, 0.4f, 0.3f, 0.6f, 0.9f, 0.5f).spread (0.8f));
        add (v, "Pads", "Frozen Organ", B (9, 0.5f, 0.1f, 0.6f)
            .op (0, 0.8f, 1.f, 0.05f, 1.f, 1.f, 0.6f).op (1, 0.5f, 2.f, 0.05f, 1.f, 1.f, 0.6f)
            .op (2, 0.35f, 3.f, 0.05f, 1.f, 1.f, 0.6f).op (3, 0.25f, 4.f, 0.05f, 1.f, 1.f, 0.6f)
            .fx (0.5f, 0.f, 0.3f, 0.3f, 0.4f, 0.75f));
        add (v, "Pads", "Glass Harmonica", B (4, 0.35f, 0.15f, 0.8f)
            .op (0, 1.f, 1.f, 0.25f, 2.f, 0.9f, 1.2f).op (1, 0.12f, 3.f, 0.35f, 2.f, 0.6f, 1.2f)
            .op (2, 0.1f, 5.f, 0.4f, 2.f, 0.5f, 1.2f).op (3, 0.f, 1.f, 0.3f, 1.f, 0.5f, 1.f)
            .lfo (5.f, 0, 0.1f, 0.f, 0.f, 0.f, 1.2f).fx (0.3f, 0.f, 0.3f, 0.3f, 0.55f, 0.85f, 0.6f));
        add (v, "Pads", "Shimmer Wash", B (3, 0.5f, 0.7f, 0.85f)
            .op (0, 0.9f, 1.f, 0.8f, 3.f, 0.7f, 3.f).op (1, 0.3f, 2.f, 0.9f, 3.f, 0.6f, 3.f)
            .op (2, 0.25f, 3.f, 1.f, 3.f, 0.6f, 3.f).op (3, 0.2f, 1.f, 1.f, 3.f, 0.6f, 3.f)
            .lfo (0.25f, 1, 0.f, 0.4f, 0.3f, 0.f, 0.5f).filt (1, 6000.f, 0.15f, 0.f).fx (0.7f, 0.3f, 0.5f, 0.5f, 0.7f, 0.95f, 0.4f).spread (0.9f));

        // ---------------- Bass & Lead ----------------
        add (v, "Bass & Lead", "FM Bass", B (0, 0.5f, 0.f, 0.4f)
            .op (0, 1.f, 1.f, 0.001f, 0.6f, 0.7f, 0.12f, 0, 0.5f).op (1, 0.6f, 1.f, 0.001f, 0.25f, 0.25f, 0.1f)
            .op (2, 0.3f, 2.f, 0.001f, 0.15f, 0.f, 0.1f).op (3, 0.f, 1.f, 0.001f, 0.1f, 0.f, 0.1f)
            .fb (0.3f).mono (0.04f).fx (0.f, 0.f, 0.3f, 0.3f, 0.08f, 0.3f)
            .pitchEnv (5.f, 0.05f));
        add (v, "Bass & Lead", "Glass Lead", B (1, 0.55f, 0.2f, 0.5f)
            .op (0, 1.f, 1.f, 0.005f, 1.f, 0.85f, 0.25f).op (1, 0.4f, 2.f, 0.005f, 0.6f, 0.4f, 0.2f)
            .op (2, 0.25f, 3.f, 0.005f, 0.4f, 0.3f, 0.2f).op (3, 0.15f, 1.f, 0.005f, 0.4f, 0.2f, 0.2f)
            .lfo (5.5f, 0, 0.2f, 0.f, 0.f, 0.f, 0.4f).mono (0.08f).fx (0.15f, 0.25f, 0.375f, 0.35f, 0.3f));
        add (v, "Bass & Lead", "Sub Bell", B (5, 0.4f, 0.1f, 0.6f)
            .op (0, 1.f, 0.5f, 0.001f, 3.f, 0.f, 1.2f).op (1, 0.4f, 1.f, 0.001f, 0.8f, 0.f, 0.4f)
            .op (2, 0.35f, 1.f, 0.001f, 1.5f, 0.f, 0.6f).op (3, 0.15f, 2.f, 0.001f, 0.3f, 0.f, 0.2f)
            .click (0.1f).fx (0.f, 0.f, 0.3f, 0.3f, 0.3f, 0.7f));
        add (v, "Bass & Lead", "Whistle Lead", B (7, 0.4f, 0.f, 0.5f)
            .op (0, 1.f, 1.f, 0.03f, 1.f, 0.9f, 0.2f).op (1, 0.25f, 1.f, 0.05f, 1.f, 0.6f, 0.2f)
            .op (2, 0.f, 1.f, 0.01f, 1.f, 0.f, 0.1f).op (3, 0.12f, 2.f, 0.1f, 1.f, 0.3f, 0.2f)
            .lfo (5.f, 0, 0.25f, 0.f, 0.f, 0.f, 0.6f).mono (0.12f).fx (0.1f, 0.2f, 0.33f, 0.3f, 0.3f));

        // ---------------- Textures ----------------
        add (v, "Textures", "Ghost Bells", B (4, 0.5f, 0.95f, 1.f)
            .op (0, 0.9f, 1.f, 0.05f, 8.f, 0.f, 5.f).op (1, 0.35f, 2.f, 0.08f, 6.f, 0.f, 5.f)
            .op (2, 0.3f, 3.f, 0.1f, 6.f, 0.f, 5.f).op (3, 0.25f, 5.f, 0.1f, 5.f, 0.f, 4.f)
            .lfo (0.3f, 0, 0.f, 0.3f, 0.2f, 0.2f).filt (1, 5000.f, 0.2f, 0.f).fx (0.6f, 0.4f, 0.55f, 0.55f, 0.75f, 0.95f, 0.45f).spread (1.f));
        add (v, "Textures", "Noise Chimes", B (6, 0.7f, 0.8f, 0.7f)
            .op (0, 0.8f, 1.f, 0.001f, 2.f, 0.f, 1.f).op (1, 0.7f, 7.f, 0.001f, 0.3f, 0.f, 0.2f)
            .op (2, 0.5f, 3.f, 0.001f, 1.5f, 0.f, 0.8f).op (3, 0.4f, 5.f, 0.001f, 1.f, 0.f, 0.6f)
            .fb (0.5f).click (0.4f).lfo (6.f, 4, 0.f, 0.f, 0.3f, 0.f).filt (2, 6000.f, 0.3f, 0.f).fx (0.3f, 0.3f, 0.4f, 0.5f, 0.55f, 0.85f)
            .pitchEnv (-12.f, 0.3f));
        add (v, "Textures", "Init (Simple Bell)", B (5, 0.5f, 0.f, 0.5f)
            .op (0, 1.f, 1.f, 0.002f, 1.8f, 0.f, 0.35f).op (1, 0.55f, 2.f, 0.002f, 0.7f, 0.f, 0.35f)
            .op (2, 0.f, 1.f, 0.002f, 0.7f, 0.f, 0.35f).op (3, 0.f, 1.f, 0.002f, 0.7f, 0.f, 0.35f));

        // ---------------- DX 6-Op (algorithm numbers follow the DX chart; algo index = 10 + n) ----------------
        auto dxa = [] (int n) { return 10 + n; };
        add (v, "DX 6-Op", "DX Tine Piano", B (dxa (5), 0.5f, 0.f, 0.55f)
            .op (0, 0.95f, 1.f, 0.001f, 3.2f, 0.05f, 0.4f, 0, 0.6f).op (1, 0.32f, 14.f, 0.001f, 0.18f, 0.f, 0.2f, 0, 0.8f)
            .op (2, 0.75f, 1.f, 0.001f, 2.4f, 0.05f, 0.4f, 0, 0.5f).op (3, 0.22f, 1.f, 0.001f, 1.1f, 0.f, 0.3f, 0, 0.7f)
            .op (4, 0.5f, 1.f, 0.001f, 1.6f, 0.f, 0.3f).op (5, 0.12f, 7.f, 0.001f, 0.25f, 0.f, 0.2f)
            .fb (0.15f).fx (0.45f, 0.f, 0.3f, 0.3f, 0.22f, 0.55f, 0.6f).spread (0.4f));
        add (v, "DX 6-Op", "DX Tubular Bells", B (dxa (7), 0.55f, 0.f, 0.7f)
            .op (0, 0.9f, 1.f, 0.001f, 5.f, 0.f, 3.f).op (1, 0.45f, 3.5f, 0.001f, 1.8f, 0.f, 1.f)
            .op (2, 0.6f, 2.f, 0.001f, 4.f, 0.f, 2.5f).op (3, 0.4f, 3.5f, 0.001f, 1.f, 0.f, 0.6f)
            .op (4, 0.3f, 1.41f, 0.001f, 0.6f, 0.f, 0.4f).op (5, 0.25f, 5.f, 0.001f, 0.3f, 0.f, 0.3f)
            .fb (0.2f).click (0.05f).fx (0.15f, 0.1f, 0.4f, 0.3f, 0.4f, 0.8f));
        add (v, "DX 6-Op", "DX Marimba", B (dxa (1), 0.5f, 0.f, 0.4f)
            .op (0, 1.f, 1.f, 0.001f, 0.9f, 0.f, 0.15f, 0, 0.6f).op (1, 0.55f, 4.f, 0.001f, 0.08f, 0.f, 0.08f, 0, 0.8f)
            .op (2, 0.5f, 1.f, 0.001f, 0.35f, 0.f, 0.1f).op (3, 0.3f, 1.f, 0.001f, 0.06f, 0.f, 0.05f)
            .op (4, 0.25f, 1.f, 0.001f, 0.05f, 0.f, 0.05f).op (5, 0.2f, 10.f, 0.001f, 0.04f, 0.f, 0.04f)
            .fb (0.1f).click (0.1f).fx (0.f, 0.f, 0.3f, 0.3f, 0.2f, 0.45f));
        add (v, "DX 6-Op", "DX Slap Bass", B (dxa (16), 0.5f, 0.f, 0.35f)
            .op (0, 1.f, 1.f, 0.001f, 0.9f, 0.45f, 0.1f, 0, 0.5f).op (1, 0.35f, 1.f, 0.001f, 0.3f, 0.2f, 0.1f)
            .op (2, 0.45f, 2.f, 0.001f, 0.12f, 0.f, 0.08f).op (3, 0.3f, 3.f, 0.001f, 0.08f, 0.f, 0.06f)
            .op (4, 0.3f, 1.f, 0.001f, 0.15f, 0.f, 0.08f).op (5, 0.25f, 5.f, 0.001f, 0.05f, 0.f, 0.05f)
            .fb (0.45f).mono (0.02f).click (0.15f).pitchEnv (3.f, 0.04f).fx (0.f, 0.f, 0.3f, 0.3f, 0.06f, 0.3f));
        add (v, "DX 6-Op", "DX Brass Stab", B (dxa (22), 0.55f, 0.f, 0.45f)
            .op (0, 0.7f, 1.f, 0.04f, 1.2f, 0.7f, 0.15f).op (1, 0.3f, 1.f, 0.05f, 1.f, 0.4f, 0.15f)
            .op (2, 0.65f, 1.f, 0.03f, 1.2f, 0.75f, 0.15f).op (3, 0.6f, 1.f, 0.035f, 1.2f, 0.7f, 0.15f)
            .op (4, 0.6f, 1.f, 0.03f, 1.2f, 0.7f, 0.15f).op (5, 0.55f, 1.f, 0.02f, 0.5f, 0.4f, 0.1f)
            .fb (0.5f).fx (0.15f, 0.f, 0.3f, 0.3f, 0.18f, 0.5f));
        add (v, "DX 6-Op", "DX Clav", B (dxa (1), 0.6f, 0.f, 0.4f)
            .op (0, 1.f, 1.f, 0.001f, 0.45f, 0.f, 0.06f, 0, 0.7f).op (1, 0.7f, 3.f, 0.001f, 0.1f, 0.f, 0.05f)
            .op (2, 0.45f, 2.f, 0.001f, 0.2f, 0.f, 0.05f).op (3, 0.3f, 4.f, 0.001f, 0.08f, 0.f, 0.05f)
            .op (4, 0.3f, 1.f, 0.001f, 0.1f, 0.f, 0.05f).op (5, 0.4f, 1.f, 0.001f, 0.05f, 0.f, 0.05f)
            .fb (0.5f).click (0.2f).fx (0.f, 0.f, 0.3f, 0.3f, 0.1f, 0.3f));
        add (v, "DX 6-Op", "DX Harp", B (dxa (5), 0.45f, 0.f, 0.6f)
            .op (0, 0.95f, 1.f, 0.001f, 2.6f, 0.f, 0.5f).op (1, 0.2f, 2.f, 0.001f, 0.2f, 0.f, 0.2f)
            .op (2, 0.4f, 2.f, 0.001f, 1.4f, 0.f, 0.4f).op (3, 0.15f, 4.f, 0.001f, 0.12f, 0.f, 0.1f)
            .op (4, 0.25f, 4.f, 0.001f, 0.8f, 0.f, 0.3f).op (5, 0.1f, 6.f, 0.001f, 0.08f, 0.f, 0.1f)
            .click (0.05f).fx (0.2f, 0.f, 0.3f, 0.3f, 0.4f, 0.75f).spread (0.8f));
        add (v, "DX 6-Op", "DX Glass Organ", B (dxa (32), 0.5f, 0.f, 0.6f)
            .op (0, 0.5f, 1.f, 0.01f, 1.f, 1.f, 0.15f).op (1, 0.35f, 2.f, 0.01f, 1.f, 1.f, 0.15f)
            .op (2, 0.25f, 3.f, 0.01f, 1.f, 1.f, 0.15f).op (3, 0.2f, 4.f, 0.01f, 1.f, 1.f, 0.15f)
            .op (4, 0.15f, 6.f, 0.01f, 1.f, 1.f, 0.15f).op (5, 0.1f, 8.f, 0.01f, 1.f, 1.f, 0.15f)
            .lfo (5.5f, 0, 0.1f, 0.f, 0.f, 0.f, 0.8f).fx (0.5f, 0.f, 0.3f, 0.3f, 0.3f, 0.7f));
        add (v, "DX 6-Op", "DX Vibes", B (dxa (5), 0.4f, 0.f, 0.65f)
            .op (0, 0.9f, 1.f, 0.001f, 3.5f, 0.f, 1.2f, 0, 0.5f).op (1, 0.18f, 4.f, 0.001f, 0.7f, 0.f, 0.3f)
            .op (2, 0.35f, 1.f, 0.001f, 2.4f, 0.f, 0.8f).op (3, 0.1f, 10.f, 0.001f, 0.15f, 0.f, 0.1f)
            .op (4, 0.2f, 1.f, 0.001f, 1.5f, 0.f, 0.5f).op (5, 0.08f, 3.f, 0.001f, 0.3f, 0.f, 0.2f)
            .lfo (4.5f, 0, 0.f, 0.f, 0.f, 0.3f).fx (0.1f, 0.f, 0.3f, 0.3f, 0.3f, 0.65f));
        add (v, "DX 6-Op", "DX Slow Strings", B (dxa (2), 0.4f, 0.f, 0.75f)
            .op (0, 0.7f, 1.f, 0.5f, 2.f, 0.9f, 1.5f).op (1, 0.2f, 1.f, 0.6f, 2.f, 0.7f, 1.5f)
            .op (2, 0.55f, 1.003f, 0.55f, 2.f, 0.9f, 1.5f).op (3, 0.22f, 1.f, 0.65f, 2.f, 0.6f, 1.5f)
            .op (4, 0.5f, 0.997f, 0.6f, 2.f, 0.9f, 1.5f).op (5, 0.25f, 2.f, 0.7f, 2.f, 0.6f, 1.5f)
            .fb (0.25f).lfo (0.5f, 0, 0.05f, 0.1f, 0.f, 0.f, 1.f).fx (0.6f, 0.f, 0.3f, 0.3f, 0.45f, 0.85f).spread (0.8f));
        add (v, "DX 6-Op", "DX Kalimba", B (dxa (12), 0.45f, 0.f, 0.45f)
            .op (0, 1.f, 1.f, 0.001f, 1.2f, 0.f, 0.3f, 0, 0.6f).op (1, 0.3f, 5.f, 0.001f, 0.12f, 0.f, 0.1f)
            .op (2, 0.5f, 2.f, 0.001f, 0.6f, 0.f, 0.2f).op (3, 0.3f, 7.f, 0.001f, 0.1f, 0.f, 0.1f)
            .op (4, 0.2f, 9.f, 0.001f, 0.08f, 0.f, 0.08f).op (5, 0.15f, 11.f, 0.001f, 0.06f, 0.f, 0.06f)
            .click (0.12f).fx (0.1f, 0.15f, 0.375f, 0.3f, 0.3f, 0.6f));
        add (v, "DX 6-Op", "DX Crystal Choir", B (dxa (31), 0.5f, 0.25f, 0.8f)
            .op (0, 0.55f, 1.f, 0.7f, 2.f, 0.9f, 2.f).op (1, 0.45f, 2.f, 0.8f, 2.f, 0.8f, 2.f)
            .op (2, 0.4f, 3.f, 0.8f, 2.f, 0.8f, 2.f).op (3, 0.3f, 4.f, 0.9f, 2.f, 0.7f, 2.f)
            .op (4, 0.35f, 1.005f, 0.8f, 2.f, 0.9f, 2.f).op (5, 0.25f, 5.f, 1.f, 2.f, 0.6f, 2.f)
            .fb (0.15f).lfo (0.35f, 0, 0.08f, 0.f, 0.f, 0.f, 1.2f).fx (0.6f, 0.f, 0.3f, 0.3f, 0.6f, 0.9f).spread (0.9f));
        add (v, "DX 6-Op", "DX Lately Bass", B (dxa (18), 0.55f, 0.f, 0.4f)
            .op (0, 1.f, 1.f, 0.001f, 0.9f, 0.5f, 0.12f, 0, 0.5f).op (1, 0.3f, 1.f, 0.001f, 0.3f, 0.2f, 0.1f)
            .op (2, 0.35f, 1.f, 0.001f, 0.2f, 0.1f, 0.1f).op (3, 0.45f, 1.f, 0.001f, 0.15f, 0.f, 0.1f)
            .op (4, 0.3f, 1.f, 0.001f, 0.1f, 0.f, 0.08f).op (5, 0.4f, 1.f, 0.001f, 0.1f, 0.f, 0.08f)
            .fb (0.55f).mono (0.03f).fx (0.f, 0.f, 0.3f, 0.3f, 0.05f, 0.3f));
        return v;
    }();
    return presets;
}
} // namespace gk
