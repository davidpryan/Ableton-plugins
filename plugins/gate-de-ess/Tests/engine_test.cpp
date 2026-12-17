// JUCE-free tests for the Gate and De-ess engine. Exit code 0 = all passed.
#include "GateEngine.h"
#include "FactoryPresets.h"
#include <cstdio>
#include <cstdlib>
#include <vector>

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL: %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const double SR = 48000.0;
using Buf = std::vector<float>;

static float frand (unsigned& s) { s = s * 1664525u + 1013904223u; return (float) ((s >> 8) & 0xffff) / 32768.f - 1.f; }
static Buf noise (int n, float amp, unsigned seed = 1)
{
    Buf v ((size_t) n); unsigned s = seed;
    for (auto& x : v) x = amp * (frand (s) + frand (s)) * 0.5f * 1.7f;
    return v;
}
static Buf sine (int n, float f, float amp)
{
    Buf v ((size_t) n);
    for (int i = 0; i < n; ++i) v[(size_t) i] = amp * (float) std::sin (2.0 * 3.14159265358979 * f * i / SR);
    return v;
}
static void addTo (Buf& a, const Buf& b) { for (size_t i = 0; i < a.size(); ++i) a[i] += b[i]; }
static float rms (const Buf& v, int a, int b)
{
    double s = 0; b = std::min (b, (int) v.size());
    for (int i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i];
    return (float) std::sqrt (s / std::max (1, b - a));
}
static float db (float x) { return 20.f * std::log10 (std::max (x, 1e-9f)); }
static bool finite (const Buf& v) { for (float x : v) if (! std::isfinite (x) || std::fabs (x) > 16.f) return false; return true; }

// runs the engine in 256-sample blocks over a stereo (identical channels) signal; returns left
static Buf run (gd::Engine& e, const gd::Params& p, const Buf& in)
{
    Buf L = in, R = in;
    L.insert (L.end(), (size_t) gd::LATENCY, 0.f); R = L;   // flush the fixed latency
    for (size_t i = 0; i < L.size(); i += 256)
    {
        const int n = (int) std::min<size_t> (256, L.size() - i);
        e.process (L.data() + i, R.data() + i, n, true, p);
    }
    L.erase (L.begin(), L.begin() + gd::LATENCY);   // latency-compensated output, same length as the input
    return L;
}

static void testBypassIsDelayedIdentity()
{
    gd::Engine e; e.prepare (SR);
    gd::Params p;   // everything off
    Buf in = noise (20000, 0.3f, 7); addTo (in, sine (20000, 440.f, 0.3f));
    Buf out = run (e, p, in);
    float worst = 0.f;
    for (int i = 0; i < 20000; ++i) worst = std::max (worst, std::fabs (out[(size_t) i] - in[(size_t) i]));
    CHECK (worst < 2e-4f, "bypass must be a pure delay of LATENCY samples, worst error %g", worst);
}

static void testDenoiseAdaptive()
{
    gd::Engine e; e.prepare (SR);
    gd::Params p; p.dn.enabled = true; p.dn.amountDb = 18.f; p.dn.sens = 0.6f; p.dn.useLearned = false;
    Buf in = noise (SR * 4, 0.02f, 3);
    Buf tone = sine (SR * 4, 1000.f, 0.0f); for (size_t i = (size_t) (SR * 2); i < tone.size(); ++i) tone[i] = 0.2f * (float) std::sin (2.0 * 3.14159265358979 * 1000.0 * (double) i / SR);
    addTo (in, tone);
    Buf out = run (e, p, in);
    const int a = (int) (SR * 1.5), b = (int) (SR * 1.9);
    const float redNoise = db (rms (in, a, b)) - db (rms (out, a, b));
    CHECK (redNoise > 8.f, "adaptive denoise should cut stationary noise by >8 dB, got %.1f", redNoise);
    const int c = (int) (SR * 3), d = (int) (SR * 3.5);
    const float tIn = db (rms (in, c, d)), tOut = db (rms (out, c, d));
    CHECK (std::fabs (tIn - tOut) < 2.5f, "tone must survive: in %.1f dB out %.1f dB", tIn, tOut);
    CHECK (finite (out), "non-finite");
}

