// Renders the editor to PNG (run under xvfb-run on Linux): LiveRoomDrumsScreenshot <outputDir>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

static void render(LiveRoomDrumsProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf(2 + 2 * lrd::kNumStems, 512);
    for (int i = 0; i < 60; ++i)
    {
        juce::MidiBuffer midi;
        if (i % 8 == 0) midi.addEvent(juce::MidiMessage::noteOn(10, 36, (juce::uint8) 120), 0);
        if (i % 8 == 4) midi.addEvent(juce::MidiMessage::noteOn(10, 38, (juce::uint8) 110), 0);
        if (i % 2 == 0) midi.addEvent(juce::MidiMessage::noteOn(10, 42, (juce::uint8) 80), 0);
        if (i == 50) midi.addEvent(juce::MidiMessage::noteOn(10, 49, (juce::uint8) 120), 0);
        proc.processBlock(buf, midi);
        if (i % 5 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil(30);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil(200);
    auto img = ed.createComponentSnapshot(ed.getLocalBounds(), true, 1.f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os(file);
    if (os.openedOk()) fmt.writeImageToStream(img, os);
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    LiveRoomDrumsProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    proc.setValue(lrd::G_GROOVE, 3);
    render(proc, *ed, out.getChildFile("editor.png"));
    ed.reset();
    return 0;
}
