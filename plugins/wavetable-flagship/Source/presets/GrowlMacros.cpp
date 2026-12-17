#include "GrowlMacros.h"
#include <array>

namespace tessera::growl
{

namespace
{
    const std::array<Style, 6> styles {{
        { "Spectral Growl", "Opens the spectral warp and the drive together: the classic growl swell.", WarpMode::HarmShift, 0.0f },
        { "Formant Snarl",  "Sweeps the formant filter vowel while the wavetable moves: talking, snarling bass.", WarpMode::Smear, 0.0f },
        { "Screamer",       "Stretches the harmonics and pushes resonance and drive for a screech.", WarpMode::HarmStretch, 0.0f },
        { "Hollow Rattle",  "Combs the spectrum into a hollow, rattling buzz.", WarpMode::Comb, 0.0f },
        { "Wobble Speed",   "Speeds up the first LFO while the filter and wavetable follow: a rising wobble.", WarpMode::TiltBright, 0.0f },
        { "Fold Fury",      "Reflects the top of the spectrum back down and adds drive: harsh, folded screech.", WarpMode::SpecFold, 0.0f },
    }};
}

int numStyles() noexcept { return (int) styles.size(); }
const Style& style (int i) noexcept { return styles[(size_t) juce::jlimit (0, (int) styles.size() - 1, i)]; }

void forEachRoute (int styleIndex, int osc, int filter, const std::function<void (PID, float)>& route)
{
    const PID warp1 = oscParam (osc, PID::oscAWarpAmt), warp2 = oscParam (osc, PID::oscAWarp2Amt), pos = oscParam (osc, PID::oscAPos);
    const PID cutoff = filterParam (filter, PID::flt1Cutoff), res = filterParam (filter, PID::flt1Res), morph = filterParam (filter, PID::flt1Var);
    switch (juce::jlimit (0, numStyles() - 1, styleIndex))
    {
        case 0: route (warp1, 0.7f); route (cutoff, 0.2f);  route (PID::fxDistDrive, 0.4f); route (pos, 0.15f); break;
        case 1: route (morph, 0.7f); route (pos, 0.4f);     route (warp1, 0.4f);            route (res, 0.15f); break;
        case 2: route (warp1, 0.55f); route (res, 0.3f);    route (PID::fxDistDrive, 0.55f); route (cutoff, 0.12f); break;
        case 3: route (warp1, 0.8f); route (pos, 0.3f);     route (PID::fxDistDrive, 0.3f); route (warp2, 0.25f); break;
        case 4: route (lfoParam (0, PID::lfo1Rate), 0.35f); route (cutoff, 0.2f); route (pos, 0.2f); route (PID::fxDistDrive, 0.25f); break;
        default: route (warp1, 0.9f); route (PID::fxDistDrive, 0.5f); route (pos, 0.25f); route (res, 0.2f); break;
    }
}

} // namespace tessera::growl
