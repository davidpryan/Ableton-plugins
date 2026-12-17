// Headless smoke test of the real processor (generator output, humanizer delay, state round trip).
// Build with -DGL_PROCESSOR_TEST=ON.
#include "PluginProcessor.h"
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

static void setParam(GrooveLabProcessor& p, const char* id, float v) {
    auto* prm = p.apvts.getParameter(id);
    prm->setValueNotifyingHost(prm->convertTo0to1(v));
}

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    constexpr double sr = 48000.0; constexpr int bs = 480;     // 10 ms blocks
    {
        GrooveLabProcessor p;
        p.setPlayConfigDetails(0, 2, sr, bs);
        FakeHost host; p.setPlayHead(&host);
        p.prepareToPlay(sr, bs);
        setParam(p, ids::mode, 0);
        juce::AudioBuffer<float> buf(2, bs);
        int ons = 0, kickAtZero = 0; double energy = 0; bool firstKickOk = false;
        for (int b = 0; b < 400; ++b) {                         // 4 s = 8 beats at 120 bpm
            juce::MidiBuffer midi;
            host.ppq = b * bs / sr * 2.0;
            p.processBlock(buf, midi);
            for (auto m : midi) if (m.getMessage().isNoteOn()) {
                ++ons;
                if (b == 0 && m.getMessage().getNoteNumber() == 36 && m.samplePosition == 0) firstKickOk = true;
            }
            energy += buf.getRMSLevel(0, 0, bs);
        }
        (void) kickAtZero;
        CHECK(ons > 20);
        CHECK(firstKickOk);
        CHECK(energy > 0.5);
        // transport stopped: silence and no notes
        host.playing = false; ons = 0;
        for (int b = 0; b < 20; ++b) { juce::MidiBuffer midi; p.processBlock(buf, midi); for (auto m : midi) ons += m.getMessage().isNoteOn(); }
        CHECK(ons == 0);
        // audition runs without host transport
        setParam(p, ids::audition, 1);
        ons = 0;
        for (int b = 0; b < 100; ++b) { juce::MidiBuffer midi; p.processBlock(buf, midi); for (auto m : midi) ons += m.getMessage().isNoteOn(); }
        CHECK(ons > 5);
    }
    {   // humanizer: a note-on at sample 100 comes out later by the window, note-off keeps the same delay
        GrooveLabProcessor p;
        p.setPlayConfigDetails(0, 2, sr, bs);
        FakeHost host; host.playing = false; p.setPlayHead(&host);
        p.prepareToPlay(sr, bs);
        setParam(p, ids::mode, 1); setParam(p, ids::hSpread, 0); setParam(p, ids::hVelSpread, 0);
        setParam(p, ids::hLatency, 20); setParam(p, ids::hSwing, 0);
        juce::AudioBuffer<float> buf(2, bs);
        long long onAt = -1, offAt = -1;
        for (int b = 0; b < 10; ++b) {
            juce::MidiBuffer midi;
            if (b == 0) { midi.addEvent(juce::MidiMessage::noteOn(1, 40, (juce::uint8) 100), 100); }
            if (b == 3) { midi.addEvent(juce::MidiMessage::noteOff(1, 40), 50); }
            p.processBlock(buf, midi);
            for (auto m : midi) {
                if (m.getMessage().isNoteOn()) onAt = (long long) b * bs + m.samplePosition;
                if (m.getMessage().isNoteOff()) offAt = (long long) b * bs + m.samplePosition;
            }
        }
        CHECK(onAt == 100 + 960);                  // 20 ms = 960 samples
        CHECK(offAt == 3 * bs + 50 + 960);
    }
    {   // state round trip keeps the pattern and parameters
        GrooveLabProcessor a;
        setParam(a, ids::style, 2); setParam(a, ids::swing, 0.4f);
        auto bank = a.getBank(); bank.p[0].s[5][3] = { 77, 60, 2 }; a.commitBank(bank);
        juce::MemoryBlock mb; a.getStateInformation(mb);
        GrooveLabProcessor b; b.setStateInformation(mb.getData(), (int) mb.getSize());
        const auto got = b.getBank().p[0].s[5][3];
        CHECK(got.vel == 77 && got.prob == 60 && got.ratchet == 2);
        CHECK(gl::encodeBank(a.getBank()) == gl::encodeBank(b.getBank()));
        CHECK(juce::roundToInt(b.apvts.getRawParameterValue(ids::style)->load()) == 2);
        // factory presets load without crashing and always produce a bank
        for (int i = 0; i < b.presets.getNumFactory(); ++i) { b.presets.loadIndex(i); CHECK(gl::countHits(b.getBank().p[0], 0) >= 0); }
        // MIDI export
        auto f = b.createMidiExportFile(); CHECK(f.existsAsFile() && f.getSize() > 40);
    }
    {   // beat school: genre + lesson step drive the generator, setup applies swing and lane push/pull
        GrooveLabProcessor a;
        setParam(a, ids::genre, 4); setParam(a, ids::lesson, 1);
        a.actionGenerate(0, false);
        CHECK(gl::countHits(a.getBank().p[0], 0) >= 2);
        for (int l = 1; l < gl::kLanes; ++l) CHECK(gl::countHits(a.getBank().p[0], l) == 0);
        setParam(a, ids::lesson, 0);
        a.actionApplyGenreSetup();
        CHECK(juce::approximatelyEqual(a.apvts.getRawParameterValue(ids::swing)->load(), gl::genreSetup(4).swing));
        CHECK(a.apvts.getRawParameterValue("l1Shift")->load() > 0.1f);
        CHECK(gl::countHits(a.getBank().p[0], 1) >= 1);
        juce::MemoryBlock mb; a.getStateInformation(mb);
        GrooveLabProcessor b; b.setStateInformation(mb.getData(), (int) mb.getSize());
        CHECK(juce::roundToInt(b.apvts.getRawParameterValue(ids::genre)->load()) == 4);
    }
    if (const char* out = std::getenv("GL_SNAPSHOT")) {   // optional: render the editor to a PNG
        GrooveLabProcessor p;
        p.setPlayConfigDetails(0, 2, sr, bs);
        p.prepareToPlay(sr, bs);
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        ed->setSize(1000, 640);
        juce::Thread::sleep(300);
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.5f);
        juce::File(out).deleteFile();
        juce::FileOutputStream fo{juce::File(out)};
        juce::PNGImageFormat().writeImageToStream(img, fo);
    }
    if (failures) { std::printf("%d failures\n", failures); return 1; }
    std::printf("processor smoke tests passed\n");
    return 0;
}
