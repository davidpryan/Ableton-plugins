#include "Engine/SeqEngine.h"
#include <cstdio>
#include <cstdlib>
using namespace stackroll;

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf ("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

// Run the engine over [0, ppqEnd) in blocks; returns all events with absolute ppq-ish position.
struct Ev { double ppq; MidiEv e; };
static std::vector<Ev> run (SeqEngine& eng, const Pattern& p, double ppqEnd, int block, unsigned mask = 0xF)
{
    const double spp = 22050.0; // 120 bpm @ 44.1k
    std::vector<Ev> all; std::vector<MidiEv> out;
    double ppq = 0;
    while (ppq < ppqEnd - 1e-9)
    {
        eng.process (p, ppq, block, spp, true, mask, out);
        for (auto& m : out) all.push_back ({ ppq + m.sampleOffset / spp, m });
        ppq += block / spp;
    }
    return all;
}

int main()
{
    { // basic note, any block size
        for (int block : { 64, 441, 512, 1000, 4410 })
        {
            Pattern p; p.bars = 1; p.addNote ({ 0, 24, 12, 60 });
            SeqEngine e; auto ev = run (e, p, 3.9, block);
            int on = 0, off = 0; for (auto& x : ev) { on += x.e.on; off += ! x.e.on; }
            CHECK (on == 1 && off == 1);
            if (ev.size() == 2) { CHECK (std::abs (ev[0].ppq - 1.0) < 1e-3); CHECK (std::abs (ev[1].ppq - 1.5) < 1e-3); CHECK (ev[0].e.channel == 1); }
        }
    }
    { // loops: 2-bar pattern over 8 quarters = 2 repeats
        Pattern p; p.bars = 1; p.addNote ({ 1, 0, 24, 40 }); p.addNote ({ 2, 48, 24, 36 });
        SeqEngine e; auto ev = run (e, p, 12.0, 441);
        int on = 0, off = 0; for (auto& x : ev) { on += x.e.on; off += ! x.e.on; }
        CHECK (on == 6); CHECK (off == 6);
    }
    { // note on and off within the same tiny block, and adjacent same-pitch notes
        Pattern p; p.bars = 1; p.addNote ({ 0, 0, 3, 60 }); p.addNote ({ 0, 3, 3, 60 });
        SeqEngine e; auto ev = run (e, p, 3.9, 4096);
        int on = 0, off = 0; for (auto& x : ev) { on += x.e.on; off += ! x.e.on; }
        CHECK (on == 2 && off == 2);
    }
    { // mute: no ons for muted track; held notes released
        Pattern p; p.bars = 1; p.addNote ({ 0, 0, 96, 60 }); p.addNote ({ 1, 24, 12, 50 });
        SeqEngine e; auto ev = run (e, p, 3.9, 256, 0x2);
        for (auto& x : ev) CHECK (x.e.channel == 2);
        SeqEngine e2; std::vector<MidiEv> out; const double spp = 22050;
        e2.process (p, 0.0, 256, spp, true, 0xF, out);
        e2.process (p, 256 / spp, 256, spp, true, 0x0, out);
        CHECK (out.size() == 1 && ! out[0].on);
    }
    { // stop and jump flush held notes
        Pattern p; p.bars = 1; p.addNote ({ 0, 0, 96, 60 });
        SeqEngine e; std::vector<MidiEv> out; const double spp = 22050;
        e.process (p, 0.0, 256, spp, true, 0xF, out); CHECK (out.size() == 1 && out[0].on);
        e.process (p, 2.0, 256, spp, true, 0xF, out); CHECK (out.size() == 1 && ! out[0].on);   // jump
        e.process (p, 2.0 + 256 / spp, 256, spp, false, 0xF, out); CHECK (out.empty());
    }
    { // serialisation round-trip + overlap trimming + bar shrink
        Pattern p; p.bars = 4; p.addNote ({ 0, 0, 12, 60 }); p.addNote ({ 0, 6, 12, 60 }); p.addNote ({ 3, 300, 6, 36 });
        CHECK (p.notes.size() == 2);
        Pattern q; q.bars = 4; q.parse (p.serialise()); CHECK (q.notes == p.notes);
        p.setBars (1); CHECK (p.notes.size() == 1);
    }
    std::printf (failures ? "FAILED (%d)\n" : "engine tests passed\n", failures);
    return failures ? 1 : 0;
}
