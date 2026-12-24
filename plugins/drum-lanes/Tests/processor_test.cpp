// Drives the real processor with a fake Live transport. Optional argument: write an editor screenshot (PNG).
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

struct Transport : juce::AudioPlayHead {
    double ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p;
        p.setBpm(120.0); p.setPpqPosition(ppq); p.setIsPlaying(playing);
        p.setPpqPositionOfLastBarStart(std::floor(ppq / 4.0) * 4.0);
        return p;
    }
};

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI init;
    DrumLanesProcessor proc;
    Transport transport;
    proc.setPlayHead(&transport);
    constexpr double sr = 48000.0;
    constexpr int block = 256;
    proc.prepareToPlay(sr, block);
    proc.setCurrentProgram(1);
    CHECK(proc.getProgramName(1) == "Warehouse Four");

    juce::AudioBuffer<float> audio(2, block);
    int ons = 0, offs = 0, sounding[128] {}, stuckOverlap = 0, kicks = 0;
    float peak = 0;
    auto run = [&](double beats) {
        const double step = block / sr * 2.0;
        for (double done = 0; done < beats - 1e-9; done += step) {
            juce::MidiBuffer midi;
            proc.processBlock(audio, midi);
            peak = juce::jmax(peak, audio.getMagnitude(0, block));
            for (const auto meta : midi) {
                const auto m = meta.getMessage();
                CHECK(meta.samplePosition >= 0 && meta.samplePosition < block);
                if (m.isNoteOn()) { ++ons; if (++sounding[m.getNoteNumber()] > 1) ++stuckOverlap; if (m.getNoteNumber() == 36) ++kicks; }
                if (m.isNoteOff()) { ++offs; --sounding[m.getNoteNumber()]; }
            }
            if (transport.playing) transport.ppq += step;
        }
    };
    run(8.0);
    CHECK(kicks == 8);           // four on the floor over two bars
    CHECK(ons > 30 && stuckOverlap == 0 && peak > 0.05f && peak <= 1.0f);
    transport.ppq = 2.0;         // Live loop jump
    run(1.0);
    transport.playing = false;
    run(0.5);
    CHECK(ons == offs);          // nothing left hanging

    // state survives a save and reload
    proc.edit([](dl::Bank& b) { b.notes[0] = 60; b.patterns[2].lanes[0].steps[0].on = 1; });
    juce::MemoryBlock state;
    proc.getStateInformation(state);
    DrumLanesProcessor other;
    other.setStateInformation(state.getData(), (int) state.getSize());
    CHECK(dl::bankToString(other.bank()) == dl::bankToString(proc.bank()));
    CHECK(other.presetName() == "Warehouse Four");
    proc.undo();
    CHECK(proc.bank().notes[0] == 36);

    // a key picks a pattern
    juce::MidiBuffer keys;
    keys.addEvent(juce::MidiMessage::noteOn(1, 25, (juce::uint8) 100), 0);
    transport.playing = true; transport.ppq = 0;
    proc.processBlock(audio, keys);
    CHECK(proc.playingPattern.load() == 1);

    CHECK(proc.createMidiExportFile().getSize() > 40);

    if (argc > 1) {
        proc.loadFactoryPreset(5);
        proc.edit([](dl::Bank& b) { b.patterns[0].lanes[3].length = 12; b.patterns[0].lanes[6].direction = dl::PingPong;
                                    b.patterns[0].lanes[6].rate = 6; });
        transport.ppq = 1.3;
        juce::MidiBuffer midi;
        proc.processBlock(audio, midi);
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
