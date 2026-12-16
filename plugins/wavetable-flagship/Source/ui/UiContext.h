#pragma once

#include "Theme.h"
#include "../PluginProcessor.h"
#include <functional>
#include <vector>

namespace tessera::ui
{

class Animated;

/** One 30 Hz timer (owned by the editor) ticks every registered, visible animated component. */
class AnimationHub
{
public:
    void add (Animated* a) { items.push_back (a); }
    void remove (Animated* a) { items.erase (std::remove (items.begin(), items.end(), a), items.end()); }
    void tickAll();
private:
    std::vector<Animated*> items;
};

class Animated
{
public:
    Animated (AnimationHub& h, juce::Component& c) : hub (h), animatedComponent (c) { hub.add (this); }
    virtual ~Animated() { hub.remove (this); }
    virtual void tick() = 0;
private:
    AnimationHub& hub;
public:
    juce::Component& animatedComponent;
};

inline void AnimationHub::tickAll()
{
    auto copy = items;   // tick() may not add/remove, but be safe
    for (auto* a : copy)
    {
        bool visible = true;
        for (auto* c = &a->animatedComponent; c != nullptr; c = c->getParentComponent())
            if (! c->isVisible()) { visible = false; break; }
        if (visible) a->tick();
    }
}

//==============================================================================
struct UiContext
{
    explicit UiContext (TesseraProcessor& p) : proc (p) {}

    TesseraProcessor& proc;
    AnimationHub hub;

    // set by the editor
    juce::Component* content = nullptr;                              // scaled root (for overlays)
    std::function<void (juce::Component* anchor, const juce::String& title, const juce::String& text)> explain;
    std::function<void (std::unique_ptr<juce::Component>)> showModal;
    std::function<void()> closeModal;
    std::function<void (const juce::String& text, juce::Component* anchor)> showValueBubble;
    std::function<void()> hideValueBubble;
    std::function<void (bool openSaveForm)> openPresetBrowser;

    // drag-and-drop of modulation sources
    int dragSource = -1;            // ModSource being dragged, -1 if none
    bool helpMode = false;

    // ---- parameter helpers (message thread) ----
    juce::RangedAudioParameter* param (PID p) const { return proc.getParams().parameter (p); }
    float getNorm (PID p) const { return proc.getParams().getNormalised (p); }
    float getPlain (PID p) const { return proc.getParams().get (p); }
    int getInt (PID p) const { return proc.getParams().getInt (p); }
    bool getBool (PID p) const { return proc.getParams().getBool (p); }
    float modNorm (PID p) const { return proc.getEngine().modulatedNorm[(size_t) idx (p)].load (std::memory_order_relaxed); }

    void beginEdit (PID p) const { if (auto* q = param (p)) q->beginChangeGesture(); }
    void endEdit (PID p) const   { if (auto* q = param (p)) q->endChangeGesture(); }
    void setNorm (PID p, float n) const { if (auto* q = param (p)) q->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n)); }
    void setPlain (PID p, float v) const { if (auto* q = param (p)) q->setValueNotifyingHost (q->convertTo0to1 (v)); }
    /** One complete automation gesture. */
    void setPlainGesture (PID p, float v) const { beginEdit (p); setPlain (p, v); endEdit (p); }
    juce::String paramText (PID p) const { if (auto* q = param (p)) return q->getCurrentValueAsText(); return {}; }
    double sampleRate() const { const double sr = proc.getSampleRate(); return sr > 1000.0 ? sr : 48000.0; }
};

} // namespace tessera::ui
