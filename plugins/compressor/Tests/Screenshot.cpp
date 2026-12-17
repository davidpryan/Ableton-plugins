// Renders the editor to PNG, one image per wave 2 model (run under xvfb-run on Linux): CompressorScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void render (CompressorProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::Random rng (1);
    for (int i = 0; i < 160; ++i)
    {
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < 512; ++s)
            {
                const int n = i * 512 + s;
                const double t = (n % 12000) / 48000.0;   // a drum-like hit every 250 ms over a quiet pad
                const double hit = 0.8 * std::exp (-t * 14.0) * std::sin (2 * juce::MathConstants<double>::pi * 90 * t);
                const double pad = 0.03 * std::sin (2 * juce::MathConstants<double>::pi * 440 * n / 48000.0);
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
    CompressorProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    const std::pair<const char*, const char*> shots[] = {
        { "All Buttons Drums", "fet.png" }, { "Vari-Mu Mix Glue", "vari-mu.png" }, { "OTT Classic", "ott.png" }, { "Snare Smack", "drum-punch.png" } };
    for (auto& [name, file] : shots)
        for (auto& p : proc.presets.factory())
            if (p.name == name) { proc.presets.apply (p); render (proc, *ed, out.getChildFile (file)); }
    ed.reset();
    return 0;
}
