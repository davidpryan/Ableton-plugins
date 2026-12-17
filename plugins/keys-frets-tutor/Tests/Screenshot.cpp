// Renders the editor to PNG (run under xvfb-run on Linux): KeysFretsTutorScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void pump (TutorProcessor& proc, juce::MidiBuffer first, int blocks = 12)
{
    juce::AudioBuffer<float> buf (2, 512);
    for (int i = 0; i < blocks; ++i)
    {
        juce::MidiBuffer m; if (i == 0) m = first;
        buf.clear(); proc.processBlock (buf, m);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    }
}
static void snap (juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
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
    TutorProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto preset = [&] (const juce::String& name)
    {
        for (int i = 0; i < proc.getNumPrograms(); ++i) if (proc.getProgramName (i) == name) proc.applyFactory (i);
        proc.newQuestion();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    };
    auto notes = [] (std::initializer_list<int> v) { juce::MidiBuffer m; for (int n : v) m.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 100), 0); return m; };
    auto off = [&] { juce::MidiBuffer m; m.addEvent (juce::MidiMessage::allNotesOff (1), 0); pump (proc, m, 2); };

    preset ("Explore: D Dorian");     pump (proc, notes ({ 62, 65, 69, 72 }));              snap (*ed, out.getChildFile ("explore-dorian.png")); off();
    preset ("Circle: Explore");       pump (proc, notes ({ 67, 71, 74 }));                  snap (*ed, out.getChildFile ("circle.png")); off();
    preset ("Scales: All Major Keys"); pump (proc, notes ({ 60 + proc.q.seq[0], 60 + proc.q.seq[1] }));
                                      snap (*ed, out.getChildFile ("scale-quiz.png")); off();
    preset ("Sight-Read: Key Signatures"); pump (proc, notes ({ 64 }), 6);                  snap (*ed, out.getChildFile ("sight-read.png")); off();
    preset ("Sight-Read: Live Staff"); pump (proc, notes ({ 48, 55, 64, 67 }));             snap (*ed, out.getChildFile ("live-staff.png")); off();
    preset ("Fretboard: Every String"); pump (proc, juce::MidiBuffer(), 6);                 snap (*ed, out.getChildFile ("fretboard-quiz.png"));
    preset ("Fretboard: Drop D Pentatonic"); pump (proc, notes ({ 57 }));                   snap (*ed, out.getChildFile ("fretboard-explore.png")); off();
    ed.reset();
    return 0;
}
