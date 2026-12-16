#pragma once

#include "Widgets.h"
#include "../dsp/Lfo.h"
#include "../dsp/Wavetable.h"

namespace tessera::ui
{

/** 3D-ish wavetable stack (or sample waveform) for one oscillator. */
class WavetableView : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    WavetableView (UiContext& c, int oscIndex);
    void paint (juce::Graphics&) override;
    void resized() override { stackDirty = true; }
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void rebuildStack();
    void rebuildSample();
    void setPosFromMouse (const juce::MouseEvent&);
    juce::Path framePath (const std::vector<float>& a, const std::vector<float>* b, float t, bool closed) const;

    UiContext& ctx;
    int osc;
    PID posPid;
    std::vector<juce::Path> stack;            // unit paths (x 0..1, y -1..1 inverted for screen)
    std::vector<juce::Path> stackFill;
    int numFrames = 0;
    juce::String tableName;
    int builtWtVersion = -1, builtSampleVersion = -1, builtEngine = -1;
    bool stackDirty = true;
    juce::Path samplePath;
    juce::String sampleName;
    float lastPos = -1.0f, lastBase = -1.0f;
    bool dragging = false;
};

/** Frequency-response display of one filter. */
class FilterView : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    FilterView (UiContext& c, int filterIndex);
    void paint (juce::Graphics&) override;
    void tick() override;
private:
    void recompute (float cutoff);
    UiContext& ctx;
    int f;
    static constexpr int kPoints = 120;
    std::array<float, kPoints> mags {};
    int lastType = -1;
    float lastCut = -1, lastRes = -1, lastDrive = -1, lastMorph = -1, lastBaseCut = -1;
    bool on = false, lastOn = false;
};

/** Draggable ADHSR envelope graph. */
class EnvView : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    EnvView (UiContext& c, int envIndex);
    void paint (juce::Graphics&) override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    struct Geo { float x0, xA, xH, xD, xS, xR, top, bottom, segW, sustainW; };
    Geo geo() const;
    int hit (juce::Point<float>) const;
    UiContext& ctx;
    int env;
    int hot = -1, active = -1;
    float startCurve = 0;
    float lastLevel = -1;
    PID pAttack, pHold, pDecay, pSustain, pRelease, pAC, pDC, pRC;
};

/** Breakpoint editor for the LFO shape. */
class LfoView : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    LfoView (UiContext& c, int lfoIndex);
    void paint (juce::Graphics&) override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    void setGrid (int divisions) { grid = divisions; repaint(); }
    int getGrid() const { return grid; }
    void applyPreset (int index);
    void reloadFromBank();
    const LfoShape& getShape() const { return shape; }
private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (8.0f, 8.0f); }
    juce::Point<float> toScreen (float x, float y) const { auto a = area(); return { a.getX() + x * a.getWidth(), a.getBottom() - y * a.getHeight() }; }
    int hitPoint (juce::Point<float>) const;
    int hitSegment (juce::Point<float>) const;
    float snap (float v, bool force = false) const;
    void commit();
    UiContext& ctx;
    int lfo;
    LfoShape shape;
    int seenVersion = -1;
    int grid = 8;
    int hotPoint = -1, dragPoint = -1, dragSeg = -1;
    float segStartCurve = 0;
    float lastPhase = -2.0f;
};

/** Mini oscilloscope. */
class ScopeView : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    explicit ScopeView (UiContext& c);
    void paint (juce::Graphics&) override;
    void tick() override;
private:
    UiContext& ctx;
    std::array<float, 2048> buf {};
    juce::Path path;
    bool wasActive = true;
};

/** Stereo peak meter, with simple ballistics. */
class LevelMeter : public juce::Component, public Animated, public juce::SettableTooltipClient
{
public:
    explicit LevelMeter (UiContext& c);
    void paint (juce::Graphics&) override;
    void tick() override;
private:
    UiContext& ctx;
    float l = 0, r = 0, holdL = 0, holdR = 0;
};

/** Little curve preview used in the mod matrix. */
void drawCurvePreview (juce::Graphics& g, juce::Rectangle<float> r, float curve, bool bipolar, juce::Colour c);

} // namespace tessera::ui
