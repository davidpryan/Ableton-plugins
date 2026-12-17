// Renders the editor to PNG (run under xvfb-run on Linux): StratAtmosScreenshot <outputDir>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

static void render(StratAtmosProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf(2, 512);
    for (int i = 0; i < 120; ++i)
    {
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < 512; ++s)
            {
                const double t = (i * 512 + s) / 48000.0;
                buf.setSample(c, s, (float) (0.2 * std::sin(2 * juce::MathConstants<double>::pi * 110 * t)
                                             + 0.1 * std::sin(2 * juce::MathConstants<double>::pi * 220 * t)));
            }
        juce::MidiBuffer midi;
        proc.processBlock(buf, midi);
        if (i % 10 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil(40);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil(400);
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
    StratAtmosProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    auto show = [&](const char* preset, const char* file)
    {
        for (int i = 0; i < proc.getNumPrograms(); ++i)
            if (proc.getProgramName(i) == preset) proc.applyFactoryPreset(i);
        render(proc, *ed, out.getChildFile(file));
    };
    show("Oxis Haze", "screenshot.png");
    show("Djent Tight", "high-gain.png");
    show("Fuzz Stack", "pedalboard.png");
    show("Glide Wall", "shoegaze-wall.png");
    ed.reset();
    return 0;
}
