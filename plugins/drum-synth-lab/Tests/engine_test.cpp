// Engine tests for Drum Synth Lab. Plain C++, no JUCE. Pass a folder to also write WAV renders.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <random>
#include <string>
#include <vector>
#include "Engine/DrumSynth.h"
#include "Presets.h"

using namespace dsl;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void writeWav(const std::string& path, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    std::ofstream f(path, std::ios::binary);
    const uint32_t n = (uint32_t) l.size(), bytes = n * 4;
    auto w32 = [&](uint32_t v) { f.write((const char*) &v, 4); };
    auto w16 = [&](uint16_t v) { f.write((const char*) &v, 2); };
    f.write("RIFF", 4); w32(36 + bytes); f.write("WAVEfmt ", 8); w32(16); w16(1); w16(2); w32((uint32_t) sr); w32((uint32_t) sr * 4); w16(4); w16(16);
    f.write("data", 4); w32(bytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        const int16_t a = (int16_t) std::lround(std::max(-1.0f, std::min(1.0f, l[i])) * 32767.0f);
        const int16_t b = (int16_t) std::lround(std::max(-1.0f, std::min(1.0f, r[i])) * 32767.0f);
        w16((uint16_t) a); w16((uint16_t) b);
    }
}

struct Render { std::vector<float> l, r; float peak = 0; bool finite = true; };

// Renders `seconds` of audio, sending events at the given sample positions.
static Render render(DrumSynth& s, double sr, double seconds, const std::vector<std::pair<int, SynthEvent>>& events, int block = 256)
{
    Render out;
    const int total = (int) (seconds * sr);
    out.l.assign((size_t) total, 0); out.r.assign((size_t) total, 0);
    size_t e = 0;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min(block, total - pos);
        while (e < events.size() && events[e].first < pos + n)
        {
            s.addEvent(std::max(0, events[e].first - pos), events[e].second);
            ++e;
        }
        s.process(out.l.data() + pos, out.r.data() + pos, n);
    }
    for (int i = 0; i < total; ++i)
    {
        if (!std::isfinite(out.l[(size_t) i]) || !std::isfinite(out.r[(size_t) i])) out.finite = false;
        out.peak = std::max(out.peak, std::max(std::abs(out.l[(size_t) i]), std::abs(out.r[(size_t) i])));
    }
    return out;
}

static float rms(const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0;
    b = std::min(b, x.size());
    for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return b > a ? (float) std::sqrt(s / (double) (b - a)) : 0.0f;
}

// Estimates frequency from positive-going zero crossings in [a, b).
static float zeroCrossHz(const std::vector<float>& x, size_t a, size_t b, double sr)
{
    int first = -1, last = -1, count = 0;
    for (size_t i = a + 1; i < b && i < x.size(); ++i)
        if (x[i - 1] <= 0 && x[i] > 0)
        {
            if (first < 0) first = (int) i; else ++count;
            last = (int) i;
        }
    return count > 0 ? (float) (count * sr / (double) (last - first)) : 0.0f;
}

static std::vector<float> soloSlotValues(int slot, int model)
{
    auto v = defaultValues();
    v[(size_t) globalParam(G_CHROMATIC)] = 0;
    v[(size_t) globalParam(G_COMP)] = 0;
    v[(size_t) globalParam(G_OUTPUT)] = 0;
    for (int s = 0; s < kNumSlots; ++s) v[(size_t) slotParam(s, S_NOTE)] = 0; // park every slot
    v[(size_t) slotParam(slot, S_NOTE)] = 36;
    v[(size_t) slotParam(slot, S_MODEL)] = (float) model;
    v[(size_t) slotParam(slot, S_LEVEL)] = 0;
    v[(size_t) slotParam(slot, S_PAN)] = 0;
    return v;
}

