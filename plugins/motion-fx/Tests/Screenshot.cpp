// Renders the editor to PNG (run under xvfb-run on Linux): MotionFXScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void render (MotionFxProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::Random rng (1);
    for (int i = 0; i < 160; ++i)
    {
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < 512; ++s)
            {
                const int n = i * 512 + s;
                const double t = (n % 12000) / 48000.0;
                const double hit = 0.7 * std::exp (-t * 14.0) * std::sin (2 * juce::MathConstants<double>::pi * 90 * t);
                const double pad = 0.1 * std::sin (2 * juce::MathConstants<double>::pi * 440 * n / 48000.0);
                buf.setSample (c, s, (float) (hit + pad + 0.01 * (rng.nextFloat() - 0.5f)));
            }
        juce::MidiBuffer midi;
        proc.processBlock (buf, midi);
        if (i % 4 == 0 || i == 159) juce::MessageManager::getInstance()->runDispatchLoopUntil (35);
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
    MotionFxProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setSize (1000, 1038);
    const std::pair<const char*, const char*> shots[] = {
        { "Morph Pad Performance", "morph.png" }, { "Stutter Roll", "stutter.png" }, { "Random Glitch Dense", "glitch-random.png" }, { "Drifting Pan", "tremolo-pan.png" } };
    for (auto& [name, file] : shots)
    {
        auto& all = motionfx::factoryPresets();
        for (int i = 0; i < (int) all.size(); ++i)
            if (juce::String (all[(size_t) i].name) == name)
            {
                proc.applyFactory (i);
                if (juce::String (name) == "Stutter Roll") proc.apvts.getParameter ("stOn")->setValueNotifyingHost (1.f);
                render (proc, *ed, out.getChildFile (file));
            }
    }
    ed.reset();
    return 0;
}
