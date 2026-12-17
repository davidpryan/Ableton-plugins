#pragma once
// Retro Box DSP engine. Header-only, standard C++17, no JUCE dependency (so it can be unit-tested standalone).
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>

#define RB_PARAM_LIST(X) \
 X(mix) X(noiseLevel) X(wobWow) X(disDrive) X(digBits) X(spcMix) X(magGlue) X(outGain) X(inGain) X(magnitude) X(simple) \
 X(noiseOn) X(noiseType) X(noiseDensity) X(noiseTone) X(noiseWidth) X(noiseFollow) X(noiseDuck) X(noiseDuckThresh) \
 X(noiseDuckRelease) X(noiseDuckSrc) X(wobOn) X(wobFlutter) X(wobRate) X(wobFlutterRate) X(wobDrift) X(wobStereo) \
 X(disOn) X(disType) X(disTone) X(disBias) X(digOn) X(digRate) X(digJitter) X(digDither) X(digMode) \
 X(spcOn) X(spcType) X(spcSize) X(spcDecay) X(spcDamp) X(spcPreDelay) X(magOn) X(magSat) X(magBump) X(magDull) \
 X(magDropout) X(fluxAmount) X(fluxRate) X(vhsLullaby) X(vhsSleep) X(vhsStatic) X(vhsCrush) X(vhsGlow) \
 X(casOn) X(casFormula) X(casSpeed) X(casDrive) X(casBias) X(casAzimuth) X(casHiss) X(casWear) X(casPrint) \
 X(vinOn) X(vinSpeed) X(vinCut) X(vinGroove) X(vinMonoBass) X(vinRumble) X(vinWarp) X(vinWear)

