#pragma once
#include "UiCommon.h"
#include "GraphView.h"

// ---------------------------------------------------------------- selected band
class BandPanel : public juce::Component, private juce::Timer
{
public:
    explicit BandPanel (PrismEqProcessor&);
    void setBand (int i);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override { repaint(); }
    void refreshEnabled();
    PrismEqProcessor& proc;
    int band = -1;
    ui::ParamToggle on { "On" }, solo { "Solo", ui::col::accent2 }, below { "Below" }, autoThr { "Auto" }, sc { "Ext SC", ui::col::accent2 };
    ui::ParamCombo type, slope, place, dyn;
    ui::ParamKnob freq { "Frequency" }, gain { "Gain" }, q { "Q" }, thr { "Threshold", ui::col::accent2 }, range { "Range", ui::col::accent2 },
                  atk { "Attack", ui::col::accent2 }, rel { "Release", ui::col::accent2 };
    juce::TextButton del { "Delete" };
    juce::Label hint;
    juce::Rectangle<int> meterArea;
    std::unique_ptr<juce::SliderParameterAttachment> soloAtt;
};

// ---------------------------------------------------------------- smart:EQ style
class SmartPanel : public juce::Component, private juce::Timer
{
public:
    explicit SmartPanel (PrismEqProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
private:
    void timerCallback() override;
    PrismEqProcessor& proc;
    ui::ParamToggle on { "Smart EQ On" }, group { "Group mode (unmask)" };
    ui::ParamCombo profile, genre;
    ui::ParamKnob amount { "Curve Amount" }, unmask { "Unmask" };
    juce::TextButton learn { "Learn" }, clear { "Clear" }, suggest { "Suggest bands" };
    juce::Slider grp, prio;
    std::unique_ptr<juce::SliderParameterAttachment> grpAtt, prioAtt;
    juce::Label status, grpLbl, prioLbl;
};

// ---------------------------------------------------------------- EQ match
class MatchPanel : public juce::Component, private juce::Timer
{
public:
    explicit MatchPanel (PrismEqProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    PrismEqProcessor& proc;
    ui::ParamToggle on { "EQ Match On" };
    ui::ParamKnob amount { "Match Amount" }, smooth { "Smoothing" };
    juce::TextButton capSrc { "Capture Source" }, capRef { "Capture Reference" }, clear { "Clear" }, bake { "Bake to bands" };
    juce::ToggleButton refFromSc { "Reference from sidechain input" };
    juce::Label status;
};

// ---------------------------------------------------------------- 32-band spacer
class SpacerBars : public juce::Component, private juce::Timer
{
public:
    explicit SpacerBars (PrismEqProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { paintAt (e); }
    void mouseDrag (const juce::MouseEvent& e) override { paintAt (e); }
    void mouseUp (const juce::MouseEvent&) override { if (last >= 0) { if (auto* p = proc.apvts.getParameter (params::sid (last))) p->endChangeGesture(); last = -1; } }
    void mouseDoubleClick (const juce::MouseEvent&) override { resetAll(); }
    void resetAll();
private:
    void timerCallback() override { repaint(); }
    void paintAt (const juce::MouseEvent&);
    PrismEqProcessor& proc;
    int last = -1;
};

class SpacerPanel : public juce::Component, private juce::Timer
{
public:
    explicit SpacerPanel (PrismEqProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override { repaint(); }
    PrismEqProcessor& proc;
    ui::ParamToggle on { "Spacer On" };
    ui::ParamKnob amount { "Amount" }, depth { "Depth" }, thr { "Threshold" }, range { "Range" }, atk { "Attack" }, rel { "Release" }, hp { "SC Low Cut" }, lp { "SC High Cut" };
    ui::ParamCombo target, scMode;
    juce::Label tl { {}, "Duck" }, sl { {}, "Sidechain" };
    SpacerBars bars;
    juce::TextButton resetBars { "Reset bands" };
};

// ---------------------------------------------------------------- instance list
class InstancePanel : public juce::Component, private juce::Timer
{
public:
    InstancePanel (PrismEqProcessor&, GraphView&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void timerCallback() override { repaint(); }
    PrismEqProcessor& proc;
    GraphView& graph;
    juce::TextEditor nameEd;
    juce::ToggleButton collisions { "Collision detection" };
    juce::Slider grp, prio;
    std::unique_ptr<juce::SliderParameterAttachment> grpAtt, prioAtt;
    juce::Label grpLbl { {}, "Group" }, prioLbl { {}, "Priority" }, nameLbl { {}, "This instance" };
    juce::Rectangle<int> listArea;
    std::vector<std::pair<juce::Rectangle<int>, int>> rowHit;
};
