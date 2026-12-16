// Renders the editor to PNG for a visual check: VoxMachineScreenshot <output dir>
// Feeds a synthetic sung vowel and a chord so the spectrum view has something to show.
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

static void render (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
}

static void feed (VoxMachineProcessor& proc, float seconds)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    static double ph = 0;
    for (int b = 0; b < (int) (seconds * 48000 / 512); ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            float s = 0;
            for (int h = 1; h < 40; ++h) s += std::sin ((float) (ph * h)) / (float) h * (1.0f + 2.5f * std::exp (-std::pow ((h * 140.0f - 750.0f) / 200.0f, 2.0f)) + 1.2f * std::exp (-std::pow ((h * 140.0f - 1250.0f) / 250.0f, 2.0f)));
            ph += 2.0 * juce::MathConstants<double>::pi * 140.0 / 48000.0;
            buf.setSample (0, i, s * 0.05f);
            buf.setSample (1, i, s * 0.05f);
        }
        proc.processBlock (buf, midi);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    VoxMachineProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    const int presets[2] = { 0, 16 };
    const char* names[2] = { "vocoder.png", "choir.png" };
    for (int k = 0; k < 2; ++k)
    {
        proc.applyFactoryPreset (presets[k]);
        juce::MidiBuffer on;
        juce::AudioBuffer<float> silent (2, 512);
        silent.clear();
        for (int n : { 48, 55, 60, 64 }) on.addEvent (juce::MidiMessage::noteOn (1, n, 0.9f), 0);
        proc.processBlock (silent, on);
        feed (proc, 0.6f);
        render (*ed, out.getChildFile (names[k]));
        juce::MidiBuffer off;
        off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
        proc.processBlock (silent, off);
    }
    ed.reset();
    return 0;
}
