// Renders the editor to PNG (run under xvfb-run on Linux): HarmonicSynthScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void render (HarmonicSynthProcessor& proc, const juce::File& file)
{
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    juce::AudioBuffer<float> buf (2, 512);
    for (int i = 0; i < 60; ++i)
    {
        juce::MidiBuffer midi;
        if (i == 0)
            for (int n : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0);
        buf.clear();
        proc.processBlock (buf, midi);
        if (i % 10 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
    juce::MidiBuffer off; off.addEvent (juce::MidiMessage::allSoundOff (1), 0);
    proc.processBlock (buf, off);
    ed.reset();
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    HarmonicSynthProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    auto shoot = [&] (const juce::String& preset, const juce::String& fileName)
    {
        for (int i = 0; i < proc.getNumPrograms(); ++i)
            if (proc.getProgramName (i) == preset) proc.applyFactory (i);
        render (proc, out.getChildFile (fileName));
    };
    shoot ("Morph Pad", "editor.png");
    shoot ("Bell Strike", "editor-resynth.png");
    return 0;
}
