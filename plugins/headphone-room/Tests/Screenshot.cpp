// Renders the editor to PNG (run under xvfb-run on Linux): HeadphoneRoomScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <random>

static void setParam (HeadphoneRoomProcessor& p, const char* id, float plain)
{
    if (auto* prm = p.apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    HeadphoneRoomProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    std::mt19937 rng (3); std::uniform_real_distribution<float> d (-1.f, 1.f);
    long long t = 0;
    auto run = [&] (int blocks)
    {
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i, ++t)
            {
                const double s = (double) t / 48000.0, beat = std::fmod (s * 2.0, 1.0);
                const float kick = (float) (std::exp (-beat * 9.0) * std::sin (6.2832 * (55.0 + 90.0 * std::exp (-beat * 25.0)) * s));
                const float hat = (beat > 0.5 ? 1.f : 0.f) * (float) std::exp (-(beat - 0.5) * 40.0) * 0.2f * d (rng);
                buf.setSample (0, i, 0.5f * kick + hat); buf.setSample (1, i, 0.5f * kick - 0.6f * hat);
            }
            proc.processBlock (buf, midi);
            if (b % 10 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
        }
    };
    auto shot = [&] (const char* name)
    {
        run (60);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.f);
        auto file = out.getChildFile (name);
        file.deleteFile();
        juce::FileOutputStream os (file);
        juce::PNGImageFormat fmt;
        if (os.openedOk()) fmt.writeImageToStream (img, os);
    };
    setParam (proc, "phone", 1.f);   // closed-back studio
    setParam (proc, "mix", 0.45f);
    shot ("editor.png");
    setParam (proc, "mode", 1.f);    // crossfeed
    setParam (proc, "phone", 5.f);   // in-ear monitors
    setParam (proc, "target", 1.f);
    setParam (proc, "xfeed", 0.6f);
    shot ("editor-crossfeed.png");
    ed.reset();
    return 0;
}
