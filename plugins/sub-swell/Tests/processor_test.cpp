// Headless smoke test of the real processor (audio output, ducking, MIDI trigger, presets, state round trip).
// Build with -DSS_PROCESSOR_TEST=ON.
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

struct FakeHost : juce::AudioPlayHead {
    double ppq = 0, bpm = 120; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo i; i.setIsPlaying(playing); i.setBpm(bpm); i.setPpqPosition(ppq); return i;
    }
};

static void setParam(SubSwellProcessor& p, const char* id, float v) {
    auto* prm = p.apvts.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(v));
}

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    constexpr double sr = 48000.0; constexpr int bs = 480;
    {   // a note produces sound at the right pitch; note-off ends it
        SubSwellProcessor p;
        p.setPlayConfigDetails(0, 2, sr, bs);
        FakeHost host; host.playing = false; p.setPlayHead(&host);
        p.prepareToPlay(sr, bs);
        setParam(p, ids::pitchAmt, 0); setParam(p, ids::sustain, 1); setParam(p, ids::decay, 4000); setParam(p, ids::tone, 18000);
        juce::AudioBuffer<float> buf(2, bs);
        double energy = 0; int zc = 0; float prev = 0; bool finite = true;
        for (int b = 0; b < 100; ++b) {
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 45, (juce::uint8) 110), 10);
            if (b == 60) midi.addEvent(juce::MidiMessage::noteOff(1, 45), 0);
            p.processBlock(buf, midi);
            auto* d = buf.getReadPointer(0);
            for (int i = 0; i < bs; ++i) {
                if (!std::isfinite(d[i])) finite = false;
                if (b >= 5 && b < 55) { if (prev < 0 && d[i] >= 0) ++zc; }
                prev = d[i];
            }
            if (b < 50) energy += buf.getRMSLevel(0, 0, bs);
            CHECK(std::abs(buf.getRMSLevel(0, 0, bs) - buf.getRMSLevel(1, 0, bs)) < 1e-9f);
        }
        CHECK(finite);
        CHECK(energy > 5.0);
        CHECK(std::abs(zc - 110.0 * 0.5 * 50 * 0.01 * 2) <= 4);       // A2 = 110 Hz over 0.5 s -> ~55 cycles
        CHECK(buf.getRMSLevel(0, 0, bs) < 1e-3);                        // released and gone
    }
    {   // host-beat ducking: volume dips right at each beat
        SubSwellProcessor p;
        p.setPlayConfigDetails(0, 2, sr, bs);
        FakeHost host; p.setPlayHead(&host);
        p.prepareToPlay(sr, bs);
        setParam(p, ids::pitchAmt, 0); setParam(p, ids::sustain, 1); setParam(p, ids::decay, 4000); setParam(p, ids::wave, 1);
        setParam(p, ids::duckTrig, 1); setParam(p, ids::duckDepth, 1); setParam(p, ids::duckAttack, 0.1f); setParam(p, ids::duckLen, 0.5f);
        setParam(p, ids::tone, 18000);
        p.setShape(ss::Linear);
        juce::AudioBuffer<float> buf(2, bs);
        std::vector<float> rmsAt;   // one entry per 10 ms block, 2 s total = 4 beats
        for (int b = 0; b < 200; ++b) {
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 57, (juce::uint8) 127), 0);
            host.ppq = b * bs / sr * 2.0;
            p.processBlock(buf, midi);
            rmsAt.push_back(buf.getRMSLevel(0, 0, bs));
        }
        // beat 1 starts at block 50: heavily ducked at the first block, recovered by block 70
        CHECK(rmsAt[50] < 0.35f * rmsAt[45]);
        CHECK(rmsAt[70] > 0.8f * rmsAt[45]);
        // stopped transport: no ducking
        host.playing = false;
        for (int b = 0; b < 3; ++b) { juce::MidiBuffer midi; p.processBlock(buf, midi); }
        CHECK(buf.getRMSLevel(0, 0, bs) > 0.8f * rmsAt[45]);
    }
    {   // MIDI trigger: kick notes on the trigger channel duck but are not played
        SubSwellProcessor p;
        p.setPlayConfigDetails(0, 2, sr, bs);
        FakeHost host; host.playing = false; p.setPlayHead(&host);
        p.prepareToPlay(sr, bs);
        setParam(p, ids::pitchAmt, 0); setParam(p, ids::sustain, 1); setParam(p, ids::decay, 4000); setParam(p, ids::wave, 1);
        setParam(p, ids::duckTrig, 2); setParam(p, ids::duckDepth, 1); setParam(p, ids::duckLen, 1); setParam(p, ids::duckAttack, 0.1f);
        setParam(p, ids::tone, 18000);
        juce::AudioBuffer<float> buf(2, bs);
        std::vector<float> r;
        for (int b = 0; b < 100; ++b) {
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 57, (juce::uint8) 127), 0);
            if (b == 40) midi.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8) 127), 0);
            p.processBlock(buf, midi);
            r.push_back(buf.getRMSLevel(0, 0, bs));
        }
        CHECK(r[39] > 0.2f);
        CHECK(r[40] < 0.35f * r[39]);
        CHECK(r[90] > 0.8f * r[39]);
        CHECK(p.lastMidiNote.load() == 57);        // the trigger note was never played
    }
    {   // every factory preset loads and renders finite, bounded audio with a note held
        SubSwellProcessor p;
        p.setPlayConfigDetails(0, 2, sr, bs);
        FakeHost host; p.setPlayHead(&host);
        p.prepareToPlay(sr, bs);
        juce::AudioBuffer<float> buf(2, bs);
        CHECK(p.presets.getNumFactory() >= 50);
        for (int i = 0; i < p.presets.getNumFactory(); ++i) {
            p.presets.loadIndex(i);
            p.engine.allNotesOff();
            double energy = 0; bool ok = true;
            for (int b = 0; b < 120; ++b) {
                juce::MidiBuffer midi;
                if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 36, (juce::uint8) 110), 0);
                if (b == 0 && i % 3 == 0) midi.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8) 110), 5);
                host.ppq = b * bs / sr * 2.0;
                p.processBlock(buf, midi);
                auto* d = buf.getReadPointer(0);
                for (int s = 0; s < bs; ++s) if (!std::isfinite(d[s]) || std::fabs(d[s]) > 1.0001f) ok = false;
                energy += buf.getRMSLevel(0, 0, bs);
            }
            if (!ok || energy < 0.2) std::printf("preset %d (%s): ok=%d energy=%f\n", i, p.presets.getNames()[i].toRawUTF8(), (int) ok, energy);
            CHECK(ok);
            CHECK(energy > 0.2);
        }
    }
    {   // state round trip keeps parameters and the drawn curve
        SubSwellProcessor a;
        a.setPlayConfigDetails(0, 2, sr, bs); a.prepareToPlay(sr, bs);
        setParam(a, ids::drive, 0.77f); setParam(a, ids::duckTrig, 1);
        a.setCustomPoint(2, 0.33f);
        CHECK(juce::roundToInt(a.apvts.getRawParameterValue(ids::duckShape)->load()) == ss::Custom);
        juce::MemoryBlock mb; a.getStateInformation(mb);
        SubSwellProcessor b;
        b.setPlayConfigDetails(0, 2, sr, bs); b.prepareToPlay(sr, bs);
        b.setStateInformation(mb.getData(), (int) mb.getSize());
        CHECK(std::abs(b.apvts.getRawParameterValue(ids::drive)->load() - 0.77f) < 1e-3f);
        float pts[ss::kCurvePoints]; b.getCurvePoints(pts);
        CHECK(std::abs(pts[2] - 0.33f) < 1e-3f);
        // user preset save/load
        CHECK(b.presets.saveUser("ci-test-preset"));
        setParam(b, ids::drive, 0.1f);
        CHECK(b.presets.loadByName("ci-test-preset"));
        CHECK(std::abs(b.apvts.getRawParameterValue(ids::drive)->load() - 0.77f) < 1e-3f);
        b.presets.deleteUser("ci-test-preset");
    }
    {   // glide sequencer through the real processor: root follows the key, pitches follow the pattern, slides land
        SubSwellProcessor p;
        p.setPlayConfigDetails(0, 2, sr, bs);
        FakeHost host; p.setPlayHead(&host);
        p.prepareToPlay(sr, bs);
        setParam(p, ids::pitchAmt, 0); setParam(p, ids::sustain, 1); setParam(p, ids::decay, 4000); setParam(p, ids::tone, 18000);
        setParam(p, ids::hpf, 5); setParam(p, ids::attack, 1);
        setParam(p, ids::seqOn, 1); setParam(p, ids::seqGrid, 2); setParam(p, ids::seqSteps, 4);   // 1/8 steps = 0.25 s at 120 bpm
        setParam(p, ids::seqGate, 0.9f); setParam(p, ids::seqSlide, 30);
        for (int i = 0; i < 16; ++i) {
            setParam(p, SubSwellProcessor::seqId(ids::seqOnPrefix, i).toRawUTF8(), i < 3 ? 1.f : 0.f);
            setParam(p, SubSwellProcessor::seqId(ids::seqSlidePrefix, i).toRawUTF8(), i == 2 ? 1.f : 0.f);
            setParam(p, SubSwellProcessor::seqId(ids::seqNotePrefix, i).toRawUTF8(), i == 1 ? 12.f : (i == 2 ? 7.f : 0.f));
        }
        juce::AudioBuffer<float> buf(2, bs);
        std::vector<float> o;
        for (int b = 0; b < 100; ++b) {     // 1 s = 4 steps
            juce::MidiBuffer midi;
            if (b == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 33, (juce::uint8) 100), 0);
            host.ppq = b * bs / sr * 2.0;
            p.processBlock(buf, midi);
            o.insert(o.end(), buf.getReadPointer(0), buf.getReadPointer(0) + bs);
        }
        auto fq = [&](int a, int z) {
            int first = -1, last = -1, cnt = 0;
            for (int i = a + 1; i < z; ++i) if (o[(size_t) i - 1] < 0.f && o[(size_t) i] >= 0.f) { if (first < 0) first = i; last = i; ++cnt; }
            return cnt < 2 ? 0.0 : (cnt - 1) * sr / (double) (last - first);
        };
        CHECK(std::abs(fq(2000, 10000) - 55.0) < 1.5);                  // A1
        CHECK(std::abs(fq(14000, 22000) - 110.0) < 3.0);                // +12
        CHECK(std::abs(fq(31000, 34500) - 55.0 * std::pow(2.0, 7.0 / 12.0)) < 3.0);   // slid up a fifth
        CHECK(p.lastMidiNote.load() == 33);
    }
    {   // editor can be created and drawn at several sizes
        SubSwellProcessor p;
        p.setPlayConfigDetails(0, 2, sr, bs); p.prepareToPlay(sr, bs);
        p.presets.loadByName("Warm Sub"); p.presets.loadByName("Pump 4/4");
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        CHECK(ed != nullptr);
        if (ed) {
            ed->setSize(1000, 640);
            juce::Image img(juce::Image::ARGB, 1000, 640, true);
            juce::Graphics g(img);
            ed->paintEntireComponent(g, false);
            if (auto* path = std::getenv("SS_SCREENSHOT")) {   // optional: write the rendered UI to a PNG
                juce::File f(path);
                f.deleteFile();
                juce::FileOutputStream out(f);
                if (out.openedOk()) juce::PNGImageFormat().writeImageToStream(img, out);
            }
            if (auto* seqPath = std::getenv("SS_SCREENSHOT_SEQ")) {   // optional: the glide sequencer page
                p.presets.loadByName("Drill Slide Classic");
                p.lastMidiNote.store(36);
                if (auto* se = dynamic_cast<SubSwellEditor*>(ed.get())) se->showSeqPage(true);
                juce::Image img2(juce::Image::ARGB, 1000, 640, true);
                juce::Graphics g2(img2);
                ed->paintEntireComponent(g2, false);
                juce::File f(seqPath);
                f.deleteFile();
                juce::FileOutputStream out(f);
                if (out.openedOk()) juce::PNGImageFormat().writeImageToStream(img2, out);
                if (auto* se = dynamic_cast<SubSwellEditor*>(ed.get())) se->showSeqPage(false);
            }
            ed->setSize(750, 480);
        }
    }
    std::printf(failures ? "%d FAILED\n" : "processor tests passed\n", failures);
    return failures ? 1 : 0;
}
