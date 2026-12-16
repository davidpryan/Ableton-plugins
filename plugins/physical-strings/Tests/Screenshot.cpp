// Renders the editor to PNG files for a visual check: PhysicalStringsScreenshot <output dir>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

static void play(PhysicalStringsProcessor& proc, std::initializer_list<int> notes, int blocks)
{
    juce::AudioBuffer<float> buf(2, 512);
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0)
            for (int n : notes) midi.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8) 100), 0);
        proc.processBlock(buf, midi);
    }
}

static void render(juce::AudioProcessorEditor& ed, const juce::File& file)
{
    for (int i = 0; i < 8; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil(40);
    auto img = ed.createComponentSnapshot(ed.getLocalBounds(), true, 2.0f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os(file);
    if (os.openedOk()) fmt.writeImageToStream(img, os);
}

static void preset(PhysicalStringsProcessor& proc, const juce::String& name)
{
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        if (proc.getProgramName(i) == name) { proc.applyFactoryPreset(i); return; }
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    struct Shot { const char* preset; const char* file; std::initializer_list<int> notes; };
    const Shot shots[] = {
        { "Music Box", "musicbox.png", { 72, 76, 79, 84 } },
        { "Kalimba Buzz", "kalimba.png", { 60, 64, 67 } },
        { "Concert Harp", "harp.png", { 48, 55, 60, 64, 67, 72 } },
        { "Marimba", "marimba.png", { 60, 63, 67, 70 } },
        { "Tanpura Drone Pa", "tanpura.png", { 48 } },
    };
    for (const auto& s : shots)
    {
        PhysicalStringsProcessor proc;
        proc.prepareToPlay(48000.0, 512);
        std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
        preset(proc, s.preset);
        render(*ed, out.getChildFile("tmp.png")); // let the parameters settle
        play(proc, s.notes, 60);
        render(*ed, out.getChildFile(s.file));
        ed.reset();
    }
    out.getChildFile("tmp.png").deleteFile();
    return 0;
}
