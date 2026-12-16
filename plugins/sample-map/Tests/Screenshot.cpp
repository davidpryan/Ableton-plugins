// Renders the editor to PNG (run under xvfb-run on Linux): SampleMapScreenshot <outputDir> [sample folder]
// With a sample folder it builds the map from it first (uses a private settings/cache folder via HOME).
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

static void pump(int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }

static void render(sm::SampleMapProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf(2, 512);
    for (int i = 0; i < 40; ++i)
    {
        juce::MidiBuffer midi;
        if (i % 8 == 0) midi.addEvent(juce::MidiMessage::noteOn(1, 36 + (i / 8) % 8, (juce::uint8) 110), 0);
        proc.processBlock(buf, midi);
        if (i % 10 == 0) pump(30);
    }
    pump(300);
    auto img = ed.createComponentSnapshot(ed.getLocalBounds(), true, 2.0f);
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
    sm::SampleMapProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    if (argc > 2)
    {
        proc.library->setFolders({ juce::File(argv[2]).getFullPathName() }, true);
        for (int i = 0; i < 600; ++i) { pump(100); if (! proc.library->isBusy() && proc.library->snapshot()->entries.size() > 0) break; }
        pump(500);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    proc.applyKit(2);
    render(proc, *ed, out.getChildFile("main.png"));
    if (argc > 2)
    {
        proc.randomKit(5, true);
        render(proc, *ed, out.getChildFile("library-kit.png"));
    }
    ed.reset();
    return 0;
}
