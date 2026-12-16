// Engine tests for Room Upright. Plain C++, returns non-zero on failure.
#include <chrono>
#include <memory>
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>
#include "Engine/KeysEngine.h"
#include "Presets.h"

using namespace ru;
static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static EngineParams paramsWith(std::initializer_list<std::pair<int, float>> overrides)
{
    auto v = defaultValues();
    for (auto& o : overrides) v[(size_t) o.first] = o.second;
    return EngineParams::fromValues(v.data());
}

struct Render { std::vector<float> l, r; };

static void run(KeysEngine& e, Render& out, size_t frames, int block = 256)
{
    const size_t start = out.l.size();
    out.l.resize(start + frames); out.r.resize(start + frames);
    for (size_t i = 0; i < frames; i += (size_t) block)
    {
        const int n = (int) std::min<size_t>((size_t) block, frames - i);
        e.process(out.l.data() + start + i, out.r.data() + start + i, n);
    }
}

static double rms(const std::vector<float>& x, size_t a, size_t n)
{
    double s = 0; n = std::min(n, x.size() - std::min(a, x.size()));
    for (size_t i = a; i < a + n; ++i) s += (double) x[i] * x[i];
    return n ? std::sqrt(s / (double) n) : 0;
}
static float peak(const Render& r)
{
    float p = 0;
    for (size_t i = 0; i < r.l.size(); ++i) p = std::max(p, std::max(std::abs(r.l[i]), std::abs(r.r[i])));
    return p;
}
static bool finite(const Render& r)
{
    for (size_t i = 0; i < r.l.size(); ++i) if (!std::isfinite(r.l[i]) || !std::isfinite(r.r[i])) return false;
    return true;
}
// fundamental estimate by normalised autocorrelation in [fmin, fmax]
static double pitchOf(const std::vector<float>& x, size_t a, size_t n, double fs, double fmin, double fmax)
{
    const int lagMin = (int) (fs / fmax), lagMax = (int) (fs / fmin);
    double best = -1; int bestLag = lagMin;
    std::vector<double> c((size_t) lagMax + 2, 0.0);
    for (int lag = lagMin; lag <= lagMax + 1; ++lag)
    {
        double s = 0, e1 = 0, e2 = 0;
        for (size_t i = a; i < a + n; ++i) { s += (double) x[i] * x[i + (size_t) lag]; e1 += (double) x[i] * x[i]; e2 += (double) x[i + (size_t) lag] * x[i + (size_t) lag]; }
        c[(size_t) lag] = s / std::sqrt(e1 * e2 + 1e-20);
    }
    // first strong peak (avoids picking an octave below)
    double gmax = 0; for (int lag = lagMin; lag <= lagMax; ++lag) gmax = std::max(gmax, c[(size_t) lag]);
    for (int lag = lagMin + 1; lag <= lagMax; ++lag)
        if (c[(size_t) lag] > 0.9 * gmax && c[(size_t) lag] >= c[(size_t) lag - 1] && c[(size_t) lag] >= c[(size_t) lag + 1]) { bestLag = lag; best = c[(size_t) lag]; break; }
    if (best < 0) return 0;
    // parabolic refinement
    const double y0 = c[(size_t) bestLag - 1], y1 = c[(size_t) bestLag], y2 = c[(size_t) bestLag + 1];
    const double d = 0.5 * (y0 - y2) / (y0 - 2 * y1 + y2 + 1e-20);
    return fs / ((double) bestLag + d);
}
static double centroid(const std::vector<float>& x, size_t a, size_t n, double fs)
{
    // crude spectral centroid via zero-crossing rate of the first difference
    double num = 0, den = 0;
    for (size_t i = a + 1; i < a + n; ++i) { const double d = x[i] - x[i - 1]; num += d * d; den += (double) x[i] * x[i]; }
    return std::sqrt(num / (den + 1e-20)) * fs / (2 * kPi);
}

