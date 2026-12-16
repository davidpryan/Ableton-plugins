#pragma once
#include "UiCommon.h"
#include "../PluginProcessor.h"

class GraphView : public juce::Component, private juce::Timer
{
public:
    explicit GraphView (PrismEqProcessor&);
    ~GraphView() override { stopTimer(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; tip.clear(); repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    int selected = -1;
    std::function<void (int)> onSelect;
    // overlays set by the editor
    bool showSmartCurve = false, showMatchCurve = false, showCollisions = false;
    std::vector<int> overlayInstances;                 // instance ids to draw

private:
    struct SlotEval { prism::SectionList list; prism::Biquad bq[prism::kMaxSections]; prism::BandParams bp; bool active = false; float gain = 0; };

    void timerCallback() override { repaint(); }
    double xOf (double f) const;
    double fOf (double x) const;
    double yOfDb (double db) const;
    double dbOfY (double y) const;
    double yOfAna (double db) const;
    double dbRangeHalf() const;
    juce::Rectangle<float> plotArea() const;
    double bandNodeDb (int i) const;
    int hitTest (juce::Point<float>) const;
    void setParam (const juce::String& id, float v, bool gesture = false);
    void beginGesture (const juce::String& id);
    void endGesture (const juce::String& id);
    int firstFreeBand() const;
    int createBand (double freq, double gainDb, prism::BandType t = prism::BandType::Bell);
    void deleteBand (int i);
    void showMenu (int band, juce::Point<float> where);
    void evalSetup (const prism::EngineParams&);
    double evalDb (const SlotEval&, double f) const;
    void drawAnalyzer (juce::Graphics&, int stream, juce::Colour c, bool fill, float alpha);
    float analyzerAt (int stream, double f, double fPrev, double fNext) const;
    void drawOverlays (juce::Graphics&);
    double anaTiltDb (double f) const;
    float ownOffset() const;

    PrismEqProcessor& proc;
    int hover = -1, dragBand = -1;
    bool qDrag = false;
    juce::Point<float> dragStart; double dragFreq0 = 0, dragGain0 = 0, dragQ0 = 1;
    juce::String tip; juce::Point<float> tipPos;
    juce::Array<juce::String> gestureOpen;
    std::vector<float> peakHold;
    SlotEval slots[prism::kSlots];
    prism::EngineParams evParams;
    float gains[prism::kSlots] {};
    int phaseMode = 0;
    double fsNow = 48000.0;
    juce::Path pathScratch;
};
