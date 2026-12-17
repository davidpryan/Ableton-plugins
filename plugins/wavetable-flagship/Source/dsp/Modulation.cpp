#include "Modulation.h"

namespace tessera
{

juce::String modSourceName (ModSource s)
{
    const int i = (int) s;
    if (s >= ModSource::Env1 && s <= ModSource::Env4)     return "Envelope " + juce::String (i - (int) ModSource::Env1 + 1);
    if (s >= ModSource::Lfo1 && s <= ModSource::Lfo8)     return "LFO " + juce::String (i - (int) ModSource::Lfo1 + 1);
    if (s >= ModSource::Macro1 && s <= ModSource::Macro8) return "Macro " + juce::String (i - (int) ModSource::Macro1 + 1);
    switch (s)
    {
        case ModSource::Velocity:   return "Velocity";
        case ModSource::Note:       return "Note (Key Track)";
        case ModSource::ModWheel:   return "Mod Wheel";
        case ModSource::PitchBend:  return "Pitch Bend";
        case ModSource::Aftertouch: return "Aftertouch";
        case ModSource::Slide:      return "MPE Slide (CC74)";
        case ModSource::Random:     return "Random (per note)";
        case ModSource::Alternate:  return "Alternate";
        case ModSource::Expression: return "Expression (CC11)";
        case ModSource::Sustain:    return "Sustain Pedal";
        case ModSource::Random2:    return "Random 2 (per note)";
        case ModSource::Random3:    return "Random 3 (per note)";
        case ModSource::Lift:       return "Lift (release velocity)";
        case ModSource::Gate:       return "Gate (key held)";
        case ModSource::VoiceAge:   return "Voice Age (0 to 1 over 4 s)";
        case ModSource::Wander:     return "Wander (smooth random drift)";
        default:                    return "None";
    }
}

juce::String modSourceShortName (ModSource s)
{
    const int i = (int) s;
    if (s >= ModSource::Env1 && s <= ModSource::Env4)     return "ENV " + juce::String (i - (int) ModSource::Env1 + 1);
    if (s >= ModSource::Lfo1 && s <= ModSource::Lfo8)     return "LFO " + juce::String (i - (int) ModSource::Lfo1 + 1);
    if (s >= ModSource::Macro1 && s <= ModSource::Macro8) return "M" + juce::String (i - (int) ModSource::Macro1 + 1);
    switch (s)
    {
        case ModSource::Velocity:   return "VEL";
        case ModSource::Note:       return "NOTE";
        case ModSource::ModWheel:   return "MW";
        case ModSource::PitchBend:  return "PB";
        case ModSource::Aftertouch: return "AT";
        case ModSource::Slide:      return "SLIDE";
        case ModSource::Random:     return "RAND";
        case ModSource::Alternate:  return "ALT";
        case ModSource::Expression: return "EXPR";
        case ModSource::Sustain:    return "SUS";
        case ModSource::Random2:    return "RND2";
        case ModSource::Random3:    return "RND3";
        case ModSource::Lift:       return "LIFT";
        case ModSource::Gate:       return "GATE";
        case ModSource::VoiceAge:   return "AGE";
        case ModSource::Wander:     return "DRFT";
        default:                    return "-";
    }
}

juce::Colour modSourceColour (ModSource s)
{
    if (s >= ModSource::Env1 && s <= ModSource::Env4)     return juce::Colour (0xffff8a4c); // amber
    if (s >= ModSource::Lfo1 && s <= ModSource::Lfo8)     return juce::Colour (0xff4cc9ff); // cyan
    if (s >= ModSource::Macro1 && s <= ModSource::Macro8) return juce::Colour (0xffc77dff); // violet
    if (s == ModSource::None)                             return juce::Colours::grey;
    return juce::Colour (0xff7ee081);                                                       // green: performance
}

bool modSourceIsBipolarByNature (ModSource s)
{
    return s == ModSource::PitchBend || s == ModSource::Note || s == ModSource::Alternate || s == ModSource::Wander;
}

bool modSourceIsPerVoice (ModSource s)
{
    return (s >= ModSource::Env1 && s <= ModSource::Lfo8) || s == ModSource::Velocity || s == ModSource::Note
        || s == ModSource::Random || s == ModSource::Alternate || s == ModSource::Slide || s == ModSource::Aftertouch
        || s == ModSource::Random2 || s == ModSource::Random3 || s == ModSource::Lift || s == ModSource::Gate || s == ModSource::VoiceAge;
}

//==============================================================================
juce::ValueTree ModSlot::toValueTree() const
{
    juce::ValueTree v ("ModSlot");
    v.setProperty ("src", (int) source, nullptr);
    v.setProperty ("aux", (int) aux, nullptr);
    v.setProperty ("dest", dest >= 0 ? juce::String (spec ((PID) dest).id) : juce::String(), nullptr);
    v.setProperty ("amount", amount, nullptr);
    v.setProperty ("bipolar", bipolar, nullptr);
    v.setProperty ("curve", curve, nullptr);
    v.setProperty ("enabled", enabled, nullptr);
    return v;
}

ModSlot ModSlot::fromValueTree (const juce::ValueTree& v)
{
    ModSlot s;
    s.source = (ModSource) juce::jlimit (0, kNumModSources - 1, (int) v.getProperty ("src", 0));
    s.aux = (ModSource) juce::jlimit (0, kNumModSources - 1, (int) v.getProperty ("aux", 0));
    const juce::String destId = v.getProperty ("dest").toString();
    s.dest = -1;
    if (destId.isNotEmpty())
        for (const auto& p : paramSpecs())
            if (destId == p.id) { s.dest = idx (p.pid); break; }
    s.amount = juce::jlimit (-1.0f, 1.0f, (float) v.getProperty ("amount", 0.0f));
    s.bipolar = (bool) v.getProperty ("bipolar", false);
    s.curve = juce::jlimit (-1.0f, 1.0f, (float) v.getProperty ("curve", 0.0f));
    s.enabled = (bool) v.getProperty ("enabled", true);
    return s;
}

//==============================================================================
ModMatrix::ModMatrix() = default;

ModSlot ModMatrix::getSlot (int i) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return slots[(size_t) juce::jlimit (0, kNumModSlots - 1, i)];
}

