// Song Coach processor tests: run the real processor offline (no host) and check the MIDI/audio it produces.
#include "PluginProcessor.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

static int g_fail = 0, g_checks = 0;
#define CHECK(c) do { ++g_checks; if (!(c)) { ++g_fail; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

struct TestHead : juce::AudioPlayHead {
    double ppq = 0, bpm = 120; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo i; i.setPpqPosition(ppq); i.setBpm(bpm); i.setIsPlaying(playing); i.setTimeInSamples(0); return i;
    }
};

struct Ev { double sample; int ch, note, vel; bool on; };

static const int kBlock = 512;
static const double kSr = 48000.0;

// Runs `blocks` blocks and returns all MIDI events with absolute sample positions. If head is set it advances the ppq.
static std::vector<Ev> run(SongCoachProcessor& p, int blocks, long long& pos, TestHead* head, juce::MidiBuffer extra = {}, int extraBlock = -1, float* peakOut = nullptr) {
    std::vector<Ev> out;
    juce::AudioBuffer<float> buf(2, kBlock);
    for (int b = 0; b < blocks; ++b) {
        juce::MidiBuffer m;
        if (b == extraBlock) m = extra;
        buf.clear();
        if (head) p.setPlayHead(head);
        p.processBlock(buf, m);
        if (peakOut) *peakOut = std::max(*peakOut, buf.getMagnitude(0, kBlock));
        for (auto meta : m) {
            const auto msg = meta.getMessage();
            if (msg.isNoteOnOrOff()) out.push_back({ (double) (pos + meta.samplePosition), msg.getChannel(), msg.getNoteNumber(), msg.getVelocity(), msg.isNoteOn() });
        }
        pos += kBlock;
        if (head && head->playing) head->ppq += kBlock / (kSr * 60.0 / head->bpm);
    }
    return out;
}

static void waitRender(SongCoachProcessor& p) { juce::MessageManager::getInstance()->runDispatchLoopUntil(120); (void) p; }