static void testEveryModelSounds()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (int m = 0; m < M_Samples; ++m)
        {
            KeysEngine e; e.prepare(fs, 512);
            e.setParams(paramsWith({ { P_MODEL, (float) m }, { P_MIC, 0 } }));
            Render out;
            for (int note : { 21, 36, 48, 60, 72, 84, 96, 108 })
            {
                e.noteOn(note, 0.8f);
                run(e, out, (size_t) (0.15 * fs));
                e.noteOff(note);
            }
            run(e, out, (size_t) (0.5 * fs));
            CHECK(finite(out), "model %d fs %.0f: non-finite output", m, fs);
            const float p = peak(out);
            CHECK(p > 0.02f && p < 1.0f, "model %d fs %.0f: peak %.4f out of range", m, fs, p);
        }
}

static void testPitch()
{
    const double fs = 48000;
    for (int m : { M_Upright, M_Felt, M_Tine, M_Reed, M_Clavi })
        for (int note : { 45, 57, 69, 76 })
        {
            KeysEngine e; e.prepare(fs, 512);
            e.setParams(paramsWith({ { P_MODEL, (float) m }, { P_MIC, 0 }, { P_STRETCH, 0 }, { P_DETUNE, 0 }, { P_MECHANICS, 0 }, { P_RESONANCE, 0 } }));
            Render out;
            e.noteOn(note, 0.6f);
            run(e, out, (size_t) (0.6 * fs));
            const double expect = 440.0 * std::pow(2.0, (note - 69) / 12.0);
            const double f = pitchOf(out.l, (size_t) (0.2 * fs), 4096, fs, expect * 0.7, expect * 1.4);
            const double cents = 1200.0 * std::log2(f / expect);
            CHECK(std::abs(cents) < 8.0, "model %d note %d: pitch %.2f Hz, expected %.2f (%.1f cents)", m, note, f, expect, cents);
        }
}

static void testTuneAndStretch()
{
    const double fs = 48000;
    KeysEngine e; e.prepare(fs, 512);
    e.setParams(paramsWith({ { P_TUNE, 50 }, { P_STRETCH, 0 } }));
    const double f = e.noteFrequency(69);
    CHECK(std::abs(1200 * std::log2(f / 440.0) - 50) < 0.1, "tune: %.3f", f);
    e.setParams(paramsWith({ { P_STRETCH, 100 } }));
    CHECK(e.noteFrequency(108) > 440.0 * std::pow(2.0, 39 / 12.0) * 1.005, "stretch should raise the top");
    CHECK(e.noteFrequency(21) < 27.5 * 0.995, "stretch should lower the bottom");
    CHECK(std::abs(e.noteFrequency(60) - 261.6256) < 0.01, "stretch must leave middle C");
}

static void testVelocity()
{
    const double fs = 48000;
    for (int m : { M_Upright, M_Felt, M_Tine, M_Reed, M_Clavi })
    {
        double prevRms = 0, prevBright = 0;
        for (float v : { 0.2f, 0.5f, 0.95f })
        {
            KeysEngine e; e.prepare(fs, 512);
            e.setParams(paramsWith({ { P_MODEL, (float) m }, { P_MIC, 0 }, { P_MECHANICS, 0 } }));
            Render out;
            e.noteOn(60, v);
            run(e, out, (size_t) (0.3 * fs));
            const double r = rms(out.l, 0, (size_t) (0.25 * fs));
            const double b = centroid(out.l, 0, (size_t) (0.1 * fs), fs);
            CHECK(r > prevRms * 1.2, "model %d: louder velocity should be louder (%.5f vs %.5f)", m, r, prevRms);
            if (m != M_Clavi) CHECK(b >= prevBright * 0.98, "model %d: harder should be brighter (%.0f vs %.0f)", m, b, prevBright);
            prevRms = r; prevBright = b;
        }
    }
}

