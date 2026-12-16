// Engine tests for Live Room Drums. Plain C++, returns non-zero on failure.
// Pass a directory as the first argument to also write WAV renders of every articulation and groove.
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <cmath>
#include <set>
#include <string>
#include <vector>
#include "Engine/DrumKit.h"
#include "Presets.h"

using namespace lrd;
static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static std::string wavDir;

struct Render
{
    std::vector<float> l, r;
    std::vector<std::vector<float>> aux; // 2 per stem
};

static void writeWav(const std::string& name, const std::vector<float>& l, const std::vector<float>& r, int sr)
{
    if (wavDir.empty()) return;
    FILE* f = std::fopen((wavDir + "/" + name + ".wav").c_str(), "wb");
    if (!f) return;
    const uint32_t n = (uint32_t) l.size(), bytes = n * 4;
    auto w32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    auto w16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f);
    w32(16); w16(1); w16(2); w32((uint32_t) sr); w32((uint32_t) sr * 4); w16(4); w16(16);
    std::fwrite("data", 1, 4, f); w32(bytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        const int16_t a = (int16_t) (clampf(l[i], -1, 1) * 32767), b = (int16_t) (clampf(r[i], -1, 1) * 32767);
        std::fwrite(&a, 2, 1, f); std::fwrite(&b, 2, 1, f);
    }
    std::fclose(f);
}

static void run(DrumKit& kit, Render& out, size_t n, int block = 256, unsigned mask = 0)
{
    out.l.assign(n, 0); out.r.assign(n, 0);
    out.aux.assign(2 * kNumStems, std::vector<float>(n, 0));
    std::vector<float*> ptrs(2 + 2 * kNumStems);
    for (size_t i = 0; i < n; i += (size_t) block)
    {
        const int len = (int) std::min<size_t>((size_t) block, n - i);
        ptrs[0] = out.l.data() + i; ptrs[1] = out.r.data() + i;
        for (int k = 0; k < 2 * kNumStems; ++k) ptrs[(size_t) (2 + k)] = out.aux[(size_t) k].data() + i;
        kit.process(ptrs.data(), len, mask);
    }
}

static double rms(const std::vector<float>& x, size_t a, size_t b)
{
    b = std::min(b, x.size());
    if (b <= a) return 0;
    double e = 0;
    for (size_t i = a; i < b; ++i) e += (double) x[i] * x[i];
    return std::sqrt(e / (double) (b - a));
}
static float peak(const std::vector<float>& x)
{
    float p = 0;
    for (float v : x) p = std::max(p, std::abs(v));
    return p;
}
static bool finite(const std::vector<float>& x)
{
    for (float v : x) if (!std::isfinite(v)) return false;
    return true;
}
// zero-crossing based brightness proxy: crossings per second
static double zcr(const std::vector<float>& x, size_t a, size_t b)
{
    int c = 0;
    for (size_t i = a + 1; i < b && i < x.size(); ++i) c += (x[i - 1] < 0) != (x[i] < 0);
    return c;
}
static double goertzel(const std::vector<float>& x, size_t start, size_t n, double freq, double fs)
{
    const double w = 2 * kPi * freq / fs, c = 2 * std::cos(w);
    double s1 = 0, s2 = 0;
    for (size_t i = start; i < start + n && i < x.size(); ++i) { const double s = x[i] + c * s1 - s2; s2 = s1; s1 = s; }
    const double re = s1 - s2 * std::cos(w), im = s2 * std::sin(w);
    return 2.0 * std::sqrt(re * re + im * im) / (double) n;
}
static double strongestFreq(const std::vector<float>& x, size_t start, size_t n, double lo, double hi, double fs)
{
    double best = 0, bestF = lo;
    for (double f = lo; f <= hi; f *= 1.005)
    {
        const double m = goertzel(x, start, n, f, fs);
        if (m > best) { best = m; bestF = f; }
    }
    return bestF;
}

static std::vector<float> withValues(std::vector<std::pair<std::string, float>> kv)
{
    auto v = defaultValues();
    v[G_HUM_VEL] = 0; // deterministic levels for comparisons
    for (auto& p : kv)
    {
        const int i = paramIndex(p.first);
        if (i < 0) { std::printf("unknown param %s\n", p.first.c_str()); ++failures; continue; }
        v[(size_t) i] = p.second;
    }
    return v;
}

