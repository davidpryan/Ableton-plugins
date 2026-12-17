#pragma once
#include "PluginProcessor.h"

class WaveView; class ChartView; class PianoStrip;

class TranscribeEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit TranscribeEditor (TranscribeProcessor&);
    ~TranscribeEditor() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }

    // Readout values, refreshed by the timer (public so the views can share them).
    struct Readout
    {
        juce::String key = "-", keySub, loopKey, bpm = "-", bpmSub, chord = "-", chordRoman, nextChord, note = "-", tuning = "-", tuningSub;
        float noteCents = 0; bool noteValid = false; int noteMidi = -1;
    } ro;
    void refreshNow();

private:
    void timerCallback() override;
    void openFile();
    void stepPreset (int);
    void updateButtons();

    TranscribeProcessor& proc;
    std::unique_ptr<WaveView> overview, wave;
    std::unique_ptr<ChartView> chart;
    std::unique_ptr<PianoStrip> piano;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::TextButton openBtn { "Open audio..." }, recBtn { "Record" }, prevBtn { "<" }, nextBtn { ">" };
    juce::ComboBox presetBox;
    juce::TextButton waveTab { "Waveform" }, chartTab { "Chord chart" };
    juce::TextButton startBtn { "|<" }, backBtn { "-5s" }, playBtn { "Play" }, fwdBtn { "+5s" }, setABtn { "Set A" }, setBBtn { "Set B" },
                     bar1 { "1 bar" }, bar2 { "2 bars" }, bar4 { "4 bars" }, halfBtn { "Loop /2" }, dblBtn { "Loop x2" }, clearBtn { "Clear loop" },
                     bpmHalf { "/2" }, bpmDouble { "x2" }, sp50 { "50%" }, sp75 { "75%" }, sp100 { "100%" };
    juce::ToggleButton loopBtn { "Loop" }, a440Btn { "Match A440" }, rampBtn { "Speed trainer" }, clickBtn { "Click" }, muteBtn { "Mute input while playing" },
                       followBtn { "Record with Live transport" };
    juce::ComboBox focusBox, snapBox;
    juce::Slider speedSl, pitchSl, fineSl, stepSl, targetSl, clickVolSl, volSl;
    juce::Label snapLbl { {}, "Snap" }, focusLbl { {}, "Focus" };
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::vector<std::unique_ptr<SA>> sAtt; std::vector<std::unique_ptr<BA>> bAtt; std::vector<std::unique_ptr<CA>> cAtt;

    std::vector<juce::Rectangle<int>> cards, panels;
    juce::StringArray panelNames;
    tl::KeySpectrum keySpec;
    std::vector<float> scratch;
    bool dragOver = false, showChart = false;
    int lastPreset = -1, seenAnalysis = -1, seenClip = -1;
    float meterIn = 0, meterOut = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TranscribeEditor)
};
