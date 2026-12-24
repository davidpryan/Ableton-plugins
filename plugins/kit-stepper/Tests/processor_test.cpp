// Headless smoke test of the real processor, plus an editor screenshot: KitStepperProcessorTest [out.png]
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <cstdio>

static int failures = 0;
#define CHECK(c) do { if (! (c)) { std::printf("FAIL line %d  %s\n", __LINE__, #c); ++failures; } } while (0)

struct Head : public juce::AudioPlayHead
{
    double ppq = 0.0;
    bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setPpqPosition(ppq);
        p.setBpm(120.0);
        p.setIsPlaying(playing);
        p.setTimeSignature(juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

struct Result { int ons = 0, offs = 0; float peak = 0, lastPeak = 0; };

static Result run(KitStepperProcessor& proc, Head& head, int blocks, juce::MidiBuffer first = {})
{
    Result r;
    juce::AudioBuffer<float> buf(proc.getTotalNumOutputChannels(), 512);
    for (int i = 0; i < blocks; ++i)
    {
        juce::MidiBuffer midi;
        if (i == 0) midi = first;
        proc.processBlock(buf, midi);
        if (head.playing) head.ppq += 512 * 2.0 / 48000.0;
        for (const auto m : midi)
        {
            r.ons += m.getMessage().isNoteOn() ? 1 : 0;
            r.offs += m.getMessage().isNoteOff() ? 1 : 0;
        }
        r.lastPeak = buf.getMagnitude(0, 512);
        r.peak = std::max(r.peak, r.lastPeak);
    }
    return r;
}

static void pump(int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    KitStepperProcessor proc;
    Head head;
    proc.setPlayHead(&head);
    proc.prepareToPlay(48000.0, 512);

    auto r = run(proc, head, 188); // one bar
    CHECK(r.peak > 0.2f && r.peak <= 1.0f);
    CHECK(r.ons > 8);
    head.playing = false;
    r.offs += run(proc, head, 700).offs;
    CHECK(r.ons == r.offs);
    CHECK(run(proc, head, 1).peak < 1.0e-3f);

    // MIDI note plays a channel
    juce::MidiBuffer in;
    in.addEvent(juce::MidiMessage::noteOn(1, 37, (juce::uint8) 100), 10);
    r = run(proc, head, 4, in);
    CHECK(r.peak > 0.05f && r.ons == 0);
    run(proc, head, 700);

    // run button, with the host stopped
    proc.setParam(ids::run, 1.0f);
    r = run(proc, head, 188);
    CHECK(r.ons > 8);
    proc.setParam(ids::run, 0.0f);
    r.offs += run(proc, head, 700).offs;
    CHECK(r.ons == r.offs);

    // user sample: loads, plays, survives a state round trip, and a missing file falls back
    auto wav = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ks_test_tone.wav");
    wav.deleteFile();
    {
        juce::AudioBuffer<float> tone(1, 4800);
        for (int i = 0; i < 4800; ++i) tone.setSample(0, i, 0.5f * std::sin((float) i * 0.1f));
        juce::WavAudioFormat fmt;
        std::unique_ptr<juce::AudioFormatWriter> w(fmt.createWriterFor(new juce::FileOutputStream(wav), 44100.0, 1, 16, {}, 0));
        CHECK(w != nullptr && w->writeFromAudioSampleBuffer(tone, 0, 4800));
    }
    CHECK(proc.loadSample(0, wav));
    CHECK(proc.channelName(0) == "ks_test_tone");
    CHECK(! proc.loadSample(1, juce::File("/nonexistent.wav")));
    proc.audition(0);
    CHECK(run(proc, head, 4).peak > 0.1f);

    juce::MemoryBlock state;
    proc.getStateInformation(state);
    {
        KitStepperProcessor other;
        other.prepareToPlay(48000.0, 512);
        other.setStateInformation(state.getData(), (int) state.getSize());
        CHECK(other.channelName(0) == "ks_test_tone" && ! other.sampleMissing(0));
        wav.deleteFile();
        KitStepperProcessor third;
        third.setStateInformation(state.getData(), (int) state.getSize());
        CHECK(third.sampleMissing(0));
        third.prepareToPlay(48000.0, 512);
        Head stopped;
        stopped.playing = false;
        third.setPlayHead(&stopped);
        third.audition(0);
        CHECK(run(third, stopped, 4).peak > 0.1f);
    }

    // every factory preset sounds (except the blank one) and undo restores the pattern
    head.playing = true;
    for (int i = 0; i < ks::numFactoryPresets(); ++i)
    {
        proc.loadFactory(i);
        head.ppq = 0.0;
        const auto p = run(proc, head, 188);
        CHECK(std::isfinite(p.peak) && p.peak <= 1.0f);
        CHECK(juce::String(ks::factoryPreset(i).name) == "Blank Kit" || p.peak > 0.2f);
        head.playing = false; run(proc, head, 2); head.playing = true;
    }
    proc.loadFactory(0);
    auto bank = proc.getBank();
    const auto before = bank[0];
    ks::clearPattern(bank[0]);
    proc.commitBank(bank, "clear");
    CHECK(proc.getBank()[0].isEmpty());
    proc.undo.undo();
    CHECK(proc.getBank()[0] == before);
    CHECK(proc.createMidiFile().getSize() > 40);

    // individual outputs
    {
        KitStepperProcessor multi;
        auto layout = multi.getBusesLayout();
        layout.outputBuses.getReference(1) = juce::AudioChannelSet::stereo();
        CHECK(multi.setBusesLayout(layout));
        multi.prepareToPlay(48000.0, 512);
        Head h;
        h.playing = false;
        multi.setPlayHead(&h);
        multi.audition(0);
        juce::AudioBuffer<float> buf(multi.getTotalNumOutputChannels(), 512);
        juce::MidiBuffer midi;
        multi.processBlock(buf, midi);
        CHECK(buf.getNumChannels() == 4);
        CHECK(buf.getMagnitude(2, 0, 512) > 0.1f && buf.getMagnitude(0, 0, 512) < 1.0e-6f);
    }

    if (argc > 1)
    {
        proc.loadFactory(9);
        std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
        ed->setVisible(true);
        head.ppq = 0.0; head.playing = true;
        for (int i = 0; i < 40; ++i) { run(proc, head, 1); if (i % 4 == 0) pump(40); }
        pump(100);
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
        juce::File out(juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]));
        out.deleteFile();
        juce::FileOutputStream os(out);
        juce::PNGImageFormat png;
        if (os.openedOk()) png.writeImageToStream(img, os);
    }
    std::printf(failures == 0 ? "All processor tests passed\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
