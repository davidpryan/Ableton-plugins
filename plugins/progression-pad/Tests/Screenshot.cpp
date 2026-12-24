// Renders the editor to editor.png (run under xvfb-run on Linux): ProgressionPadShot <outputDir>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    ProgressionProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        if (proc.getProgramName(i) == "Sunday Walk-Up") proc.setCurrentProgram(i);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    proc.setParam(ids::sync, 1.f);
    proc.padDown(1);
    juce::AudioBuffer<float> audio(2, 512);
    juce::MidiBuffer midi;
    for (int i = 0; i < 300; ++i) { midi.clear(); proc.processBlock(audio, midi); }
    juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.f);
    const auto f = out.getChildFile("editor.png");
    f.deleteFile();
    juce::FileOutputStream os(f);
    if (os.openedOk()) juce::PNGImageFormat().writeImageToStream(img, os);
    return 0;
}
