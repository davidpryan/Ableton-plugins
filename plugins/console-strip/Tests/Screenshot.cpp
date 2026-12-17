// Renders the editor to PNG (run under xvfb-run on Linux): ConsoleStripScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void render (ConsoleStripProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf (2, 512);
    for (int i = 0; i < 120; ++i)
    {
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < 512; ++s)
            {
                const double t = (i * 512 + s) / 48000.0;
                const double env = std::exp (-std::fmod (t, 0.5) * 8.0);
                buf.setSample (c, s, (float) (env * (0.6 * std::sin (2 * juce::MathConstants<double>::pi * 80 * t)
                                                    + 0.1 * (juce::Random::getSystemRandom().nextFloat() - 0.5f))));
            }
        juce::MidiBuffer midi;
        proc.processBlock (buf, midi);
        if (i % 10 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.f);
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
    ConsoleStripProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto shoot = [&] (const juce::String& preset, const juce::String& fileName)
    {
        for (int i = 0; i < proc.getNumPrograms(); ++i)
            if (proc.getProgramName (i) == preset) proc.applyFactory (i);
        render (proc, *ed, out.getChildFile (fileName));
    };
    shoot ("Punchy Kick", "editor.png");
    shoot ("Lead Vocal", "editor-vocal.png");
    ed.reset();
    return 0;
}
