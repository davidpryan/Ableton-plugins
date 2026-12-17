// Renders the editor to PNG (run under xvfb-run on Linux): GlassKeysScreenshot <outputDir>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

static void render (GlassKeysProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
    midi.addEvent (juce::MidiMessage::noteOn (1, 67, 0.7f), 64);
    for (int i = 0; i < 40; ++i)
    {
        proc.processBlock (buf, midi);
        midi.clear();
        if (i % 4 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (35);
    }
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    GlassKeysProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (1040, 970);
    const std::pair<const char*, const char*> shots[] = { { "DX Tine Piano", "dx-tine-piano.png" }, { "DX Glass Organ", "dx-glass-organ.png" }, { "Glass Bell", "classic-glass-bell.png" } };
    for (auto& [name, file] : shots)
    {
        const auto& all = gk::factoryPresets();
        for (int i = 0; i < (int) all.size(); ++i)
            if (juce::String (all[(size_t) i].name) == name) { proc.loadFactoryPreset (i); render (proc, *ed, out.getChildFile (file)); }
    }
    ed.reset();
    return 0;
}
