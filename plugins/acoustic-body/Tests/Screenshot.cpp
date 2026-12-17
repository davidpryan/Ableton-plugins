// Renders the editor to PNG files for a visual check: AcousticBodyScreenshot <output dir>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

static void strum (AcousticBodyProcessor& proc, int blocks)
{
    // a crude plucked-string DI so the meters show signal
    juce::AudioBuffer<float> buf (2, 512);
    juce::Random r (7);
    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float env = std::exp (-(float) ((b % 20) * 512 + i) / 6000.f);
            const float v = 0.3f * env * (r.nextFloat() * 2.f - 1.f);
            buf.setSample (0, i, v); buf.setSample (1, i, v);
        }
        juce::MidiBuffer midi;
        proc.processBlock (buf, midi);
    }
}

static void render (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    for (int i = 0; i < 8; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.0f);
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
    struct Shot { const char* preset; const char* file; };
    const Shot shots[] = { { "Classic Spaced Pair", "editor.png" }, { "Sound Hole Boom", "soundhole.png" },
                           { "Jazz Archtop", "archtop.png" }, { "Resonator Slide", "resonator.png" } };
    for (const auto& s : shots)
    {
        AcousticBodyProcessor proc;
        proc.prepareToPlay (48000.0, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        for (int i = 0; i < proc.getNumPrograms(); ++i)
            if (proc.getProgramName (i) == s.preset) { proc.applyFactory (i); break; }
        render (*ed, out.getChildFile ("tmp.png"));
        strum (proc, 30);
        render (*ed, out.getChildFile (s.file));
        ed.reset();
    }
    out.getChildFile ("tmp.png").deleteFile();
    return 0;
}
