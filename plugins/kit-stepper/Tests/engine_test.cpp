// Engine tests: no JUCE needed.
#include "Engine/Sampler.h"
#include "Engine/Sequencer.h"
#include "Presets.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

using namespace ks;

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

struct Played { long long at; int channel, velocity; };

// Runs the sequencer from `from` for `quarters` beats in `block`-sized pieces.
static std::vector<Played> play(const Bank& bank, SeqSettings s, double quarters, int block, double from = 0.0,
                                int switchTo = -1, double switchAt = 0.0)
{
    const double sr = 48000.0, bpm = 120.0, qps = bpm / 60.0 / sr;
    auto seq = std::make_unique<Sequencer>();
    seq->prepare(sr);
    std::vector<Hit> hits(Sequencer::kMaxHits);
    std::vector<Played> out;
    const long long total = (long long) std::llround(quarters / qps);
    for (long long done = 0; done < total; done += block)
    {
        const int n = (int) std::min<long long>(block, total - done);
        const double pos = from + done * qps;
        if (switchTo >= 0 && pos >= switchAt) s.pattern = switchTo;
        const int got = seq->process(bank, s, pos, bpm, n, hits.data());
        for (int i = 0; i < got; ++i)
        {
            CHECK(hits[(size_t) i].offset >= 0 && hits[(size_t) i].offset < n);
            out.push_back({ done + hits[(size_t) i].offset, hits[(size_t) i].channel, hits[(size_t) i].velocity });
        }
    }
    return out;
}

static void timing()
{
    Bank bank {};
    for (int i = 0; i < 16; ++i) bank[0].cells[0][(size_t) i] = kHard;
    SeqSettings s;
    for (int block : { 17, 64, 512, 4096 })
    {
        const auto e = play(bank, s, 8.0, block);
        CHECK(e.size() == 32);
        for (size_t i = 0; i < e.size(); ++i) CHECK(std::llabs(e[i].at - (long long) i * 6000) <= 1);
    }
    // shuffle delays every second step only, and only when the pattern has it on
    s.shuffle = 0.5;
    CHECK(play(bank, s, 4.0, 256)[1].at == 6000);
    bank[0].shuffle = true;
    const auto sw = play(bank, s, 4.0, 256);
    CHECK(sw.size() == 16);
    CHECK(std::llabs(sw[1].at - 7500) <= 1);
    CHECK(std::llabs(sw[2].at - 12000) <= 1);
    // starting mid-song keeps the pattern in phase with the bar
    Bank one {};
    one[0].cells[2][4] = kMedium;
    const auto mid = play(one, SeqSettings(), 4.0, 128, 4.0);
    CHECK(mid.size() == 1 && std::llabs(mid[0].at - 24000) <= 1 && mid[0].velocity == 90);
}

static void flamAndLength()
{
    Bank bank {};
    bank[0].cells[1][0] = kHard | kFlam;
    SeqSettings s;
    s.flamMs = 30.0;
    const auto e = play(bank, s, 4.0, 100); // the second hit crosses several blocks
    CHECK(e.size() == 2 && e[1].at - e[0].at == 1440);

    bank[0].cells[1][0] = kSoft;
    bank[0].length = 64;
    bank[0].cells[1][63] = kSoft;
    CHECK(play(bank, SeqSettings(), 16.0, 512).size() == 2);
    bank[0].length = 3; // polymetric: repeats every three sixteenths
    CHECK(play(bank, SeqSettings(), 3.0, 512).size() == 4);
}

static void patternChange()
{
    Bank bank {};
    bank[0].cells[0][0] = kHard;
    bank[1].cells[1][0] = kHard;
    // asked for half way through bar 1: lands on the downbeat of bar 2
    const auto e = play(bank, SeqSettings(), 12.0, 512, 0.0, 1, 2.0);
    CHECK(e.size() == 3);
    CHECK(e[0].channel == 0 && e[1].channel == 1 && e[2].channel == 1);
    CHECK(std::llabs(e[1].at - 96000) <= 1);
}

