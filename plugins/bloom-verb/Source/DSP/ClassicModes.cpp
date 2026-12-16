#include "BloomEngine.h"

namespace bloom
{
// ------------------------------------------------------------------------------------------------
// Tank
// ------------------------------------------------------------------------------------------------
// Dattorro's plate lengths converted from samples at 29761 Hz to ms
static constexpr float kAp1Ms[2] = { 22.58f, 30.51f }, kD1Ms[2] = { 149.6f, 141.7f };
static constexpr float kAp2Ms[2] = { 60.48f, 89.24f }, kD2Ms[2] = { 125.0f, 106.28f };
static constexpr float kHalfSec = (22.58f + 149.6f + 60.48f + 125.0f) * 0.001f;

void Tank::prepare (double f, float maxScale)
{
    fs = f;
    const float s = (float) fs * 0.001f * maxScale;
    for (int c = 0; c < 2; ++c)
    {
        ap1[c].init ((int) (kAp1Ms[c] * s) + 64); ap2[c].init ((int) (kAp2Ms[c] * s) + 64);
        d1[c].init ((int) (kD1Ms[c] * s) + 64);   d2[c].init ((int) (kD2Ms[c] * s) + 64);
        lo[c].setCutoff (250.0f, fs);
    }
    scaleCoef = 1.0f - std::exp (-1.0f / (0.2f * (float) fs));
    clear();
}

void Tank::clear()
{
    for (int c = 0; c < 2; ++c) { ap1[c].clear(); ap2[c].clear(); d1[c].clear(); d2[c].clear(); damp[c].clear(); lo[c].clear(); feed[c] = 0; }
}

void Tank::set (float sc, float rt60, bool infinite, float dampHz, float bassMult, float diffusion,
                float modDepthMs, float modRateHz, float killGain)
{
    tgtScale = sc;
    const float half = kHalfSec * sc;
    const float gh = infinite ? 1.0f : std::pow (10.0f, -3.0f * half / std::max (0.05f, rt60));
    const float gl = infinite ? 1.0f : std::pow (10.0f, -3.0f * half / std::max (0.05f, rt60 * bassMult));
    gHi = std::min (1.0f, gh) * killGain;
    gLo = std::min (1.0f, gl) * killGain;
    const float hz = infinite ? (float) fs * 0.45f : dampHz;
    for (auto& d : damp) d.setCutoff (hz, fs);
    const float d = 0.55f + 0.45f * diffusion;
    for (int c = 0; c < 2; ++c) { ap1[c].g = -0.7f * d; ap2[c].g = 0.5f * d; }
    modS = modDepthMs * 0.001f * (float) fs;
    modInc = modRateHz / (float) fs;
}

void Tank::tick (float inL, float inR, float exL, float exR, float& oL, float& oR)
{
    scale += scaleCoef * (tgtScale - scale);
    const float s = scale * (float) fs * 0.001f;
    phase += modInc; if (phase >= 1.0f) phase -= 1.0f;
    const float mL = fastSin (phase) * modS + exL;
    const float mR = fastSin (phase + 0.25f >= 1.0f ? phase - 0.75f : phase + 0.25f) * modS + exR;
    const float in[2] = { inL, inR }, mod[2] = { mL, mR };
    float fb[2] = { feed[1], feed[0] };
    for (int c = 0; c < 2; ++c)
    {
        float a = ap1[c].process (in[c] + fb[c], std::max (2.0f, kAp1Ms[c] * s + mod[c]));
        d1[c].push (a);
        float x = damp[c].lp (d1[c].read (kD1Ms[c] * s));
        const float l = lo[c].lp (x);
        x = (x - l) * gHi + l * gLo;
        x = ap2[c].process (x, kAp2Ms[c] * s);
        d2[c].push (x);
        feed[c] = loopSat (flushDenormal (d2[c].read (kD2Ms[c] * s)));
    }
    const float t = (float) fs * 0.001f * scale;
    auto tap = [&] (const DelayLine& d, float ms) { return d.readInt (std::max (1, std::min ((int) (ms * t), d.mask - 4))); };
    oL = 0.6f * ( tap (d1[1], 8.94f) + tap (d1[1], 99.93f) - tap (ap2[1].d, 64.28f) + tap (d2[1], 67.07f)
                - tap (d1[0], 66.87f) - tap (ap2[0].d, 6.28f) - tap (d2[0], 35.82f));
    oR = 0.6f * ( tap (d1[0], 11.86f) + tap (d1[0], 121.87f) - tap (ap2[0].d, 41.26f) + tap (d2[0], 89.82f)
                - tap (d1[1], 70.93f) - tap (ap2[1].d, 11.26f) - tap (d2[1], 4.07f));
}

// ------------------------------------------------------------------------------------------------
// Static tables
// ------------------------------------------------------------------------------------------------
static const float kRoomBases[8]    = { 5.3f, 6.7f, 8.1f, 9.7f, 11.3f, 13.1f, 15.7f, 17.9f };
static const float kChamberBases[8] = { 13.7f, 17.9f, 21.1f, 25.3f, 28.9f, 33.1f, 37.7f, 43.1f };
static const float kGateBases[8]    = { 9.7f, 12.1f, 14.3f, 16.9f, 19.3f, 22.7f, 25.1f, 28.3f };
static const float kHugeA[8]        = { 143.f, 171.f, 199.f, 233.f, 271.f, 307.f, 353.f, 397.f };
static const float kHugeB[8]        = { 167.f, 193.f, 229.f, 263.f, 293.f, 337.f, 379.f, 421.f };
static const float kSwellBases[8]   = { 31.3f, 37.9f, 43.1f, 47.9f, 55.7f, 63.1f, 71.9f, 83.3f };
static const float kSpringMs[3]     = { 33.0f, 41.0f, 47.0f };
static const float kChamberEr[8]    = { 7.f, 11.f, 16.f, 19.f, 23.f, 29.f, 34.f, 41.f };
static const float kChamberErG[8][2]= { {.7f,.3f}, {-.3f,-.6f}, {.5f,.2f}, {-.2f,.5f}, {.4f,-.3f}, {-.35f,.15f}, {.2f,.4f}, {-.25f,-.2f} };
static const float kDigScale[4]     = { 1.0f, 0.62f, 0.35f, 1.3f };
static const float kDigDiff[4]      = { 0.9f, 1.0f, 0.7f, 0.85f };
static const float kDigMod[4]       = { 0.35f, 0.15f, 0.1f, 0.9f };    // ms of random modulation at full Mod Depth

static float sizeScaleOf (float size) { return 0.4f * std::pow (6.25f, size); }

// ------------------------------------------------------------------------------------------------
void ClassicModes::prepare (double sampleRate)
{
    sr = sampleRate;
    const float ms = (float) sr * 0.001f;

    // Plate
    static const float pl[2][4] = { { 4.77f, 3.6f, 12.73f, 9.3f }, { 4.31f, 3.9f, 11.9f, 8.7f } };
    for (int c = 0; c < 2; ++c) for (int k = 0; k < 4; ++k) plate.inAp[c][k].init ((int) (pl[c][k] * ms));
    plate.tank.prepare (sr, 1.8f);

    // Room
    room.er.init ((int) (0.35 * sr));
    room.fdn.prepare (sr, kRoomBases, 3.2f);
    static const float rd[2][3] = { { 1.3f, 2.9f, 4.1f }, { 1.7f, 2.3f, 4.7f } };
    for (int c = 0; c < 2; ++c) for (int k = 0; k < 3; ++k) room.diff[c][k].init ((int) (rd[c][k] * ms));

    // Chamber
    chamber.fdn.prepare (sr, kChamberBases, 1.8f);
    chamber.er.init ((int) (0.1 * sr));
    static const float cd[2][6] = { { 3.1f, 4.7f, 7.3f, 9.9f, 13.3f, 17.1f }, { 2.9f, 5.3f, 6.9f, 10.7f, 12.7f, 18.3f } };
    for (int c = 0; c < 2; ++c) for (int k = 0; k < 6; ++k) { chamber.diff[c][k].init ((int) (cd[c][k] * ms)); chamber.diff[c][k].g = 0.6f; }
    for (int c = 0; c < 2; ++c) { chamber.spkHp[c].setHP (110.0f, 0.7f, sr); chamber.spkLp[c].setLP (9500.0f, 0.7f, sr); }

    // Spring: stretched allpass dispersion; the stretch K puts the chirp band below ~4 kHz like a real tank
    const int K = std::max (1, std::min (SpringLine::kMaxK, (int) std::lround (sr / (2.0 * 4000.0))));
    for (auto& s : spring.s)
    {
        s.K = K; s.loop.init ((int) (kSpringMs[2] * 1.6f * 1.3f * ms) + 64);
        s.lp.setLP (3900.0f, 0.6f, sr);
    }
    for (int c = 0; c < 2; ++c) { spring.inHp[c].setHP (140.0f, 0.7f, sr); spring.dripHp[c].setHP (1800.0f, 0.7f, sr); spring.outHp[c].setHP (90.0f, 0.7f, sr); }

    // Gated
    gated.fdn.prepare (sr, kGateBases, 2.0f);
    static const float gd[2][4] = { { 1.9f, 3.1f, 4.3f, 6.1f }, { 2.3f, 2.9f, 4.9f, 5.7f } };
    for (int c = 0; c < 2; ++c) for (int k = 0; k < 4; ++k) { gated.diff[c][k].init ((int) (gd[c][k] * ms)); gated.diff[c][k].g = 0.7f; }
    gated.env.set (0.3f, 40.0f, sr);
    gated.gs.setTime (0.002f, sr);

    // 80s Digital: run the tank at roughly 22-24 kHz like early digital units
    digi.D = std::max (1, (int) std::lround (sr / 24000.0));
    digi.fsLow = sr / digi.D;
    const float aa = (float) digi.fsLow * 0.42f;
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < 2; ++k) { digi.aaIn[c][k].setLP (aa, k ? 1.31f : 0.54f, sr); digi.aaOut[c][k].setLP (aa, k ? 1.31f : 0.54f, sr); }
    static const float dd[2][3] = { { 3.3f, 4.9f, 8.7f }, { 3.7f, 5.3f, 7.9f } };
    const float msLow = (float) digi.fsLow * 0.001f;
    for (int c = 0; c < 2; ++c) for (int k = 0; k < 3; ++k) digi.inAp[c][k].init ((int) (dd[c][k] * msLow));
    digi.tank.prepare (digi.fsLow, 1.7f);

