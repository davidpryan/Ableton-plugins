#pragma once
#include "PluginProcessor.h"
#include "Displays.h"

class CompressorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit CompressorEditor (CompressorProcessor&);
    ~CompressorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using Knob = cmp::ui::Knob;
    using Toggle = cmp::ui::Toggle;
    using Choice = cmp::ui::Choice;
    enum Tab { TabComp = 0, TabMb, TabTs, TabCk };

    struct Content : juce::Component { void paint (juce::Graphics&) override {} };

    void timerCallback() override;
    void setTab (int t);
    void layoutAll();
    void layoutRow (juce::Rectangle<int> area, std::vector<juce::Component*> items, int itemW, int gap = 6);
    void showPresetMenu();
    void stepPreset (int dir);
    void savePresetDialog();
    void selectBand (int b);
    void updatePresetLabel();
    void syncStyleCombo();
    int currentModel() const;
    juce::Colour tabColour (int t) const;

    CompressorProcessor& proc;
    cmp::ui::LnF lnf;
    juce::TooltipWindow tooltip { this, 500 };
    Content content;

    // header
    juce::TextButton presetPrev { "<" }, presetNext { ">" }, presetBtn, saveBtn { "Save" }, abBtn { "A" }, copyBtn { "A>B" }, undoBtn { "Undo" }, redoBtn { "Redo" };
    Toggle bypassBtn;
    juce::TextButton tabBtn[4];
    Toggle tabOn[4];
    int tab = 0, lastStyle = -1, lastBands = -1;

    // footer / globals
    Knob kIn, kOut, kMix;
    Toggle msBtn;
    cmp::ui::LevelMeter inMeter, outMeter;
    juce::Label latencyLabel, scLabel;

    // compressor tab
    cmp::ui::HistoryDisplay compHist;
    cmp::ui::CurveDisplay compCurve;
    cmp::ui::NeedleMeter needle;
    cmp::ui::GrBar grBar;
    juce::ComboBox styleCombo;
    std::unique_ptr<juce::ParameterAttachment> styleAtt, modelAtt;
    int styleVal = 0, modelVal = 0;   // latest values from the attachments (the raw atomics can lag inside the callback)
    Choice detector, busRatioC, busAttackC, busReleaseC;
    Knob kThr, kRatio, kKnee, kAtk, kRel, kMakeup, kCMix, kRange, kLook, kLink, kChar, kScHp, kScLp, kPeak;
    Toggle tAutoRel, tAutoGain, tScExt, tScListen, tLimit, tNoise;
    juce::Label styleLbl, detLbl, busRatioLbl, busAtkLbl, busRelLbl, scGroupLbl;
    // wave 2 models
    Knob kFetIn, kFetOut, kFetAtk, kFetRel, kVmThr, kVmOut, kVmDrive;
    Knob kOttDepth, kOttTime, kOttUp, kOttDown, kOttIn, kOttOut, kOttLow, kOttMid, kOttHigh, kOttX1, kOttX2;
    Knob kDpPunch, kDpBody, kDpCrush;
    Choice fetRatioC, vmTimeC;
    juce::Label fetRatioLbl, vmTimeLbl;
    cmp::ui::OttMeter ottMeter;

    // multiband tab
    cmp::ui::BandDisplay bandDisplay;
    Choice bModeC, phaseC;
    juce::ComboBox bandsC;
    std::unique_ptr<juce::ParameterAttachment> bandsAtt;
    Knob kMbKnee, kBThr, kBRatio, kBAtt, kBRel, kBGain, kBRange;
    Toggle tBSolo, tBByp, tBSc;
    juce::Label phaseLbl, bandsLbl, bandTitle, modeLbl;
    int selBand = 0;

    // transient tab
    cmp::ui::HistoryDisplay tsHist;
    Knob kTsAtk, kTsSus, kTsSpeed, kTsOut;
    Toggle tTsSc;

    // clipper tab
    cmp::ui::HistoryDisplay ckHist;
    cmp::ui::CurveDisplay ckCurve;
    Knob kCkDrive, kCkCeil, kCkKnee, kCkMix;
    Choice ckShapeC, ckOsC;
    juce::Label ckShapeLbl, ckOsLbl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompressorEditor)
};