static void testDenoiseLearned()
{
    gd::Engine e; e.prepare (SR);
    gd::Params p; p.dn.enabled = true; p.dn.amountDb = 20.f; p.dn.sens = 0.6f; p.dn.useLearned = true;
    Buf nz = noise (SR * 2, 0.03f, 11);
    p.dn.learn = true; run (e, p, nz);
    p.dn.learn = false;
    CHECK (e.dn.hasProfile(), "profile should exist after learning");
    Buf in = noise (SR * 2, 0.03f, 99);
    Buf out = run (e, p, in);
    const int a = (int) (SR * 1.0), b = (int) (SR * 1.8);
    const float red = db (rms (in, a, b)) - db (rms (out, a, b));
    CHECK (red > 8.f, "learned denoise should cut the learned noise by >8 dB, got %.1f", red);

    // profile round trip
    std::vector<float> prof ((size_t) gd::BINS * 2); e.dn.getProfile (prof.data());
    gd::Engine e2; e2.prepare (SR); e2.dn.setProfile (prof.data());
    Buf out2 = run (e2, p, in);
    const float red2 = db (rms (in, a, b)) - db (rms (out2, a, b));
    CHECK (red2 > 8.f, "restored profile should work too, got %.1f", red2);

    // learned selected but no profile: pass-through
    gd::Engine e3; e3.prepare (SR);
    Buf out3 = run (e3, p, in);
    CHECK (std::fabs (db (rms (in, a, b)) - db (rms (out3, a, b))) < 0.5f, "no profile must not change the signal");
}

static Buf burstSignal (int n, float burstAmp, float noiseAmp)
{   // 0.5 s noise floor, 0.5 s 220 Hz burst, repeating
    Buf v = noise (n, noiseAmp, 5);
    for (int i = 0; i < n; ++i) if ((i / (int) (SR * 0.5)) % 2 == 1) v[(size_t) i] += burstAmp * (float) std::sin (2.0 * 3.14159265358979 * 220.0 * i / SR);
    return v;
}

static void testGate()
{
    gd::Engine e; e.prepare (SR);
    gd::Params p; p.gate.enabled = true; p.gate.threshold = -40.f; p.gate.range = 50.f; p.gate.attackMs = 0.3f; p.gate.holdMs = 40.f; p.gate.releaseMs = 80.f;
    Buf in = burstSignal ((int) (SR * 3), 0.5f, 0.003f);
    Buf out = run (e, p, in);
    const float closed = db (rms (out, (int) (SR * 1.2), (int) (SR * 1.45)));
    const float burstIn = db (rms (in, (int) (SR * 1.7), (int) (SR * 1.9))), burstOut = db (rms (out, (int) (SR * 1.7), (int) (SR * 1.9)));
    const float floorIn = db (rms (in, (int) (SR * 1.2), (int) (SR * 1.45)));
    CHECK (closed < floorIn - 35.f, "closed gate should attenuate floor: %.1f vs %.1f", closed, floorIn);
    CHECK (std::fabs (burstIn - burstOut) < 0.5f, "open gate must pass signal: %.2f vs %.2f", burstIn, burstOut);
    CHECK (finite (out), "non-finite");
}