    // Huge Space
    huge.a.prepare (sr, kHugeA, 2.6f);
    huge.b.prepare (sr, kHugeB, 2.6f);
    static const float hd[2][6] = { { 5.1f, 7.9f, 11.3f, 16.7f, 23.9f, 31.1f }, { 4.7f, 8.3f, 12.1f, 15.9f, 25.3f, 29.9f } };
    for (int c = 0; c < 2; ++c) for (int k = 0; k < 6; ++k) huge.diff[c][k].init ((int) (hd[c][k] * 1.7f * ms));

    // Auto-Swell
    swell.fdn.prepare (sr, kSwellBases, 2.6f);
    static const float sd[2][4] = { { 4.77f, 3.59f, 12.7f, 9.3f }, { 4.2f, 3.9f, 11.3f, 8.6f } };
    for (int c = 0; c < 2; ++c) for (int k = 0; k < 4; ++k) swell.diff[c][k].init ((int) (sd[c][k] * ms));
    swell.fast.set (1.0f, 30.0f, sr);
    swell.slow.set (40.0f, 300.0f, sr);

    for (int m = Plate; m < NumModes; ++m) reset (m);
}

void ClassicModes::SpringLine::clear()
{
    for (auto& r : xb) std::fill (std::begin (r), std::end (r), 0.0f);
    for (auto& r : yb) std::fill (std::begin (r), std::end (r), 0.0f);
    idx = 0; loop.clear(); lp.clear(); fb = 0;
}

