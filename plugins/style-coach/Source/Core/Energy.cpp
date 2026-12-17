#include "Energy.h"
#include <cstdio>

namespace sc
{
namespace
{
std::string fmt (const char* f, double a = 0, double b = 0)
{
    char buf[160];
    std::snprintf (buf, sizeof (buf), f, a, b);
    return buf;
}
std::string mmss (double sec)
{
    const int s = (int) std::lround (std::max (0.0, sec));
    char buf[24];
    std::snprintf (buf, sizeof (buf), "%d:%02d", s / 60, s % 60);
    return buf;
}
double clamp01 (double v) { return std::min (1.0, std::max (0.0, v)); }
double db10 (double p) { return 10.0 * std::log10 (std::max (p, 1e-12)); }
}

//==============================================================================
double Slice::rmsDb() const { return ms <= 1e-12 ? -120.0 : 10.0 * std::log10 (ms); }
double Slice::peakDb() const { return peak <= 1e-6 ? -120.0 : 20.0 * std::log10 (peak); }

double Slice::correlation() const
{
    const double d = std::sqrt (LL * RR);
    return d > 1e-14 ? std::max (-1.0, std::min (1.0, LR / d)) : 1.0;
}

double Slice::monoLossDb() const
{
    if (ms < 1e-12) return 0;
    return std::min (30.0, std::max (0.0, -db10 (mid / ms)));
}

double Slice::balanceDb() const
{
    if (LL < 1e-12 || RR < 1e-12) return 0;
    return db10 (RR) - db10 (LL);
}

void Slice::merge (const Slice& o)
{
    const double a = frames, b = o.frames, tot = a + b;
    if (tot <= 0) return;
    auto mix = [&] (double& x, double y) { x = (x * a + y * b) / tot; };
    mix (ms, o.ms); mix (mid, o.mid); mix (side, o.side); mix (lowMs, o.lowMs); mix (highMs, o.highMs); mix (subMs, o.subMs);
    mix (lowMid, o.lowMid); mix (lowSide, o.lowSide); mix (LL, o.LL); mix (RR, o.RR); mix (LR, o.LR); mix (dc, o.dc);
    peak = std::max (peak, o.peak);
    clips += o.clips;
    frames = tot;
    dur += o.dur;
}

//==============================================================================
void SliceMeter::prepare (double sampleRate, double sliceSeconds)
{
    fs = sampleRate > 0 ? sampleRate : 48000.0;
    sliceLen = sliceSeconds;
    sliceFrames = std::max<long long> (1, (long long) std::llround (fs * sliceLen));
    for (int c = 0; c < 2; ++c)
    {
        lp[c].lowPass (fs, 150.0);
        hp[c].highPass (fs, std::min (4000.0, fs * 0.45));
        sub[c].lowPass (fs, 30.0);
    }
    reset();
}

void SliceMeter::reset()
{
    for (int c = 0; c < 2; ++c) { lp[c].reset(); hp[c].reset(); sub[c].reset(); }
    cur = Slice();
    pos = 0; time = 0;
}

void SliceMeter::process (const float* L, const float* R, int n, std::vector<Slice>& out)
{
    for (int i = 0; i < n; ++i)
    {
        const double l = L[i], r = R != nullptr ? R[i] : L[i];
        const double m = 0.5 * (l + r), sd = 0.5 * (l - r);
        cur.ms += 0.5 * (l * l + r * r);
        cur.mid += m * m; cur.side += sd * sd;
        cur.LL += l * l; cur.RR += r * r; cur.LR += l * r;
        cur.dc += m;
        const double pk = std::max (std::abs (l), std::abs (r));
        cur.peak = std::max (cur.peak, pk);
        if (std::abs (l) >= 0.999 || std::abs (r) >= 0.999) ++cur.clips;

        const double ll = lp[0].process (l), lr = lp[1].process (r);
        cur.lowMs += 0.5 * (ll * ll + lr * lr);
        const double lm = 0.5 * (ll + lr), ls = 0.5 * (ll - lr);
        cur.lowMid += lm * lm; cur.lowSide += ls * ls;
        const double hl = hp[0].process (l), hr = hp[1].process (r);
        cur.highMs += 0.5 * (hl * hl + hr * hr);
        const double sl = sub[0].process (l), sr = sub[1].process (r);
        cur.subMs += 0.5 * (sl * sl + sr * sr);

        if (++pos >= sliceFrames)
        {
            const double k = 1.0 / (double) pos;
            for (double* x : { &cur.ms, &cur.mid, &cur.side, &cur.lowMs, &cur.highMs, &cur.subMs, &cur.lowMid, &cur.lowSide,
                               &cur.LL, &cur.RR, &cur.LR, &cur.dc })
                *x *= k;
            cur.frames = (double) pos;
            cur.t0 = time;
            cur.dur = (double) pos / fs;
            time += cur.dur;
            out.push_back (cur);
            cur = Slice();
            pos = 0;
        }
    }
}

//==============================================================================
double sliceEnergy (const Slice& s, double loudestDb)
{
    if (s.silent()) return 0;
    const double ln = clamp01 (1.0 + (s.rmsDb() - loudestDb) / 30.0);
    const double hb = clamp01 ((db10 (s.highShare() + 1e-9) + 35.0) / 25.0);
    const double wd = clamp01 (s.sidePct() / 50.0);
    const double lb = clamp01 ((db10 (s.lowShare() + 1e-9) + 15.0) / 15.0);
    return 100.0 * (0.55 * ln + 0.20 * hb + 0.10 * wd + 0.15 * lb);
}

//==============================================================================
double GenreTemplate::at (double x) const
{
    double total = 0;
    for (auto& p : parts) total += p.length;
    if (total <= 0 || parts.empty()) return 0;
    x = clamp01 (x) * total;
    double start = 0;
    for (size_t i = 0; i < parts.size(); ++i)
    {
        const double end = start + parts[i].length;
        if (x <= end || i + 1 == parts.size())
        {
            const double ramp = 0.02 * total;
            if (i > 0 && x - start < ramp)
            {
                const double k = (x - start) / ramp;
                return parts[i - 1].energy + (parts[i].energy - parts[i - 1].energy) * k;
            }
            return parts[i].energy;
        }
        start = end;
    }
    return parts.back().energy;
}

std::string GenreTemplate::partAt (double x) const
{
    double total = 0;
    for (auto& p : parts) total += p.length;
    x = clamp01 (x) * total;
    double start = 0;
    for (auto& p : parts)
    {
        start += p.length;
        if (x <= start) return p.label;
    }
    return parts.empty() ? "" : parts.back().label;
}

const std::vector<GenreTemplate>& genreTemplates()
{
    static const std::vector<GenreTemplate> t = []
    {
        std::vector<GenreTemplate> v;
        v.push_back ({ "Pop", "Verse / pre-chorus / chorus, a stripped bridge and a lifted last chorus.",
            { { "Intro", 6, 35 }, { "Verse 1", 14, 45 }, { "Pre-chorus", 6, 62 }, { "Chorus", 12, 85 }, { "Verse 2", 12, 50 },
              { "Pre-chorus", 5, 64 }, { "Chorus", 12, 86 }, { "Bridge", 8, 40 }, { "Final chorus", 16, 95 }, { "Outro", 5, 30 } } });
        v.push_back ({ "Hip-Hop / Trap", "Short intro, hook-verse-hook, beat drops out before the hook returns.",
            { { "Intro", 6, 40 }, { "Hook", 12, 80 }, { "Verse 1", 24, 62 }, { "Hook", 12, 82 }, { "Verse 2", 24, 64 },
              { "Hook", 14, 88 }, { "Outro", 8, 35 } } });
        v.push_back ({ "EDM / Dance", "Intro, build, drop, breakdown, second build and bigger drop.",
            { { "Intro", 12, 30 }, { "Build", 8, 58 }, { "Drop", 16, 92 }, { "Breakdown", 12, 38 }, { "Build", 8, 66 },
              { "Drop 2", 20, 98 }, { "Outro", 10, 28 } } });
        v.push_back ({ "Rock", "Quiet verses, loud choruses, a solo or bridge and a big finish.",
            { { "Intro", 5, 50 }, { "Verse 1", 15, 52 }, { "Chorus", 12, 82 }, { "Verse 2", 15, 56 }, { "Chorus", 12, 84 },
              { "Solo / bridge", 10, 70 }, { "Final chorus", 18, 94 }, { "Outro", 5, 55 } } });
        v.push_back ({ "Lo-fi / Chill", "Low, steady energy with small waves; no big peaks.",
            { { "Intro", 10, 28 }, { "Loop A", 25, 42 }, { "Loop B", 25, 52 }, { "Loop A", 25, 44 }, { "Outro", 15, 26 } } });
        v.push_back ({ "Ambient / Cinematic", "A long slow build to one climax, then a gradual fall.",
            { { "Opening", 20, 18 }, { "Rise", 30, 45 }, { "Climax", 15, 92 }, { "Fall", 25, 40 }, { "Fade", 10, 14 } } });
        v.push_back ({ "Singer-Songwriter", "Intimate verses that grow into a modest final chorus.",
            { { "Intro", 6, 25 }, { "Verse 1", 20, 35 }, { "Chorus", 14, 60 }, { "Verse 2", 18, 42 }, { "Chorus", 14, 66 },
              { "Bridge", 8, 52 }, { "Final chorus", 14, 80 }, { "Outro", 6, 28 } } });
        v.push_back ({ "R&B / Neo-Soul", "Smooth groove, restrained hooks, an open bridge and a warm ad-lib outro.",
            { { "Intro", 7, 32 }, { "Verse 1", 18, 48 }, { "Hook", 12, 72 }, { "Verse 2", 18, 52 }, { "Hook", 12, 76 },
              { "Bridge", 10, 56 }, { "Hook / ad-libs", 16, 84 }, { "Outro", 7, 34 } } });
        v.push_back ({ "House / Techno", "Long DJ-friendly intro, slow build, peak, breakdown, peak, long outro.",
            { { "Intro", 18, 28 }, { "Build", 14, 58 }, { "Peak", 22, 90 }, { "Breakdown", 12, 42 }, { "Peak 2", 22, 94 },
              { "Outro", 12, 30 } } });
        return v;
    }();
    return t;
}

int templateForTarget (int i)
{
    static const int map[] = { 0, 1, 2, 3, 6, 4, 5, 6, 7, 0, 8, 0, 6, 5 };
    return (i >= 0 && i < 14) ? map[i] : -1;
}

//==============================================================================
void EnergyMap::reset()
{
    slices.clear();
    hasPending = false;
    hop = 1.0;
}

void EnergyMap::add (const Slice& s)
{
    if (! hasPending) { pending = s; hasPending = true; }
    else pending.merge (s);
    if (pending.dur < hop - 1e-6) return;
    slices.push_back (pending);
    hasPending = false;
    if ((int) slices.size() >= kMaxSlices)
    {
        std::vector<Slice> merged;
        for (size_t i = 0; i + 1 < slices.size(); i += 2)
        {
            Slice a = slices[i];
            a.merge (slices[i + 1]);
            merged.push_back (a);
        }
        if (slices.size() % 2) merged.push_back (slices.back());
        slices.swap (merged);
        hop *= 2.0;
    }
}

std::vector<double> EnergyMap::rawCurve() const
{
    double loudest = -120.0;
    for (auto& s : slices) loudest = std::max (loudest, s.rmsDb());
    std::vector<double> c;
    c.reserve (slices.size());
    for (auto& s : slices) c.push_back (sliceEnergy (s, loudest));
    return c;
}

namespace
{
std::vector<Section> findSections (const std::vector<double>& c, double hop)
{
    std::vector<Section> out;
    if (c.empty()) return out;
    // levels with hysteresis
    std::vector<int> lv (c.size());
    int cur = c[0] < 35 ? 0 : (c[0] < 65 ? 1 : 2);
    for (size_t i = 0; i < c.size(); ++i)
    {
        const double v = c[i];
        if (cur == 0 && v > 40) cur = v > 70 ? 2 : 1;
        else if (cur == 1 && v < 30) cur = 0;
        else if (cur == 1 && v > 70) cur = 2;
        else if (cur == 2 && v < 60) cur = v < 30 ? 0 : 1;
        lv[i] = cur;
    }
    struct Run { size_t a, b; int level; };   // [a, b)
    std::vector<Run> runs;
    for (size_t i = 0; i < lv.size();)
    {
        size_t j = i;
        while (j < lv.size() && lv[j] == lv[i]) ++j;
        runs.push_back ({ i, j, lv[i] });
        i = j;
    }
    const size_t minLen = (size_t) std::max (2.0, std::ceil (8.0 / hop));
    auto mean = [&] (const Run& r) { double s = 0; for (size_t i = r.a; i < r.b; ++i) s += c[i]; return s / (double) (r.b - r.a); };
    for (;;)
    {
        size_t shortest = runs.size();
        for (size_t i = 0; i < runs.size(); ++i)
            if (runs[i].b - runs[i].a < minLen && (shortest == runs.size() || runs[i].b - runs[i].a < runs[shortest].b - runs[shortest].a)) shortest = i;
        if (shortest == runs.size() || runs.size() == 1) break;
        size_t into;
        if (shortest == 0) into = 1;
        else if (shortest + 1 == runs.size()) into = shortest - 1;
        else into = std::abs (mean (runs[shortest]) - mean (runs[shortest - 1])) <= std::abs (mean (runs[shortest]) - mean (runs[shortest + 1])) ? shortest - 1 : shortest + 1;
        Run merged { std::min (runs[into].a, runs[shortest].a), std::max (runs[into].b, runs[shortest].b), runs[into].level };
        runs[std::min (into, shortest)] = merged;
        runs.erase (runs.begin() + (long) std::max (into, shortest));
        for (size_t i = 0; i + 1 < runs.size();)       // join neighbours that ended up on the same level
        {
            if (runs[i].level == runs[i + 1].level) { runs[i].b = runs[i + 1].b; runs.erase (runs.begin() + (long) i + 1); }
            else ++i;
        }
    }
    static const char* names[] = { "Low", "Medium", "High" };
    for (auto& r : runs)
    {
        Section s;
        s.start = (double) r.a * hop; s.end = (double) r.b * hop;
        s.energy = mean (r); s.level = r.level; s.label = names[r.level];
        out.push_back (s);
    }
    return out;
}

Tip mk (int sev, std::string title, std::string why, std::string how, double weight = 0)
{
    Tip t; t.severity = sev; t.area = "Arrangement"; t.title = std::move (title); t.why = std::move (why); t.how = std::move (how); t.weight = weight;
    return t;
}
}

ArrangementReport EnergyMap::report (const GenreTemplate* tpl) const
{
    ArrangementReport r;
    r.seconds = seconds();
    const auto raw = rawCurve();
    const size_t n = raw.size();
    r.valid = r.seconds >= 20.0;
    if (n == 0) { r.tips.push_back (mk (Tip::Info, "Play your song from the start", "The energy map needs about 20 seconds of audio and is clearest over the whole arrangement.", "Press play on the Master track from the first bar, or click Reset first so the map starts at zero.")); return r; }

    const int w = (int) std::max (1.0, std::round (3.0 / hop)) | 1;
    r.curve.resize (n);
    for (size_t i = 0; i < n; ++i)
    {
        double s = 0; int k = 0;
        for (int j = -(w / 2); j <= w / 2; ++j)
        {
            const long idx = (long) i + j;
            if (idx >= 0 && idx < (long) n) { s += raw[(size_t) idx]; ++k; }
        }
        r.curve[i] = s / std::max (1, k);
    }

    std::vector<double> nz;
    for (size_t i = 0; i < n; ++i) if (! slices[i].silent()) nz.push_back (r.curve[i]);
    if (! nz.empty())
    {
        std::sort (nz.begin(), nz.end());
        r.range = nz[(size_t) ((double) (nz.size() - 1) * 0.9)] - nz[(size_t) ((double) (nz.size() - 1) * 0.1)];
    }
    size_t pk = 0;
    for (size_t i = 0; i < n; ++i) if (r.curve[i] > r.curve[pk]) pk = i;
    r.peakTime = ((double) pk + 0.5) * hop;
    r.sections = findSections (r.curve, hop);

    if (tpl != nullptr && r.valid)
    {
        double sum = 0;
        for (int i = 0; i < 100; ++i)
        {
            const double x = (i + 0.5) / 100.0;
            const size_t idx = std::min (n - 1, (size_t) (x * (double) n));
            sum += std::abs (r.curve[idx] - tpl->at (x));
        }
        r.match = std::max (0.0, 100.0 - 2.5 * sum / 100.0);
    }

    auto& tips = r.tips;
    if (! r.valid)
    {
        tips.push_back (mk (Tip::Info, "Keep playing: " + fmt ("%.0f", r.seconds) + " s so far", "The energy map needs about 20 seconds before it can judge the shape of your song.",
                            "Play from the first bar of the arrangement and let it run through. Click Reset to start over."));
        return r;
    }

    if (r.seconds >= 45 && r.range < 15)
        tips.push_back (mk (Tip::Important, "The arrangement is flat (energy range " + fmt ("%.0f", r.range) + " of 100)",
                            "Listeners lose interest when nothing builds or drops. Contrast between sections is what makes a chorus or a drop feel big.",
                            "Strip the verse back (mute drums or a layer for 8 bars), then bring everything in for the chorus. Automate a filter or reverb send up before the change. Mute the kick for the bar before a drop.", 15 - r.range));
    if (r.seconds >= 90 && r.range >= 15 && r.peakTime < 0.25 * r.seconds)
        tips.push_back (mk (Tip::Minor, "The loudest, fullest moment comes early (" + mmss (r.peakTime) + ")",
                            "If the song peaks in the first quarter there is nowhere left to go, so the rest can feel like a slow fade.",
                            "Hold something back early: delay a layer, keep the first chorus smaller, and save the widest, brightest, loudest version for the final chorus or last drop.", 5));

    int jumps = 0;
    for (size_t i = 3; i < n && jumps < 2; ++i)
    {
        if (slices[i - 1].silent()) continue;
        if (raw[i] - raw[i - 1] > 40 && raw[i - 1] - raw[i - 3] < 12)
        {
            tips.push_back (mk (Tip::Minor, "Sudden jump in energy at " + mmss ((double) i * hop) + " (+" + fmt ("%.0f", raw[i] - raw[i - 1]) + ")",
                                "A big change with no lead-in can feel abrupt. Often it needs a little tension first so the arrival hits harder.",
                                "Add a riser, snare roll, filter sweep or reverse reverb for the last 1-2 bars, or a one-beat gap of silence right before the downbeat.", raw[i] - raw[i - 1]));
            ++jumps;
            i += 3;
        }
    }

    for (auto& s : r.sections)
    {
        if (s.end - s.start < 45) continue;
        const size_t a = (size_t) (s.start / hop), b = std::min (n, (size_t) (s.end / hop));
        double m = 0, v = 0;
        for (size_t i = a; i < b; ++i) m += r.curve[i];
        m /= (double) (b - a);
        for (size_t i = a; i < b; ++i) v += (r.curve[i] - m) * (r.curve[i] - m);
        if (std::sqrt (v / (double) (b - a)) < 4.0 && n * hop > 90)
        {
            tips.push_back (mk (Tip::Minor, mmss (s.start) + " to " + mmss (s.end) + " stays the same for " + fmt ("%.0f", s.end - s.start) + " s",
                                "A long stretch with no change in level, brightness or width tends to lose attention.",
                                "Every 8-16 bars add or remove something: a new percussion layer, a filter opening, a pad, a drop-out, or a width change.", 3));
            break;
        }
    }

    // silence gaps inside the song
    {
        size_t first = 0, last = n;
        while (first < n && slices[first].silent()) ++first;
        while (last > first && slices[last - 1].silent()) --last;
        for (size_t i = first; i < last;)
        {
            if (! slices[i].silent()) { ++i; continue; }
            size_t j = i;
            while (j < last && slices[j].silent()) ++j;
            if ((double) (j - i) * hop >= 3.0)
            {
                tips.push_back (mk (Tip::Info, "Silent gap at " + mmss ((double) i * hop) + " (" + fmt ("%.0f", (double) (j - i) * hop) + " s)",
                                    "A few seconds of silence mid-song is fine if you meant it (a dramatic break), but it can also be a muted track or a missing clip.",
                                    "Check the arrangement view around that time for gaps or muted clips; if it is deliberate, ignore this."));
                break;
            }
            i = j;
        }
    }

    // ending
    if (r.seconds >= 60)
    {
        const size_t a = (size_t) ((double) n * 0.92);
        double m = 0; int k = 0;
        for (size_t i = a; i < n; ++i) { m += r.curve[i]; ++k; }
        m /= std::max (1, k);
        const bool tplWantsOutro = tpl == nullptr || tpl->at (0.99) < 60;
        if (tplWantsOutro && m > 0.85 * r.curve[pk] && r.range >= 15)
            tips.push_back (mk (Tip::Minor, "The song ends at full energy",
                                "A hard stop can be a choice, but with no outro it may feel unfinished, and listeners often skip before the end on streaming.",
                                "Add an outro: drop drums or bass, let a reverb tail ring, or fade the last 4-8 bars. For a hard stop, make it on the beat with a reverb throw.", 3));
    }

    // template comparison
    if (tpl != nullptr && r.match >= 0)
    {
        double worst = 0, worstDiff = 0; int worstStart = 0;
        for (int a = 0; a + 10 <= 100; a += 5)
        {
            double sum = 0;
            for (int i = a; i < a + 10; ++i)
            {
                const double x = (i + 0.5) / 100.0;
                sum += r.curve[std::min (n - 1, (size_t) (x * (double) n))] - tpl->at (x);
            }
            sum /= 10.0;
            if (std::abs (sum) > std::abs (worst)) { worst = sum; worstStart = a; }
        }
        worstDiff = std::abs (worst);
        if (worstDiff > 22.0)
        {
            const double x = (worstStart + 5) / 100.0;
            tips.push_back (mk (worst > 0 ? Tip::Minor : Tip::Important,
                                "At " + mmss (worstStart * 0.01 * r.seconds) + " you are " + fmt ("%.0f", worstDiff) + " points " + (worst > 0 ? "above" : "below") + " the " + tpl->name + " template",
                                "At this point in a typical " + tpl->name + " song the energy is around " + fmt ("%.0f", tpl->at (x)) + " (" + tpl->partAt (x) + "), and yours is about " + fmt ("%.0f", tpl->at (x) + worst) + ".",
                                worst > 0 ? "If this should be a smaller moment, take out a layer, narrow the stereo image or roll off highs for that section."
                                          : "If this should be a bigger moment, add a layer, open the filter, widen the pads or lift the level of the drums and bass.",
                                worstDiff - 22.0));
        }
    }

    if (tips.empty())
        tips.push_back (mk (Tip::Info, "The arrangement has a healthy shape (" + std::to_string (r.sections.size()) + " sections, range " + fmt ("%.0f", r.range) + ")",
                            "Energy rises and falls across the song instead of staying in one place.", "Keep an eye on the transitions between sections; a riser or a drop-out helps each change land."));
    std::stable_sort (tips.begin(), tips.end(), [] (const Tip& a, const Tip& b) { return a.severity != b.severity ? a.severity > b.severity : a.weight > b.weight; });
    return r;
}

//==============================================================================
namespace
{
const AlertInfo kAlerts[kNumAlerts] = {
    { "Clipping", Tip::Critical, "Samples hit full scale. Hard clipping adds harsh distortion that stays in the file.",
      "Turn down the loudest tracks or groups (aim for peaks around -6 dBFS on the Master before the limiter). Check for a clipping red light on each channel and fix the source, not the Master." },
    { "Inter-sample peaks over 0 dBTP", Tip::Important, "The reconstructed waveform goes over full scale, which can distort after MP3 or AAC encoding.",
      "Lower the Limiter's ceiling to -1.0 dBTP, or reduce the gain going into it." },
    { "Out of phase", Tip::Critical, "Left and right are cancelling each other. The mix will thin out or vanish in mono (phones, clubs, smart speakers).",
      "Use Utility on suspect tracks: flip Phase L or R, or reduce Width. Look at stereo synths, widening plug-ins and multi-mic recordings first." },
    { "Mono sum loses level", Tip::Important, "A lot of the mix is in the side channel, so it drops in level when summed to mono.",
      "Set Utility on the Master to Mono and listen. Pull back stereo wideners, chorus and delays on the loud elements, and keep the lead vocal, kick, bass and snare in the middle." },
    { "DC offset", Tip::Minor, "A constant offset wastes headroom and can click at edits.",
      "Put Utility with DC Filter on, or an EQ Eight high-pass at 20 Hz, on the offending track." },
    { "Left/right imbalance", Tip::Minor, "One side is clearly louder than the other.",
      "Check pans on the loud elements and any mono-ised stereo tracks. Utility has a Balance control for a quick fix." },
    { "Bass is too wide", Tip::Important, "Wide sub and bass energy makes the low end weak on speakers and can cause problems when cutting vinyl or streaming in mono.",
      "Utility on the bass and pads: Bass Mono on, around 120 Hz. Keep kick and sub in the centre." },
    { "Sub rumble under 30 Hz", Tip::Important, "Energy this low is inaudible on most systems but uses up headroom and makes the limiter work harder.",
      "EQ Eight high-pass at 25-30 Hz on the Master (or on each bass-heavy track), 24 dB per octave." },
    { "Mud (160-400 Hz)", Tip::Important, "Too much between 160 and 400 Hz makes the mix cloudy and masks the lead vocal.",
      "On pads, guitars and keys, EQ Eight bell cut of 2-4 dB around 250 Hz. Check the low-end of the vocal and snare too." },
    { "Boxiness (400-1000 Hz)", Tip::Minor, "A hump here sounds like the mix is coming out of a cardboard box.",
      "Cut 2-3 dB around 500-800 Hz on the worst track (find it by sweeping a narrow boost first)." },
    { "Harshness (2-5 kHz)", Tip::Important, "The ear is most sensitive here. Too much is fatiguing and gets worse when you add loudness.",
      "EQ Eight bell cut of 2-3 dB around 3 kHz on vocals, synths or guitars, or use the Multiband Dynamics high-mid band to tame it only on loud moments." },
    { "Sibilance / sizzle (5-10 kHz)", Tip::Minor, "S sounds and hats spit and the top end sounds brittle.",
      "De-ess the vocal (Multiband Dynamics high band or an EQ-keyed Compressor around 6-8 kHz). Turn hats down before cutting the master." },
    { "Squashed dynamics", Tip::Important, "Peaks are very close to the average level, so the track has little punch.",
      "Lower the Limiter's gain or the compressor ratio on the Master; let transients through on kick and snare." },
};
}

const AlertInfo& alertInfo (int k) { return kAlerts[std::max (0, std::min (kNumAlerts - 1, k))]; }

void AlertEngine::reset()
{
    st.fill (AlertState());
    on.fill (0); off.fill (0);
}

void AlertEngine::update (int kind, bool cond, const Slice& s, double value, const std::string& detail)
{
    auto& a = st[(size_t) kind];
    const int need = kind <= aTruePeak ? 1 : 2;
    if (cond)
    {
        off[(size_t) kind] = 0;
        if (on[(size_t) kind] < 1000) ++on[(size_t) kind];
        if (! a.active && on[(size_t) kind] >= need)
        {
            a.active = true;
            ++a.count;
            if (a.firstTime < 0) a.firstTime = s.t0 - (need - 1) * s.dur;
            a.worst = value;
        }
        if (a.active)
        {
            a.lastTime = s.t0 + s.dur;
            if (std::abs (value) > std::abs (a.worst)) a.worst = value;
            a.detail = detail;
        }
    }
    else
    {
        on[(size_t) kind] = 0;
        if (a.active && ++off[(size_t) kind] >= 3) { a.active = false; off[(size_t) kind] = 0; }
    }
}

namespace
{
double regionDev (const Snapshot& snap, const Target& t, double lo, double hi)
{
    double sum = 0; int n = 0;
    for (int b = kNormFirst; b <= kNormLast; ++b)
    {
        const double f = bandCentreHz (b);
        if (f < lo || f > hi) continue;
        sum += snap.bands[(size_t) b] - t.curve[(size_t) b];
        ++n;
    }
    return n > 0 ? sum / n : 0.0;
}
}

void AlertEngine::add (const Slice& s, const Snapshot& recent, const Target& target)
{
    if (s.silent()) return;
    const double corr = s.correlation();
    const bool phase = corr < -0.4;
    update (aClip, s.clips > 0 || s.peakDb() >= -0.1, s, (double) s.clips, fmt ("%.0f clipped samples", (double) s.clips));
    update (aTruePeak, recent.valid && recent.truePeak > 0.0 && s.peakDb() < -0.1, s, recent.truePeak, fmt ("%+.1f dBTP", recent.truePeak));
    update (aPhase, phase, s, corr, fmt ("correlation %.2f", corr));
    update (aMonoLoss, ! phase && s.monoLossDb() > 4.0, s, s.monoLossDb(), fmt ("%.1f dB quieter in mono", s.monoLossDb()));
    update (aDc, std::abs (s.dc) > 0.01, s, s.dc, fmt ("%.1f%% of full scale", 100.0 * s.dc));
    const double bal = s.balanceDb();
    update (aBalance, std::abs (bal) > 3.0, s, bal, fmt ("%.1f dB louder on the ", std::abs (bal)) + (bal > 0 ? "right" : "left"));
    const double low = s.lowSidePct();
    update (aWideBass, s.lowShare() > 0.05 && low > std::max (25.0, target.lowWidthMax * 2.0), s, low, fmt ("%.0f%% of the lows are side signal", low));
    update (aSubRumble, s.subShare() > 0.35, s, s.subShare(), fmt ("%.0f%% of the energy is below 30 Hz", 100.0 * s.subShare()));

    if (recent.valid)
    {
        const double mud = regionDev (recent, target, 160, 400), box = regionDev (recent, target, 400, 1000),
                     harsh = regionDev (recent, target, 2000, 5000), sib = regionDev (recent, target, 5000, 10000);
        update (aMud, mud > 4.0, s, mud, fmt ("%+.1f dB vs target", mud));
        update (aBoxy, box > 4.0, s, box, fmt ("%+.1f dB vs target", box));
        update (aHarsh, harsh > 4.0, s, harsh, fmt ("%+.1f dB vs target", harsh));
        update (aSibilance, sib > 5.0, s, sib, fmt ("%+.1f dB vs target", sib));
        update (aSquashed, recent.plr > 0 && recent.plr < target.plrLo - 3.0, s, recent.plr, fmt ("PLR %.1f dB", recent.plr));
    }
}

int AlertEngine::activeCount() const
{
    int n = 0;
    for (auto& a : st) n += a.active ? 1 : 0;
    return n;
}

int AlertEngine::totalCount() const
{
    int n = 0;
    for (auto& a : st) n += a.count;
    return n;
}
}
