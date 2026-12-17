// Renders the editor to PNG (run under xvfb-run on Linux): RetroBoxScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void render(RetroBoxAudioProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf(2, 512);
    for (int i = 0; i < 90; ++i)
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int n = 0; n < 512; ++n) buf.setSample(ch, n, 0.3f * std::sin(0.03f * (float) (n + i * 512)));
        juce::MidiBuffer midi;
        proc.processBlock(buf, midi);
        if (i % 4 == 0 || i == 89) juce::MessageManager::getInstance()->runDispatchLoopUntil(35);
    }
    auto img = ed.createComponentSnapshot(ed.getLocalBounds(), true, 1.f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os(file);
    if (os.openedOk()) fmt.writeImageToStream(img, os);
}

static void loadPreset(RetroBoxAudioProcessor& proc, const juce::String& name)
{
    const auto& e = proc.presets.getEntries();
    for (size_t i = 0; i < e.size(); ++i)
        if (e[i].name == name) proc.presets.load((int) i);
    juce::MessageManager::getInstance()->runDispatchLoopUntil(100);
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    RetroBoxAudioProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    loadPreset(proc, "Deck: Chewed Mixtape");
    // the DECK page is an editor-only toggle: find it and switch it on
    for (int i = 0; i < ed->getNumChildComponents(); ++i)
        if (auto* b = dynamic_cast<juce::ToggleButton*>(ed->getChildComponent(i)))
            if (b->getButtonText() == "DECK") { b->setToggleState(true, juce::sendNotificationSync); }
    loadPreset(proc, "Cut: Vinyl to Cassette");
    render(proc, *ed, out.getChildFile("deck.png"));
    ed.reset();
    return 0;
}