static std::unique_ptr<DrumKit> makeKit(const std::vector<float>& v, double sr = 48000, int block = 256)
{
    auto k = std::make_unique<DrumKit>();
    k->setParams(v.data());
    k->prepare(sr, block);
    return k;
}

static Render hitOnce(int note, float vel, const std::vector<float>& v, double seconds = 1.5, double sr = 48000)
{
    auto kit = makeKit(v, sr);
    kit->addEvent(0, { KitEvent::NoteOn, note, vel });
    Render r;
    run(*kit, r, (size_t) (seconds * sr));
    return r;
}

static void testParams()
{
    const auto& d = paramDefs();
    CHECK((int) d.size() == kNumParams, "param count %d vs %d", (int) d.size(), kNumParams);
    std::set<std::string> ids;
    for (const auto& p : d)
    {
        CHECK(ids.insert(p.id).second, "duplicate id %s", p.id.c_str());
        CHECK(p.def >= p.min && p.def <= p.max, "default out of range %s", p.id.c_str());
        if (p.kind == ParamKind::Choice) CHECK((int) p.choices.size() == (int) p.max + 1, "choices %s", p.id.c_str());
    }
    for (int note = 0; note < 128; ++note)
    {
        const int a = artForNote(note);
        CHECK(a >= -1 && a < kNumArts, "note map %d", note);
    }
    for (int a = 0; a < kNumArts; ++a) CHECK(artForNote(noteForArt(a)) >= 0, "art %d note unmapped", a);
}

static void testGrooves()
{
    const auto& g = grooves();
    CHECK(g.size() == grooveNames().size(), "groove names");
    CHECK(g.size() >= 25, "groove count %d", (int) g.size());
    for (size_t i = 1; i < g.size(); ++i)
    {
        const auto& gr = g[i];
        CHECK(!gr.lines.empty(), "%s empty", gr.name.c_str());
        const size_t len = gr.lines.front().pattern.size();
        for (const auto& l : gr.lines)
        {
            CHECK(l.pattern.size() == len, "%s line length", gr.name.c_str());
            for (char c : l.pattern) CHECK(c == '.' || c == 'o' || c == 'x' || c == 'X', "%s bad char", gr.name.c_str());
            CHECK(l.art >= 0 && l.art < kNumArts, "%s art", gr.name.c_str());
        }
        CHECK(len % (size_t) (gr.beatsPerBar * gr.stepsPerBeat) == 0, "%s not whole bars", gr.name.c_str());
        auto notes = grooveNotes(gr, 4, 0.5f, 1.0f);
        CHECK(!notes.empty(), "%s no notes", gr.name.c_str());
        for (auto& n : notes) CHECK(n.beat >= 0 && n.beat < 4.0 * gr.beatsPerBar + 1e-9 && n.velocity > 0 && n.velocity <= 1, "%s note", gr.name.c_str());
    }
}

static void testEveryArticulation()
{
    const auto v = withValues({});
    for (int a = 0; a < kNumArts; ++a)
    {
        const int note = noteForArt(a);
        auto r = hitOnce(note, 1.0f, v, 2.0);
        const float p = peak(r.l);
        CHECK(finite(r.l) && finite(r.r), "art %d not finite", a);
        CHECK(p > 0.05f && p < 2.0f, "art %d peak %.3f", a, p);
        std::printf("  art %2d note %d peak %.3f rms(0-100ms) %.4f\n", a, note, p, rms(r.l, 0, 4800));
        writeWav("art_" + std::to_string(a), r.l, r.r, 48000);
    }
}