void ClassicModes::reset (int m)
{
    switch (m)
    {
        case Plate:
            for (auto& r : plate.inAp) for (auto& a : r) a.clear();
            for (int c = 0; c < 2; ++c) { plate.bw[c].clear(); plate.hp[c].clear(); }
            plate.tank.clear(); break;
        case Room:
            room.er.clear(); room.fdn.clear(); room.fresh = true;
            for (auto& r : room.diff) for (auto& a : r) a.clear();
            for (auto& w : room.wall) w.clear();
            break;
        case Chamber:
            chamber.fdn.clear(); chamber.er.clear();
            for (auto& r : chamber.diff) for (auto& a : r) a.clear();
            for (int c = 0; c < 2; ++c) { chamber.spkHp[c].clear(); chamber.spkPk[c].clear(); chamber.spkLp[c].clear(); }
            break;
        case Spring:
            for (auto& s : spring.s) s.clear();
            for (int c = 0; c < 2; ++c) { spring.inHp[c].clear(); spring.dripHp[c].clear(); spring.outHp[c].clear(); }
            break;
        case Gated:
            gated.fdn.clear(); gated.env.env = 0; gated.gs.snap (0); gated.hold = 0; gated.sinceTrig = 1 << 29; gated.above = false;
            for (auto& r : gated.diff) for (auto& a : r) a.clear();
            break;
        case Digital80s:
            digi.tank.clear(); digi.ph = 0; digi.prevL = digi.prevR = digi.curL = digi.curR = 0;
            for (auto& r : digi.aaIn) for (auto& b : r) b.clear();
            for (auto& r : digi.aaOut) for (auto& b : r) b.clear();
            for (auto& r : digi.inAp) for (auto& a : r) a.clear();
            break;
        case HugeSpace:
            huge.a.clear(); huge.b.clear(); huge.tailAge = 0;
            for (auto& r : huge.diff) for (auto& a : r) a.clear();
            break;
        case AutoSwell:
            swell.fdn.clear(); swell.fast.env = swell.slow.env = 0; swell.pos = 1.0e9f; swell.quiet = 1 << 29; swell.above = false;
            for (auto& r : swell.diff) for (auto& a : r) a.clear();
            break;
        default: break;
    }
}