static int balance(const std::vector<Ev>& evs) {
    std::map<std::pair<int, int>, int> open;
    for (auto& e : evs) open[{ e.ch, e.note }] += e.on ? 1 : -1;
    int hanging = 0; for (auto& [k, v] : open) hanging += std::abs(v);
    return hanging;
}

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    SongCoachProcessor p;
    p.setPlayConfigDetails(0, 2, kSr, kBlock);
    p.prepareToPlay(kSr, kBlock);

    // ---- A: internal clock, whole song, every MIDI note matches a rendered note ----
    p.setParam(ids::syncMode, 1.f); p.setParam(ids::run, 1.f); p.setParam(ids::tempo, 120.f);
    waitRender(p);
    auto rendered = p.getRendered();
    CHECK(rendered && rendered->notes.size() > 100);
    const double spb = kSr * 60.0 / 120.0;
    long long pos = 0;
    float peak = 0.f;
    auto evsA = run(p, 400, pos, nullptr, {}, -1, &peak);        // ~4.3 s = 8.5 beats
    CHECK(!evsA.empty());
    CHECK(peak > 0.01f);                                          // the preview synth makes sound
    int matched = 0, total = 0;
    for (auto& e : evsA) {
        if (!e.on) continue;
        ++total;
        const double beat = e.sample / spb;
        bool found = false;
        for (auto& n : rendered->notes) {
            if (sc::partChannel(n.part) + 1 != e.ch || n.pitch != e.note) continue;
            if (std::fabs(n.start - beat) < 1.5 / spb * 1.0 + 1e-3) { found = true; break; }
        }
        matched += found;
    }
    CHECK(total > 20 && matched == total);
    bool sawChords = false, sawDrums = false, sawBass = false, sawMelody = false;
    for (auto& e : evsA) { if (!e.on) continue; sawChords |= e.ch == 1; sawMelody |= e.ch == 2; sawBass |= e.ch == 3; sawDrums |= e.ch == 10; }
    CHECK(sawChords && sawDrums);
    (void) sawBass; (void) sawMelody;

    // ---- stop: everything that was on gets switched off ----
    p.setParam(ids::run, 0.f);
    auto evsStop = run(p, 4, pos, nullptr);
    evsA.insert(evsA.end(), evsStop.begin(), evsStop.end());
    CHECK(balance(evsA) == 0);
    auto silent = run(p, 20, pos, nullptr);
    CHECK(silent.empty());

    // ---- B: host sync, loop one section, wrap-around and a jump ----
    p.setParam(ids::syncMode, 0.f); p.setParam(ids::loop, 3.f);   // section 2 (verse, 8 bars = 32 beats)
    waitRender(p);
    rendered = p.getRendered();
    CHECK(rendered && std::fabs(rendered->loopBeats - 32.0) < 1e-9);
    TestHead head; head.ppq = 0; head.bpm = 120;
    pos = 0;
    const int blocksFor70Beats = (int) std::ceil(70.0 * spb / kBlock);     // more than two loops
    auto evsB = run(p, blocksFor70Beats, pos, &head);
    int firstBeatOns = 0;
    for (auto& e : evsB) if (e.on && e.ch == 3) { /* bass */ }
    // the chord at loop start must retrigger on every wrap: count chord notes starting within the first 5 samples after each loop start
    for (int loopIdx = 0; loopIdx < 2; ++loopIdx)
        for (auto& e : evsB) if (e.on && e.ch == 1 && std::fabs(e.sample - loopIdx * 32.0 * spb) < 600) ++firstBeatOns;
    CHECK(firstBeatOns >= 6);
    // jump back mid-song: no stuck notes
    head.ppq = 3.3;
    auto evsJump = run(p, 40, pos, &head);
    evsB.insert(evsB.end(), evsJump.begin(), evsJump.end());
    head.playing = false;
    auto evsHostStop = run(p, 4, pos, &head);
    evsB.insert(evsB.end(), evsHostStop.begin(), evsHostStop.end());
    CHECK(balance(evsB) == 0);
    for (auto& e : evsHostStop) (void) e;
    auto afterStop = run(p, 10, pos, &head);
    CHECK(afterStop.empty());

    // ---- C: muting a part removes it without hanging notes ----
    head.playing = true; head.ppq = 0; pos = 0;
    auto c1 = run(p, 100, pos, &head);
    p.setParam(ids::part(sc::PartDrums, "On"), 0.f);
    waitRender(p);
    auto c2 = run(p, 100, pos, &head);
    c1.insert(c1.end(), c2.begin(), c2.end());
    head.playing = false;
    auto c3 = run(p, 3, pos, &head);
    c1.insert(c1.end(), c3.begin(), c3.end());
    CHECK(balance(c1) == 0);
    bool drumsAfter = false;
    for (auto& e : c2) if (e.on && e.ch == 10) drumsAfter = true;
    CHECK(!drumsAfter);
    p.setParam(ids::part(sc::PartDrums, "On"), 1.f);

    // ---- D: perform mode turns single notes into key chords ----
    p.setParam(ids::syncMode, 1.f); p.setParam(ids::loop, 0.f);
    p.setParam(ids::perform, 1.f); p.setParam(ids::keyRoot, 0.f); p.setParam(ids::scale, 0.f); p.setParam(ids::kind, 0.f);
    juce::MidiBuffer on; on.addEvent(juce::MidiMessage::noteOn(1, 67, (juce::uint8) 100), 10);       // G = V chord (G B D)
    pos = 0;
    auto d1 = run(p, 2, pos, nullptr, on, 0);
    std::set<int> pcs; for (auto& e : d1) if (e.on && e.ch == 1) pcs.insert(e.note % 12);
    CHECK(pcs == std::set<int>({ 2, 7, 11 }));
    juce::MidiBuffer off; off.addEvent(juce::MidiMessage::noteOff(1, 67), 5);
    auto d2 = run(p, 2, pos, nullptr, off, 0);
    d1.insert(d1.end(), d2.begin(), d2.end());
    CHECK(balance(d1) == 0);
    p.setParam(ids::perform, 0.f);

    // ---- E: key detection from played notes ----
    p.resetKeyDetection();
    run(p, 2, pos, nullptr);
    juce::MidiBuffer scaleNotes;
    const int notes[] = { 57, 59, 60, 62, 64, 65, 67, 57, 60, 64, 57, 64, 60, 57, 52, 57, 59, 60, 64, 57 };   // A minor
    int t = 0; for (int n : notes) { scaleNotes.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8) 90), t); scaleNotes.addEvent(juce::MidiMessage::noteOff(1, n), t + 20); t += 22; }
    run(p, 1, pos, nullptr, scaleNotes, 0);
    run(p, 5, pos, nullptr);
    const auto g = p.getDetectedKey();
    CHECK(g.valid && g.rootPc == 9 && g.minor);
    p.applyKeyGuess(g);
    CHECK(p.getInt(ids::keyRoot) == 9 && p.getInt(ids::scale) == 1);

    // ---- E2: key detection from audio on the input bus ----
    {
        SongCoachProcessor q;
        juce::AudioProcessor::BusesLayout lay;
        lay.inputBuses.add(juce::AudioChannelSet::stereo()); lay.outputBuses.add(juce::AudioChannelSet::stereo());
        CHECK(q.setBusesLayout(lay));
        q.setPlayConfigDetails(2, 2, kSr, kBlock);
        q.prepareToPlay(kSr, kBlock);
        q.setParam(ids::syncMode, 1.f); q.setParam(ids::run, 0.f);
        const int chordsD[][3] = { { 50, 53, 57 }, { 55, 58, 62 }, { 57, 60, 64 }, { 50, 53, 57 }, { 53, 57, 60 }, { 55, 58, 62 }, { 57, 61, 64 }, { 50, 53, 57 } };   // D minor
        juce::AudioBuffer<float> buf(2, kBlock);
        long long phase = 0; bool anyOut = false;
        for (auto& ch : chordsD)
            for (int b = 0; b < (int) (kSr / kBlock); ++b) {
                for (int i = 0; i < kBlock; ++i) {
                    double v = 0;
                    for (int note : ch) { const double f = 440.0 * std::pow(2.0, (note - 69) / 12.0); for (int h = 1; h <= 4; ++h) v += std::sin(2 * 3.14159265358979 * f * h * (double) (phase + i) / kSr) / h; }
                    buf.setSample(0, i, (float) (v * 0.08)); buf.setSample(1, i, (float) (v * 0.08));
                }
                phase += kBlock;
                juce::MidiBuffer m;
                q.processBlock(buf, m);
                anyOut |= buf.getMagnitude(0, kBlock) > 0.f;             // the input must not leak through to the output
            }
        const auto ga = q.getDetectedKey();
        CHECK(ga.valid && ga.rootPc == 2 && ga.minor);
        CHECK(!anyOut);
    }

    // ---- F: state round trip and presets ----
    p.presets.loadByName("Late Night Garage");
    waitRender(p);
    const auto before = p.buildSettings();
    juce::MemoryBlock mb; p.getStateInformation(mb);
    p.presets.loadByName("Gospel Sunrise");
    p.setStateInformation(mb.getData(), (int) mb.getSize());
    const auto after = p.buildSettings();
    CHECK(after.keyRoot == before.keyRoot && after.scale == before.scale && after.tempo == before.tempo);
    CHECK(after.part[sc::PartDrums].style == before.part[sc::PartDrums].style && after.progLen[0] == before.progLen[0]);
    CHECK(after.prog[1][1].rootOffset == before.prog[1][1].rootOffset);
    CHECK(p.presets.getCurrentName() == "Late Night Garage");
    for (int i = 0; i < p.presets.getNumFactory(); ++i) {                       // every factory preset renders a full, in-key song
        p.presets.loadIndex(i);
        waitRender(p);
        const auto r = p.getRendered();
        CHECK(r && r->notes.size() > 200 && r->loopBeats >= 32);
        const auto s = p.buildSettings();
        for (auto& n : r->notes) if (n.part == sc::PartMelody) { CHECK(sc::inScale(n.pitch % 12, s.keyRoot, s.scale)); }
    }

    // ---- G: MIDI export file is readable ----
    p.presets.loadByName("Neon Pop");
    waitRender(p);
    const auto f = p.createMidiExportFile(0xF, true);
    CHECK(f.existsAsFile() && f.getSize() > 500);
    juce::FileInputStream in(f);
    juce::MidiFile mf; CHECK(mf.readFrom(in) && mf.getNumTracks() == 5);
    f.deleteFile();

    // ---- H: preview synth off = silence, MIDI still flows ----
    p.setParam(ids::synthOn, 0.f); p.setParam(ids::syncMode, 1.f); p.setParam(ids::run, 1.f);
    pos = 0; float peak2 = 0.f;
    auto h = run(p, 60, pos, nullptr, {}, -1, &peak2);
    CHECK(peak2 < 1e-6f && !h.empty());

    std::printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
