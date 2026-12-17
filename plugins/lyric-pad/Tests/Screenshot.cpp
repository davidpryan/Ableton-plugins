// Renders the editor to PNG (run under xvfb-run on Linux): LyricPadScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void snap (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 2.f);
    juce::PNGImageFormat fmt; file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    PadProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto preset = [&] (const juce::String& name, int line)
    {
        for (int i = 0; i < proc.getNumPrograms(); ++i) if (proc.getProgramName (i) == name) proc.applyFactory (i);
        proc.selectedLine = line;
        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
        proc.analysis();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    };
    preset ("Pop 4/4: Verse Couplets", 1);   snap (*ed, out.getChildFile ("verse-couplets.png"));
    preset ("Demo: Fix the Stress", 0);      snap (*ed, out.getChildFile ("fix-the-stress.png"));
    preset ("Waltz 3/4: Lantern Ballad", 2); snap (*ed, out.getChildFile ("waltz.png"));
    preset ("Hip-Hop: 16-Bar Bounce", 0);    snap (*ed, out.getChildFile ("hip-hop.png"));
    ed.reset();
    return 0;
}
