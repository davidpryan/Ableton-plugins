// Tonal, loudness, dynamics and width targets for Style Coach.
//
// Built-in targets are hand-tuned starting points (not measurements of any specific record): a
// parametric long-term spectrum (tilt, bass weight, presence, top-end roll-off) plus ranges for
// loudness, PLR and stereo width. For an exact match, build a custom target from reference tracks.
#pragma once
#include "Analyzer.h"
#include <string>
#include <vector>

namespace sc
{
struct Target
{
    std::string name, category, description;
    std::array<double, kNumBands> curve {};   // normalised dB (same units as Snapshot::bands)
    std::array<double, kNumBands> tol {};     // +/- dB considered "on target"
    std::array<double, kNumBroad> broad {};   // centre of each broad band
    double broadTol = 1.5;
    double lufs = -10;                        // master loudness typical of the style
    double plrLo = 7, plrHi = 11;             // dB
    double lraHi = 12;                        // LU
    double widthLo = 15, widthHi = 40;        // % side energy overall
    double lowWidthMax = 12;                  // % side energy below 150 Hz
    bool custom = false;
    int sourceCount = 0;                      // custom targets: how many references built it

    /** Plain-text form for saving custom targets ("key=value" lines). */
    std::string serialise() const;
    static bool deserialise (const std::string& text, Target& out);
};

struct CurveShape
{
    double tilt = -1.8;        // dB per octave of third-octave band power (0 = pink noise)
    double bassDb = 5;         // bass bump height
    double bassHz = 70;        // bass bump centre
    double bassWidthOct = 1.1; // bump width (octaves, std dev)
    double subCutHz = 30;      // 12 dB/oct roll-off below this
    double lowMidDb = 0;       // bump around 250 Hz (warmth, + ) or scoop ( - )
    double presenceDb = 0;     // bump around 3 kHz
    double airDb = 0;          // shelf above 10 kHz
    double topCutHz = 15000;   // roll-off above this (darker styles start lower)
    double topSlope = 12;      // dB per octave above topCutHz
};

/** Turns a parametric shape into a normalised band curve. */
std::array<double, kNumBands> makeCurve (const CurveShape& s);

/** Default tolerance: about +/-2.5 dB in the mids, widening towards the extremes. */
std::array<double, kNumBands> defaultTolerance (double mid = 2.5);

/** Fills Target::broad from Target::curve. */
void computeBroad (Target& t);

/** All built-in targets, genre ones first, then artist-style ones. */
const std::vector<Target>& builtInTargets();

/** Builds a target from analysed reference tracks (power-averaged spectrum, spread sets tolerances). */
Target buildCustomTarget (const std::vector<Snapshot>& refs, const std::string& name);

/** A target that is simply one reference track's measurements (used when comparing to a reference). */
Target targetFromReference (const Snapshot& ref, const std::string& name);
}