void ClassicModes::snap (const EngineParams& p)
{
    plate.tank.set (0.55f + 1.1f * p.size, p.decay, p.freeze, p.hiDampHz, p.bassMult, p.diffusion, 0, 0, 1);
    plate.tank.snapScale();
    roomTargets (p.size, p.character);
    std::copy (std::begin (room.tgtL), std::end (room.tgtL), std::begin (room.curL));
    std::copy (std::begin (room.tgtR), std::end (room.tgtR), std::begin (room.curR));
    room.fresh = false;
    const int t = std::max (0, std::min (3, p.digiType));
    digi.tank.set (kDigScale[t] * (0.6f + 0.8f * p.size), p.decay, p.freeze, 9000, 1, 1, 0, 0, 1);
    digi.tank.snapScale();
}

// Shoebox image sources, orders 1 and 2, for two omni mics 50 cm apart. Delays are relative to the direct path.
void ClassicModes::roomTargets (float size, float character)
{
    const float rs = 0.35f + 1.65f * size;
    const float Lx = 7.0f * rs, Ly = 5.2f * rs, Lz = 3.1f * std::sqrt (rs);
    const float sx = 0.32f * Lx, sy = 0.55f * Ly, sz = 0.45f * Lz;
    const float refl = 0.55f + 0.4f * character;
    const float micX = 0.7f * Lx, micZ = 0.42f * Lz;
    const float micY[2] = { 0.5f * Ly - 0.25f, 0.5f * Ly + 0.25f };
    int k = 0;
    for (int nx = -2; nx <= 2; ++nx)
        for (int ny = -2; ny <= 2; ++ny)
            for (int nz = -2; nz <= 2; ++nz)
            {
                const int order = std::abs (nx) + std::abs (ny) + std::abs (nz);
                if (order < 1 || order > 2 || k >= RoomEng::kTaps) continue;
                auto img = [] (int n, float L, float s) { return (float) n * L + ((std::abs (n) & 1) ? L - s : s); };
                const float ix = img (nx, Lx, sx), iy = img (ny, Ly, sy), iz = img (nz, Lz, sz);
                const float g = std::pow (refl, (float) order);
                float* tgt[2] = { room.tgtL, room.tgtR }; float* gg[2] = { room.gL, room.gR };
                for (int m = 0; m < 2; ++m)
                {
                    const float d0 = std::sqrt ((sx - micX) * (sx - micX) + (sy - micY[m]) * (sy - micY[m]) + (sz - micZ) * (sz - micZ));
                    const float d = std::sqrt ((ix - micX) * (ix - micX) + (iy - micY[m]) * (iy - micY[m]) + (iz - micZ) * (iz - micZ));
                    tgt[m][k] = 0.5f + 1000.0f * (d - d0) / 343.0f;                            // ms
                    gg[m][k] = g * std::min (1.0f, d0 / std::max (0.1f, d)) * ((nx + ny + nz) & 1 ? -1.0f : 1.0f) * 1.6f;
                }
                ++k;
            }
}