static void testEveryModel(const std::string& outDir)
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int m = 0; m < kNumModels; ++m)
        {
            DrumSynth s;
            auto v = soloSlotValues(0, m);
            s.setParams(v.data());
            s.prepare(sr, 512);
            auto r = render(s, sr, 2.5, { { 100, { SynthEvent::NoteOn, 36, 1.0f } } });
            CHECK(r.finite, "model %s at %.0f: non-finite output", modelNames()[(size_t) m].c_str(), sr);
            CHECK(r.peak > 0.05f, "model %s at %.0f: too quiet (peak %.4f)", modelNames()[(size_t) m].c_str(), sr, r.peak);
            CHECK(r.peak < 2.0f, "model %s at %.0f: too loud (peak %.3f)", modelNames()[(size_t) m].c_str(), sr, r.peak);
            // tail ends and the voice frees itself
            const size_t endA = (size_t) (2.3 * sr), endB = (size_t) (2.5 * sr);
            CHECK(rms(r.l, endA, endB) < 1e-3f, "model %s: tail did not die (rms %.5f)", modelNames()[(size_t) m].c_str(), rms(r.l, endA, endB));
            CHECK(s.activeVoices() == 0, "model %s: voice still active after tail", modelNames()[(size_t) m].c_str());
            if (!outDir.empty() && sr == 48000.0)
                writeWav(outDir + "/model_" + std::to_string(m) + ".wav", r.l, r.r, (int) sr);
        }
}

static void testKickPitchFollowsTune()
{
    const double sr = 48000.0;
    for (int model : { (int) M_KICK, (int) M_KICK808, (int) M_TOM })
    {
        float hz[2] {};
        int k = 0;
        for (float tune : { 0.0f, 12.0f })
        {
            auto v = soloSlotValues(0, model);
            v[(size_t) slotParam(0, S_TUNE)] = tune;
            v[(size_t) slotParam(0, S_DECAY)] = 3000;
            v[(size_t) slotParam(0, S_CLICK)] = 0;
            v[(size_t) slotParam(0, S_NOISE)] = 0;
            v[(size_t) slotParam(0, S_SWEEP)] = 10;
            std::vector<float> buf((size_t) sr);
            DrumSynth::renderPreview(v.data(), 0, (float) sr, buf.data(), (int) buf.size());
            hz[k++] = zeroCrossHz(buf, (size_t) (0.4 * sr), (size_t) (0.9 * sr), sr);
        }
        const float base = modelBaseHz(model);
        CHECK(std::abs(hz[0] - base) < base * 0.06f, "%s: settled pitch %.1f Hz, expected %.1f", modelNames()[(size_t) model].c_str(), hz[0], base);
        CHECK(std::abs(hz[1] / hz[0] - 2.0f) < 0.08f, "%s: +12 st gave ratio %.3f", modelNames()[(size_t) model].c_str(), hz[1] / hz[0]);
    }
}

static void testPitchSweep()
{
    // Punch makes the kick start higher than it ends
    const double sr = 48000.0;
    auto v = soloSlotValues(0, M_KICK);
    v[(size_t) slotParam(0, S_PUNCH)] = 80;
    v[(size_t) slotParam(0, S_SWEEP)] = 40;
    v[(size_t) slotParam(0, S_CLICK)] = 0;
    v[(size_t) slotParam(0, S_NOISE)] = 0;
    std::vector<float> buf((size_t) sr);
    DrumSynth::renderPreview(v.data(), 0, (float) sr, buf.data(), (int) buf.size());
    const float early = zeroCrossHz(buf, 0, (size_t) (0.015 * sr), sr);
    const float late = zeroCrossHz(buf, (size_t) (0.3 * sr), (size_t) (0.5 * sr), sr);
    CHECK(early > late * 2.0f, "kick sweep: early %.1f Hz should be well above late %.1f Hz", early, late);
}