static void testCharacter()
{
    // close mic only, centred, so we compare the drums themselves
    auto v = withValues({ { "oh", -60 }, { "room", -60 }, { "bleed", 0 } });
    auto kick = hitOnce(36, 1.0f, v, 0.5), snare = hitOnce(38, 1.0f, v, 0.5), hat = hitOnce(42, 1.0f, v, 0.5);
    const double zk = zcr(kick.l, 0, 2400), zs = zcr(snare.l, 0, 2400), zh = zcr(hat.l, 0, 2400);
    CHECK(zk < zs && zs < zh, "brightness order kick %.0f snare %.0f hat %.0f", zk, zs, zh);

    // kick fundamental tracks the tune knob
    const double f0 = strongestFreq(kick.l, 9600, 9600, 30, 120, 48000);
    auto v2 = v; v2[(size_t) drumParam(D_KICK, P_TUNE)] = 12;
    auto kickUp = hitOnce(36, 1.0f, v2, 0.5);
    const double f1 = strongestFreq(kickUp.l, 9600, 9600, 60, 240, 48000);
    CHECK(std::abs(f1 / f0 - 2.0) < 0.12, "kick tune: %.1f -> %.1f Hz", f0, f1);
    std::printf("  kick f0 %.1f Hz, +12 st %.1f Hz\n", f0, f1);

    // toms: high > mid > floor
    auto t1 = hitOnce(48, 1.0f, v, 0.6), t2 = hitOnce(45, 1.0f, v, 0.6), t3 = hitOnce(43, 1.0f, v, 0.6);
    const double ft1 = strongestFreq(t1.l, 4800, 9600, 50, 300, 48000), ft2 = strongestFreq(t2.l, 4800, 9600, 50, 300, 48000), ft3 = strongestFreq(t3.l, 4800, 9600, 50, 300, 48000);
    CHECK(ft1 > ft2 && ft2 > ft3, "tom pitches %.0f %.0f %.0f", ft1, ft2, ft3);

    // velocity: louder and brighter
    auto soft = hitOnce(38, 0.3f, v, 0.5), loud = hitOnce(38, 1.0f, v, 0.5);
    CHECK(rms(loud.l, 0, 4800) > 3.0 * rms(soft.l, 0, 4800), "velocity level");

    // decay knob: longer tail
    auto v3 = v; v3[(size_t) drumParam(D_TOM2, P_DECAY)] = 250;
    auto longTom = hitOnce(45, 1.0f, v3, 1.0);
    CHECK(rms(longTom.l, 24000, 48000) > 2.0 * rms(t2.l, 24000, 28800), "tom decay");

    // snare wires knob adds high-frequency noise
    auto v4 = v; v4[(size_t) drumParam(D_SNARE, P_CHAR)] = 0;
    auto dry = hitOnce(38, 1.0f, v4, 0.5);
    CHECK(zcr(snare.l, 2400, 12000) > 1.5 * zcr(dry.l, 2400, 12000), "snare wires");
}

static void testRoundRobin()
{
    const auto v = withValues({});
    auto kit = makeKit(v);
    kit->addEvent(0, { KitEvent::NoteOn, 38, 0.8f });
    Render a; run(*kit, a, 24000);
    kit->addEvent(0, { KitEvent::NoteOn, 38, 0.8f });
    Render b; run(*kit, b, 24000);
    double diff = 0;
    for (size_t i = 0; i < 4800; ++i) diff += std::abs(a.l[i] - b.l[i]);
    const double ra = rms(a.l, 0, 4800), rb = rms(b.l, 0, 4800);
    CHECK(diff > 1.0, "repeated hits are identical");
    CHECK(std::abs(20 * std::log10(ra / rb)) < 3.0, "round robin level spread %.2f dB", 20 * std::log10(ra / rb));
}

static void testHatChoke()
{
    const auto v = withValues({ { "room", -60 } });
    auto open = hitOnce(46, 1.0f, v, 1.0);
    auto kit = makeKit(v);
    kit->addEvent(0, { KitEvent::NoteOn, 46, 1.0f });
    kit->addEvent(9600, { KitEvent::NoteOn, 44, 0.5f });
    Render r; run(*kit, r, 48000);
    CHECK(rms(r.l, 24000, 48000) < 0.25 * rms(open.l, 24000, 48000), "pedal doesn't choke open hat");

    // CC4: pedal fully open makes the closed-hat note ring
    auto kit2 = makeKit(v);
    kit2->addEvent(0, { KitEvent::Controller, 4, 0.0f });
    kit2->addEvent(1, { KitEvent::NoteOn, 42, 1.0f });
    Render r2; run(*kit2, r2, 48000);
    auto closed = hitOnce(42, 1.0f, v, 1.0);
    CHECK(rms(r2.l, 9600, 24000) > 4.0 * rms(closed.l, 9600, 24000), "CC4 openness ignored");

    // cymbal grab via aftertouch
    auto kit3 = makeKit(v);
    kit3->addEvent(0, { KitEvent::NoteOn, 49, 1.0f });
    kit3->addEvent(9600, { KitEvent::PolyPressure, 49, 1.0f });
    Render r3; run(*kit3, r3, 48000);
    auto crash = hitOnce(49, 1.0f, v, 1.0);
    CHECK(rms(r3.l, 24000, 48000) < 0.05 * rms(crash.l, 24000, 48000), "crash choke");
}

