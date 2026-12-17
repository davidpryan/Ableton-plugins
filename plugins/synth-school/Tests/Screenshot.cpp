// Renders the editor to PNG (run under xvfb-run on Linux): SynthSchoolScreenshot <outputDir>
#include "PluginProcessor.h"
#include "PluginEditor.h"

static void render (SynthSchoolProcessor& proc, juce::AudioProcessorEditor& ed, const juce::File& file)
{
    juce::AudioBuffer<float> buf (2, 512);
    for (int i = 0; i < 70; ++i)
    {
        juce::MidiBuffer midi;
        if (i == 0) { midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 100), 0); midi.addEvent (juce::MidiMessage::noteOn (1, 55, (juce::uint8) 100), 0); }
        buf.clear();
        proc.processBlock (buf, midi);
        if (i % 10 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.f);
    juce::PNGImageFormat fmt;
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk()) fmt.writeImageToStream (img, os);
    juce::MidiBuffer off; off.addEvent (juce::MidiMessage::allNotesOff (1), 0);
    proc.processBlock (buf, off);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    SynthSchoolProcessor proc;
    proc.setPlayConfigDetails (0, 2, 48000.0, 512);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());

    // Lessons tab: lesson 2 started, first step done
    proc.tabSelected = 0; proc.lessonSelected = 1; proc.resetLesson (1);
    if (auto* p = proc.apvts.getParameter ("cutoff")) p->setValueNotifyingHost (p->convertTo0to1 (900.f));
    juce::MessageManager::getInstance()->runDispatchLoopUntil (150);
    proc.updateLessonProgress();
    render (proc, *ed, out.getChildFile ("lessons.png"));

    // Challenges tab with a score
    proc.tabSelected = 1; proc.challengeSelected = 3;
    proc.applyOverridesToParams ({ { "cutoff", 1500 }, { "envamt", 2 }, { "fltd", 200 }, { "amps", 0 }, { "ampd", 300 } });
    proc.checkChallenge (3);
    ed.reset(); ed.reset (proc.createEditor());
    render (proc, *ed, out.getChildFile ("challenges.png"));

    // Explain tab
    proc.tabSelected = 2;
    for (int i = 0; i < proc.getNumPrograms(); ++i) if (proc.getProgramName (i) == "Acid Squelch") proc.applyFactory (i);
    ed.reset(); ed.reset (proc.createEditor());
    render (proc, *ed, out.getChildFile ("explain.png"));
    ed.reset();
    return 0;
}
