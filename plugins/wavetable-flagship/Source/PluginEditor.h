#pragma once

#include "PluginProcessor.h"
#include "ui/Chrome.h"

namespace tessera
{

/**
    Tessera's editor. Everything is laid out at a base size of 1280 x 820 inside a content
    component, which is scaled to the real window size (aspect ratio is fixed).
*/
class TesseraEditor : public juce::AudioProcessorEditor,
                      public juce::DragAndDropContainer,
                      private juce::Timer,
                      private juce::KeyListener
{
public:
    explicit TesseraEditor (TesseraProcessor&);
    ~TesseraEditor() override;

    void resized() override;
    void paint (juce::Graphics&) override {}

    /** Switch page: 0 SYNTH, 1 MOD MATRIX, 2 FX, 3 VOICE / ARP. */
    void showPage (int page);
    /** SYNTH page lower strip tab: 0-3 ENV, 4-11 LFO, 12 MACROS. */
    void selectModTab (int tab);
    void openPresetBrowser (bool saveForm = false);
    void closePresetBrowser();
    void setHelpMode (bool on);
    /** Runs one animation frame (used by the screenshot tool). */
    void tickNow() { timerCallback(); }

private:
    struct Content : juce::Component
    {
        void paint (juce::Graphics&) override;
    };

    void timerCallback() override;
    bool keyPressed (const juce::KeyPress&, juce::Component*) override;
    void layoutPages();

    ui::TesseraLookAndFeel laf;
    TesseraProcessor& proc;
    ui::UiContext ctx;
    Content content;
    ui::Header header;
    ui::SynthPage synthPage;
    ui::MatrixPage matrixPage;
    ui::FxPage fxPage;
    ui::VoicePage voicePage;
    ui::PresetBrowser browser;
    ui::KeyboardBar keys;
    ui::HintBar hintBar;
    ui::ModalHost modal;
    ui::ValueBubble valueBubble;
    ui::ExplainBubble explainBubble;
    std::unique_ptr<juce::TooltipWindow> tooltip;
    juce::ComponentBoundsConstrainer constrainer;
    int page = 0;
    bool helpMode = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TesseraEditor)
};

} // namespace tessera