static void testMuteSolo()
{
    auto v = withValues({ { "snare_solo", 1 } });
    auto r = hitOnce(36, 1.0f, v, 0.5);
    CHECK(peak(r.l) < 1e-4f, "solo snare: kick still heard %.5f", peak(r.l));
    auto v2 = withValues({ { "kick_mute", 1 } });
    auto r2 = hitOnce(36, 1.0f, v2, 0.5);
    CHECK(peak(r2.l) < 1e-4f, "muted kick heard");
    auto r3 = hitOnce(38, 1.0f, v2, 0.5);
    CHECK(peak(r3.l) > 0.05f, "mute kick silenced snare");
}

static void testMics()
{
    auto closeOnly = hitOnce(38, 1.0f, withValues({ { "oh", -60 }, { "room", -60 } }), 1.5);
    auto roomOnly = hitOnce(38, 1.0f, withValues({ { "close", -60 }, { "oh", -60 }, { "room", 0 } }), 1.5);
    auto ohOnly = hitOnce(38, 1.0f, withValues({ { "close", -60 }, { "room", -60 }, { "oh", 0 } }), 1.5);
    CHECK(peak(roomOnly.l) > 0.01f && peak(ohOnly.l) > 0.01f, "room/oh silent");
    // room tail is longer relative to its peak
    const double tailClose = rms(closeOnly.l, 24000, 36000) / peak(closeOnly.l);
    const double tailRoom = rms(roomOnly.l, 24000, 36000) / peak(roomOnly.l);
    CHECK(tailRoom > 3.0 * tailClose, "room tail %.5f vs close %.5f", tailRoom, tailClose);
    // overheads arrive after the close mic
    auto first = [](const std::vector<float>& x) { for (size_t i = 0; i < x.size(); ++i) if (std::abs(x[i]) > 1e-3f) return (int) i; return -1; };
    CHECK(first(ohOnly.l) > first(closeOnly.l) + 60, "OH arrival %d vs close %d", first(ohOnly.l), first(closeOnly.l));
    // perspective flips the stereo image of the hi-hat
    auto drummer = hitOnce(42, 1.0f, withValues({ { "oh", -60 }, { "room", -60 } }), 0.3);
    auto audience = hitOnce(42, 1.0f, withValues({ { "oh", -60 }, { "room", -60 }, { "perspective", 1 } }), 0.3);
    CHECK(rms(drummer.l, 0, 4800) > rms(drummer.r, 0, 4800) && rms(audience.r, 0, 4800) > rms(audience.l, 0, 4800), "perspective");
    // bleed: the snare close mic picks up the kick
    auto bleedOn = hitOnce(36, 1.0f, withValues({ { "oh", -60 }, { "room", -60 }, { "kick_mute", 0 }, { "kick_level", -60 } }), 0.5);
    auto bleedOff = hitOnce(36, 1.0f, withValues({ { "oh", -60 }, { "room", -60 }, { "kick_level", -60 }, { "bleed", 0 } }), 0.5);
    CHECK(rms(bleedOn.l, 0, 9600) > 1e-4 && rms(bleedOff.l, 0, 9600) < 1e-6, "bleed %.6f / %.6f", rms(bleedOn.l, 0, 9600), rms(bleedOff.l, 0, 9600));
    writeWav("mic_close", closeOnly.l, closeOnly.r, 48000);
    writeWav("mic_room", roomOnly.l, roomOnly.r, 48000);
    writeWav("mic_oh", ohOnly.l, ohOnly.r, 48000);
}

