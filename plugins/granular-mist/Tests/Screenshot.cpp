// Renders the editor to PNG for the 1.1 features (run under xvfb-run on Linux): GranularMistScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void feed (GranularMistAudioProcessor& proc, int blocks, int& t)
{
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    juce::Random rnd (7);
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < 512; ++i, ++t)
        {
            const double x = t / 48000.0;
            const float env = (float) (0.6 + 0.4 * std::sin (x * 1.3));
            const float v = env * (0.18f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * x)
                                 + 0.12f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 330.0 * x)
                                 + 0.08f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 554.4 * x))
                          + 0.03f * (rnd.nextFloat() * 2.0f - 1.0f);
            buf.setSample (0, i, v); buf.setSample (1, i, v);
        }
        proc.processBlock (buf, midi);
        if (b % 4 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
    }
}

static void snap (juce::Component& ed, const juce::File& file)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
}

static void loadPreset (GranularMistAudioProcessor& proc, const char* name)
{
    const auto& all = proc.presets.getAll();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].name == name) { proc.presets.loadIndex ((int) i); break; }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
}

static void setParam (GranularMistAudioProcessor& proc, const char* id, float real)
{
    if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (real));
}

static void clickButton (juce::Component& root, const juce::String& text)
{
    for (auto* c : root.getChildren())
        if (auto* b = dynamic_cast<juce::Button*> (c))
            if (b->getButtonText() == text) { b->triggerClick(); break; }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    GranularMistAudioProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    int t = 0;

    loadPreset (proc, "Spectral Echoes");
    feed (proc, 200, t);
    snap (*ed, out.getChildFile ("spectral-bin-fx.png"));

    loadPreset (proc, "Capture And Stretch");
    setParam (proc, mist::ids::spCapture, 1.0f);
    feed (proc, 280, t);
    setParam (proc, mist::ids::spCapture, 0.0f);
    feed (proc, 120, t);
    snap (*ed, out.getChildFile ("spectral-sampler.png"));

    loadPreset (proc, "Slice Shuffle");
    clickButton (*ed, "SEQ");
    feed (proc, 220, t);
    snap (*ed, out.getChildFile ("fragments.png"));

    ed.reset();
    return 0;
}
