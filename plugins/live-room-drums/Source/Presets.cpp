#include "Presets.h"
#include <algorithm>

namespace lrd
{
const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Studio Live Room", "Studio", {} },
        { "Dry Seventies", "Studio", {
            { "room", -24 }, { "roomsize", 15 }, { "roomcomp", 0 }, { "oh", -8 }, { "bleed", 60 },
            { "kick_decay", 55 }, { "kick_tone", -40 }, { "kick_char", 30 },
            { "snare_decay", 60 }, { "snare_tone", -35 }, { "snare_tune", -2 }, { "snare_char", 45 },
            { "tom1_decay", 60 }, { "tom2_decay", 60 }, { "tom3_decay", 60 },
            { "tom1_tone", -40 }, { "tom2_tone", -40 }, { "tom3_tone", -40 },
            { "hat_tone", -30 }, { "crash_decay", 70 }, { "ride_decay", 70 }, { "glue", 20 } } },
        { "Big Rock Room", "Rock", {
            { "room", -4 }, { "roomsize", 75 }, { "roomcomp", 70 }, { "oh", -3 }, { "output", -2 },
            { "kick_tune", -2 }, { "kick_char", 70 }, { "kick_comp", 55 },
            { "snare_tune", -3 }, { "snare_decay", 130 }, { "snare_comp", 50 }, { "snare_level", 2 },
            { "tom1_decay", 140 }, { "tom2_decay", 140 }, { "tom3_decay", 150 },
            { "crash_level", -4 }, { "glue", 35 } } },
        { "Bedroom Indie", "Indie", {
            { "room", -12 }, { "roomsize", 22 }, { "roomcomp", 15 }, { "roomtone", -30 }, { "oh", -3 },
            { "kick_tone", -30 }, { "kick_decay", 70 }, { "kick_char", 35 },
            { "snare_tone", -20 }, { "snare_decay", 80 }, { "snare_char", 70 }, { "snare_tune", 1 },
            { "hat_tone", -25 }, { "hat_level", -7 }, { "ride_tone", -20 }, { "crash_tone", -20 },
            { "humvel", 25 }, { "humtime", 6 }, { "glue", 15 } } },
        { "Soft Folk Brush", "Indie", {
            { "room", -10 }, { "roomsize", 35 }, { "roomcomp", 0 }, { "roomtone", -20 },
            { "kick_level", -4 }, { "kick_tone", -60 }, { "kick_char", 15 },
            { "snare_tone", -70 }, { "snare_char", 90 }, { "snare_level", -3 },
            { "hat_tone", -50 }, { "ride_tone", -40 }, { "crash_tone", -40 }, { "velcurve", -40 }, { "humvel", 30 }, { "humtime", 8 } } },
        { "Tight Funk", "Funk", {
            { "room", -26 }, { "roomsize", 10 }, { "oh", -9 }, { "bleed", 40 },
            { "kick_decay", 45 }, { "kick_tune", 3 }, { "kick_char", 80 },
            { "snare_tune", 4 }, { "snare_decay", 55 }, { "snare_tone", 40 }, { "snare_char", 50 },
            { "hat_decay", 70 }, { "hat_tone", 30 }, { "glue", 30 } } },
        { "Jazz Club", "Jazz", {
            { "room", -10 }, { "roomsize", 40 }, { "roomcomp", 0 }, { "close", -6 }, { "oh", 0 },
            { "kick_tune", 7 }, { "kick_decay", 130 }, { "kick_tone", 10 }, { "kick_char", 20 }, { "kick_comp", 0 },
            { "snare_tune", 5 }, { "snare_char", 55 }, { "snare_comp", 0 },
            { "tom1_tune", 5 }, { "tom2_tune", 5 }, { "tom3_tune", 5 },
            { "ride_level", -2 }, { "ride_decay", 130 }, { "ride_char", 60 } } },
        { "Burial Crushed Room", "Style", {
            { "close", -10 }, { "room", 4 }, { "roomsize", 85 }, { "roomcomp", 95 }, { "roomtone", -60 }, { "oh", -14 },
            { "kick_tone", -50 }, { "snare_tone", -30 }, { "snare_char", 80 }, { "hat_tone", -40 },
            { "glue", 50 }, { "humvel", 30 }, { "humtime", 10 } } },
        { "Purity Ring Big Snare", "Style", {
            { "room", -4 }, { "roomsize", 90 }, { "roomcomp", 40 }, { "roomtone", 20 },
            { "snare_tune", -4 }, { "snare_decay", 180 }, { "snare_room", 100 }, { "snare_level", 3 },
            { "kick_tune", -3 }, { "kick_decay", 140 }, { "kick_room", 30 }, { "hat_level", -9 } } },
        { "Samia Live Take", "Style", {
            { "room", -9 }, { "roomsize", 50 }, { "roomcomp", 35 }, { "oh", -2 },
            { "kick_tone", -15 }, { "snare_tone", -10 }, { "snare_char", 65 },
            { "ride_tone", -10 }, { "humvel", 30 }, { "humtime", 7 }, { "glue", 25 } } },
        { "Dream Pop Wash", "Style", {
            { "room", -3 }, { "roomsize", 95 }, { "roomcomp", 55 }, { "roomtone", -10 }, { "oh", -2 }, { "ohwidth", 140 },
            { "crash_decay", 200 }, { "crash_level", -3 }, { "ride_decay", 170 }, { "snare_decay", 140 }, { "kick_tone", -30 } } },
        { "Arena", "Rock", {
            { "room", 0 }, { "roomsize", 100 }, { "roomcomp", 50 }, { "oh", 0 }, { "ohwidth", 130 },
            { "kick_char", 85 }, { "kick_comp", 60 }, { "snare_comp", 55 }, { "snare_decay", 150 },
            { "tom1_decay", 160 }, { "tom2_decay", 160 }, { "tom3_decay", 170 }, { "glue", 40 } } },
        { "Close Mics Only", "Utility", { { "oh", -60 }, { "room", -60 }, { "bleed", 0 } } },
        { "Overheads Only", "Utility", { { "close", -60 }, { "room", -60 }, { "oh", 4 } } },
        { "Room Only", "Utility", { { "close", -60 }, { "oh", -60 }, { "room", 4 } } },
        { "Lo-Fi Tape Kit", "Lo-fi", {
            { "room", -10 }, { "roomsize", 30 }, { "roomcomp", 80 }, { "roomtone", -80 },
            { "kick_tone", -70 }, { "snare_tone", -60 }, { "hat_tone", -80 }, { "crash_tone", -80 }, { "ride_tone", -80 },
            { "tom1_tone", -60 }, { "tom2_tone", -60 }, { "tom3_tone", -60 }, { "glue", 60 } } },
        { "Deep Toms", "Cinematic", {
            { "room", -4 }, { "roomsize", 80 }, { "roomcomp", 30 },
            { "tom1_tune", -5 }, { "tom2_tune", -5 }, { "tom3_tune", -6 },
            { "tom1_decay", 200 }, { "tom2_decay", 220 }, { "tom3_decay", 250 },
            { "tom1_level", 2 }, { "tom2_level", 2 }, { "tom3_level", 3 }, { "kick_tune", -4 } } },
        { "Audience View", "Studio", { { "perspective", 1 } } },
    };
    return p;
}

std::vector<float> presetValues(const Preset& p)
{
    auto v = defaultValues();
    const auto& defs = paramDefs();
    for (const auto& kv : p.values)
    {
        const int i = paramIndex(kv.first);
        if (i >= 0) v[(size_t) i] = std::min(defs[(size_t) i].max, std::max(defs[(size_t) i].min, kv.second));
    }
    return v;
}
} // namespace lrd