static void testSeparateOuts()
{
    auto v = withValues({ { "glue", 0 } });
    auto play = [&](unsigned mask, Render& r)
    {
        auto kit = makeKit(v);
        for (int i = 0; i < 4; ++i)
        {
            kit->addEvent(i * 6000, { KitEvent::NoteOn, 36, 0.9f });
            kit->addEvent(i * 6000 + 3000, { KitEvent::NoteOn, 38, 0.8f });
            kit->addEvent(i * 6000 + 1500, { KitEvent::NoteOn, 42, 0.7f });
            kit->addEvent(i * 6000 + 2000, { KitEvent::NoteOn, 45, 0.7f });
        }
        run(*kit, r, 48000, 512, mask);
    };
    Render all, split;
    play(0u, all);
    play(0x3Fu, split);
    CHECK(peak(split.l) < 1e-6f, "main not empty with every stem routed");
    double err = 0;
    for (size_t i = 0; i < all.l.size(); ++i)
    {
        float s = 0;
        for (int k = 0; k < kNumStems; ++k) s += split.aux[(size_t) (2 * k)][i];
        err = std::max(err, (double) std::abs(s - all.l[i]));
    }
    CHECK(err < 1e-4, "stems don't sum to the mix (%.6f)", err);
    for (int k = 0; k < kNumStems; ++k) CHECK(peak(split.aux[(size_t) (2 * k)]) > 1e-3f, "stem %d silent", k);
    // routed kick only: kick stem has the kick, main has the rest
    Render kickOnly;
    play(1u << ST_KICK, kickOnly);
    CHECK(peak(kickOnly.aux[0]) > 0.05f && peak(kickOnly.aux[2]) < 1e-6f, "single stem routing");
}

static void testGroove()
{
    auto v = withValues({ { "groove", 1 }, { "grooveplay", 1 } }); // Straight Rock
    auto kit = makeKit(v);
    Transport t; t.valid = true; t.playing = true; t.bpm = 120; t.ppq = 0;
    Render r;
    r.l.assign(96000, 0); r.r.assign(96000, 0);
    std::vector<std::vector<float>> aux(2 * kNumStems, std::vector<float>(512, 0));
    std::vector<float*> ptrs(2 + 2 * kNumStems);
    int firstStepSeen = -2;
    for (size_t i = 0; i < 96000; i += 512)
    {
        t.ppq = (double) i / 48000.0 * 2.0;
        kit->setTransport(t);
        ptrs[0] = r.l.data() + i; ptrs[1] = r.r.data() + i;
        for (int k = 0; k < 2 * kNumStems; ++k) ptrs[(size_t) (2 + k)] = aux[(size_t) k].data();
        kit->process(ptrs.data(), (int) std::min<size_t>(512, 96000 - i), 0);
        if (firstStepSeen == -2) firstStepSeen = kit->grooveStep.load();
    }
    CHECK(firstStepSeen >= 0, "groove step not reported");
    // at 120 bpm a quarter note is 24000 samples: kick on beat 1, snare on beat 2
    CHECK(rms(r.l, 0, 2400) > 0.01, "no hit on beat 1");
    CHECK(rms(r.l, 24000, 26400) > 0.01, "no hit on beat 2");
    writeWav("groove_straight_rock", r.l, r.r, 48000);

    // stopped transport: silence
    auto kit2 = makeKit(v);
    t.playing = false; kit2->setTransport(t);
    Render s; run(*kit2, s, 24000);
    CHECK(peak(s.l) < 1e-6f, "groove plays while stopped");

    // render each groove for listening (free-running clock, no host)
    if (!wavDir.empty())
        for (size_t gi = 1; gi < grooves().size(); ++gi)
        {
            auto vg = withValues({ { "groove", (float) gi }, { "grooveplay", 1 } });
            auto k = makeKit(vg);
            Render g; run(*k, g, 48000 * 8);
            writeWav("groove_" + std::to_string(gi), g.l, g.r, 48000);
        }
}

static void testHumanize()
{
    auto v = withValues({ { "humtime", 20 }, { "oh", -60 }, { "room", -60 } });
    auto kit = makeKit(v);
    kit->addEvent(1000, { KitEvent::NoteOn, 38, 1.0f });
    Render r; run(*kit, r, 9600);
    int first = -1;
    for (size_t i = 0; i < r.l.size(); ++i) if (std::abs(r.l[i]) > 1e-3f) { first = (int) i; break; }
    CHECK(first >= 1000 && first <= 1000 + 960 + 64, "humanize timing out of range: %d", first);
}

static void testSilenceAndReset()
{
    auto kit = makeKit(withValues({}));
    Render r; run(*kit, r, 48000);
    CHECK(peak(r.l) == 0.0f && peak(r.r) == 0.0f, "not silent with no input");
    kit->addEvent(0, { KitEvent::NoteOn, 49, 1.0f });
    kit->addEvent(0, { KitEvent::NoteOn, 51, 1.0f });
    kit->addEvent(0, { KitEvent::NoteOn, 46, 1.0f });
    kit->addEvent(0, { KitEvent::NoteOn, 43, 1.0f });
    run(*kit, r, 48000 * 14);
    CHECK(kit->activeVoices() == 0, "voices still active after 14 s: %d", kit->activeVoices());
    kit->addEvent(0, { KitEvent::NoteOn, 49, 1.0f });
    run(*kit, r, 4800);
    kit->addEvent(0, { KitEvent::AllOff, 0, 0 });
    run(*kit, r, 9600);
    CHECK(kit->activeVoices() == 0, "all-off left voices");
}