void ClassicModes::configure (int m, const EngineParams& p, int n, float killGain, float inputEnv)
{
    const float ms = (float) sr * 0.001f;
    switch (m)
    {
        case Plate:
        {
            for (int c = 0; c < 2; ++c) { plate.bw[c].setLP (6000.0f + 12000.0f * p.character, 0.6f, sr); plate.hp[c].setHP (70.0f, 0.6f, sr); }
            const float d = 0.6f + 0.4f * p.diffusion;
            for (auto& r : plate.inAp) { r[0].g = r[1].g = 0.75f * d; r[2].g = r[3].g = 0.625f * d; }
            plate.tank.set (0.55f + 1.1f * p.size, p.decay, p.freeze, p.hiDampHz * (0.6f + 0.8f * p.character), p.bassMult * 0.8f,
                            p.diffusion, 0.25f * p.modDepth, 0.3f + 1.5f * p.modRate, killGain);
            break;
        }
        case Room:
        {
            roomTargets (p.size, p.character);
            if (room.fresh)
            {
                std::copy (std::begin (room.tgtL), std::end (room.tgtL), std::begin (room.curL));
                std::copy (std::begin (room.tgtR), std::end (room.tgtR), std::begin (room.curR));
                room.fresh = false;
            }
            const float k = std::min (1.0f, (float) n / (0.05f * (float) sr));
            for (int i = 0; i < RoomEng::kTaps; ++i) { room.curL[i] += k * (room.tgtL[i] - room.curL[i]); room.curR[i] += k * (room.tgtR[i] - room.curR[i]); }
            for (auto& w : room.wall) w.setCutoff (p.hiDampHz * (0.45f + 0.9f * p.character), sr);
            room.fdn.setParams (0.5f + 2.5f * p.size, p.decay, p.freeze, p.diffusion, p.modDepth * 0.5f, p.modRate, p.hiDampHz, p.bassMult, killGain);
            for (auto& r : room.diff) for (auto& a : r) a.g = 0.3f + 0.4f * p.diffusion;
            room.erLevel = p.erLevel;
            break;
        }
        case Chamber:
        {
            const float sc = 0.5f + 1.2f * p.size;
            for (int c = 0; c < 2; ++c) chamber.spkPk[c].setPeak (500.0f + 1300.0f * p.character, 0.8f, 4.0f, sr);
            chamber.fdn.setParams (sc, p.decay, p.freeze, p.diffusion, p.modDepth * 0.6f, p.modRate, p.hiDampHz * (0.7f + 0.5f * p.character), p.bassMult, killGain);
            for (auto& r : chamber.diff) for (auto& a : r) a.g = 0.45f + 0.3f * p.diffusion;
            chamber.erLevel = p.erLevel; chamber.erScale = sc;
            break;
        }
        case Spring:
        {
            spring.count = std::max (1, std::min (3, p.springs));
            spring.drip = p.springDrip;
            const float lenMul = (1.4f - 0.8f * p.springTension) * (0.7f + 0.6f * p.size);
            for (int i = 0; i < 3; ++i)
            {
                auto& s = spring.s[i];
                s.lenS = kSpringMs[i] * lenMul * ms;
                s.a = clampf (0.42f + 0.33f * p.springDrip + 0.04f * (float) i, 0.3f, 0.85f);
                const float sec = s.lenS / (float) sr;
                const float g = p.freeze ? 0.999f : std::pow (10.0f, -3.0f * sec / std::max (0.05f, p.decay));
                s.g = std::min (0.999f, g) * killGain;
            }
            spring.modS = p.modDepth * 0.0006f * (float) sr;
            spring.modInc = (0.4f + 4.0f * p.modRate) / (float) sr;
            spring.outGain = 1.8f / std::sqrt ((float) spring.count);
            break;
        }
        case Gated:
        {
            gated.shape = std::max (0, std::min (2, p.gateShape));
            gated.thr = dbToGain (p.gateThreshDb);
            gated.gateN = std::max (1, (int) (p.gateTimeMs * ms));
            gated.frozen = p.freeze;
            const float rt = gated.shape == 0 ? p.decay : std::max (p.decay, 6.0f);
            gated.fdn.setParams (0.6f + 1.2f * p.size, rt, p.freeze, std::max (0.7f, p.diffusion), p.modDepth * 0.4f, p.modRate, p.hiDampHz, p.bassMult, killGain);
            break;
        }
        case Digital80s:
        {
            const int t = std::max (0, std::min (3, p.digiType));
            const float dmp = std::min (p.hiDampHz, (float) digi.fsLow * 0.42f);
            digi.tank.set (kDigScale[t] * (0.6f + 0.8f * p.size), p.decay, p.freeze, dmp, p.bassMult, kDigDiff[t] * (0.5f + 0.5f * p.diffusion),
                           0.05f * p.modDepth, 0.5f + p.modRate, killGain);
            const float g = 0.55f + 0.2f * kDigDiff[t];
            for (auto& r : digi.inAp) for (auto& a : r) a.g = g;
            digi.modMs = kDigMod[t] * p.modDepth * 2.0f;
            digi.quant = std::pow (2.0f, 15.0f - 7.0f * p.age);
            break;
        }
        case HugeSpace:
        {
            if (inputEnv > 0.01f) huge.tailAge = 0; else huge.tailAge += (float) n / (float) sr;
            const float ageN = std::min (1.0f, huge.tailAge / std::max (1.0f, p.decay));
            const float bend = 1.0f + 3.0f * std::max (0.0f, p.gravity) * ageN;
            const float sc = sizeScaleOf (p.size);
            const float md = std::min (1.0f, p.modDepth * 1.5f);
            huge.a.setParams (sc, p.decay, p.freeze, p.diffusion, md, p.modRate, p.hiDampHz, p.bassMult, killGain, bend);
            huge.b.setParams (sc * 0.93f, p.decay * 1.15f, p.freeze, p.diffusion, md, p.modRate * 0.8f, p.hiDampHz * 0.8f, p.bassMult, killGain, bend);
            for (auto& r : huge.diff) for (auto& a : r) a.g = 0.35f + 0.4f * p.diffusion;
            huge.spread = p.character;
            break;
        }
        case AutoSwell:
        {
            swell.fdn.setParams (sizeScaleOf (p.size), p.decay, p.freeze, p.diffusion, std::min (1.0f, p.modDepth * 1.2f), p.modRate, p.hiDampHz, p.bassMult, killGain);
            for (auto& r : swell.diff) for (auto& a : r) a.g = 0.3f + 0.4f * p.diffusion;
            swell.riseN = std::max (1.0f, p.autoRiseMs * ms);
            swell.thr = dbToGain (p.autoSensDb);
            break;
        }
        default: break;
    }
}

