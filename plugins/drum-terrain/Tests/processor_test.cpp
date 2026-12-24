// Drives the real processor with a fake Live transport. Optional argument: write an editor screenshot (PNG).
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"
#include <cstdio>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

struct Transport : juce::AudioPlayHead {
    double ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setBpm(120.0); p.setPpqPosition(ppq); p.setIsPlaying(playing);
        return p;
    }
};

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    DrumTerrainProcessor proc;
    Transport transport;
    proc.setPlayHead(&transport);
    constexpr double sr = 48000.0;
    constexpr int block = 256;
    proc.prepareToPlay(sr, block);
    proc.setCurrentProgram(1);
    CHECK(proc.getProgramName(1) == "Press Line");
    proc.setParam("x", 0.f);
    proc.setParam("y", 0.f);

    juce::AudioBuffer<float> audio(2, block);
    int ons = 0, offs = 0, sounding[128] {}, overlap = 0, kicks = 0;
    float peak = 0;
    auto process = [&](juce::MidiBuffer& midi) {
        proc.processBlock(audio, midi);
        peak = juce::jmax(peak, audio.getMagnitude(0, block));
        for (const auto meta : midi) {
            const auto m = meta.getMessage();
            CHECK(meta.samplePosition >= 0 && meta.samplePosition < block);
            if (m.isNoteOn()) { ++ons; if (++sounding[m.getNoteNumber()] > 1) ++overlap; if (m.getNoteNumber() == 36) ++kicks; }
            if (m.isNoteOff()) { ++offs; --sounding[m.getNoteNumber()]; }
        }
    };
    auto run = [&](double beats) {
        const double step = block / sr * 2.0;
        for (double done = 0; done < beats - 1e-9; done += step) {
            juce::MidiBuffer midi;
            process(midi);
            if (transport.playing) transport.ppq += step;
        }
    };
    run(8.0);
    CHECK(kicks == 8);           // four on the floor over two bars
    CHECK(ons > 20 && overlap == 0 && peak > 0.05f && peak <= 1.0f);
    transport.ppq = 2.0;         // Live loop jump
    run(1.0);
    transport.playing = false;
    run(0.5);
    CHECK(ons == offs);          // nothing left hanging

    // auditioning a part while stopped sends a note and releases it
    const int before = ons;
    proc.audition(2);
    run(1.0);
    CHECK(ons == before + 1 && ons == offs);

    // switched off, it stays quiet
    proc.setParam("on", 0.f);
    transport.playing = true; transport.ppq = 0;
    const int quiet = ons;
    run(2.0);
    CHECK(ons == quiet);
    proc.setParam("on", 1.f);

    // learn assigns incoming notes to the boxes in turn (the timer applies them)
    proc.learn(0);
    juce::MidiBuffer key;
    key.addEvent(juce::MidiMessage::noteOn(1, 60, (juce::uint8) 100), 0);
    process(key);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
    CHECK(juce::roundToInt(proc.param("note1")) == 60 && proc.learning() == 1);
    proc.learn(-1);

    // note 24 restarts the beat
    transport.ppq = 1.0;
    juce::MidiBuffer reset;
    reset.addEvent(juce::MidiMessage::noteOn(1, 24, (juce::uint8) 100), 0);
    process(reset);
    CHECK(proc.resetTick.load() == 4);

    // lock takes the current position
    proc.setParam("x", 0.8f);
    proc.setLock(0, true);
    CHECK(std::abs(proc.param("lockx1") - 0.8f) < 1e-4f && proc.param("lock1") > 0.5f);
    proc.undo();
    CHECK(proc.param("lock1") < 0.5f);

    // state survives a save and reload
    juce::MemoryBlock state;
    proc.getStateInformation(state);
    DrumTerrainProcessor other;
    other.setStateInformation(state.getData(), (int) state.getSize());
    CHECK(juce::roundToInt(other.param("note1")) == 60);
    CHECK(std::abs(other.param("x") - 0.8f) < 1e-4f);
    CHECK(other.presetName() == "Press Line");

    // every factory preset makes a beat
    for (int i = 0; i < dtp::numFactory(); ++i) {
        proc.loadFactoryPreset(i);
        std::vector<dt::Hit> hits(1024);
        CHECK(dt::collectHits(proc.settings(), 0.0, 8.0, hits.data(), 1024) > 8);
    }
    CHECK(proc.createMidiExportFile().getSize() > 60);

    if (argc > 1) {
        proc.loadFactoryPreset(5);
        proc.setParam("note1", 36.f);
        proc.setParam("x", 0.2f); proc.setParam("y", 0.25f);
        proc.setLock(1, true);
        proc.setParam("x", 0.72f); proc.setParam("y", 0.64f);
        transport.ppq = 0.0;
        proc.prepareToPlay(sr, block);
        run(1.6);
        std::unique_ptr<juce::AudioProcessorEditor> editor(proc.createEditor());
        const auto image = editor->createComponentSnapshot(editor->getLocalBounds(), true, 1.5f);
        juce::File out(juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]));
        out.deleteFile();
        juce::FileOutputStream stream(out);
        CHECK(juce::PNGImageFormat().writeImageToStream(image, stream));
    }
    std::printf(failures ? "%d failure(s)\n" : "all processor tests passed\n", failures);
    return failures ? 1 : 0;
}