void ModMatrix::setSlot (int i, const ModSlot& s)
{
    if (i < 0 || i >= kNumModSlots) return;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        slots[(size_t) i] = s;
    }
    version.fetch_add (1);
}

void ModMatrix::clearAll()
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        for (auto& s : slots) s = {};
    }
    version.fetch_add (1);
}

int ModMatrix::addRoute (ModSource src, PID dest, float amount, bool bipolar)
{
    int target = -1;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        for (int i = 0; i < kNumModSlots; ++i)
            if (slots[(size_t) i].source == src && slots[(size_t) i].dest == idx (dest) && slots[(size_t) i].aux == ModSource::None)
            { target = i; break; }
        if (target < 0)
            for (int i = 0; i < kNumModSlots; ++i)
                if (slots[(size_t) i].source == ModSource::None || slots[(size_t) i].dest < 0)
                { target = i; break; }
        if (target < 0) return -1;
        auto& s = slots[(size_t) target];
        s.source = src; s.dest = idx (dest); s.amount = juce::jlimit (-1.0f, 1.0f, amount); s.bipolar = bipolar; s.enabled = true;
    }
    version.fetch_add (1);
    return target;
}

void ModMatrix::removeRoutesFor (PID dest, ModSource src)
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        for (auto& s : slots)
            if (s.dest == idx (dest) && (src == ModSource::None || s.source == src)) s = {};
    }
    version.fetch_add (1);
}

std::vector<int> ModMatrix::findSlotsForDest (PID dest) const
{
    std::vector<int> r;
    const juce::SpinLock::ScopedLockType sl (lock);
    for (int i = 0; i < kNumModSlots; ++i)
        if (slots[(size_t) i].dest == idx (dest) && slots[(size_t) i].source != ModSource::None) r.push_back (i);
    return r;
}

int ModMatrix::getNumUsedSlots() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    int n = 0;
    for (auto& s : slots) if (s.source != ModSource::None || s.dest >= 0) ++n;
    return n;
}

juce::ValueTree ModMatrix::toValueTree() const
{
    juce::ValueTree v ("ModMatrix");
    const juce::SpinLock::ScopedLockType sl (lock);
    for (int i = 0; i < kNumModSlots; ++i)
        if (slots[(size_t) i].source != ModSource::None || slots[(size_t) i].dest >= 0)
        {
            auto c = slots[(size_t) i].toValueTree();
            c.setProperty ("index", i, nullptr);
            v.appendChild (c, nullptr);
        }
    return v;
}

void ModMatrix::fromValueTree (const juce::ValueTree& v)
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        for (auto& s : slots) s = {};
        int next = 0;
        for (const auto& c : v)
        {
            int i = c.getProperty ("index", next);
            if (i < 0 || i >= kNumModSlots) continue;
            slots[(size_t) i] = ModSlot::fromValueTree (c);
            next = i + 1;
        }
    }
    version.fetch_add (1);
}

bool ModMatrix::snapshot (std::vector<Route>& dest, int& lastVersion) const
{
    const int v = version.load();
    if (v == lastVersion) return false;
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked()) return false;
    dest.clear();
    for (const auto& s : slots)
        if (s.isActive())
            dest.push_back ({ (int) s.source, (int) s.aux, s.dest, s.amount, s.curve, s.bipolar });
    lastVersion = v;
    return true;
}

} // namespace tessera
