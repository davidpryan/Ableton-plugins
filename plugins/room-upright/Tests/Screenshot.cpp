// Renders the editor to PNG files for a visual check: RoomUprightScreenshot <output dir>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

static void render(RoomUprightProcessor&, juce::AudioProcessorEditor& ed, const juce::File& file)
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
    RoomUprightProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    proc.applyFactoryPreset(0);
    render(proc, *ed, out.getChildFile("upright.png"));
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        if (proc.getProgramName(i) == "Tine Classic") proc.applyFactoryPreset(i);
    render(proc, *ed, out.getChildFile("tine.png"));
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        if (proc.getProgramName(i) == "User Samples") proc.applyFactoryPreset(i);
    render(proc, *ed, out.getChildFile("samples.png"));
    ed.reset();
    return 0;
}
