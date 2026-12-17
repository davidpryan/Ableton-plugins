// Renders the VOICING page to PNG (run under xvfb-run on Linux): ChordEngineScreenshot <outputDir>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <functional>

static void pump(int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil(ms); }

static void loadPreset(ChordEngineProcessor& proc, const juce::String& name)
{
    const auto names = proc.presets.getNames();
    const int i = names.indexOf(name);
    if (i >= 0) proc.presets.loadIndex(i);
    pump(150);
}

static void snap(juce::AudioProcessorEditor& ed, const juce::File& f)
{
    auto img = ed.createComponentSnapshot(ed.getLocalBounds(), true, 1.f);
    juce::PNGImageFormat fmt;
    f.deleteFile();
    juce::FileOutputStream os(f);
    if (os.openedOk()) fmt.writeImageToStream(img, os);
}

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    ChordEngineProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    std::function<bool(juce::Component&)> click = [&](juce::Component& c) {
        if (auto* b = dynamic_cast<juce::Button*>(&c))
            if (b->getButtonText() == "VOICING") { b->triggerClick(); return true; }
        for (auto* k : c.getChildren()) if (click(*k)) return true;
        return false;
    };
    auto showVoicing = [&] { click(*ed); pump(200); };
    loadPreset(proc, "Gospel Praise 2-5-1");
    showVoicing();
    snap(*ed, out.getChildFile("voicing-gospel.png"));
    loadPreset(proc, "Supersaw Lift");
    pump(300);
    snap(*ed, out.getChildFile("voicing-future-bass.png"));
    ed.reset();
    return 0;
}
