// Stack Step engine tests (no JUCE).
#include "Engine/StackEngine.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

using namespace ss;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

struct Got { double beat; Event e; };

// Play `beats` beats in blocks of `block` samples at 120 bpm / 48 kHz.
static std::vector<Got> play(const Bank& b, const Settings& s, double beats, int block = 512, Sequencer* keep = nullptr,
                             double start = 0.0) {
    auto own = std::make_unique<Sequencer>();
    Sequencer& q = keep ? *keep : *own;
    if (!keep) q.reset();
    auto ev = std::make_unique<EventList>();
    const double bps = 120.0 / 60.0 / 48000.0;
    std::vector<Got> out;
    const int64_t total = (int64_t) std::llround(beats / bps);
    for (int64_t pos = 0; pos < total; pos += block) {
        const int n = (int) std::min<int64_t>(block, total - pos);
        ev->clear();
        q.process(b, s, start + (double) pos * bps, bps, n, *ev);
        for (int i = 0; i < ev->n; ++i) out.push_back({ start + (double) (pos + ev->e[(size_t) i].offset) * bps, ev->e[(size_t) i] });
    }
    return out;
}
static std::vector<Got> ons(const std::vector<Got>& g) {
    std::vector<Got> r;
    for (auto& x : g) if (x.e.type == Event::NoteOn) r.push_back(x);
    return r;
}
static std::vector<Got> offs(const std::vector<Got>& g) {
    std::vector<Got> r;
    for (auto& x : g) if (x.e.type == Event::NoteOff) r.push_back(x);
    return r;
}
static bool near(double a, double b, double tol = 0.001) { return std::abs(a - b) < tol; }
static Bank oneRiff(const char* riff) {
    Bank b;
    b.patterns[0].vars[0] = parseRiff(riff, 0, 0);
    for (auto& l : b.patterns[0].lanes) l.target = LaneOff;
    return b;
}