static void testGateHold()
{
    gd::Engine e; e.prepare (SR);
    gd::Params p; p.gate.enabled = true; p.gate.threshold = -30.f; p.gate.range = 60.f; p.gate.attackMs = 0.1f; p.gate.holdMs = 200.f; p.gate.releaseMs = 20.f;
    Buf in (SR * 1, 0.f);
    auto s = sine ((int) (SR * 0.1), 300.f, 0.5f);
    for (size_t i = 0; i < s.size(); ++i) in[(size_t) (SR * 0.2) + i] = s[i];
    Buf out = run (e, p, in);
    // a quiet tone right after the burst passes while the gate is held, and is cut once the hold has run out
    (void) in; (void) out;
    Buf in2 (SR * 1, 0.f);
    for (size_t i = 0; i < s.size(); ++i) in2[(size_t) (SR * 0.2) + i] = s[i];
    auto quiet = sine ((int) (SR * 0.6), 300.f, 0.003f);
    for (size_t i = 0; i < quiet.size(); ++i) in2[(size_t) (SR * 0.3) + i] += quiet[i];
    gd::Engine e2; e2.prepare (SR);
    Buf out2 = run (e2, p, in2);
    const float held = db (rms (out2, (int) (SR * 0.34), (int) (SR * 0.46))), after = db (rms (out2, (int) (SR * 0.65), (int) (SR * 0.85)));
    CHECK (held > db (0.003f * 0.7071f) - 3.f, "tone inside the hold window should pass: %.1f", held);
    CHECK (after < held - 30.f, "tone after the hold should be gated: %.1f vs %.1f", after, held);
}

static void testGateHysteresis()
{
    gd::Engine e; e.prepare (SR);
    gd::Params p; p.gate.enabled = true; p.gate.threshold = -30.f; p.gate.hysteresis = 8.f; p.gate.range = 60.f; p.gate.holdMs = 0.f; p.gate.releaseMs = 10.f;
    // loud burst opens it, then a signal 4 dB under the threshold (inside the hysteresis band) must stay open
    Buf in (SR * 1, 0.f);
    auto loud = sine ((int) (SR * 0.1), 300.f, 0.5f);
    for (size_t i = 0; i < loud.size(); ++i) in[(size_t) (SR * 0.1) + i] = loud[i];
    auto mid = sine ((int) (SR * 0.5), 300.f, std::pow (10.f, -34.f / 20.f));
    for (size_t i = 0; i < mid.size(); ++i) in[(size_t) (SR * 0.2) + i] = mid[i];
    Buf out = run (e, p, in);
    const float g = db (rms (out, (int) (SR * 0.4), (int) (SR * 0.7))) - db (rms (in, (int) (SR * 0.4), (int) (SR * 0.7)));
    CHECK (g > -1.f, "hysteresis should keep the gate open, gain %.1f dB", g);
    gd::Engine e2; e2.prepare (SR); p.gate.hysteresis = 0.f;
    Buf out2 = run (e2, p, in);
    const float g2 = db (rms (out2, (int) (SR * 0.4), (int) (SR * 0.7))) - db (rms (in, (int) (SR * 0.4), (int) (SR * 0.7)));
    CHECK (g2 < -20.f, "without hysteresis it should close, gain %.1f dB", g2);
}

static void testExpander()
{
    gd::Engine e; e.prepare (SR);
    gd::Params p; p.gate.enabled = true; p.gate.expander = true; p.gate.threshold = -20.f; p.gate.ratio = 2.f; p.gate.range = 60.f; p.gate.holdMs = 0.f; p.gate.releaseMs = 30.f; p.gate.attackMs = 0.2f;
    Buf in = sine ((int) (SR * 1), 300.f, std::pow (10.f, -30.f / 20.f));   // 10 dB under threshold: expect ~ -10 dB of extra reduction at 2:1
    Buf out = run (e, p, in);
    const float g = db (rms (out, (int) (SR * 0.5), (int) (SR * 0.9))) - db (rms (in, (int) (SR * 0.5), (int) (SR * 0.9)));
    CHECK (g < -7.f && g > -14.f, "2:1 expander 10 dB below threshold should give about -10 dB, got %.1f", g);
    Buf loud = sine ((int) (SR * 1), 300.f, 0.5f);
    gd::Engine e2; e2.prepare (SR);
    Buf out2 = run (e2, p, loud);
    CHECK (std::fabs (db (rms (out2, 20000, 40000)) - db (rms (loud, 20000, 40000))) < 0.2f, "expander must not touch signal above threshold");
}