static void testFeltDarker()
{
    const double fs = 48000;
    double c[2];
    for (int i = 0; i < 2; ++i)
    {
        KeysEngine e; e.prepare(fs, 512);
        e.setParams(paramsWith({ { P_FELT, i ? 100.0f : 0.0f }, { P_MIC, 0 }, { P_MECHANICS, 0 } }));
        Render out; e.noteOn(64, 0.8f); run(e, out, (size_t) (0.2 * fs));
        c[i] = centroid(out.l, 0, (size_t) (0.2 * fs), fs);
    }
    CHECK(c[1] < c[0] * 0.8, "felt should darken: %.0f vs %.0f", c[1], c[0]);
}

static void testReleaseAndSustain()
{
    const double fs = 48000;
    for (int m : { M_Upright, M_Felt, M_Tine, M_Reed, M_Clavi })
    {
        // key up: the note stops
        {
            KeysEngine e; e.prepare(fs, 512);
            e.setParams(paramsWith({ { P_MODEL, (float) m }, { P_MIC, 0 }, { P_RELEASE, 100 }, { P_MECHANICS, 0 }, { P_RESONANCE, 0 } }));
            Render out; e.noteOn(60, 0.8f); run(e, out, (size_t) (0.3 * fs));
            const double held = rms(out.l, (size_t) (0.2 * fs), (size_t) (0.1 * fs));
            e.noteOff(60); run(e, out, (size_t) (1.0 * fs));
            const double after = rms(out.l, out.l.size() - (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            CHECK(after < held * 0.01, "model %d: note should stop after key up (%.6f vs %.6f)", m, after, held);
            CHECK(e.activeVoices() == 0, "model %d: %d voices still active after release", m, e.activeVoices());
        }
        // pedal down: the note keeps ringing after key up, stops when the pedal lifts
        {
            KeysEngine e; e.prepare(fs, 512);
            e.setParams(paramsWith({ { P_MODEL, (float) m }, { P_MIC, 0 }, { P_RELEASE, 100 }, { P_MECHANICS, 0 }, { P_PEDALNOISE, 0 }, { P_RESONANCE, 0 } }));
            Render out;
            e.controller(64, 127);
            e.noteOn(60, 0.8f); run(e, out, (size_t) (0.3 * fs));
            const double held = rms(out.l, (size_t) (0.2 * fs), (size_t) (0.1 * fs));
            e.noteOff(60); run(e, out, (size_t) (0.4 * fs));
            const double sustained = rms(out.l, out.l.size() - (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            CHECK(sustained > held * 0.2, "model %d: pedal should sustain (%.6f vs %.6f)", m, sustained, held);
            e.controller(64, 0); run(e, out, (size_t) (1.0 * fs));
            const double after = rms(out.l, out.l.size() - (size_t) (0.1 * fs), (size_t) (0.1 * fs));
            CHECK(after < held * 0.01, "model %d: pedal up should damp (%.6f)", m, after);
        }
    }
    // sostenuto holds only the notes down when it was pressed
    {
        KeysEngine e; e.prepare(fs, 512);
        e.setParams(paramsWith({ { P_RELEASE, 50 }, { P_MECHANICS, 0 }, { P_MIC, 0 } }));
        Render out;
        e.noteOn(48, 0.8f); e.controller(66, 127); e.noteOn(67, 0.8f);
        run(e, out, 4800);
        e.noteOff(48); e.noteOff(67);
        run(e, out, 48000);
        CHECK(e.activeVoices() == 1, "sostenuto: expected 1 voice, got %d", e.activeVoices());
        e.controller(66, 0); run(e, out, 48000);
        CHECK(e.activeVoices() == 0, "sostenuto release: %d voices", e.activeVoices());
    }
}

static void testTopNotesHaveNoDampers()
{
    const double fs = 48000;
    KeysEngine e; e.prepare(fs, 512);
    e.setParams(paramsWith({ { P_RELEASE, 50 }, { P_MECHANICS, 0 }, { P_MIC, 0 }, { P_RESONANCE, 0 } }));
    Render out; e.noteOn(96, 0.8f); run(e, out, 4800); e.noteOff(96); run(e, out, 9600);
    const double r = rms(out.l, out.l.size() - 2400, 2400);
    CHECK(r > 1e-4, "top notes should ring on without dampers (%.6f)", r);
}

static void testPolyphonyAndStealing()
{
    const double fs = 48000;
    KeysEngine e; e.prepare(fs, 512);
    e.setParams(paramsWith({ { P_POLY, 0 }, { P_MIC, 0 } })); // 16 voices
    Render out;
    for (int i = 0; i < 40; ++i) { e.noteOn(30 + i, 0.7f); run(e, out, 256); }
    run(e, out, 2048);
    CHECK(e.activeVoices() <= 17, "polyphony limit: %d voices active", e.activeVoices());
    CHECK(finite(out) && peak(out) < 1.0f, "stealing output bad (peak %.3f)", peak(out));
    e.allNotesOff(); run(e, out, (size_t) fs);
    CHECK(e.activeVoices() == 0, "all notes off: %d voices", e.activeVoices());
}

static void testRestrikeStopsOldVoice()
{
    KeysEngine e; e.prepare(48000, 512);
    e.setParams(paramsWith({ { P_MIC, 0 } }));
    Render out;
    e.controller(64, 127);
    for (int i = 0; i < 20; ++i) { e.noteOn(60, 0.8f); run(e, out, 512); e.noteOff(60); }
    run(e, out, 2048);
    CHECK(e.activeVoices() <= 2, "re-striking one key should not pile up voices (%d)", e.activeVoices());
}

static void testPedalAndMechanicsNoise()
{
    KeysEngine e; e.prepare(48000, 512);
    e.setParams(paramsWith({ { P_PEDALNOISE, 100 }, { P_MIC, 0 } }));
    Render out; e.controller(64, 127); run(e, out, 4800);
    CHECK(rms(out.l, 0, 4800) > 1e-4, "pedal down should make a sound");
    KeysEngine q; q.prepare(48000, 512);
    q.setParams(paramsWith({ { P_PEDALNOISE, 0 }, { P_MIC, 0 }, { P_RESONANCE, 0 } }));
    Render o2; q.controller(64, 127); run(q, o2, 4800);
    CHECK(rms(o2.l, 0, 4800) < 1e-6, "pedal noise at zero should be silent (%.8f)", rms(o2.l, 0, 4800));
}

static void testResonanceWithPedal()
{
    const double fs = 48000;
    double tail[2];
    for (int i = 0; i < 2; ++i)
    {
        KeysEngine e; e.prepare(fs, 512);
        e.setParams(paramsWith({ { P_RESONANCE, i ? 100.0f : 0.0f }, { P_MIC, 0 }, { P_PEDALNOISE, 0 }, { P_MECHANICS, 0 } }));
        Render out; e.controller(64, 127);
        e.noteOn(48, 1.0f); run(e, out, (size_t) (0.05 * fs));
        e.allNotesOff(); e.controller(64, 127);
        run(e, out, (size_t) (0.5 * fs));
        tail[i] = rms(out.l, out.l.size() - (size_t) (0.2 * fs), (size_t) (0.2 * fs));
    }
    CHECK(tail[1] > tail[0] * 3.0, "pedal resonance should ring after the notes stop (%.6f vs %.6f)", tail[1], tail[0]);
}

static void testFxStable()
{
    std::mt19937 rng(7);
    const auto& defs = paramDefs();
    for (int trial = 0; trial < 30; ++trial)
    {
        auto v = defaultValues();
        for (size_t i = 0; i < defs.size(); ++i)
        {
            std::uniform_real_distribution<float> d(defs[i].min, defs[i].max);
            v[i] = defs[i].kind == ParamKind::Float ? d(rng) : std::round(d(rng));
        }
        if ((int) v[P_MODEL] == M_Samples) v[P_MODEL] = M_Upright;
        KeysEngine e; e.prepare(trial % 2 ? 44100 : 96000, 1024);
        e.setParams(EngineParams::fromValues(v.data()));
        Render out;
        std::uniform_int_distribution<int> nd(21, 108);
        for (int k = 0; k < 12; ++k)
        {
            e.noteOn(nd(rng), 1.0f);
            if (k % 3 == 0) e.controller(64, k % 2 ? 0 : 127);
            run(e, out, 1500, 1 + (k * 97) % 700);
        }
        run(e, out, 20000);
        CHECK(finite(out), "trial %d: non-finite", trial);
        CHECK(peak(out) < 1.0f, "trial %d: peak %.3f", trial, peak(out));
    }
}

static void testSilenceWithoutNotes()
{
    KeysEngine e; e.prepare(48000, 512);
    Render out; run(e, out, 48000);
    CHECK(peak(out) == 0.0f, "no notes should be silent (%.8f)", peak(out));
}

static void testSampleNames()
{
    struct Case { const char* name; bool ok; int root; int layer; bool rel; };
    const Case cases[] = {
        { "Upright_C4_v3.wav", true, 60, 103, false },
        { "piano-F#2-mf.aif", true, 42, 5, false },
        { "60_pp.wav", true, 60, 2, false },
        { "rel_A3.wav", true, 57, 0, true },
        { "Keys Db5 vel2.flac", true, 73, 102, false },
        { "kit_c-1.wav", true, 0, 0, false },
        { "Bb0.wav", true, 22, 0, false },
        { "noise.wav", false, 60, 0, false },
        { "C4v1.wav", true, 60, 101, false },
        { "e-piano_G3_f.wav", true, 55, 6, false },
        { "x/y/Felt_Cs3_v12.wav", true, 49, 112, false },
    };
    for (const auto& c : cases)
    {
        const auto info = parseSampleName(c.name);
        CHECK(info.ok == c.ok, "%s: ok %d", c.name, info.ok);
        if (c.ok) CHECK(info.root == c.root && info.layer == c.layer && info.release == c.rel,
                        "%s: root %d layer %d rel %d", c.name, info.root, info.layer, info.release);
    }
}

static SampleSet* makeSampleSet(double fs)
{
    auto* s = new SampleSet();
    for (int root : { 48, 60, 72 })
        for (int layer : { 101, 102 })
        {
            SampleZone z;
            z.root = root; z.layer = layer; z.sampleRate = fs;
            const double f = 440.0 * std::pow(2.0, (root - 69) / 12.0);
            z.left.resize((size_t) fs);
            for (size_t i = 0; i < z.left.size(); ++i)
                z.left[i] = (float) ((layer == 101 ? 0.2 : 0.6) * std::sin(kTwoPi * f * (double) i / fs) * std::exp(-(double) i / fs * 2));
            s->zones.push_back(std::move(z));
        }
    SampleZone rel; rel.root = 60; rel.release = true; rel.sampleRate = fs; rel.left.assign(2000, 0.1f);
    s->zones.push_back(std::move(rel));
    return s;
}

static void testSampleMapping()
{
    std::unique_ptr<SampleSet> s(makeSampleSet(48000));
    CHECK(s->build() == 6, "6 playable zones");
    CHECK(s->numLayers == 2, "2 layers, got %d", s->numLayers);
    const int z = s->zoneFor(61, 0.9f);
    CHECK(z >= 0 && s->zones[(size_t) z].root == 60 && s->zones[(size_t) z].layer == 1, "61 loud -> C4 layer 1");
    const int zq = s->zoneFor(30, 0.1f);
    CHECK(zq >= 0 && s->zones[(size_t) zq].root == 48 && s->zones[(size_t) zq].layer == 0, "30 soft -> C3 layer 0");
    CHECK(s->releaseZoneFor(100) >= 0, "release zone");
}

static void testSamplePlayback()
{
    const double fs = 48000;
    KeysEngine e; e.prepare(fs, 512);
    e.setParams(paramsWith({ { P_MODEL, (float) M_Samples }, { P_MIC, 0 }, { P_MECHANICS, 0 }, { P_STRETCH, 0 }, { P_RESONANCE, 0 } }));
    Render out;
    e.noteOn(60, 0.8f); run(e, out, 4800);
    CHECK(peak(out) == 0.0f, "no samples loaded: silent");
    auto* set = makeSampleSet(fs);
    set->build();
    CHECK(e.offerSampleSet(set), "offer accepted");
    run(e, out, 256); // picked up on the next block
    CHECK(e.hasSamples(), "samples installed");
    Render o2;
    e.noteOn(64, 0.8f); run(e, o2, (size_t) (0.4 * fs));
    const double expect = 440.0 * std::pow(2.0, (64 - 69) / 12.0);
    const double f = pitchOf(o2.l, 4800, 4096, fs, expect * 0.7, expect * 1.4);
    CHECK(std::abs(1200 * std::log2(f / expect)) < 5, "sample repitch: %.2f vs %.2f", f, expect);
    e.noteOff(64); run(e, o2, (size_t) fs);
    CHECK(e.activeVoices() == 0, "sample voices should end (%d)", e.activeVoices());
    // swapping sets while notes play must not crash; old set is retired, then collected
    e.noteOn(60, 0.8f); run(e, o2, 2048);
    auto* set2 = makeSampleSet(fs); set2->build();
    CHECK(e.offerSampleSet(set2), "second offer accepted");
    run(e, o2, 512);
    e.collectGarbage();
    run(e, o2, 512);
    CHECK(finite(o2), "swap output finite");
}

static void testPresets()
{
    const double fs = 48000;
    const auto& ps = factoryPresets();
    CHECK(ps.size() >= 25, "at least 25 presets (%zu)", ps.size());
    for (const auto& p : ps)
    {
        for (const auto& kv : p.values) CHECK(paramIndex(kv.first) >= 0, "preset %s: unknown param %s", p.name.c_str(), kv.first.c_str());
        auto v = presetValues(p);
        KeysEngine e; e.prepare(fs, 512);
        e.setParams(EngineParams::fromValues(v.data()));
        Render out;
        for (int n : { 48, 55, 60, 64, 67, 72 }) e.noteOn(n, 0.75f);
        run(e, out, (size_t) (0.5 * fs));
        for (int n : { 48, 55, 60, 64, 67, 72 }) e.noteOff(n);
        run(e, out, (size_t) (0.5 * fs));
        CHECK(finite(out), "preset %s: non-finite", p.name.c_str());
        const float pk = peak(out);
        if (e.getParams().model != M_Samples) CHECK(pk > 0.05f && pk < 1.0f, "preset %s: chord peak %.3f", p.name.c_str(), pk);
    }
}

static void testCpu()
{
    const double fs = 48000;
    KeysEngine e; e.prepare(fs, 512);
    e.setParams(paramsWith({ { P_POLY, 1 }, { P_MIC, 50 } }));
    e.controller(64, 127);
    Render out;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 32; ++i) { e.noteOn(24 + i * 2, 0.9f); run(e, out, 1024); }
    run(e, out, (size_t) (2 * fs));
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const double audio = (double) out.l.size() / fs;
    std::printf("cpu: %.1f s of audio with 32 held bass-to-treble piano notes in %.2f s (%.1fx realtime)\n", audio, secs, audio / secs);
    CHECK(audio / secs > 2.0, "too slow: %.2fx realtime", audio / secs);
}

int main()
{
    testEveryModelSounds();
    testPitch();
    testTuneAndStretch();
    testVelocity();
    testFeltDarker();
    testReleaseAndSustain();
    testTopNotesHaveNoDampers();
    testPolyphonyAndStealing();
    testRestrikeStopsOldVoice();
    testPedalAndMechanicsNoise();
    testResonanceWithPedal();
    testFxStable();
    testSilenceWithoutNotes();
    testSampleNames();
    testSampleMapping();
    testSamplePlayback();
    testPresets();
    testCpu();
    if (failures == 0) std::printf("All Room Upright engine tests passed\n");
    else std::printf("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