namespace rb::dsp
{
struct EngineParams
{
#define X(n) float n = 0.f;
    RB_PARAM_LIST(X)
#undef X
};

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;
inline float clamp01(float x) { return x < 0.f ? 0.f : (x > 1.f ? 1.f : x); }
inline int clampi(int x, int a, int b) { return x < a ? a : (x > b ? b : x); }
inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float dbToLin(float d) { return std::exp(d * 0.115129255f); }
inline float linToDb(float l) { return 8.685889638f * std::log(std::max(l, 1e-9f)); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float onePoleA(float fc, float sr) { return 1.f - std::exp(-kTwoPi * std::min(fc, 0.49f * sr) / sr); }

struct Rng
{
    uint32_t s = 22222u;
    float uni() { s = s * 1664525u + 1013904223u; return (float)(s >> 8) * (1.f / 16777216.f); }
    float bi()  { return uni() * 2.f - 1.f; }
};

struct Smooth   // control-rate one-pole
{
    float v = 0, a = 1, a0 = 1;
    void init(float x, float coef) { v = x; a = coef; a0 = coef; }
    float next(float t) { v += a * (t - v); return v; }
};

struct Ramp     // per-sample linear ramp towards a control-rate target
{
    float v = 0, inc = 0;
    void set(float t, int n) { inc = (t - v) / (float) n; }
    float next() { v += inc; return v; }
    void snap(float t) { v = t; inc = 0; }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float process(float x) { float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
    void set(float B0, float B1, float B2, float A0, float A1, float A2) { float i = 1.f / A0; b0 = B0*i; b1 = B1*i; b2 = B2*i; a1 = A1*i; a2 = A2*i; }
    void lowpass(float f, float q, float sr)  { f = clampf(f, 20.f, 0.49f*sr); float w=kTwoPi*f/sr, c=std::cos(w), al=std::sin(w)/(2*q); set((1-c)/2,1-c,(1-c)/2,1+al,-2*c,1-al); }
    void highpass(float f, float q, float sr) { f = clampf(f, 20.f, 0.49f*sr); float w=kTwoPi*f/sr, c=std::cos(w), al=std::sin(w)/(2*q); set((1+c)/2,-(1+c),(1+c)/2,1+al,-2*c,1-al); }
    void peak(float f, float q, float dB, float sr) { float A=std::pow(10.f,dB/40.f), w=kTwoPi*f/sr, c=std::cos(w), al=std::sin(w)/(2*q); set(1+al*A,-2*c,1-al*A,1+al/A,-2*c,1-al/A); }
    void lowShelf(float f, float dB, float sr)  { float A=std::pow(10.f,dB/40.f), w=kTwoPi*f/sr, c=std::cos(w), be=2*std::sqrt(A)*(std::sin(w)*0.5f*1.41421356f);
        set(A*((A+1)-(A-1)*c+be), 2*A*((A-1)-(A+1)*c), A*((A+1)-(A-1)*c-be), (A+1)+(A-1)*c+be, -2*((A-1)+(A+1)*c), (A+1)+(A-1)*c-be); }
    void highShelf(float f, float dB, float sr) { float A=std::pow(10.f,dB/40.f), w=kTwoPi*f/sr, c=std::cos(w), be=2*std::sqrt(A)*(std::sin(w)*0.5f*1.41421356f);
        set(A*((A+1)+(A-1)*c+be), -2*A*((A-1)+(A+1)*c), A*((A+1)+(A-1)*c-be), (A+1)-(A-1)*c+be, 2*((A-1)-(A+1)*c), (A+1)-(A-1)*c-be); }
};

struct Delay    // power-of-two ring buffer, 4-point Hermite read. read(d) after push: d=1 is the newest sample.
{
    std::vector<float> b; int mask = 0, w = 0;
    void init(int n) { int s = 1; while (s < n + 8) s <<= 1; b.assign((size_t) s, 0.f); mask = s - 1; w = 0; }
    void clear() { std::fill(b.begin(), b.end(), 0.f); }
    void push(float x) { b[(size_t) w] = x; w = (w + 1) & mask; }
    float read(float d) const
    {
        d = std::max(d, 2.f);
        const float rp = (float) w - d; const int i0 = (int) std::floor(rp); const float f = rp - (float) i0;
        const float y0 = b[(size_t)((i0 - 1) & mask)], y1 = b[(size_t)(i0 & mask)], y2 = b[(size_t)((i0 + 1) & mask)], y3 = b[(size_t)((i0 + 2) & mask)];
        const float c1 = 0.5f*(y2-y0), c2 = y0 - 2.5f*y1 + 2.f*y2 - 0.5f*y3, c3 = 0.5f*(y3-y0) + 1.5f*(y1-y2);
        return ((c3*f + c2)*f + c1)*f + y1;
    }
};

struct RandomWalk   // smooth random drift in roughly [-1,1]
{
    Rng r; float cur = 0, target = 0; int count = 0;
    float tick(float rateHz, float ctlRate)
    {
        if (--count <= 0) { target = r.bi(); count = (int)(ctlRate / std::max(rateHz, 0.001f) * (0.5f + r.uni())) + 1; }
        cur += std::min(1.f, 3.f * rateHz / ctlRate) * (target - cur); return cur;
    }
};

// ---------------------------------------------------------------- Noise beds
struct NoiseChan
{
    Rng r; float pb0=0,pb1=0,pb2=0, brown=0, lpA=0, lpB=0, lpC=0, crk=0, pop=0, drop=0, burstAmp=0, hum=0, humPh=0; int burstLeft=0;
    RandomWalk gust; Biquad bp1, bp2;
    float crkDecay=0.99f, popDecay=0.999f, dropDecay=0.99f, sr=48000.f;
    void prepare(float s, uint32_t seed)
    {
        sr = s; r.s = seed; gust.r.s = seed * 7u + 3u; crkDecay = std::exp(-1.f/(0.0006f*sr)); popDecay = std::exp(-1.f/(0.006f*sr)); dropDecay = std::exp(-1.f/(0.003f*sr));
        bp1.lowpass(6500.f, 0.7f, sr); bp2.highpass(3500.f, 0.7f, sr); humPh = r.uni()*kTwoPi; pb0=pb1=pb2=brown=lpA=lpB=lpC=crk=pop=drop=0;
    }
    float pink(float w) { pb0=0.99765f*pb0+w*0.0990460f; pb1=0.96300f*pb1+w*0.2965164f; pb2=0.57000f*pb2+w*1.0526913f; return (pb0+pb1+pb2+w*0.1848f)*0.25f; }
    // type: 0 Vinyl 1 Rain 2 Tape 3 Street 4 Static 5 Hum.  d = density 0..1. gustVal from per-sample slow walk (ctl-rate handled by caller)
    float gen(int type, float d, float gv)
    {
        const float w = r.bi(); float o = 0.f;
        switch (type)
        {
        case 0: {
            const float hiss = bp1.process(pink(w)) * (0.10f + 0.08f*d);
            brown += w*0.02f; brown *= 0.998f; lpA += 0.01f*(brown - lpA);
            if (r.uni() < (3.f + 70.f*d*d) / sr) crk = 0.25f + 0.75f*std::pow(r.uni(), 3.f);
            if (r.uni() < (0.2f + 2.5f*d) / sr)  pop = 0.5f + 0.5f*r.uni();
            lpB += 0.18f*(r.bi() - lpB);
            o = hiss + lpA*1.2f + crk*r.bi()*0.9f + pop*lpB*2.2f;
            crk *= crkDecay; pop *= popDecay; break; }
        case 1: {
            if (r.uni() < (60.f + 1100.f*d) / sr) drop = 0.25f + 0.75f*r.uni();
            const float bed = bp1.process(w) * (0.20f + 0.14f*gv);
            brown += w*0.02f; brown *= 0.998f;
            o = bed + bp2.process(w) * drop * 1.6f + brown*0.5f; drop *= dropDecay; break; }
        case 2: {
            lpA += onePoleA(1800.f, sr)*(w - lpA);
            o = ((w - lpA)*0.55f + pink(w)*0.25f) * (0.5f + 0.9f*d) * (1.f + 0.18f*gv); break; }
        case 3: {
            brown += w*0.03f; brown *= 0.998f; lpA += 0.02f*(brown - lpA);
            lpB += onePoleA(2200.f, sr)*(pink(w) - lpB);
            const float swell = 0.15f + 1.5f*std::fabs(gv);
            o = lpA*swell*3.f + lpB*0.9f; break; }
        case 4: {
            if (burstLeft <= 0 && r.uni() < (0.6f + 10.f*d)/sr) { burstLeft = (int)(sr*(0.004f + 0.07f*r.uni())); burstAmp = 0.35f + 0.65f*r.uni(); }
            o = w * (0.04f + (burstLeft > 0 ? burstAmp : 0.f)); if (burstLeft > 0) --burstLeft; break; }
        default: {
            humPh += kTwoPi*60.f/sr; if (humPh > kTwoPi) humPh -= kTwoPi;
            const float a = 1.f + 0.06f*gv;
            o = (std::sin(humPh)*0.55f + std::sin(2*humPh+0.7f)*0.3f + std::sin(3*humPh)*(0.1f+0.3f*d) + std::sin(5*humPh+1.3f)*0.18f*d) * a;
            lpA += 0.08f*(w - lpA); o += lpA * 0.25f * d; break; }
        }
        return o;
    }
};
// RMS of each bed at density 0.5 measured by the test harness, used so noiseLevel is an RMS level (0 dB ~ -12 dBFS bed).
inline float noiseTypeGain(int t) { static const float g[6] = { 6.16f, 3.85f, 5.33f, 1.89f, 7.74f, 3.47f }; return g[std::min(std::max(t,0),5)]; }

// ---------------------------------------------------------------- 2x oversampler (47-tap windowed-sinc, 23 samples total latency)
struct Os2
{
    static constexpr int N = 47;
    float h[N], hd[N]; float up[2][64] = {}, dn[2][64] = {}; int pu[2] = {0,0}, pd[2] = {0,0};
    Os2() { float s = 0; for (int n = 0; n < N; ++n) { const float x = (float)(n - 23) * 0.5f; const float sinc = x == 0.f ? 1.f : std::sin(kPi*x)/(kPi*x);
            const float win = 0.42f - 0.5f*std::cos(kTwoPi*n/46.f) + 0.08f*std::cos(2*kTwoPi*n/46.f); h[n] = sinc*win; s += h[n]; }
        for (int n = 0; n < N; ++n) h[n] *= 2.f / s;
        for (int n = 0; n < N; ++n) hd[n] = h[n]*0.5f; }
    static float fir(const float* hh, float* buf, int& p, float x, bool compute) { buf[p] = x; float y = 0; if (compute) for (int i = 0; i < N; ++i) y += hh[i]*buf[(p - i) & 63]; p = (p+1)&63; return y; }
    void reset() { for (int c=0;c<2;++c){ std::fill(up[c],up[c]+64,0.f); std::fill(dn[c],dn[c]+64,0.f);} }
    template <class F> float process(int c, float x, F&& shaper)
    {
        float y0 = fir(h, up[c], pu[c], x, true), y1 = fir(h, up[c], pu[c], 0.f, true);
        y0 = shaper(y0); y1 = shaper(y1);
        const float o = fir(hd, dn[c], pd[c], y0, true); fir(hd, dn[c], pd[c], y1, false); return o;
    }
};

// ---------------------------------------------------------------- Space (small FDN reverb + tape echo)
struct Allpass { Delay d; float g = 0.6f; void init(int n) { d.init(n); } float process(float x, float len) { const float z = d.read(len); d.push(x + g*z); return -g*x + z; } };

struct Space
{
    float sr = 48000.f;
    Delay pre[2]; Allpass ap[2][2]; Delay line[4]; float lp[4] = {}, lenCur[4] = {1,1,1,1}, ph[4] = {0,1.3f,2.1f,4.0f};
    Delay echo[2]; float echoLen = 1000.f, echoLp[2] = {}, echoHp[2] = {}, echoPh = 0.f;
    float echoMix = 0.f;
    static constexpr float base[4] = { 23.3f, 29.1f, 37.7f, 43.9f };
    void prepare(float s) { sr = s; for (int c = 0; c < 2; ++c) { pre[c].init((int)(0.25f*sr)); ap[c][0].init((int)(0.02f*sr)); ap[c][1].init((int)(0.02f*sr)); echo[c].init((int)(0.7f*sr)); }
        for (int i = 0; i < 4; ++i) { line[i].init((int)(0.6f*sr)); lenCur[i] = base[i]*0.001f*sr; }
        echoLen = 0.2f*sr; }
    void reset() { for (int c = 0; c < 2; ++c) { pre[c].clear(); ap[c][0].d.clear(); ap[c][1].d.clear(); echo[c].clear(); echoLp[c]=echoHp[c]=0; } for (int i=0;i<4;++i){ line[i].clear(); lp[i]=0; } }

    // control-rate values
    float lenT[4] = {}, g[4] = {}, dampA = 0.5f, preSamp = 10.f, fb = 0.4f, echoT = 1000.f, echoDampA = 0.3f, echoTarget = 0.f;
    void control(int type, float size, float decay, float damp, float preMs)
    {
        float scale, rt, fcBase = 14000.f;
        switch (type) { case 1: scale = 1.2f + size*2.0f; rt = 0.8f + decay*5.f; break;
                        case 2: scale = 0.7f + size*0.8f; rt = 0.5f + decay*2.5f; fcBase = 18000.f; break;
                        default: scale = 0.5f + size*1.2f; rt = 0.15f + decay*1.5f; break; }
        for (int i = 0; i < 4; ++i) { lenT[i] = base[i]*scale*0.001f*sr; g[i] = std::exp(-6.9078f * (lenT[i]/sr) / rt); }
        dampA = onePoleA(fcBase * std::pow(0.07f, damp), sr);
        preSamp = std::max(2.f, preMs*0.001f*sr);
        echoT = (0.06f + size*0.4f)*sr; fb = 0.1f + decay*0.72f; echoDampA = onePoleA(7000.f*std::pow(0.15f, damp), sr);
        echoTarget = type == 3 ? 1.f : 0.f;
        for (int i = 0; i < 4; ++i) lenCur[i] += 0.04f*(lenT[i] - lenCur[i]);
        echoLen += 0.04f*(echoT - echoLen);
    }
    void process(float inL, float inR, float& oL, float& oR)
    {
        pre[0].push(inL); pre[1].push(inR);
        float dl = pre[0].read(preSamp), dr = pre[1].read(preSamp);
        dl = ap[0][1].process(ap[0][0].process(dl, 0.0053f*sr), 0.0077f*sr);
        dr = ap[1][1].process(ap[1][0].process(dr, 0.0061f*sr), 0.0089f*sr);
        float x[4], y[4], sum = 0;
        for (int i = 0; i < 4; ++i) { ph[i] += kTwoPi*(0.17f + 0.07f*i)/sr; if (ph[i] > kTwoPi) ph[i] -= kTwoPi;
            x[i] = line[i].read(lenCur[i] + 0.0003f*sr*std::sin(ph[i])); lp[i] += dampA*(x[i] - lp[i]); y[i] = lp[i]*g[i]; sum += y[i]; }
        const float inj[4] = { dl, dr, -dr, -dl };
        for (int i = 0; i < 4; ++i) line[i].push(y[i] - 0.5f*sum + 0.6f*inj[i]);
        float rvL = 0.5f*(y[0] + y[2]), rvR = 0.5f*(y[1] + y[3]);
        // tape echo, ping-pong
        echoPh += kTwoPi*0.6f/sr; if (echoPh > kTwoPi) echoPh -= kTwoPi;
        const float tt = echoLen*(1.f + 0.003f*std::sin(echoPh));
        float el = echo[0].read(tt), er = echo[1].read(tt*1.0f);
        echoLp[0] += echoDampA*(el - echoLp[0]); echoLp[1] += echoDampA*(er - echoLp[1]);
        echoHp[0] += 0.02f*(echoLp[0] - echoHp[0]); echoHp[1] += 0.02f*(echoLp[1] - echoHp[1]);
        const float fl = echoLp[0] - echoHp[0], fr = echoLp[1] - echoHp[1];
        echo[0].push(std::tanh(inL*0.7f + fb*fr)); echo[1].push(std::tanh(inR*0.7f + fb*fl));
        echoMix += 0.002f*(echoTarget - echoMix);
        oL = lerpf(rvL, fl*1.1f, echoMix); oR = lerpf(rvR, fr*1.1f, echoMix);
    }
};

// ---------------------------------------------------------------- Engine
class Engine
{
public:
    static constexpr int kSub = 32;
    static constexpr int kOsLatency = 23;

    void prepare(double sampleRate)
    {
        sr = (float) sampleRate; ctlRate = sr / (float) kSub;
        wobCenter = (int) std::lround(0.006 * sampleRate);
        latency = wobCenter + kOsLatency;
        for (int c = 0; c < 2; ++c) { wob[c].init(wobCenter * 2 + 64); dryD[c].init(latency + 16); osDelay[c].init(kOsLatency + 16); noise[c].prepare(sr, 12345u + 977u * (uint32_t) c); wobRng[c].s = 99u + (uint32_t) c; digRng[c].s = 5u + (uint32_t) c; }
        space.prepare(sr);
        for (int c = 0; c < 2; ++c) { casAz[c].init((int) (0.003f * sr)); casPrintD[c].init((int) (0.5f * sr)); casRng[c].s = 31u + (uint32_t) c; casWalk[c].r.s = 611u + (uint32_t) c; }
        rumbleRng.s = 8888u; vinMonoA = 0.f; warpPh = 0.f;
        const float a = 1.f - std::exp(-(float) kSub / (0.02f * sr)), aSlow = 1.f - std::exp(-(float) kSub / (0.06f * sr));
        for (auto* s : { &sIn,&sOut,&sMix,&sWow,&sFlut,&sDrift,&sDrive,&sDisOn,&sBits,&sRatio,&sDigOn,&sJit,&sDith,&sSat,&sBump,&sDull,&sDrop,&sGlow,&sNoise,&sSpc,&sBlend,&sCasDrive,&sCasAz,&sCasWear,&sCasPrint,&sVinCut,&sVinGroove,&sVinWear }) s->init(0.f, a);
        sSize.init(0.5f, aSlow); sDecay.init(0.4f, aSlow); sDamp.init(0.5f, aSlow);
        allSmooth = { &sIn,&sOut,&sMix,&sWow,&sFlut,&sDrift,&sDrive,&sDisOn,&sBits,&sRatio,&sDigOn,&sJit,&sDith,&sSat,&sBump,&sDull,&sDrop,&sGlow,&sNoise,&sSpc,&sBlend,&sSize,&sDecay,&sDamp,&sCasDrive,&sCasAz,&sCasWear,&sCasPrint,&sVinCut,&sVinGroove,&sVinWear };
        for (int k = 0; k < 5; ++k) flux[k].r.s = 4242u + 31u*(uint32_t) k;
        walkDrift[0].r.s = 71u; walkDrift[1].r.s = 72u; gustWalk[0].r.s = 17u; gustWalk[1].r.s = 18u;
        durAtt = 1.f - std::exp(-1.f/(0.003f*sr)); rmsA = 1.f - std::exp(-1.f/(0.010f*sr)); gAtt = 1.f - std::exp(-1.f/(0.020f*sr)); gRel = 1.f - std::exp(-1.f/(0.160f*sr));
        keyDecay = std::exp(-1.f/(0.05f*sr)); folAtt = 1.f - std::exp(-1.f/(0.005f*sr)); folRel = 1.f - std::exp(-1.f/(0.12f*sr));
        dcR = 1.f - 2.f*kPi*10.f/sr;
        dropDecay = std::exp(-1.f/(0.12f*sr)); lastNt = lastDt = lastDull = lastBump = -9.f; lastCasLp = lastCasBump = lastVinLp = lastVinCut = -9.f; reset(); first = true;
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c) { wob[c].clear(); dryD[c].clear(); osDelay[c].clear(); os.reset(); dcX[c]=dcY[c]=0; digPh[c]=digHeld[c]=digLp[c]=0; for (auto& b : tone[c]) b.reset(); for (auto& b : toneD[c]) b.reset(); bump[c].reset(); dull[c].reset(); dropLp[c]=0; casAz[c].clear(); casPrintD[c].clear(); casLp[c].reset(); casBumpF[c].reset(); vinPre[c].reset(); vinDe[c].reset(); vinLp[c].reset(); rumbleLp[c].reset(); casHissPrev[c]=casPrintLp[c]=casWearLp[c]=vinLow[c]=0; }
        space.reset(); glueRms = 0; glueGr = 0; duckG = 1.f; keyEnv = 0; folEnv = 0; first = true;
    }
    int getLatency() const { return latency; }
    float getNoiseActivity() const { return noiseAct; }
    float getWobbleValue() const { return wobVal; }
    float getPeakIn() const { return peakIn; }
    float getPeakOut() const { return peakOut; }
    void clearPeaks() { peakIn = peakOut = 0; }

    // kL/kR may be null (no sidechain). L/R processed in place.
    void process(float* L, float* R, const float* kL, const float* kR, int n, const EngineParams& p)
    {
        for (int s = 0; s < n; s += kSub)
        {
            const int m = std::min(kSub, n - s);
            control(p, m);
            render(L + s, R + s, kL ? kL + s : nullptr, kR ? kR + s : nullptr, m, p);
        }
    }

private:
    float sr = 48000.f, ctlRate = 1500.f; int wobCenter = 288, latency = 303; bool first = true;
    Delay wob[2], dryD[2], osDelay[2]; NoiseChan noise[2]; Rng wobRng[2], digRng[2]; Space space; Os2 os;
    RandomWalk flux[5], walkDrift[2], gustWalk[2];
    std::vector<Smooth*> allSmooth;
    Smooth sIn,sOut,sMix,sWow,sFlut,sDrift,sDrive,sDisOn,sBits,sRatio,sDigOn,sJit,sDith,sSat,sBump,sDull,sDrop,sGlow,sNoise,sSpc,sBlend,sSize,sDecay,sDamp;
    Ramp rIn,rOut,rMix,rWow,rFlut,rDrift,rDrive,rDisOn,rDigOn,rNoise,rSpc;
    Biquad tone[2][2], bump[2], dull[2];
    // ---- 1.1 deck models: cassette deck and vinyl cut (both bypassed bit-exactly when off) ----
    Delay casAz[2], casPrintD[2]; Biquad casLp[2], casBumpF[2], vinPre[2], vinDe[2], vinLp[2], rumbleLp[2];
    float casHissPrev[2]={}, casPrintLp[2]={}, casWearLp[2]={}, vinLow[2]={}, vinMonoA = 0.f, warpPh = 0.f, warpWave = 0.f, rumbleCommon = 0.f;
    Rng casRng[2], rumbleRng; RandomWalk casWalk[2];
    Smooth sCasDrive, sCasAz, sCasWear, sCasPrint, sVinCut, sVinGroove, sVinWear;
    Ramp rCasOn, rVinOn, rHiss, rRumble, rWarp;
    float lastCasLp = -9.f, lastCasBump = -9.f, lastVinLp = -9.f, lastVinCut = -9.f;
    struct D { float casG = 1.f, casA = 0.f, casNorm = 1.f, casAzSamp = 0.f, casPrintG = 0.f, casPrintDly = 100.f, hissAmp = 0.f, wear = 0.f, wearMix = 0.f,
               vinG = 0.3f, vinA = 0.f, vinMakeup = 1.f, rumbleAmp = 0.f, warpRate = 0.f; } d;
    float wowPh = 0, flutPh = 0, dcX[2]={}, dcY[2]={}, dcR = 0.999f;
    float digPh[2]={}, digHeld[2]={}, digLp[2]={}, dropLp[2]={}, dropEnv = 0, dropDepth = 0; Rng dropRng;
    float glueRms = 0, glueGr = 0, duckG = 1.f, keyEnv = 0, folEnv = 0, durAtt=0, rmsA=0, gAtt=0, gRel=0, keyDecay=0, folAtt=0, folRel=0;
    float dropDecay = 0.9999f; float peakIn = 0, peakOut = 0, noiseAct = 0, wobVal = 0.5f;
    // sub-block controls (set in control())
    struct C { float wowRate=.6f, flutRate=9.f, stereo=.3f, bias=0, driveShape=0, bitsLev=32768.f, jitter=0, dither=0, ratio=1.f, lpA=1.f;
               int disType=0, noiseType=0, duckSrc=0, digMode=0; float density=.5f, width=.7f, follow=0, duck=0, duckThr=-24.f, duckRelA=0.001f, glueThr=0, glueRatio=1, glueMakeup=0, dropRate=0;
               float noiseBase = 0; } c;

    void control(const EngineParams& p, int m)
    {
        if (first) for (auto* sm : allSmooth) sm->a = 1.f;
        const float M = clamp01(p.magnitude * 0.01f), F = clamp01(p.fluxAmount * 0.01f);
        float w[5]; for (int k = 0; k < 5; ++k) w[k] = flux[k].tick(p.fluxRate, ctlRate) * 2.f;
        const float Lu = p.vhsLullaby*0.01f, Sl = p.vhsSleep*0.01f, St = p.vhsStatic*0.01f, Cr = p.vhsCrush*0.01f, Gl = p.vhsGlow*0.01f;
        const float onWob = (p.wobOn > .5f || Lu > 0) ? 1.f : 0.f, onDis = p.disOn > .5f ? 1.f : 0.f, onDig = (p.digOn > .5f || Cr > 0) ? 1.f : 0.f,
                    onMag = (p.magOn > .5f || Sl > 0 || Lu > 0) ? 1.f : 0.f, onSpc = (p.spcOn > .5f || Gl > 0) ? 1.f : 0.f, onNoise = (p.noiseOn > .5f || St > 0) ? 1.f : 0.f;
        sIn.next(dbToLin(p.inGain)); sOut.next(dbToLin(p.outGain)); sMix.next(clamp01(p.mix*0.01f));
        sWow.next(clamp01((p.wobWow*0.01f + Lu*0.6f) * M * (1.f + F*w[0]*0.8f)) * onWob);
        sFlut.next(clamp01((p.wobFlutter*0.01f + Lu*0.25f) * M) * onWob);
        sDrift.next(clamp01(p.wobDrift*0.01f * M) * onWob);
        sDrive.next(clamp01(p.disDrive*0.01f * M * (1.f + F*w[1]*0.8f))); sDisOn.next(onDis);
        const float baseBits = clampf(p.digBits - Cr*8.f, 2.f, 16.f);
        sBits.next(clampf(16.f - (16.f - baseBits)*M + F*w[4]*2.f, 2.f, 16.f)); sDigOn.next(onDig);
        float rate = p.digRate * std::pow(0.12f, Cr); rate = 48000.f * std::pow(std::max(rate, 500.f)/48000.f, M);
        sRatio.next(rate >= 47999.f ? 1.f : std::min(1.f, rate * std::pow(2.f, F*w[4]*0.5f) / sr));
        sJit.next(p.digJitter*0.01f); sDith.next(p.digDither*0.01f);
        sSat.next(clamp01((p.magSat*0.01f + Sl*0.4f) * M) * onMag); sBump.next(clamp01((p.magBump*0.01f + Sl*0.3f) * M) * onMag);
        sDull.next(clamp01(((p.magDull*0.01f + Lu*0.5f + Sl*0.6f) * M + F*w[2]*0.3f) * onMag)); sDrop.next(clamp01(p.magDropout*0.01f * M) * onMag);
        sGlow.next(clamp01((p.magGlue*0.01f + Sl*0.7f) * M) * onMag);
        const float lvDb = p.noiseLevel; float lv = lvDb <= -59.9f ? 0.f : dbToLin(lvDb); if (St > 0) lv = std::max(lv, dbToLin(-50.f + 28.f*St));
        sNoise.next(lv * 0.25f * M * std::max(0.f, 1.f + F*w[3]*0.7f) * onNoise);
        sSpc.next(clamp01((p.spcMix*0.01f + Gl*0.6f) * M) * onSpc);
        sSize.next(p.spcSize*0.01f); sDecay.next(clamp01(p.spcDecay*0.01f + Gl*0.3f)); sDamp.next(clamp01(p.spcDamp*0.01f + Gl*0.4f));
        space.control((int) p.spcType, sSize.v, sDecay.v, sDamp.v, p.spcPreDelay);

        c.wowRate = p.wobRate; c.flutRate = p.wobFlutterRate; c.stereo = p.wobStereo*0.01f; c.disType = (int) p.disType; c.bias = p.disBias*0.01f;
        c.driveShape = sDrive.v; c.bitsLev = std::pow(2.f, sBits.v - 1.f); c.jitter = sJit.v; c.dither = sDith.v; c.ratio = sRatio.v; c.digMode = (int) p.digMode;
        c.lpA = onePoleA(clampf(c.ratio*sr*0.35f, 500.f, 0.45f*sr), sr); if (c.ratio >= 0.999f) c.lpA = 1.f;
        c.noiseType = (int) p.noiseType; c.duckSrc = (int) p.noiseDuckSrc; c.density = p.noiseDensity*0.01f; c.width = p.noiseWidth*0.01f; c.follow = p.noiseFollow*0.01f;
        c.duck = p.noiseDuck*0.01f; c.duckThr = p.noiseDuckThresh; c.duckRelA = 1.f - std::exp(-1.f/(std::max(5.f, p.noiseDuckRelease)*0.001f*sr));
        const float g = sGlow.v; c.glueThr = -4.f - g*20.f; c.glueRatio = 1.f + g*3.f; c.glueMakeup = (-c.glueThr * (1.f - 1.f/c.glueRatio)) * 0.35f;
        c.dropRate = sDrop.v * 1.5f;
        // tone filters: noise tilt and distortion tilt
        const float nt = clampf(p.noiseTone*0.01f, -1.f, 1.f), dt = clampf(p.disTone*0.01f, -1.f, 1.f);
        // (coefficients are only redesigned when their inputs move: saves ~10 trig/pow designs per 32 samples)
        if (nt != lastNt) { lastNt = nt; for (int ch = 0; ch < 2; ++ch) { tone[ch][0].lowShelf(400.f, -nt*9.f, sr); tone[ch][1].highShelf(2500.f, nt*9.f, sr); } }
        if (dt != lastDt) { lastDt = dt; for (int ch = 0; ch < 2; ++ch) { toneD[ch][0].lowShelf(400.f, -dt*9.f, sr); toneD[ch][1].highShelf(2500.f, dt*9.f, sr); } }
        distToneActive = std::fabs(dt) > 0.003f;
        // magnetic filters
        if (sDull.v != lastDull) { lastDull = sDull.v; const float dullF = 0.46f*sr * std::pow(2500.f/(0.46f*sr), sDull.v); for (int ch = 0; ch < 2; ++ch) dull[ch].lowpass(dullF, 0.65f, sr); }
        if (sBump.v != lastBump) { lastBump = sBump.v; for (int ch = 0; ch < 2; ++ch) bump[ch].peak(62.f, 0.9f, sBump.v * 5.f, sr); }
        // ---- deck models ----
        {
            const bool cOn = p.casOn > .5f, vOn = p.vinOn > .5f;
            const float cDrive = sCasDrive.next(clamp01(p.casDrive*0.01f * M)), cAz = sCasAz.next(clamp01(p.casAzimuth*0.01f)), cWear = sCasWear.next(clamp01(p.casWear*0.01f * M)),
                        cPrint = sCasPrint.next(clamp01(p.casPrint*0.01f * M));
            const int form = clampi((int) (p.casFormula + 0.5f), 0, 2); const bool half = p.casSpeed > .5f;
            static const float fK[3] = { 1.7f, 1.25f, 0.85f }, fLp[3] = { 12500.f, 15000.f, 17500.f }, fBump[3] = { 2.2f, 1.2f, 0.6f }, fHiss[3] = { 1.f, 0.8f, 0.55f };
            const float bias = clampf(p.casBias*0.01f, 0.f, 1.f), under = clamp01((0.5f - bias)*2.f), over = clamp01((bias - 0.5f)*2.f);
            d.casG = (0.3f + cDrive*5.f*fK[form]) * (1.f - 0.35f*over); d.casA = under*0.35f*cDrive + under*0.05f;
            d.casNorm = 1.f / (d.casG * (1.f - std::tanh(d.casA)*std::tanh(d.casA)));
            float lp = fLp[form] * (1.f - 0.45f*over) * (1.f + 0.2f*under) * (half ? 0.55f : 1.f) * (1.f - 0.55f*cAz) * (1.f - 0.35f*cWear);
            lp = clampf(lp, 1500.f, 0.45f*sr);
            if (lp != lastCasLp) { lastCasLp = lp; for (int ch = 0; ch < 2; ++ch) casLp[ch].lowpass(lp, 0.7f, sr); }
            const float bdb = fBump[form] * (half ? 1.5f : 1.f);
            if (bdb != lastCasBump) { lastCasBump = bdb; for (int ch = 0; ch < 2; ++ch) casBumpF[ch].peak(90.f, 0.8f, bdb, sr); }
            d.casAzSamp = cAz * 0.0005f * sr;
            d.casPrintG = cPrint * 0.22f; d.casPrintDly = 0.36f * sr;
            const float h = clamp01(p.casHiss*0.01f * M);
            rHiss.set(h <= 0.f ? 0.f : dbToLin(-72.f + 30.f*h) * fHiss[form] * (half ? 1.6f : 1.f) * (1.f + cWear*0.6f), m);
            d.wear = cWear;
            rCasOn.set(cOn ? 1.f : 0.f, m);

            // vinyl cut
            const int vs = clampi((int) (p.vinSpeed + 0.5f), 0, 2);
            static const float vCap[3] = { 16500.f, 17000.f, 11000.f }, vRev[3] = { 0.5556f, 0.75f, 1.3f };
            const float vCut = sVinCut.next(clamp01(p.vinCut*0.01f * M)), vGr = sVinGroove.next(clamp01(p.vinGroove*0.01f * M)), vWe = sVinWear.next(clamp01(p.vinWear*0.01f * M));
            d.vinG = 0.3f + vCut*2.5f*(1.f + vWe + vGr*1.2f); d.vinA = vCut*0.12f;
            d.vinMakeup = 1.f + 0.3f*vCut;
            float vlp = vCap[vs] * std::pow(0.28f, vGr) * (1.f - 0.45f*vWe); vlp = clampf(vlp, 1500.f, 0.45f*sr);
            if (vlp != lastVinLp) { lastVinLp = vlp; for (int ch = 0; ch < 2; ++ch) vinLp[ch].lowpass(vlp, 0.6f, sr); }
            if (lastVinCut < -1.f) { for (int ch = 0; ch < 2; ++ch) { vinPre[ch].highShelf(2100.f, 12.f, sr); vinDe[ch].highShelf(2100.f, -12.f, sr); rumbleLp[ch].lowpass(32.f, 0.7f, sr); } lastVinCut = 0.f; }
            vinMonoA = p.vinMonoBass >= 20.f ? onePoleA(p.vinMonoBass, sr) : 0.f;
            rRumble.set(clamp01(p.vinRumble*0.01f * M) * 0.5f * (vs == 2 ? 1.6f : 1.f), m);
            d.warpRate = vRev[vs];
            rWarp.set(vOn ? clamp01(p.vinWarp*0.01f * M) * 1.2f : 0.f, m);
            rVinOn.set(vOn ? 1.f : 0.f, m);
            for (int ch = 0; ch < 2; ++ch) casWalkV[ch] = casWalk[ch].tick(0.7f, ctlRate);
        }
        if (first) { rIn.snap(sIn.v); rOut.snap(sOut.v); rMix.snap(sMix.v); rWow.snap(sWow.v); rFlut.snap(sFlut.v); rDrift.snap(sDrift.v); rDrive.snap(sDrive.v); rDisOn.snap(sDisOn.v);
                     rDigOn.snap(sDigOn.v); rNoise.snap(sNoise.v); rSpc.snap(sSpc.v);
                     for (Ramp* r : { &rCasOn, &rVinOn, &rHiss, &rRumble, &rWarp }) { r->snap(r->v + r->inc * (float) m); }
                     first = false; for (auto* sm : allSmooth) sm->a = sm->a0; }
        rIn.set(sIn.v, m); rOut.set(sOut.v, m); rMix.set(sMix.v, m); rWow.set(sWow.v, m); rFlut.set(sFlut.v, m); rDrift.set(sDrift.v, m); rDrive.set(sDrive.v, m);
        rDisOn.set(sDisOn.v, m); rDigOn.set(sDigOn.v, m); rNoise.set(sNoise.v, m); rSpc.set(sSpc.v, m);
        driftW[0] = walkDrift[0].tick(0.35f, ctlRate); driftW[1] = walkDrift[1].tick(0.35f, ctlRate);
        gustV[0] = gustWalk[0].tick(0.08f + 0.5f*c.density, ctlRate); gustV[1] = gustWalk[1].tick(0.08f + 0.5f*c.density, ctlRate);
        if (dropRng.uni() < c.dropRate * (float) m / sr) { dropEnv = 1.f; dropDepth = 0.35f + 0.5f*dropRng.uni(); }
    }
    // Per-channel distortion tilt filters (a single shared pair mixed L and R filter state).
    Biquad toneD[2][2]; bool distToneActive = false; float lastNt = -9.f, lastDt = -9.f, lastDull = -9.f, lastBump = -9.f; float driftW[2] = {}, gustV[2] = {}, casWalkV[2] = {};

    float shape(float x, int type, float gain, float bias) const
    {
        const float b = bias*0.6f; float y;
        switch (type)
        {
        case 1: { const float bb = b + 0.25f; y = std::tanh(gain*x + bb) - std::tanh(bb); break; }
        case 2: { const float v = gain*x + b; const float a = std::fabs(v); y = (v / std::cbrt(1.f + a*a*a)) - (b / std::cbrt(1.f + std::fabs(b)*std::fabs(b)*std::fabs(b))); break; }
        case 3: { const float gg = 1.f + (gain - 1.f)*0.25f; y = std::sin(gg*x*1.2f + b) - std::sin(b); break; }
        default: y = std::tanh(gain*x + b) - std::tanh(b); break;
        }
        return y;
    }

    void render(float* L, float* R, const float* kL, const float* kR, int m, const EngineParams& p)
    {
        const float gainDrive = 1.f + c.driveShape*c.driveShape*62.f;     // up to ~36 dB
        const float comp = std::pow(gainDrive, -0.55f);
        const int type = c.disType;
        const float stereoOff = c.stereo * 1.4f;
        float* ch[2] = { L, R };
        for (int i = 0; i < m; ++i)
        {
            const float gIn = rIn.next(), gOut = rOut.next(), mixv = rMix.next(), wowA = rWow.next(), flA = rFlut.next(), drA = rDrift.next(), driveA = rDrive.next(),
                        disOn = rDisOn.next(), digOn = rDigOn.next(), nGain = rNoise.next(), spcMixv = rSpc.next(),
                        casOnR = rCasOn.next(), vinOnR = rVinOn.next(), hissA = rHiss.next(), rumbleA = rRumble.next(), warpA = rWarp.next();
            (void) driveA;
            const float in[2] = { L[i]*gIn, R[i]*gIn };
            peakIn = std::max(peakIn, std::max(std::fabs(L[i]), std::fabs(R[i])));
            // key / follow envelopes
            const float kl = (c.duckSrc == 1 && kL) ? kL[i] : in[0], kr = (c.duckSrc == 1 && kR) ? kR[i] : in[1];
            const float ka = std::max(std::fabs(kl), std::fabs(kr)); keyEnv = std::max(ka, keyEnv*keyDecay);
            float duckT = 1.f; if (c.duck > 0.f) duckT = 1.f - c.duck*clamp01((linToDb(keyEnv) - c.duckThr)/6.f);
            duckG += (duckT < duckG ? durAtt : c.duckRelA) * (duckT - duckG);
            const float fa = std::max(std::fabs(in[0]), std::fabs(in[1])); folEnv += (fa > folEnv ? folAtt : folRel)*(fa - folEnv);
            const float folLvl = clamp01((linToDb(folEnv) + 54.f)/48.f);
            const float follow = (1.f - c.follow) + c.follow*folLvl;
            // wobble modulators
            wowPh += kTwoPi*c.wowRate*(1.f + 0.25f*driftW[0])/sr; if (wowPh > kTwoPi) wowPh -= kTwoPi;
            flutPh += kTwoPi*c.flutRate*(1.f + 0.1f*driftW[1])/sr; if (flutPh > kTwoPi) flutPh -= kTwoPi;
            warpPh += kTwoPi*d.warpRate/sr; if (warpPh > kTwoPi) warpPh -= kTwoPi;
            const float warpMs = warpA * (std::sin(warpPh) + 0.25f*std::sin(2.f*warpPh + 1.f)) * 0.8f;
            float x[2];
            for (int k = 0; k < 2; ++k)
            {
                dryD[k].push(in[k]); wob[k].push(in[k]);
                const float off = k ? stereoOff : 0.f;
                const float wow = (std::sin(wowPh + off) + 0.35f*std::sin(2.37f*wowPh + 1.1f + off)) * (1.f/1.35f);
                const float fl = std::sin(flutPh + off*1.7f) * 0.7f + std::sin(2.9f*flutPh + off) * 0.3f;
                const float dMs = wowA*2.6f*wow + flA*0.45f*fl + drA*1.3f*(k ? driftW[1] : driftW[0]) + warpMs;
                const float d = (float) wobCenter + dMs*0.001f*sr;
                x[k] = wob[k].read(d + 1.f);
                if (k == 0) wobVal = clamp01(0.5f + dMs*0.1f);
                // distortion (oversampled), crossfaded by module-on state inside the oversampled domain
                osDelay[k].push(x[k]); const float byp = osDelay[k].read((float) kOsLatency + 1.f);
                if (disOn > 0.0005f) { const float ov = os.process(k, x[k], [&](float v) { return shape(v, type, gainDrive, c.bias*c.driveShape)*comp; }); x[k] = byp + disOn*(ov - byp); }
                else x[k] = byp;
                { const float y = x[k] - dcX[k] + dcR*dcY[k]; dcX[k] = x[k]; dcY[k] = y; x[k] = y; }
                if (distToneActive) x[k] = toneD[k][1].process(toneD[k][0].process(x[k]));
                // digital
                {
                    digPh[k] += c.ratio * (1.f + c.jitter*0.8f*digRng[k].bi());
                    if (digPh[k] >= 1.f) { digPh[k] -= 1.f; if (digPh[k] >= 1.f) digPh[k] = 0.f; digHeld[k] = x[k]; }
                    float y = digHeld[k];
                    if (c.digMode == 1) { digLp[k] += c.lpA*(y - digLp[k]); y = digLp[k]; }
                    if (c.bitsLev < 32000.f || c.dither > 0.f) { const float dn = c.dither*(digRng[k].uni() - digRng[k].uni()); y = std::floor(y*c.bitsLev + 0.5f + dn)/c.bitsLev; }
                    x[k] = x[k] + digOn*(y - x[k]);
                }
                // magnetic: sat, bump, dull, dropouts
                { const float kk = 1.f + sSat.v*4.f; x[k] = lerpf(x[k], std::tanh(x[k]*kk)/kk, clamp01(sSat.v*8.f)); x[k] = bump[k].process(x[k]); x[k] = dull[k].process(x[k]);
                  if (dropEnv > 0.001f) { dropLp[k] += 0.05f*(x[k] - dropLp[k]); const float e = dropEnv; x[k] = (x[k]*(1.f - e*0.6f) + dropLp[k]*e*0.6f) * (1.f - dropDepth*e); } else dropLp[k] = x[k]; }
            }
            dropEnv *= dropDecay;
            // vinyl cut: mono bass, RIAA-style pre-emphasis into a cutter overload, de-emphasis, groove loss, rumble
            if (vinOnR > 0.0005f)
            {
                if (vinMonoA > 0.f)
                {
                    for (int k = 0; k < 2; ++k) vinLow[k] += vinMonoA*(x[k] - vinLow[k]);
                    const float lm = 0.5f*(vinLow[0] + vinLow[1]); x[0] += vinOnR*(lm - vinLow[0]); x[1] += vinOnR*(lm - vinLow[1]);
                }
                rumbleCommon = rumbleRng.bi();
                for (int k = 0; k < 2; ++k)
                {
                    float v = vinPre[k].process(x[k]);
                    const float tA = std::tanh(d.vinA); v = (std::tanh(d.vinG*v + d.vinA) - tA) / (d.vinG*(1.f - tA*tA)) * d.vinMakeup;
                    v = vinDe[k].process(v); v = vinLp[k].process(v);
                    v += rumbleLp[k].process(0.7f*rumbleCommon + 0.3f*rumbleRng.bi()) * rumbleA;
                    x[k] += vinOnR*(v - x[k]);
                }
            }
            // cassette deck: azimuth skew, tape formulation saturation, head bump, HF loss, oxide wear, print-through, hiss
            {
                for (int k = 0; k < 2; ++k)
                {
                    casAz[k].push(x[k]); casPrintD[k].push(x[k]);
                    if (casOnR > 0.0005f)
                    {
                        float v = casAz[k].read(2.f + (k ? d.casAzSamp : 0.f));
                        const float tA = std::tanh(d.casA); v = (std::tanh(d.casG*v + d.casA) - tA) * d.casNorm;
                        v = casLp[k].process(casBumpF[k].process(v));
                        if (d.wear > 0.f) { casWearLp[k] += 0.15f*(v - casWearLp[k]); const float wk = std::max(0.f, 0.5f + 0.5f*casWalkV[k]); v = lerpf(v, casWearLp[k], clamp01(d.wear*wk)) * (1.f - d.wear*0.25f*wk); }
                        casPrintLp[k] += 0.12f*(casPrintD[k].read(d.casPrintDly) - casPrintLp[k]); v += casPrintLp[k]*d.casPrintG;
                        const float hz = casRng[k].bi(); v += (hz - casHissPrev[k]) * hissA; casHissPrev[k] = hz;
                        x[k] += casOnR*(v - x[k]);
                    }
                }
            }
            // glue (linked)
            { const float sq = 0.5f*(x[0]*x[0] + x[1]*x[1]); glueRms += rmsA*(sq - glueRms);
              const float over = 10.f*std::log10(glueRms + 1e-12f) - c.glueThr, R1 = 1.f - 1.f/c.glueRatio; float gr = 0.f;
              if (over > 4.f) gr = over*R1; else if (over > -4.f) gr = R1*(over + 4.f)*(over + 4.f)/16.f;
              glueGr += (gr > glueGr ? gAtt : gRel)*(gr - glueGr);
              const float gg = dbToLin(c.glueMakeup - glueGr); x[0] *= gg; x[1] *= gg; }
            // space (send style)
            float sl, sr_; space.process(x[0], x[1], sl, sr_); x[0] += sl*spcMixv*0.8f; x[1] += sr_*spcMixv*0.8f;
            // noise bed
            { const float n0 = noise[0].gen(c.noiseType, c.density, gustV[0]), n1 = noise[1].gen(c.noiseType, c.density, gustV[1]);
              const float tg = noiseTypeGain(c.noiseType) * nGain * duckG * follow;
              float nl = tone[0][1].process(tone[0][0].process(n0)), nr = tone[1][1].process(tone[1][0].process(n1));
              const float mid = 0.5f*(nl + nr)*1.41421356f; nl = mid*(1.f - c.width) + nl*c.width; nr = mid*(1.f - c.width) + nr*c.width;
              x[0] += nl*tg; x[1] += nr*tg; noiseAct = clamp01((linToDb(nGain*4.f*duckG*follow) + 60.f)/60.f); }
            for (int k = 0; k < 2; ++k)
            {
                const float dry = dryD[k].read((float) latency + 1.f);
                const float o = (dry*(1.f - mixv) + x[k]*mixv) * gOut;
                ch[k][i] = o; peakOut = std::max(peakOut, std::fabs(o));
            }
        }
        (void) p;
    }
};
} // namespace rb::dsp