static void testDeEss()
{
    // 220 Hz voice-like tone plus a 6.5 kHz sibilant burst in the middle
    const int n = (int) (SR * 1);
    Buf voice = sine (n, 220.f, 0.2f), sib (n, 0.f);
    auto s = sine ((int) (SR * 0.3), 6500.f, 0.3f);
    for (size_t i = 0; i < s.size(); ++i) sib[(size_t) (SR * 0.4) + i] = s[i];
    Buf in = voice; addTo (in, sib);

    gd::Engine e; e.prepare (SR);
    gd::Params p; p.ds.enabled = true; p.ds.threshold = -30.f; p.ds.range = 12.f; p.ds.freq = 6500.f; p.ds.width = 1.5f; p.ds.wideband = false;
    Buf out = run (e, p, in);
    // measure the 6.5 kHz content by differencing against the voice
    Buf sibOut ((size_t) n); for (int i = 0; i < n; ++i) sibOut[(size_t) i] = out[(size_t) i] - voice[(size_t) i];
    const float red = db (rms (sib, (int) (SR * 0.5), (int) (SR * 0.65))) - db (rms (sibOut, (int) (SR * 0.5), (int) (SR * 0.65)));
    CHECK (red > 6.f, "split-band de-ess should reduce the sibilant by >6 dB, got %.1f", red);
    const float lowIn = db (rms (voice, (int) (SR * 0.1), (int) (SR * 0.3))), lowOut = db (rms (out, (int) (SR * 0.1), (int) (SR * 0.3)));
    CHECK (std::fabs (lowIn - lowOut) < 0.3f, "voice outside the sibilant must be untouched: %.2f vs %.2f", lowIn, lowOut);
    const float lowDuring = db (rms (voice, (int) (SR * 0.5), (int) (SR * 0.65))), lowDuringOut = db (rms (out, (int) (SR * 0.5), (int) (SR * 0.65)));
    (void) lowDuring; (void) lowDuringOut;

    // wideband mode pulls the whole signal down
    gd::Engine e2; e2.prepare (SR); p.ds.wideband = true;
    Buf out2 = run (e2, p, in);
    const float wide = db (rms (in, (int) (SR * 0.5), (int) (SR * 0.65))) - db (rms (out2, (int) (SR * 0.5), (int) (SR * 0.65)));
    CHECK (wide > 3.f, "wideband de-ess should reduce level during the ess, got %.1f", wide);

    // below threshold: untouched
    gd::Engine e3; e3.prepare (SR); p.ds.wideband = false; p.ds.threshold = 0.f;
    Buf out3 = run (e3, p, in);
    float worst = 0.f; for (int i = 0; i < n; ++i) worst = std::max (worst, std::fabs (out3[(size_t) i] - in[(size_t) i]));
    CHECK (worst < 1e-3f, "under threshold the de-esser must be transparent, worst %g", worst);

    // listen outputs the detector band
    gd::Engine e4; e4.prepare (SR); p.ds.listen = true;
    Buf out4 = run (e4, p, in);
    CHECK (rms (out4, (int) (SR * 0.1), (int) (SR * 0.3)) < 0.02f, "listen should drop the low voice");
    CHECK (rms (out4, (int) (SR * 0.5), (int) (SR * 0.65)) > 0.15f, "listen should keep the ess band");
}