int main() {
    // chord on a step, gate length
    {
        auto g = play(oneRiff("0,2,4/g50 . . ."), Settings(), 2.0);
        CHECK(ons(g).size() == 6);                       // 1-beat loop, twice
        CHECK(ons(g)[0].e.data1 == 48 && ons(g)[1].e.data1 == 52 && ons(g)[2].e.data1 == 55);
        CHECK(near(offs(g)[0].beat, 0.125));
        CHECK(near(ons(g)[3].beat, 1.0));
    }
    // ties lengthen the previous step, and do not retrigger
    {
        auto g = play(oneRiff("0/g100 ~ ~ ."), Settings(), 1.0);
        CHECK(ons(g).size() == 1);
        CHECK(offs(g).size() == 1 && near(offs(g)[0].beat, 0.75));
    }
    // repeats cut the step
    {
        auto g = play(oneRiff("0/r4/g50 . . ."), Settings(), 1.0);
        CHECK(ons(g).size() == 4);
        CHECK(near(ons(g)[1].beat, 0.0625) && near(ons(g)[3].beat, 0.1875));
    }
    // arpeggio spreads the chord across the step
    {
        auto g = play(oneRiff("4,0,2/a2 . . ."), Settings(), 1.0);
        CHECK(ons(g).size() == 3);
        CHECK(ons(g)[0].e.data1 == 55 && ons(g)[1].e.data1 == 52 && ons(g)[2].e.data1 == 48);
    }
    // strum staggers the notes but keeps one release
    {
        auto g = play(oneRiff("0,2,4/s1/g100 . . ."), Settings(), 1.0);
        CHECK(ons(g).size() == 3 && ons(g)[1].beat > ons(g)[0].beat && ons(g)[2].beat > ons(g)[1].beat);
    }
    // nudge, swing
    {
        auto g = play(oneRiff(". 0/n-50 . ."), Settings(), 1.0);
        CHECK(ons(g).size() == 1 && near(ons(g)[0].beat, 0.125));
        Settings s; s.swing = 1.0;
        g = play(oneRiff("0 0 0 0"), s, 1.0);
        CHECK(near(ons(g)[1].beat, 0.375) && near(ons(g)[2].beat, 0.5));
    }
    // chance: every pass condition and percentages
    {
        auto g = play(oneRiff("0/c6 2/c7 . ."), Settings(), 4.0);    // 1 of 2, 2 of 2
        CHECK(ons(g).size() == 4);
        CHECK(near(ons(g)[0].beat, 0.0) && near(ons(g)[1].beat, 1.25));
        g = play(oneRiff("0/c3 0/c3 0/c3 0/c3"), Settings(), 100.0);
        CHECK(ons(g).size() > 150 && ons(g).size() < 250);
        Settings none; none.density = 0.0;
        CHECK(ons(play(oneRiff("0 0 0 0"), none, 4.0)).empty());
    }
    // directions
    {
        auto notes = [](int dir, int count) {
            Bank b = oneRiff("0 1 2 3");
            b.patterns[0].vars[0].direction = dir;
            auto g = ons(play(b, Settings(), count * 0.25));
            std::vector<int> r;
            for (auto& x : g) r.push_back(x.e.data1);
            return r;
        };
        CHECK((notes(Forward, 5) == std::vector<int> { 48, 50, 52, 53, 48 }));
        CHECK((notes(Reverse, 5) == std::vector<int> { 53, 52, 50, 48, 53 }));
        CHECK((notes(PingPong, 8) == std::vector<int> { 48, 50, 52, 53, 52, 50, 48, 50 }));
        CHECK((notes(Pendulum, 9) == std::vector<int> { 48, 50, 52, 53, 53, 52, 50, 48, 48 }));
        CHECK(notes(RandomOrder, 64).size() == 64 && notes(RandomOrder, 16) == notes(RandomOrder, 16));
        CHECK(notes(Wander, 32).size() == 32);
    }
    // transpose: chromatic keyboard shift, in-key shift and knob
    {
        Settings s; s.keyShift = 2; s.transpose = 12;
        CHECK(ons(play(oneRiff("2 . . ."), s, 1.0))[0].e.data1 == 52 + 14);
        s.keyShiftInScale = true; s.transpose = 0; s.keyShift = 4;
        CHECK(ons(play(oneRiff("2 . . ."), s, 1.0))[0].e.data1 == 55);       // two scale degrees up: E to G
    }
    // every note-on gets exactly one note-off, whatever the block size; block size does not change timing
    {
        const char* riff = "0,2,4/g300 0/r3 ~ 7,9/a3 4/g1600 . 0/s2/n30 1/c4";
        auto a = play(oneRiff(riff), Settings(), 16.0, 64);
        auto b = play(oneRiff(riff), Settings(), 16.0, 4096);
        CHECK(ons(a).size() == ons(b).size());
        for (size_t i = 0; i < ons(a).size() && i < ons(b).size(); ++i)
            CHECK(near(ons(a)[i].beat, ons(b)[i].beat, 0.0005) && ons(a)[i].e.data1 == ons(b)[i].e.data1);
        auto q = std::make_unique<Sequencer>();
        q->reset();
        Bank bank = oneRiff(riff);
        auto g = play(bank, Settings(), 7.3, 512, q.get());
        auto ev = std::make_unique<EventList>();
        q->stop(*ev, 0);
        for (int i = 0; i < ev->n; ++i) g.push_back({ 7.3, ev->e[(size_t) i] });
        std::vector<int> held(128, 0);
        for (auto& x : g) {
            if (x.e.type == Event::NoteOn) { CHECK(held[(size_t) x.e.data1] == 0); ++held[(size_t) x.e.data1]; }
            if (x.e.type == Event::NoteOff) { CHECK(held[(size_t) x.e.data1] == 1); --held[(size_t) x.e.data1]; }
        }
        for (int h : held) CHECK(h == 0);
    }
    // pattern switches wait for the loop end; auto switch walks the variations
    {
        Bank b = oneRiff("0 0 0 0");
        b.patterns[1].vars[0] = parseRiff("7 7 7 7", 0, 0);
        auto q = std::make_unique<Sequencer>();
        q->reset();
        Settings s;
        play(b, s, 0.5, 512, q.get());
        s.pattern = 1;
        auto g = ons(play(b, s, 1.0, 512, q.get(), 0.5));
        CHECK(g.size() == 4 && g[0].e.data1 == 48 && g[1].e.data1 == 48 && g[2].e.data1 == 60);

        b.patterns[0].vars[1] = parseRiff("1 1", 0, 0);
        b.patterns[0].vars[2] = parseRiff("2 2", 0, 0);
        b.patterns[0].vars[3] = parseRiff("3 3", 0, 0);
        Settings n; n.autoSwitch = SwitchNext;
        g = ons(play(b, n, 2.5));
        CHECK(g.size() == 10 && g[4].e.data1 == 50 && g[6].e.data1 == 52 && g[8].e.data1 == 53);
        CHECK(variationFor(SwitchPairs, 2, 1, 1) == 3 && variationFor(SwitchAAAB, 0, 3, 1) == 1);
    }
    // control lanes: values, lag glide, bend restored on stop
    {
        Bank b = oneRiff("0/x0 . 0/x127 .");
        b.patterns[0].lanes[0] = Lane { LaneCC, 74, 100 };
        auto g = play(b, Settings(), 1.0);
        int count = 0, last = -1;
        for (auto& x : g) if (x.e.type == Event::Control) { CHECK(x.e.data1 == 74 && x.e.value >= last); last = x.e.value; ++count; }
        CHECK(count > 20 && last == 127);
        b.patterns[0].lanes[0] = Lane { LaneBend, 0, 0 };
        auto q = std::make_unique<Sequencer>();
        q->reset();
        play(b, Settings(), 0.6, 512, q.get());
        auto ev = std::make_unique<EventList>();
        q->stop(*ev, 0);
        bool centred = false;
        for (int i = 0; i < ev->n; ++i) if (ev->e[(size_t) i].type == Event::Bend) centred = ev->e[(size_t) i].value == 8192;
        CHECK(centred);
    }
    // step recording: held notes stack, release advances, rest, tie
    {
        Variation v; v.length = 8;
        Recorder r;
        r.stepNoteOn(v, 60, 90); r.stepNoteOn(v, 64, 90);
        r.stepNoteOff(v, 60); r.stepNoteOn(v, 67, 90);
        r.stepNoteOff(v, 64); r.stepNoteOff(v, 67);
        CHECK(v.steps[0].count == 3 && v.steps[0].velocity == 90 && r.getCursor() == 1);
        r.rest(v);
        CHECK(r.getCursor() == 2);
        r.stepNoteOn(v, 62, 100); r.tie(v); r.tie(v); r.stepNoteOff(v, 62);
        CHECK(v.steps[3].tie && v.steps[4].tie && r.getCursor() == 5);
        r.liveNoteOn(v, 6, 6.0, 72, 110);
        r.liveNoteOff(v, 7.5, 72);
        CHECK(v.steps[6].has(72) && v.steps[6].gate == 150);
    }
    // editing
    {
        Variation v = parseRiff("0 1 2 3", 0, 0);
        rotate(v, 1);
        CHECK(v.steps[0].notes[0] == 53 && v.steps[1].notes[0] == 48);
        rotate(v, -1);
        CHECK(v.steps[0].notes[0] == 48);
        transposeSteps(v, 1, true, 0, 0);
        CHECK(v.steps[2].notes[0] == 53);
        transposeSteps(v, -12, false, 0, 0);
        CHECK(v.steps[2].notes[0] == 41);
        Step s;
        applyShape(s, 4, 60, 0, 0);
        CHECK(s.count == 4 && s.has(64) && s.has(67) && s.has(71));
        randomize(v, 2, 1, 48, 99, true);
        for (int i = 0; i < v.length; ++i)
            for (int n = 0; n < v.steps[(size_t) i].count; ++n) CHECK(inScale(v.steps[(size_t) i].notes[(size_t) n], 2, 1));
        alterPitches(v, 2, 1, 7);
        CHECK(snapToScale(61, 0, 0) == 60);
        for (int i = 0; i < 40; ++i) s.add(20 + i);
        CHECK(s.count == kMaxNotes);
    }
    // state and MIDI export
    {
        Bank b = oneRiff("0,2,4/v77/g120/r2/c3/a1/s2/n-12/x5/y90 ~ . 7");
        b.patterns[5].root = 3; b.patterns[5].vars[2].length = 31; b.patterns[5].vars[2].direction = Wander;
        const auto text = writeBank(b);
        Bank c;
        CHECK(readBank(text, c));
        CHECK(writeBank(c) == text);
        CHECK(!readBank("nonsense", c));
        const auto mid = exportMidi(b, Settings(), 2, 120.0);
        CHECK(mid.size() > 30 && mid[0] == 'M' && mid[14] == 'M');
        int on = 0, off = 0;
        for (size_t i = 22; i + 2 < mid.size(); ++i) { if (mid[i] == 0x90) ++on; if (mid[i] == 0x80) ++off; }
        CHECK(on > 0 && on == off);
    }
    std::printf(failures ? "%d checks failed\n" : "all engine tests passed\n", failures);
    return failures ? 1 : 0;
}
