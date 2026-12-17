// Renders the editor to PNG, one image per classic voice model (run under xvfb-run on Linux): DreamPolyScreenshot <outputDir>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

static void render (DreamPolyProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf (2, 512);
    for (int i = 0; i < 120; ++i)
    {
        juce::MidiBuffer midi;
        if (i == 0)
            for (int n : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
        proc.processBlock (buf, midi);
        if (i % 4 == 0 || i == 119) juce::MessageManager::getInstance()->runDispatchLoopUntil (35);
    }
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
    juce::MidiBuffer off;
    off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
    proc.processBlock (buf, off);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    DreamPolyProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    const std::pair<const char*, const char*> shots[] = {
        { "JP Brass", "jupiter.png" }, { "Poly-Mod Bell", "prophet.png" }, { "SEM Notch Sweep", "ob.png" }, { "CS Blade Brass", "cs.png" } };
    auto& bank = dp::factoryPresets();
    for (auto& [name, file] : shots)
        for (size_t i = 0; i < bank.size(); ++i)
            if (juce::String (bank[i].name) == name)
            {
                proc.setCurrentProgram ((int) i);
                juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
                render (proc, *ed, out.getChildFile (file));
            }
    ed.reset();
    return 0;
}