static void testSample()
{
    auto v = withValues({ { "oh", -60 }, { "room", -60 }, { "bleed", 0 } });
    auto kit = makeKit(v);
    SampleData s;
    s.sampleRate = 44100;
    s.data.resize(22050);
    for (size_t i = 0; i < s.data.size(); ++i) s.data[i] = 0.8f * (float) std::sin(2 * kPi * 220.0 * (double) i / 44100.0) * std::exp(-(float) i / 8000.0f);
    kit->setSample(D_SNARE, &s);
    kit->addEvent(0, { KitEvent::NoteOn, 38, 1.0f });
    Render r; run(*kit, r, 24000);
    const double f = strongestFreq(r.l, 0, 9600, 100, 500, 48000);
    CHECK(std::abs(f - 220.0) < 6.0, "sample pitch %.1f", f);
    kit->setSample(D_SNARE, nullptr);
}

static void testFuzz()
{
    const double rates[] = { 44100, 48000, 88200, 96000, 192000 };
    std::mt19937 gen(7);
    std::uniform_real_distribution<float> u(0, 1);
    for (double sr : rates)
    {
        auto v = defaultValues();
        const auto& defs = paramDefs();
        for (size_t i = 0; i < v.size(); ++i)
            if (i != G_GROOVE_PLAY && i != G_HUM_TIME) v[i] = defs[i].min + u(gen) * (defs[i].max - defs[i].min);
        for (int d = 0; d < kNumDrums; ++d) { v[(size_t) drumParam(d, P_MUTE)] = 0; v[(size_t) drumParam(d, P_SOLO)] = 0; }
        auto kit = makeKit(v, sr, 1024);
        Render r;
        const size_t n = (size_t) (sr * 3);
        for (int e = 0; e < 300; ++e)
            kit->addEvent((int) (u(gen) * 0.9f * (float) n), { KitEvent::NoteOn, 35 + (int) (u(gen) * 25), u(gen) });
        run(*kit, r, n, 1024);
        CHECK(finite(r.l) && finite(r.r), "fuzz not finite at %.0f", sr);
        CHECK(peak(r.l) < 100.0f, "fuzz peak %.2f at %.0f", peak(r.l), sr);
    }
}

static void testPresets()
{
    for (const auto& p : factoryPresets())
    {
        auto v = presetValues(p);
        auto kit = makeKit(v);
        for (int i = 0; i < 8; ++i) kit->addEvent(i * 3000, { KitEvent::NoteOn, noteForArt(i % kNumArts), 0.9f });
        Render r; run(*kit, r, 48000);
        const float pk = std::max(peak(r.l), peak(r.r));
        CHECK(finite(r.l) && pk > 0.02f && pk < 2.0f, "preset %s peak %.3f", p.name.c_str(), pk);
    }
}

static void testCpu()
{
    auto v = withValues({ { "groove", 11 }, { "grooveplay", 1 }, { "roomcomp", 50 }, { "glue", 30 } });
    auto kit = makeKit(v, 48000, 256);
    Render r;
    const auto t0 = std::chrono::steady_clock::now();
    run(*kit, r, 48000 * 10, 256, 0);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("  10 s of Funk 16ths rendered in %.3f s (%.1f%% of real time)\n", secs, secs * 10.0);
    CHECK(secs < 10.0, "slower than real time");
}

int main(int argc, char** argv)
{
    if (argc > 1) wavDir = argv[1];
    testParams();
    testGrooves();
    testEveryArticulation();
    testCharacter();
    testRoundRobin();
    testHatChoke();
    testMuteSolo();
    testMics();
    testSeparateOuts();
    testGroove();
    testHumanize();
    testSilenceAndReset();
    testSample();
    testFuzz();
    testPresets();
    testCpu();
    std::printf(failures ? "%d FAILURE(S)\n" : "All engine tests passed\n", failures);
    return failures ? 1 : 0;
}
