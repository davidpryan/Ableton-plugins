// Hat Roller visual components: cycle visualizer, custom step grid, curve preview, drag-MIDI pad.
#pragma once
#include "UIKit.h"
#include "../Engine/HatEngine.h"
#include <set>

namespace hrui {

// Cached result of hat::generateCycle for the current settings.
struct CycleData
{
    hat::Settings settings;
    std::vector<hat::NoteEvent> events;
};

class Visualizer : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Visualizer (const CycleData& d) : data (d) { setInterceptsMouseClicks (false, false); }
    void setPlayhead (float pos, bool active) { if (pos != playhead || active != live) { playhead = pos; live = active; repaint(); } }
    void setFlash (float f) { if (f != flash) { flash = f; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    const CycleData& data;
    float playhead = 0.f, flash = 0.f;
    bool live = false;
};

// Plots velocity or pitch of the generated events (a "curve preview").
class CurvePreview : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Mode { Velocity, Pitch };
    CurvePreview (const CycleData& d, Mode m, juce::Colour c) : data (d), mode (m), colour (c) {}
    void paint (juce::Graphics&) override;
private:
    const CycleData& data;
    Mode mode;
    juce::Colour colour;
};

// Editable 16 step grid (velocity bars + ratchet row) bound to gOn/gVel/gRat parameters.
class StepGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepGrid (juce::AudioProcessorValueTreeState&);
    ~StepGrid() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setPlayhead (int step) { if (step != playStep) { playStep = step; repaint(); } }
private:
    static constexpr int N = hat::kGridSteps;
    int colAt (int x) const;
    int barsHeight() const { return getHeight() - 24; }
    void setReal (juce::RangedAudioParameter*, float v, bool openGesture);
    void closeGestures();
    bool isOn (int i) const { return on[(size_t) i]->load() > 0.5f; }
    float vel (int i) const { return vel_[(size_t) i]->load(); }
    int rat (int i) const { return juce::jlimit (1, 6, juce::roundToInt (rat_[(size_t) i]->load())); }

    std::array<juce::RangedAudioParameter*, N> pOn{}, pVel{}, pRat{};
    std::array<std::atomic<float>*, N> on{}, vel_{}, rat_{};
    std::set<juce::RangedAudioParameter*> openGestures;
    enum class Mode { None, Pending, Velocity, Ratchet } mode = Mode::None;
    int downCol = -1, playStep = -1;
    juce::Point<int> downPos;
};

// Draggable pad that exports the current cycle as a MIDI file to the host / desktop.
class DragPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragPad (const CycleData& d, std::function<juce::File()> fileMaker) : data (d), makeFile (std::move (fileMaker))
    {
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        setWantsKeyboardFocus (true);
    }
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { started = false; repaint(); }
private:
    const CycleData& data;
    std::function<juce::File()> makeFile;
    bool over = false, started = false;
};

} // namespace hrui
