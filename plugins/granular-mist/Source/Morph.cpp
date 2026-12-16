#include "Morph.h"

namespace mist
{
MorphState::MorphState (juce::AudioProcessorValueTreeState& s) : apvts (s)
{
    for (auto& corner : c) for (auto& v : corner) v.store (0.0f);
    captureAll();
}

void MorphState::captureCorner (int corner)
{
    if (corner < 0 || corner > 3) return;
    const auto& defs = paramDefs();
    for (size_t k = 0; k < defs.size(); ++k)
        if (defs[k].kind == Kind::Float && defs[k].morphable)
            if (auto* p = apvts.getParameter (defs[k].id))
                c[(size_t) corner][k].store (p->getValue());
}

void MorphState::captureAll() { for (int k = 0; k < 4; ++k) captureCorner (k); }

void MorphState::applyOverrides (int corner, const ValueList& real)
{
    if (corner < 0 || corner > 3) return;
    for (const auto& kv : real)
    {
        const int k = defIndex (kv.first);
        if (k < 0 || paramDefs()[(size_t) k].kind != Kind::Float || ! paramDefs()[(size_t) k].morphable) continue;
        if (auto* p = apvts.getParameter (kv.first))
            c[(size_t) corner][(size_t) k].store (p->convertTo0to1 (kv.second));
    }
}

juce::ValueTree MorphState::toValueTree() const
{
    juce::ValueTree t ("Morph");
    static const char* names[4] = { "A", "B", "C", "D" };
    const auto& defs = paramDefs();
    for (int k = 0; k < 4; ++k)
    {
        juce::ValueTree corner ("Corner");
        corner.setProperty ("name", names[k], nullptr);
        for (size_t i = 0; i < defs.size(); ++i)
            if (defs[i].kind == Kind::Float && defs[i].morphable)
                if (auto* p = apvts.getParameter (defs[i].id))
                    corner.setProperty (defs[i].id, p->convertFrom0to1 (c[(size_t) k][i].load()), nullptr);
        t.appendChild (corner, nullptr);
    }
    return t;
}

void MorphState::fromValueTree (const juce::ValueTree& t)
{
    captureAll();                                   // start from the knobs: missing entries stay at the knob value
    if (! t.isValid()) return;
    const auto& defs = paramDefs();
    for (int k = 0; k < 4 && k < t.getNumChildren(); ++k)
    {
        const auto corner = t.getChild (k);
        for (size_t i = 0; i < defs.size(); ++i)
            if (defs[i].kind == Kind::Float && defs[i].morphable && corner.hasProperty (defs[i].id))
                if (auto* p = apvts.getParameter (defs[i].id))
                    c[(size_t) k][i].store (juce::jlimit (0.0f, 1.0f, p->convertTo0to1 ((float) (double) corner.getProperty (defs[i].id))));
    }
}
}