float ClassicModes::swellGain (float l, float r)
{
    const float x = std::max (std::fabs (l), std::fabs (r));
    const float f = swell.fast.tick (x), s = swell.slow.tick (x);
    const bool on = f > swell.thr;
    if (on)
    {
        if (! swell.above && swell.quiet > (int) (0.03 * sr)) swell.pos = 0;                                   // new note after a gap
        else if (swell.above && f > 2.5f * s + swell.thr && swell.pos > 0.08f * (float) sr) swell.pos = 0;     // re-articulated note
        swell.above = true; swell.quiet = 0;
    }
    else if (f < swell.thr * 0.5f) { swell.above = false; if (swell.quiet < (1 << 29)) ++swell.quiet; }
    swell.pos += 1.0f;
    const float u = std::min (1.0f, swell.pos / swell.riseN);
    return u * u * (3.0f - 2.0f * u);
}

void ClassicModes::tick (int m, float l, float r, float& oL, float& oR)
{
    switch (m)
    {
        case Plate:
        {
            float x[2] = { plate.hp[0].process (plate.bw[0].process (l)), plate.hp[1].process (plate.bw[1].process (r)) };
            for (int c = 0; c < 2; ++c) for (auto& a : plate.inAp[c]) x[c] = a.process (x[c]);
            plate.tank.tick (x[0], x[1], 0, 0, oL, oR);
            oL *= 1.1f; oR *= 1.1f;
            break;
        }
        case Room:
        {
            room.er.push (0.5f * (l + r));
            const float fs = (float) sr * 0.001f, lim = (float) room.er.mask - 8.0f;
            float eL = 0, eR = 0;
            for (int i = 0; i < RoomEng::kTaps; ++i)
            {
                eL += room.er.read (std::max (1.0f, std::min (room.curL[i] * fs, lim))) * room.gL[i];
                eR += room.er.read (std::max (1.0f, std::min (room.curR[i] * fs, lim))) * room.gR[i];
            }
            eL = room.wall[0].lp (eL); eR = room.wall[1].lp (eR);
            float uL = eL * 0.5f, uR = eR * 0.5f;
            for (int k = 0; k < 3; ++k) { uL = room.diff[0][k].process (uL); uR = room.diff[1][k].process (uR); }
            float fl, fr;
            room.fdn.tick (uL, uR, 0, 0, fl, fr);
            oL = eL * room.erLevel * 0.9f + fl * 1.2f;
            oR = eR * room.erLevel * 0.9f + fr * 1.2f;
            break;
        }
        case Chamber:
        {
            float x[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                x[c] = chamber.spkLp[c].process (chamber.spkPk[c].process (chamber.spkHp[c].process (x[c])));
                for (auto& a : chamber.diff[c]) x[c] = a.process (x[c]);
            }
            chamber.er.push (0.5f * (x[0] + x[1]));
            float eL = 0, eR = 0;
            const float fs = (float) sr * 0.001f * chamber.erScale, lim = (float) chamber.er.mask - 8.0f;
            for (int i = 0; i < 8; ++i)
            {
                const float v = chamber.er.read (std::max (1.0f, std::min (kChamberEr[i] * fs, lim)));
                eL += v * kChamberErG[i][0]; eR += v * kChamberErG[i][1];
            }
            float fl, fr;
            chamber.fdn.tick (x[0], x[1], 0, 0, fl, fr);
            oL = fl * 1.1f + eL * chamber.erLevel * 0.8f;
            oR = fr * 1.1f + eR * chamber.erLevel * 0.8f;
            break;
        }
        case Spring:
        {
            // the driver: band-limited, slightly driven; Drip adds a high-passed transient kick
            float in[2];
            for (int c = 0; c < 2; ++c)
            {
                const float x = spring.inHp[c].process (c ? r : l);
                in[c] = std::tanh ((x + spring.drip * 1.5f * spring.dripHp[c].process (x)) * 1.2f) / 1.2f;
            }
            const float mono = 0.5f * (in[0] + in[1]);
            float out[3] = {};
            for (int i = 0; i < spring.count; ++i)
            {
                auto& s = spring.s[i];
                s.phase += spring.modInc * (1.0f + 0.31f * (float) i); if (s.phase >= 1.0f) s.phase -= 1.0f;
                const float src = spring.count == 1 ? mono : (i == 0 ? in[0] : i == 1 ? in[1] : mono);
                float w = s.disperse (src + s.fb);
                w = s.lp.process (w);
                s.loop.push (w);
                const float d = std::max (8.0f, s.lenS + spring.modS * fastSin (s.phase));
                s.fb = loopSat (flushDenormal (s.loop.read (d) * s.g));
                out[i] = w;
            }
            float yl, yr;
            if (spring.count == 1) yl = yr = out[0];
            else if (spring.count == 2) { yl = out[0] * 0.85f + out[1] * 0.15f; yr = out[1] * 0.85f + out[0] * 0.15f; }
            else { yl = out[0] * 0.8f + out[2] * 0.45f; yr = out[1] * 0.8f + out[2] * 0.45f; }
            oL = spring.outHp[0].process (yl) * spring.outGain;
            oR = spring.outHp[1].process (yr) * spring.outGain;
            break;
        }
        case Gated:
        {
            auto& G = gated;
            const float e = G.env.tick (std::max (std::fabs (l), std::fabs (r)));
            float target = 0.0f;
            const bool on = e > G.thr;
            if (G.shape == 0)
            {
                if (on) G.hold = G.gateN;
                target = G.hold > 0 ? 1.0f : 0.0f;
                if (G.hold > 0) --G.hold;
            }
            else
            {
                if (on && ! G.above && G.sinceTrig > (int) (0.04 * sr)) G.sinceTrig = 0;
                const float u = (float) G.sinceTrig / (float) G.gateN;
                if (u < 1.0f)
                {
                    if (G.shape == 1) target = u < 0.85f ? 1.0f - 0.2f * u : (1.0f - (u - 0.85f) / 0.15f) * 0.83f;   // nonlinear: flat burst, fast fall
                    else              target = 0.04f + 0.96f * u * u;                                                    // reverse: rising, then cut
                }
                if (G.sinceTrig < (1 << 29)) ++G.sinceTrig;
            }
            if (on) G.above = true; else if (e < G.thr * 0.7f) G.above = false;
            if (G.frozen) target = 1.0f;
            const float gg = G.gs.tick (target);
            float uL = l, uR = r;
            for (int k = 0; k < 4; ++k) { uL = G.diff[0][k].process (uL); uR = G.diff[1][k].process (uR); }
            float fl, fr;
            G.fdn.tick (uL, uR, 0, 0, fl, fr);
            oL = fl * gg * 1.4f; oR = fr * gg * 1.4f;
            break;
        }
        case Digital80s:
        {
            auto& D = digi;
            float xl = l, xr = r;
            for (int k = 0; k < 2; ++k) { xl = D.aaIn[0][k].process (xl); xr = D.aaIn[1][k].process (xr); }
            if (++D.ph >= D.D)
            {
                D.ph = 0;
                const float q = D.quant;
                float il = std::round (xl * q) / q, ir = std::round (xr * q) / q;
                for (auto& a : D.inAp[0]) il = a.process (il);
                for (auto& a : D.inAp[1]) ir = a.process (ir);
                // slow random-walk modulation (the chorused tails of 80s units)
                if (D.rndCount-- <= 0)
                {
                    D.rndCount = (int) (D.fsLow * 0.12);
                    for (int c = 0; c < 2; ++c) D.rndStep[c] = (D.rng.bipolar() - D.rnd[c]) / (float) std::max (1, D.rndCount);
                }
                for (int c = 0; c < 2; ++c) D.rnd[c] += D.rndStep[c];
                const float mS = D.modMs * 0.001f * (float) D.fsLow;
                float tl, tr;
                D.tank.tick (il, ir, D.rnd[0] * mS, D.rnd[1] * mS, tl, tr);
                D.prevL = D.curL; D.prevR = D.curR;
                D.curL = std::round (tl * q) / q; D.curR = std::round (tr * q) / q;
            }
            const float fr = (float) D.ph / (float) D.D;
            float yl = D.prevL + (D.curL - D.prevL) * fr, yr = D.prevR + (D.curR - D.prevR) * fr;
            for (int k = 0; k < 2; ++k) { yl = D.aaOut[0][k].process (yl); yr = D.aaOut[1][k].process (yr); }
            oL = yl * 1.1f; oR = yr * 1.1f;
            break;
        }
        case HugeSpace:
        {
            float uL = l, uR = r;
            for (int k = 0; k < 6; ++k) { uL = huge.diff[0][k].process (uL); uR = huge.diff[1][k].process (uR); }
            float aL, aR, bL, bR;
            huge.a.tick (uL, uR, 0, 0, aL, aR);
            const float sp = huge.spread;
            huge.b.tick (aR * (0.3f + 0.6f * sp) + uL * 0.2f, aL * (0.3f + 0.6f * sp) + uR * 0.2f, 0, 0, bL, bR);
            oL = (aL * (1.0f - 0.4f * sp) + bL * (0.4f + 0.5f * sp)) * 1.7f;
            oR = (aR * (1.0f - 0.4f * sp) + bR * (0.4f + 0.5f * sp)) * 1.7f;
            break;
        }
        case AutoSwell:
        {
            float uL = l, uR = r;
            for (int k = 0; k < 4; ++k) { uL = swell.diff[0][k].process (uL); uR = swell.diff[1][k].process (uR); }
            swell.fdn.tick (uL, uR, 0, 0, oL, oR);
            break;
        }
        default: oL = oR = 0;
    }
}
} // namespace bloom
