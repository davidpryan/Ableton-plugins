// Renders the editor to PNG files for a visual check: SeedSynthScreenshot <output dir> [sound to match]
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

static void render(juce::AudioProcessorEditor& ed, const juce::File& file)
{
    for (int i = 0; i < 5; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil(30);
    auto img = ed.createComponentSnapshot(ed.getLocalBounds(), true, 2.0f);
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
    SeedSynthProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    proc.applyFactoryPreset(3);
    proc.selectNode(2, false);
    render(*ed, out.getChildFile("garden.png"));
    if (argc > 2)
    {
        juce::String err;
        if (proc.loadMatchTarget(juce::File(argv[2]), err))
        {
            proc.startMatch();
            while (proc.isMatching()) juce::MessageManager::getInstance()->runDispatchLoopUntil(100);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
            render(*ed, out.getChildFile("matched.png"));
        }
        else
            std::printf("match target error: %s\n", err.toRawUTF8());
    }
    ed.reset();
    return 0;
}
