#include "PluginEditor.h"

using Att = juce::AudioProcessorValueTreeState;

StackRollEditor::StackRollEditor (StackRollProcessor& p) : AudioProcessorEditor (&p), proc (p), grid (p)
{
    setSize (1040, 700);
    setResizable (true, true);
    setResizeLimits (760, 520, 1800, 1200);
    addAndMakeVisible (grid);
    startTimerHz (8);

    auto setupCombo = [this] (juce::ComboBox& b, juce::Label& l, const juce::StringArray& items)
    {
        b.addItemList (items, 1);
        addAndMakeVisible (b);
        l.setJustificationType (juce::Justification::centredRight);
        l.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.7f));
        addAndMakeVisible (l);
    };
    setupCombo (barsBox, barsLbl, { "1", "2", "4", "8" });
    setupCombo (gridBox, gridLbl, { "1/4", "1/8", "1/16", "1/32" });
    setupCombo (tracksBox, tracksLbl, { "3", "4" });
    barsA = std::make_unique<Att::ComboBoxAttachment> (proc.apvts, "bars", barsBox);
    gridA = std::make_unique<Att::ComboBoxAttachment> (proc.apvts, "grid", gridBox);
    tracksA = std::make_unique<Att::ComboBoxAttachment> (proc.apvts, "tracks", tracksBox);
    tracksBox.onChange = [this] { resized(); repaint(); };

    addAndMakeVisible (previewToggle);
    previewA = std::make_unique<Att::ButtonAttachment> (proc.apvts, "preview", previewToggle);

    bpm.setSliderStyle (juce::Slider::LinearHorizontal);
    bpm.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 22);
    bpmA = std::make_unique<Att::SliderAttachment> (proc.apvts, "bpm", bpm);
    bpmLbl.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.7f));
    const bool standalone = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    if (standalone)
    {
        addAndMakeVisible (bpm); addAndMakeVisible (bpmLbl); addAndMakeVisible (playButton);
        playButton.setClickingTogglesState (true);
        playButton.onClick = [this] { proc.internalPlay.store (playButton.getToggleState()); playButton.setButtonText (playButton.getToggleState() ? "Stop" : "Play"); };
    }
    clearButton.onClick = [this] { proc.editPattern ([] (stackroll::Pattern& pat) { pat.notes.clear(); }); };
    addAndMakeVisible (clearButton);

    for (int t = 0; t < stackroll::kMaxTracks; ++t)
    {
        auto& l = lanes[(size_t) t];
        l.muteA = std::make_unique<Att::ButtonAttachment> (proc.apvts, "mute" + juce::String (t + 1), l.mute);
        l.soloA = std::make_unique<Att::ButtonAttachment> (proc.apvts, "solo" + juce::String (t + 1), l.solo);
        l.up.onClick = [this, t] { proc.setLaneBase (t, proc.getLaneBase (t) + 12); };
        l.down.onClick = [this, t] { proc.setLaneBase (t, proc.getLaneBase (t) - 12); };
        l.up.setTooltip ("Octave up (or scroll the mouse wheel over the lane)");
        for (juce::Component* c : { (juce::Component*) &l.mute, (juce::Component*) &l.solo, (juce::Component*) &l.up, (juce::Component*) &l.down })
            addAndMakeVisible (c);
    }
}

void StackRollEditor::resized()
{
    auto r = getLocalBounds();
    grid.setBounds (kGutter, kTop, r.getWidth() - kGutter - kPad, r.getHeight() - kTop - kBottom);

    auto top = juce::Rectangle<int> (150, 8, r.getWidth() - 160, 30);
    auto place = [&top] (juce::Component& lbl, juce::Component& c, int lw, int cw)
    { lbl.setBounds (top.removeFromLeft (lw)); c.setBounds (top.removeFromLeft (cw).reduced (0, 2)); top.removeFromLeft (8); };
    place (barsLbl, barsBox, 36, 56); place (gridLbl, gridBox, 36, 66); place (tracksLbl, tracksBox, 50, 56);
    previewToggle.setBounds (top.removeFromLeft (120));
    clearButton.setBounds (top.removeFromLeft (80).reduced (0, 2)); top.removeFromLeft (12);
    playButton.setBounds (top.removeFromLeft (64).reduced (0, 2)); top.removeFromLeft (6);
    bpmLbl.setBounds (top.removeFromLeft (32)); bpm.setBounds (top.removeFromLeft (200));

    const int tracks = grid.numTracks();
    const float lh = (float) (grid.getHeight() - StackGrid::kRulerH) / (float) tracks;
    for (int t = 0; t < stackroll::kMaxTracks; ++t)
    {
        auto& l = lanes[(size_t) t];
        const bool vis = t < tracks;
        for (juce::Component* c : { (juce::Component*) &l.mute, (juce::Component*) &l.solo, (juce::Component*) &l.up, (juce::Component*) &l.down })
            c->setVisible (vis);
        if (! vis) continue;
        const int y = kTop + StackGrid::kRulerH + (int) (lh * (float) t);
        l.mute.setBounds (10, y + 24, 46, 24);
        l.solo.setBounds (58, y + 24, 46, 24);
        l.up.setBounds (10, y + 54, 46, 22);
        l.down.setBounds (58, y + 54, 46, 22);
    }
}

void StackRollEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0c0e12));
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
    g.drawText ("STACK ROLL", 12, 8, 140, 30, juce::Justification::centredLeft);

    const int tracks = grid.numTracks();
    const float lh = (float) (grid.getHeight() - StackGrid::kRulerH) / (float) tracks;
    for (int t = 0; t < tracks; ++t)
    {
        const int y = kTop + StackGrid::kRulerH + (int) (lh * (float) t);
        g.setColour (StackGrid::laneColour (t));
        g.fillRect (0, y, 5, (int) lh);
        g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
        g.drawText (StackGrid::laneName (t), 12, y + 4, 100, 20, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.setFont (11.0f);
        const int base = proc.getLaneBase (t);
        g.drawText ("ch " + juce::String (t + 1) + "  " + juce::MidiMessage::getMidiNoteName (base, true, true, 4) + "-" + juce::MidiMessage::getMidiNoteName (base + 12, true, true, 4),
                    12, y + (int) lh - 24, 110, 18, juce::Justification::centredLeft);
    }
    g.setColour (juce::Colours::white.withAlpha (0.35f)); g.setFont (11.0f);
    g.drawText ("Click: add   Drag: move   Drag right edge: length   Right-click: delete   Wheel: scroll pitch (Shift = octave)",
                kGutter, getHeight() - 18, getWidth() - kGutter, 14, juce::Justification::centredLeft);
}
