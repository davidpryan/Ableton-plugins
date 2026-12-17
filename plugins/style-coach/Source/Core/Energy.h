// Arrangement energy map, genre templates and mix-mistake alerts for Style Coach 1.1 (JUCE-free).
//
// SliceMeter cuts the incoming stereo stream into one-second slices and measures each one (level, how much of the
// energy is low / high / sub, side share, correlation, balance, clips, DC). EnergyMap stores the slices for the
// whole song, folds them into a single 0..100 "energy" curve, finds sections and compares the shape with a genre
// template. AlertEngine watches the same slices (plus the 10 s spectrum snapshot) for common mix mistakes and
// remembers when each one happened.
#pragma once
#include "Advisor.h"
#include <array>
#include <string>
#include <vector>

namespace sc
{
//==============================================================================
/** Raw sums over one slice. Everything is a mean over the frames in the slice, so slices can be merged by weighting. */
struct Slice
{
    double t0 = 0, dur = 0;           // seconds since reset
    double frames = 0;
    double ms = 0;                    // mean of (L^2 + R^2) / 2
    double mid = 0, side = 0;         // mean M^2, S^2 (M = (L+R)/2, S = (L-R)/2)
    double lowMs = 0, highMs = 0, subMs = 0;     // same as ms, after 150 Hz low-pass, 4 kHz high-pass, 30 Hz low-pass
    double lowMid = 0, lowSide = 0;              // M^2 and S^2 below 150 Hz
    double LL = 0, RR = 0, LR = 0;
    double dc = 0;                    // mean of M
    double peak = 0;                  // linear sample peak
    int clips = 0;

    double rmsDb() const;             // dBFS of the (L, R) RMS, -120 when silent
    double peakDb() const;
    bool silent() const { return rmsDb() < -65.0; }
    double lowShare() const { return ms > 1e-14 ? lowMs / ms : 0; }
    double highShare() const { return ms > 1e-14 ? highMs / ms : 0; }
    double subShare() const { return ms > 1e-14 ? subMs / ms : 0; }
    double sidePct() const { return (mid + side) > 1e-14 ? 100.0 * side / (mid + side) : 0; }
    double lowSidePct() const { return (lowMid + lowSide) > 1e-14 ? 100.0 * lowSide / (lowMid + lowSide) : 0; }
    double correlation() const;       // -1 .. +1
    double monoLossDb() const;        // how much quieter the mono sum is than the stereo mix (0 = no loss)
    double balanceDb() const;         // +ve = right louder
    void merge (const Slice& o);      // frame-weighted merge of the next slice
};

class SliceMeter
{
public:
    void prepare (double sampleRate, double sliceSeconds = 1.0);
    void reset();
    /** Appends every completed slice to out. R may be null (mono). */
    void process (const float* L, const float* R, int n, std::vector<Slice>& out);
    double elapsed() const { return time; }

private:
    double fs = 48000, sliceLen = 1.0, time = 0;
    long long sliceFrames = 48000, pos = 0;
    Slice cur;
    Biquad lp[2], hp[2], sub[2];
};

//==============================================================================
/** Energy (0..100) of one slice relative to the loudest slice of the song. */
double sliceEnergy (const Slice& s, double loudestDb);

struct Section
{
    double start = 0, end = 0;       // seconds
    double energy = 0;               // average 0..100
    int level = 0;                   // 0 low, 1 medium, 2 high
    std::string label;               // "Low", "Medium", "High"
};

struct TemplatePart { const char* label; double length; double energy; };   // length in relative units

struct GenreTemplate
{
    std::string name, description;
    std::vector<TemplatePart> parts;
    /** Energy (0..100) the template expects at fraction x (0..1) of the song. */
    double at (double x) const;
    std::string partAt (double x) const;
};

/** Choice order of the "template" parameter: 0 follows the target, 1 is off, then these. */
const std::vector<GenreTemplate>& genreTemplates();
/** Which genre template matches a built-in target index (0..13); -1 if none. */
int templateForTarget (int targetIndex);

struct ArrangementReport
{
    bool valid = false;               // at least 20 s of audio
    double seconds = 0;
    std::vector<double> curve;        // smoothed energy, one value per slice
    std::vector<Section> sections;
    double range = 0;                 // p90 - p10 of the curve
    double peakTime = 0;
    double match = -1;                // 0..100 vs the template, -1 without one
    std::vector<Tip> tips;
};

class EnergyMap
{
public:
    void reset();
    void add (const Slice& s);
    int size() const { return (int) slices.size(); }
    double sliceSeconds() const { return hop; }
    double seconds() const { return slices.empty() ? 0.0 : slices.back().t0 + slices.back().dur; }
    const std::vector<Slice>& all() const { return slices; }

    /** Raw (unsmoothed) 0..100 energy per slice. */
    std::vector<double> rawCurve() const;
    /** Curve, sections, tips and template match. t may be null. */
    ArrangementReport report (const GenreTemplate* t) const;

private:
    std::vector<Slice> slices;
    Slice pending;
    bool hasPending = false;
    double hop = 1.0;
    static constexpr int kMaxSlices = 1200;
};

//==============================================================================
enum AlertKind
{
    aClip, aTruePeak, aPhase, aMonoLoss, aDc, aBalance, aWideBass, aSubRumble,
    aMud, aBoxy, aHarsh, aSibilance, aSquashed, kNumAlerts
};

struct AlertInfo
{
    const char* name;
    int severity;
    const char* why;
    const char* how;
};
const AlertInfo& alertInfo (int kind);

struct AlertState
{
    bool active = false;
    int count = 0;                    // separate occurrences since reset
    double firstTime = -1, lastTime = -1;     // seconds since reset
    double worst = 0;                 // the measurement at its worst (units depend on the alert)
    std::string detail;               // e.g. "-2.1 dB right", for the latest occurrence
};

class AlertEngine
{
public:
    void reset();
    /** recent = 10 s snapshot (may be invalid early on). */
    void add (const Slice& s, const Snapshot& recent, const Target& target);
    const std::array<AlertState, kNumAlerts>& states() const { return st; }
    int activeCount() const;
    int totalCount() const;

private:
    void update (int kind, bool cond, const Slice& s, double value, const std::string& detail);
    std::array<AlertState, kNumAlerts> st {};
    std::array<int, kNumAlerts> on {}, off {};
};
}
