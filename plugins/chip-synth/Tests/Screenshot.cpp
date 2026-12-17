// Renders the editor to PNG (run under xvfb-run on Linux): ChipSynthScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void render (ChipSynthProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf (2, 512);
    for (int i = 0; i < 90; ++i)
    {
        juce::MidiBuffer midi;
        if (i == 0) { midi.addEvent (juce::MidiMessage::noteOn (1, 57, (juce::uint8) 100), 0); midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0); }
        buf.clear();
        proc.processBlock (buf, midi);
        if (i % 10 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
    juce::MidiBuffer off; off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
    proc.processBlock (buf, off);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    ChipSynthProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto shoot = [&] (const juce::String& preset, const juce::String& fileName)
    {
        for (int i = 0; i < proc.getNumPrograms(); ++i)
            if (proc.getProgramName (i) == preset) proc.applyFactory (i);
        render (proc, *ed, out.getChildFile (fileName));
    };
    shoot ("Boss Fight", "editor.png");
    shoot ("Fast Triad Shimmer", "editor-arp.png");
    ed.reset();
    return 0;
}