static void storageAndTools()
{
    for (int i = 0; i < numFactoryPresets(); ++i)
    {
        const auto bank = factoryBank(factoryPreset(i));
        Bank back {};
        CHECK(decodeBank(encodeBank(bank), back));
        for (int p = 0; p < kPatterns; ++p) CHECK(back[(size_t) p] == bank[(size_t) p]);
        for (const auto& c : factoryPreset(i).channels) CHECK(c.sound >= 0 && c.sound < kNumBuiltIns);
    }
    Bank junk {};
    CHECK(! decodeBank("nonsense", junk));
    decodeBank("KS1|999,99,7,3333", junk);
    CHECK(junk[0].length == kMaxSteps && junk[0].resolution == kNumResolutions - 1);

    Pattern p = factoryBank(factoryPreset(0))[0];
    const Pattern original = p;
    shiftPattern(p, 3);
    shiftPattern(p, -3);
    CHECK(p == original);
    shiftChannel(p, 0, 1);
    CHECK(p.cells[0][1] == kHard && p.cells[0][0] == kOff);
    p = original;
    doublePattern(p);
    CHECK(p.length == 32 && p.cells[0][16] == p.cells[0][0]);
    alterPattern(p, 5);
    int before = 0, after = 0;
    Pattern d = original;
    doublePattern(d);
    for (int i = 0; i < 32; ++i) { before += d.cells[0][(size_t) i] != 0; after += p.cells[0][(size_t) i] != 0; }
    CHECK(before == after);
    randomizePattern(p, 9);
    CHECK(! p.isEmpty());

    ExportSettings ex;
    for (int c = 0; c < kChannels; ++c) { ex.note[(size_t) c] = 36 + c; ex.audible[(size_t) c] = true; }
    const auto midi = exportMidiFile(original, ex);
    CHECK(midi.size() > 40 && midi[0] == 'M' && midi[1] == 'T' && midi[midi.size() - 3] == 0xff);
}

static void sound()
{
    for (int i = 0; i < kNumBuiltIns; ++i)
    {
        const auto s = renderBuiltIn(i);
        float peak = 0;
        for (float x : s->left) { CHECK(std::isfinite(x)); peak = std::max(peak, std::abs(x)); }
        CHECK(s->length() > 1000 && peak > 0.6f && peak <= 0.71f);
    }

    const auto kick = renderBuiltIn(0);
    Channel ch;
    ch.prepare(44100.0);
    auto run = [&ch, &kick](ChannelSettings s, float vel, int gate = -1) {
        ch.reset();
        ch.trigger(kick.get(), s, vel, gate);
        std::vector<float> l(44100, 0.0f), r(44100, 0.0f);
        for (int i = 0; i < 44100; i += 100) ch.render(&l[(size_t) i], &r[(size_t) i], 100, s);
        float el = 0, er = 0;
        int last = 0;
        for (int i = 0; i < 44100; ++i)
        {
            CHECK(std::isfinite(l[(size_t) i]) && std::isfinite(r[(size_t) i]));
            el += l[(size_t) i] * l[(size_t) i];
            er += r[(size_t) i] * r[(size_t) i];
            if (std::abs(l[(size_t) i]) + std::abs(r[(size_t) i]) > 1.0e-4f) last = i;
        }
        return std::array<float, 3> { el, er, (float) last };
    };
    ChannelSettings base;
    const auto full = run(base, 1.0f);
    CHECK(full[0] > 1.0f && std::abs(full[0] - full[1]) < 0.01f * full[0]);
    CHECK(run(base, 0.3f)[0] < full[0] * 0.5f);
    auto s = base; s.velocity = -1.0f;
    CHECK(run(s, 0.3f)[0] > run(s, 1.0f)[0]);
    s = base; s.pan = -1.0f;
    CHECK(run(s, 1.0f)[1] < 1.0e-6f);
    s = base; s.length = 0.3f;
    CHECK(run(s, 1.0f)[2] < full[2] * 0.6f);
    s = base; s.pitch = 12.0f;
    CHECK(run(s, 1.0f)[2] < full[2] * 0.7f);
    s = base; s.gate = true;
    CHECK(run(s, 1.0f, 2000)[2] < 2000 + 600);
    s = base; s.levelDb = -48.0f;
    CHECK(run(s, 1.0f)[0] < 1.0e-6f);
    s = base; s.tone = 1.0f; s.start = 0.5f;
    run(s, 1.0f);

    // choke silences a ringing voice
    ch.reset();
    ch.trigger(kick.get(), base, 1.0f, -1);
    std::vector<float> l(2000, 0.0f), r(2000, 0.0f);
    ch.render(l.data(), r.data(), 100, base);
    ch.choke();
    ch.render(l.data() + 100, r.data() + 100, 1900, base);
    CHECK(! ch.active());
}

int main()
{
    timing();
    flamAndLength();
    patternChange();
    storageAndTools();
    sound();
    std::printf(failures == 0 ? "All engine tests passed\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
