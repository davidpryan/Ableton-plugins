// Renders the editor to PNG (run under xvfb-run on Linux): FXXRayScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <random>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    XRayProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    std::mt19937 rng (3); std::uniform_real_distribution<float> d (-1.f, 1.f);
    long long t = 0;
    // "Before": a dry bass + hat pattern; capture it, then hear an "After" with a wide, louder, bass-light version
    auto fill = [&] (juce::AudioBuffer<float>& b, bool after)
    {
        for (int i = 0; i < b.getNumSamples(); ++i, ++t)
        {
            const double s = (double) t / 48000.0, beat = std::fmod (s * 2.0, 1.0);
            const float kick = (float) (std::exp (-beat * 9.0) * std::sin (6.2832 * (55.0 + 90.0 * std::exp (-beat * 25.0)) * s));
            const float hat = (beat > 0.5 ? 1.f : 0.f) * (float) std::exp (-(beat - 0.5) * 40.0) * 0.25f * d (rng);
            const float pad = 0.15f * (float) (std::sin (6.2832 * 220.0 * s) + std::sin (6.2832 * 277.2 * s));
            float l = 0.7f * kick + hat + pad, r = l;
            if (after) { l = 0.5f * kick + 1.6f * hat + 1.5f * pad + 0.1f * d (rng); r = 0.5f * kick - 1.4f * hat + 1.5f * pad + 0.1f * d (rng); }
            b.setSample (0, i, l); b.setSample (1, i, r);
        }
    };
    auto run = [&] (bool after, int blocks)
    {
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi;
        for (int i = 0; i < blocks; ++i)
        {
            fill (buf, after); proc.processBlock (buf, midi);
            if (i % 10 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
        }
    };
    run (false, 300);
    proc.requestCapture();
    run (false, 2);
    if (auto* p = proc.apvts.getParameter ("source")) p->setValueNotifyingHost (p->convertTo0to1 (1.f));
    proc.apvts.getParameter ("match")->setValueNotifyingHost (1.f);
    run (true, 300);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.f);
    juce::PNGImageFormat fmt;
    auto file = out.getChildFile ("editor.png");
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
    ed.reset();
    return 0;
}
