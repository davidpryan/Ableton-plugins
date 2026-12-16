#include "PresetManager.h"

namespace sc
{
namespace
{
using KV = std::pair<const char*, float>;
Preset mk (const char* name, const char* cat, std::initializer_list<KV> kv)
{
    Preset p; p.name = name; p.category = cat;
    for (auto& [id, v] : kv)
    {
        const int idx = indexOfId (id);
        jassert (idx >= 0);
        if (idx >= 0) p.values.push_back ({ idx, v });
    }
    return p;
}
enum Tg { Pop, HipHop, Edm, Rock, Indie, Lofi, Ambient, Acoustic, Rnb, PurityRing, Burial, Grimes, Samia, Oxis, Custom };
enum St { Mixing, Mastering };
enum Gl { StyleDefault, Stream14, Apple16, Loud9, Club7, Broadcast23 };
enum Ls { Stereo, Mono, Side, Lows, Mids, Highs };
}

std::vector<Preset> makeFactoryPresets()
{
    std::vector<Preset> v;
    // ---- Mix checks: tone, width and headroom while mixing (no loudness pressure)
    v.push_back (mk ("Mix Check - Pop", "Mix checks", { {"target",Pop}, {"stage",Mixing} }));
    v.push_back (mk ("Mix Check - Hip-Hop / Trap", "Mix checks", { {"target",HipHop}, {"stage",Mixing} }));
    v.push_back (mk ("Mix Check - EDM", "Mix checks", { {"target",Edm}, {"stage",Mixing} }));
    v.push_back (mk ("Mix Check - Rock", "Mix checks", { {"target",Rock}, {"stage",Mixing} }));
    v.push_back (mk ("Mix Check - Indie / Bedroom", "Mix checks", { {"target",Indie}, {"stage",Mixing} }));
    v.push_back (mk ("Mix Check - Lo-fi", "Mix checks", { {"target",Lofi}, {"stage",Mixing} }));
    v.push_back (mk ("Mix Check - Acoustic", "Mix checks", { {"target",Acoustic}, {"stage",Mixing} }));
    v.push_back (mk ("Mix Check - R&B", "Mix checks", { {"target",Rnb}, {"stage",Mixing} }));
    v.push_back (mk ("Quick Look - Last 10 s", "Mix checks", { {"target",Pop}, {"stage",Mixing}, {"window",1} }));

    // ---- Master checks: loudness goal, true peak, punch
    v.push_back (mk ("Master - Streaming Pop (-14)", "Master checks", { {"target",Pop}, {"stage",Mastering}, {"goal",Stream14} }));
    v.push_back (mk ("Master - Loud Pop (-9)", "Master checks", { {"target",Pop}, {"stage",Mastering}, {"goal",Loud9} }));
    v.push_back (mk ("Master - Trap (-8)", "Master checks", { {"target",HipHop}, {"stage",Mastering}, {"goal",StyleDefault} }));
    v.push_back (mk ("Master - Club EDM (-7)", "Master checks", { {"target",Edm}, {"stage",Mastering}, {"goal",Club7} }));
    v.push_back (mk ("Master - Apple Music (-16)", "Master checks", { {"target",Indie}, {"stage",Mastering}, {"goal",Apple16} }));
    v.push_back (mk ("Master - Ambient (-16)", "Master checks", { {"target",Ambient}, {"stage",Mastering}, {"goal",Apple16} }));
    v.push_back (mk ("Master - Broadcast (-23)", "Master checks", { {"target",Acoustic}, {"stage",Mastering}, {"goal",Broadcast23} }));
    v.push_back (mk ("Master - Lo-fi Chill", "Master checks", { {"target",Lofi}, {"stage",Mastering}, {"goal",StyleDefault} }));

    // ---- Artist styles (approximate starting points; build a custom target from real references for accuracy)
    v.push_back (mk ("Purity Ring Style - Master", "Artist styles", { {"target",PurityRing}, {"stage",Mastering}, {"goal",StyleDefault} }));
    v.push_back (mk ("Purity Ring Style - Mix", "Artist styles", { {"target",PurityRing}, {"stage",Mixing} }));
    v.push_back (mk ("Burial Style - Master", "Artist styles", { {"target",Burial}, {"stage",Mastering}, {"goal",StyleDefault} }));
    v.push_back (mk ("Burial Style - Mix", "Artist styles", { {"target",Burial}, {"stage",Mixing} }));
    v.push_back (mk ("Grimes Style - Master", "Artist styles", { {"target",Grimes}, {"stage",Mastering}, {"goal",StyleDefault} }));
    v.push_back (mk ("Samia Style - Mix", "Artist styles", { {"target",Samia}, {"stage",Mixing} }));
    v.push_back (mk ("Samia Style - Master", "Artist styles", { {"target",Samia}, {"stage",Mastering}, {"goal",StyleDefault} }));
    v.push_back (mk ("Oxis Style - Mix", "Artist styles", { {"target",Oxis}, {"stage",Mixing} }));
    v.push_back (mk ("Oxis Style - Master", "Artist styles", { {"target",Oxis}, {"stage",Mastering}, {"goal",StyleDefault} }));

    // ---- Reference workflows
    v.push_back (mk ("A/B Shootout (level-matched)", "References", { {"compareTo",1}, {"levelMatch",1}, {"loop",1}, {"stage",Mastering} }));
    v.push_back (mk ("A/B In Sync With Transport", "References", { {"compareTo",1}, {"levelMatch",1}, {"follow",1}, {"loop",0}, {"stage",Mastering} }));
    v.push_back (mk ("Match My Reference Album", "References", { {"target",Custom}, {"stage",Mastering}, {"goal",StyleDefault} }));
    v.push_back (mk ("Loudness Reality Check (no match)", "References", { {"compareTo",1}, {"levelMatch",0}, {"stage",Mastering} }));

    // ---- Ear training: the Listen modes isolate what the numbers are talking about
    v.push_back (mk ("Ear: Mono Compatibility", "Ear training", { {"listen",Mono} }));
    v.push_back (mk ("Ear: Sides Only", "Ear training", { {"listen",Side} }));
    v.push_back (mk ("Ear: Low End Only", "Ear training", { {"listen",Lows} }));
    v.push_back (mk ("Ear: Mids Only (vocal zone)", "Ear training", { {"listen",Mids} }));
    v.push_back (mk ("Ear: Highs Only (air and sibilance)", "Ear training", { {"listen",Highs} }));
    v.push_back (mk ("Ear: Section By Section", "Ear training", { {"window",1}, {"resetOnPlay",1} }));
    return v;
}
}