static void testChromaticAndGlide()
{
    const double sr = 48000.0;
    auto pitchAt = [&](int note, float glide, int firstNote)
    {
        DrumSynth s;
        auto v = soloSlotValues(0, M_LOGDRUM);
        v[(size_t) slotParam(0, S_NOTE)] = 0;
        v[(size_t) globalParam(G_CHROMATIC)] = 1;
        v[(size_t) globalParam(G_GLIDE)] = glide;
        v[(size_t) slotParam(0, S_DECAY)] = 3000;
        v[(size_t) slotParam(0, S_CLICK)] = 0;
        v[(size_t) slotParam(0, S_NOISE)] = 0;
        v[(size_t) slotParam(0, S_TONE)] = -100;
        s.setParams(v.data());
        s.prepare(sr, 512);
        std::vector<std::pair<int, SynthEvent>> ev;
        if (firstNote >= 0) ev.push_back({ 0, { SynthEvent::NoteOn, firstNote, 1.0f } });
        ev.push_back({ (int) (0.2 * sr), { SynthEvent::NoteOn, note, 1.0f } });
        auto r = render(s, sr, 1.2, ev);
        return zeroCrossHz(r.l, (size_t) (0.8 * sr), (size_t) (1.1 * sr), sr);
    };
    const float c = pitchAt(60, 0, -1), c2 = pitchAt(72, 0, -1), g = pitchAt(67, 0, -1);
    CHECK(std::abs(c - modelBaseHz(M_LOGDRUM)) < 6.0f, "log drum at C3: %.1f Hz", c);
    CHECK(std::abs(c2 / c - 2.0f) < 0.05f, "log drum octave ratio %.3f", c2 / c);
    CHECK(std::abs(g / c - 1.4983f) < 0.04f, "log drum fifth ratio %.3f", g / c);
    // legato glide: hold 60, then play 72; the held voice slides up without a new hit
    const float slid = pitchAt(72, 80, 60);
    CHECK(std::abs(slid / c - 2.0f) < 0.06f, "glide target ratio %.3f", slid / c);
}

static void testChoke()
{
    const double sr = 48000.0;
    DrumSynth s;
    auto v = defaultValues();
    v[(size_t) globalParam(G_CHROMATIC)] = 0;
    s.setParams(v.data());
    s.prepare(sr, 512);
    // open hat (slot 5, note 46) then closed hat (slot 4, note 42) 100 ms later
    auto r = render(s, sr, 0.4, { { 0, { SynthEvent::NoteOn, 46, 1.0f } }, { (int) (0.1 * sr), { SynthEvent::NoteOn, 42, 1.0f } } });
    // closed hat decays in 60 ms, so by 300 ms the open hat must be gone too
    CHECK(rms(r.l, (size_t) (0.3 * sr), (size_t) (0.4 * sr)) < 2e-3f, "choke: open hat still ringing (rms %.4f)", rms(r.l, (size_t) (0.3 * sr), (size_t) (0.4 * sr)));

    // without choke the open hat rings on
    DrumSynth s2;
    v[(size_t) slotParam(3, S_CHOKE)] = 0;
    s2.setParams(v.data());
    s2.prepare(sr, 512);
    auto r2 = render(s2, sr, 0.4, { { 0, { SynthEvent::NoteOn, 46, 1.0f } }, { (int) (0.1 * sr), { SynthEvent::NoteOn, 42, 1.0f } } });
    const float choked = rms(r.l, (size_t) (0.2 * sr), (size_t) (0.3 * sr)), open = rms(r2.l, (size_t) (0.2 * sr), (size_t) (0.3 * sr));
    CHECK(open > choked * 10.0f && open > 5e-4f, "no choke: open hat should still ring (%.5f vs choked %.5f)", open, choked);
}

static void testVelocity()
{
    const double sr = 48000.0;
    auto peakFor = [&](float vel)
    {
        DrumSynth s;
        auto v = soloSlotValues(0, M_KICK);
        s.setParams(v.data());
        s.prepare(sr, 512);
        return render(s, sr, 0.3, { { 0, { SynthEvent::NoteOn, 36, vel } } }).peak;
    };
    CHECK(peakFor(0.3f) < peakFor(1.0f) * 0.8f, "velocity should change level");
}

