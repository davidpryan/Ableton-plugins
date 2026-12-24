// Drives the real processor with a fake transport, then saves a screenshot of the editor.
#include "PluginProcessor.h"
#include "Presets.h"
#include <cstdio>
#include <set>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

struct Head : juce::AudioPlayHead {
    double ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override {
        PositionInfo p; p.setBpm (120.0); p.setIsPlaying (playing); p.setPpqPosition (ppq); return p;
    }
};

struct Run { int ons = 0, offs = 0, sounding = 0; std::set<int> pitches; float peak = 0; };

static Run run (LowWalkerProcessor& p, Head& h, double beats, juce::MidiBuffer first = {}) {
    Run r;
    juce::AudioBuffer<float> audio (2, 480);
    const double blockBeats = 480 * 2.0 / 48000.0;
    for (double t = 0; t < beats - 1e-9; t += blockBeats) {
        juce::MidiBuffer midi;
        if (t == 0) midi = first;
        p.processBlock (audio, midi);
        for (const auto m : midi) {
            const auto msg = m.getMessage();
            if (msg.isNoteOn()) { ++r.ons; ++r.sounding; r.pitches.insert (msg.getNoteNumber()); }
            if (msg.isNoteOff()) { ++r.offs; --r.sounding; }
        }
        r.peak = juce::jmax (r.peak, audio.getMagnitude (0, 480));
        h.ppq += blockBeats;
    }
    return r;
}

int main (int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    LowWalkerProcessor p;
    Head h;
    p.setPlayHead (&h);
    p.prepareToPlay (48000.0, 480);

    // transport: notes come out, the synth is audible, stopping releases everything
    auto r = run (p, h, 8.0);
    CHECK (r.ons > 8 && r.peak > 0.01f && r.peak <= 1.0f);
    h.playing = false;
    auto stop = run (p, h, 1.0);
    CHECK (r.sounding + stop.sounding == 0);
    CHECK (stop.ons == 0);

    // a held minor chord moves the line to its root
    h.playing = true; h.ppq = 0;
    juce::MidiBuffer chord;
    for (int n : { 62, 65, 69 }) chord.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
    auto c = run (p, h, 4.0, chord);
    CHECK (c.pitches.count (38) == 1);
    CHECK (p.liveMinor.load());

    // Key mode: silent without a key, plays while held even with the transport stopped
    auto setMode = [&] (int m) { auto* prm = p.apvts.getParameter (ids::mode); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) m)); };
    p.prepareToPlay (48000.0, 480);
    setMode (2);
    h.playing = false;
    CHECK (run (p, h, 2.0).ons == 0);
    juce::MidiBuffer key;
    key.addEvent (juce::MidiMessage::noteOn (1, 40, (juce::uint8) 100), 0);
    CHECK (run (p, h, 4.0, key).ons > 2);
    juce::MidiBuffer up;
    up.addEvent (juce::MidiMessage::noteOff (1, 40), 0);
    CHECK (run (p, h, 2.0, up).ons == 0);
    setMode (0);

    // state round-trip with hand edits
    auto e = p.editsFor (0);
    lw::freezePitch (p.settingsFor (0), e);
    e.steps[3].pitch = 7;
    p.setEdits (0, e);
    p.loadPreset (9);
    CHECK (! p.editsFor (0).manualPitch);
    CHECK (p.settingsFor (0).minorness == lw::presetSettings (9, 0).minorness);
    p.setEdits (2, e);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    LowWalkerProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (q.editsFor (2).toString() == e.toString());
    CHECK (q.settingsFor (0).line == p.settingsFor (0).line);
    CHECK (q.currentPreset.load() == 9);
    CHECK (p.createMidiExportFile().getSize() > 40);

    if (argc > 1) {
        p.prepareToPlay (48000.0, 480);
        p.loadPreset (7);
        h.playing = true; h.ppq = 0;
        run (p, h, 1.3);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        const juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getChildFile ("editor.png");
        out.getParentDirectory().createDirectory();
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat().writeImageToStream (img, stream);
    }
    std::printf (failures ? "%d failures\n" : "plugin check passed\n", failures);
    return failures ? 1 : 0;
}
