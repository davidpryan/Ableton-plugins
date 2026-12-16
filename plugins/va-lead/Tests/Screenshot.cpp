// Renders every editor tab to PNG (run under xvfb-run): Screenshot <outputDir>
#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out = argc > 1 ? juce::File(argv[1]) : juce::File::getCurrentWorkingDirectory();
    out.createDirectory();
    VaLeadProcessor proc;
    proc.prepareToPlay(48000.0, 512);
    proc.applyFactoryPreset(3);
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setBounds(0, 0, 1100, 740);
    // play a chord so scope and meters show something
    juce::AudioBuffer<float> buf(2, 512);
    juce::MidiBuffer midi;
    for (int n : { 48, 55, 60, 64 }) midi.addEvent(juce::MidiMessage::noteOn(1, n, 0.8f), 0);
    for (int i = 0; i < 80; ++i) { proc.processBlock(buf, midi); midi.clear(); }
    juce::MessageManager::getInstance()->runDispatchLoopUntil(300);
    const char* names[4] = { "sound", "mod", "arp", "fx" };
    for (int t = 0; t < 4; ++t)
    {
        // find the tab buttons by text and click them
        for (int c = 0; c < ed->getNumChildComponents(); ++c) {}
        std::function<void(juce::Component*)> click = [&](juce::Component* comp)
        {
            if (auto* b = dynamic_cast<juce::TextButton*>(comp))
                if (b->getButtonText() == juce::String(names[t]).toUpperCase()) b->triggerClick();
            for (auto* ch : comp->getChildren()) click(ch);
        };
        click(ed.get());
        if (t == 1) { proc.setParamValue(va::modP(0, va::M_SRC), 1); proc.setParamValue(va::modP(0, va::M_DST), 4); proc.setParamValue(va::modP(0, va::M_AMT), 0.5f); }
        if (t == 2) { proc.setParamValue(va::kArpBase + va::A_ON, 1); }
        if (t == 3) { for (int on : { va::X_DIST_ON, va::X_PH_ON, va::X_CH_ON, va::X_DL_ON, va::X_RV_ON }) proc.setParamValue(on, 1); }
        for (int i = 0; i < 30; ++i) { proc.processBlock(buf, midi); }
        juce::MessageManager::getInstance()->runDispatchLoopUntil(400);
        auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.f);
        juce::PNGImageFormat fmt;
        juce::FileOutputStream os(out.getChildFile(juce::String(names[t]) + ".png"));
        if (os.openedOk()) { os.setPosition(0); os.truncate(); fmt.writeImageToStream(img, os); }
    }
    ed.reset();
    return 0;
}