static void testPresets(const std::string& outDir)
{
    const auto& presets = factoryPresets();
    CHECK(presets.size() >= 16, "expected at least 16 factory kits, got %zu", presets.size());
    const double sr = 48000.0;
    int idx = 0;
    for (const auto& p : presets)
    {
        for (const auto& kv : p.values)
            CHECK(paramIndex(kv.first) >= 0, "preset %s: unknown parameter %s", p.name.c_str(), kv.first.c_str());
        auto v = presetValues(p);
        DrumSynth s;
        s.setParams(v.data());
        s.prepare(sr, 512);
        std::vector<std::pair<int, SynthEvent>> ev;
        // a bar of every slot's note plus a chromatic phrase
        int t = 0;
        for (int sl = 0; sl < kNumSlots; ++sl, t += (int) (0.12 * sr))
            ev.push_back({ t, { SynthEvent::NoteOn, (int) v[(size_t) slotParam(sl, S_NOTE)], 0.9f } });
        for (int n : { 60, 63, 67, 72 }) { ev.push_back({ t, { SynthEvent::NoteOn, n, 1.0f } }); t += (int) (0.15 * sr); ev.push_back({ t - 10, { SynthEvent::NoteOff, n, 0.0f } }); }
        auto r = render(s, sr, 3.0, ev);
        CHECK(r.finite, "preset %s: non-finite", p.name.c_str());
        CHECK(r.peak > 0.05f && r.peak < 3.0f, "preset %s: peak %.3f", p.name.c_str(), r.peak);
        if (!outDir.empty()) writeWav(outDir + "/kit_" + std::to_string(idx) + ".wav", r.l, r.r, (int) sr);
        ++idx;
    }
}

static void testFuzz()
{
    std::mt19937 rng(1234);
    const auto& defs = paramDefs();
    for (int iter = 0; iter < 60; ++iter)
    {
        std::vector<float> v(defs.size());
        for (size_t i = 0; i < defs.size(); ++i)
        {
            std::uniform_real_distribution<float> d(defs[i].min, defs[i].max);
            v[i] = defs[i].kind == ParamKind::Float ? d(rng) : std::round(d(rng));
        }
        const double sr = iter % 3 == 0 ? 44100.0 : (iter % 3 == 1 ? 48000.0 : 192000.0);
        DrumSynth s;
        s.setParams(v.data());
        s.prepare(sr, 1024);
        std::vector<std::pair<int, SynthEvent>> ev;
        std::uniform_int_distribution<int> note(30, 90), pos(0, (int) (0.9 * sr));
        for (int k = 0; k < 40; ++k) ev.push_back({ pos(rng), { k % 5 == 4 ? SynthEvent::NoteOff : SynthEvent::NoteOn, note(rng), 0.8f } });
        ev.push_back({ (int) (0.5 * sr), { SynthEvent::PitchBend, 0, 1.0f } });
        std::sort(ev.begin(), ev.end(), [](auto& a, auto& b) { return a.first < b.first; });
        std::uniform_int_distribution<int> blk(1, 1024);
        auto r = render(s, sr, 1.0, ev, blk(rng));
        CHECK(r.finite, "fuzz %d: non-finite", iter);
        CHECK(r.peak <= 4.0f, "fuzz %d: peak %.2f", iter, r.peak);
    }
}

static void testZeroLengthAndOddBlocks()
{
    DrumSynth s;
    auto v = defaultValues();
    s.setParams(v.data());
    s.prepare(44100.0, 64);
    float l[1] {}, r[1] {};
    s.process(l, r, 0);
    // a block larger than prepared must not crash
    std::vector<float> L(4096), R(4096);
    s.addEvent(10, { SynthEvent::NoteOn, 36, 1.0f });
    s.addEvent(9999, { SynthEvent::NoteOn, 38, 1.0f }); // offset past the block end is clamped
    s.process(L.data(), R.data(), 4096);
    bool ok = true;
    for (float x : L) ok = ok && std::isfinite(x);
    CHECK(ok, "large block: non-finite");
    s.addEvent(0, { SynthEvent::AllOff, 0, 0 });
    s.process(L.data(), R.data(), 4096);
    CHECK(s.activeVoices() == 0, "all notes off should silence every voice (%d active)", s.activeVoices());
}

int main(int argc, char** argv)
{
    const std::string outDir = argc > 1 ? argv[1] : "";
    testEveryModel(outDir);
    testKickPitchFollowsTune();
    testPitchSweep();
    testChromaticAndGlide();
    testChoke();
    testVelocity();
    testPresets(outDir);
    testFuzz();
    testZeroLengthAndOddBlocks();
    if (failures == 0) std::printf("All Drum Synth Lab engine tests passed.\n");
    else std::printf("%d failure(s).\n", failures);
    return failures == 0 ? 0 : 1;
}