static void testDeBreath()
{
    // voiced: 150 Hz + harmonics at -26 dB level; breath: highpassed noise at -42 dB
    const int n = (int) (SR * 2);
    Buf in (n, 0.f);
    for (int i = 0; i < n / 2; ++i)
        for (int h = 1; h <= 8; ++h) in[(size_t) i] += 0.06f / (float) h * (float) std::sin (2.0 * 3.14159265358979 * 150.0 * h * i / SR);
    Buf br = noise (n, 0.02f, 21);
    gd::Biquad hp; hp.set (gd::Biquad::HP, 2500.0, 0.7071, SR);
    for (int i = n / 2; i < n; ++i) in[(size_t) i] = hp.process (br[(size_t) i]) * 1.2f;
    gd::Engine e; e.prepare (SR);
    gd::Params p; p.db.enabled = true; p.db.amountDb = 12.f; p.db.threshold = -34.f;
    Buf out = run (e, p, in);
    const float voiced = db (rms (out, (int) (SR * 0.3), (int) (SR * 0.9))) - db (rms (in, (int) (SR * 0.3), (int) (SR * 0.9)));
    const float breath = db (rms (out, (int) (SR * 1.3), (int) (SR * 1.9))) - db (rms (in, (int) (SR * 1.3), (int) (SR * 1.9)));
    CHECK (std::fabs (voiced) < 0.3f, "voiced signal must not be reduced, got %.2f dB", voiced);
    CHECK (breath < -6.f, "breath should be reduced by >6 dB, got %.2f dB", breath);
}

static void testSafetyAndPresets()
{
    gd::Engine e; e.prepare (SR);
    gd::Params p;
    p.dn.enabled = p.gate.enabled = p.db.enabled = p.ds.enabled = true;
    p.dn.amountDb = 30.f; p.dn.sens = 1.f; p.dn.smooth = 0.f; p.gate.ratio = 20.f; p.gate.attackMs = 0.05f; p.gate.releaseMs = 5.f;
    p.ds.threshold = -60.f; p.ds.range = 24.f; p.ds.freq = 12000.f; p.ds.width = 4.f; p.db.amountDb = 18.f; p.outputDb = 12.f;
    Buf in = noise (SR * 3, 1.0f, 17);
    for (size_t i = 100; i < 3000; ++i) in[i] = 4.f;   // hot step
    Buf out = run (e, p, in);
    CHECK (finite (out), "extreme settings must stay finite");
    // mono path
    Buf L = noise (4096, 0.2f, 2);
    for (size_t i = 0; i < L.size(); i += 256) e.process (L.data() + i, nullptr, 256, false, p);
    CHECK (finite (L), "mono path must stay finite");

    const auto& presets = gd::getFactoryPresets();
    CHECK (presets.size() >= 25, "expected at least 25 presets, got %d", (int) presets.size());
    for (const auto& pr : presets)
    {
        CHECK (pr.dnAmount >= 0 && pr.dnAmount <= 30 && pr.gtThresh >= -80 && pr.gtThresh <= 0 && pr.gtRange >= 0 && pr.gtRange <= 80, "preset %s out of range", pr.name);
        CHECK (pr.gtAttack >= 0.05f && pr.gtAttack <= 50.f && pr.gtHold >= 0 && pr.gtHold <= 500 && pr.gtRelease >= 5 && pr.gtRelease <= 2000, "preset %s gate times", pr.name);
        CHECK (pr.dsFreq >= 2000 && pr.dsFreq <= 12000 && pr.dsThresh >= -60 && pr.dsThresh <= 0 && pr.dsRange >= 0 && pr.dsRange <= 24, "preset %s de-ess", pr.name);
        CHECK (pr.dbAmount >= 0 && pr.dbAmount <= 18 && pr.dbThresh >= -60 && pr.dbThresh <= -20, "preset %s de-breath", pr.name);
        CHECK (pr.output >= -24 && pr.output <= 12, "preset %s output", pr.name);
    }
}

int main()
{
    testBypassIsDelayedIdentity();
    testDenoiseAdaptive();
    testDenoiseLearned();
    testGate();
    testGateHold();
    testGateHysteresis();
    testExpander();
    testDeEss();
    testDeBreath();
    testSafetyAndPresets();
    if (failures == 0) std::printf("All engine tests passed\n");
    return failures == 0 ? 0 : 1;
}
