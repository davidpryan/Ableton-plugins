#include "Advisor.h"
#include <cstdio>

namespace sc
{
namespace
{
std::string num (double v, int decimals = 1)
{
    char b[32];
    std::snprintf (b, sizeof (b), "%.*f", decimals, v);
    std::string s (b);
    if (s == "-0.0" || s == "-0") s = s.substr (1);
    return s;
}
std::string signedNum (double v, int decimals = 1) { return (v >= 0 ? "+" : "") + num (v, decimals); }
std::string hz (double f)
{
    if (f >= 1000) return num (f / 1000.0, f >= 10000 ? 0 : 1) + " kHz";
    return num (f, 0) + " Hz";
}

Tip tip (int sev, const char* area, std::string title, std::string why, std::string how, double weight)
{
    Tip t; t.severity = sev; t.area = area; t.title = std::move (title); t.why = std::move (why); t.how = std::move (how); t.weight = weight;
    return t;
}

struct BroadText { const char* tooMuch; const char* tooMuchWhy; const char* tooMuchHow; const char* tooLittle; const char* tooLittleWhy; const char* tooLittleHow; };
const BroadText kBroad[kNumBroad] = {
    { "Low end is heavy", "Too much bass makes a mix boomy, masks the kick and eats headroom, so it ends up quieter after limiting.",
      "Find the loudest low source (often the 808, bass or kick) by soloing. On that track, EQ Eight: low shelf around 100 Hz, pull down until the meter moves into the band. High-pass everything that isn't bass or kick at 80-150 Hz.",
      "Low end is thin", "Without enough low end the track feels small on big speakers and the kick has no weight.",
      "Turn up the bass or 808 first rather than EQ-boosting the master. If the bass is there but small, add Saturator (Analog Clip, a little drive) to add harmonics, or layer a sine sub an octave below." },
    { "Low-mids are crowded (mud / boxiness)", "Many instruments pile up between 150 and 800 Hz. Too much there makes a mix sound cloudy and cardboard-like.",
      "On pads, guitars, keys and backing vocals, EQ Eight bell cut of 2-4 dB somewhere between 200 and 500 Hz (sweep a narrow boost to find the ugly spot, then cut). Keep the cut off the bass and lead vocal if they sound right.",
      "Low-mids are scooped (sounds hollow)", "The low-mids carry the body and warmth of vocals, guitars and snares. Too little sounds thin and hollow.",
      "Look for EQ cuts at 200-600 Hz you no longer need. A gentle wide boost (1-2 dB, Q 0.7) around 250-400 Hz on the music bus, or Saturator on the vocal, brings back body." },
    { "High-mids are harsh", "The ear is most sensitive at 2-5 kHz. Too much there is fatiguing and sounds harsh on phones and earbuds.",
      "Find the source (often vocals, distorted synths, snares or cymbals). EQ Eight bell cut 2-3 dB at 2.5-4 kHz on that track, or use Multiband Dynamics with only the mid-high band compressing, so it only tames the loud moments.",
      "High-mids are dull (lacks presence)", "The 1-5 kHz region is where clarity and vocal intelligibility live. Too little and the mix sounds distant and muffled.",
      "Lift the lead vocal and key instruments 1-3 dB around 2-4 kHz with EQ Eight (wide bell), and cut low-mids on competing tracks instead of boosting everything." },
    { "Top end is too bright (sizzle / sibilance)", "Too much above 6 kHz sounds thin, makes hats and S sounds spit, and gets harsh when it's limited.",
      "Turn the hats and cymbals down first. De-ess vocals (Multiband Dynamics high band, or a Compressor sidechain with an EQ boost at 6-8 kHz). A gentle high shelf cut of 1-2 dB above 8 kHz on the master if everything is bright.",
      "Top end is dark (lacks air)", "Without enough content above 6 kHz a mix sounds dull and closed in next to commercial tracks.",
      "High shelf boost of 1-3 dB at 10-12 kHz on the vocal or music bus (EQ Eight, shelf). Hats, shakers and reverb returns are the cheapest air. Saturator or Roar on the vocal adds upper harmonics without harsh EQ." },
};
}

const char* severityName (int s)
{
    switch (s)
    {
        case Tip::Critical:  return "Fix now";
        case Tip::Important: return "Important";
        case Tip::Minor:     return "Worth a look";
        default:             return "Good";
    }
}

std::string regionName (int band, bool tooMuch)
{
    const double f = bandCentreHz (band);
    if (f < 40)    return tooMuch ? "sub rumble" : "missing deep sub";
    if (f < 110)   return tooMuch ? "boom" : "missing weight";
    if (f < 450)   return tooMuch ? "mud" : "missing warmth";
    if (f < 1100)  return tooMuch ? "boxiness" : "missing body";
    if (f < 2200)  return tooMuch ? "honk / nasal tone" : "missing definition";
    if (f < 5500)  return tooMuch ? "harshness" : "missing presence";
    if (f < 11000) return tooMuch ? "sibilance / sizzle" : "missing brilliance";
    return tooMuch ? "excess air / hiss" : "missing air";
}

std::vector<Tip> advise (const AdvisorInput& in)
{
    std::vector<Tip> out;
    const auto& m = in.mix;
    const auto& t = in.target;
    const bool master = in.stage == Stage::Master;

    if (! m.valid)
    {
        out.push_back (tip (Tip::Info, "Listening", "Play your track to start",
                            "Style Coach needs at least 3 seconds of audio. Longer is better: the long-term view averages everything since you reset it.",
                            "Put Style Coach last on the Master track and play the busiest section (usually the chorus or drop). Press Reset when you change sections or make big changes.", 0));
        return out;
    }

    // ---------------------------------------------------------------- clipping and peaks
    if (m.clipsPerMinute > 0.5)
        out.push_back (tip (Tip::Critical, "Peaks", "The signal is clipping (" + num (m.clipsPerMinute, 0) + " clips a minute)",
                            "Samples are hitting full scale, which is hard digital distortion. It also hides how loud the mix really is.",
                            "Find where it clips: check the meters on each track and the Master. Lower the Utility gain before the device that clips. On the Master, finish with Limiter (Ceiling -1 dB) instead of letting the output hit 0 dB.", m.clipsPerMinute));

    if (master && m.truePeak > -1.0)
        out.push_back (tip (m.truePeak > 0.0 ? Tip::Critical : Tip::Important, "Peaks", "True peak is " + num (m.truePeak) + " dBTP (aim for -1 or lower)",
                            "Peaks between samples can go over 0 dB when the track is converted to MP3/AAC for streaming, which causes distortion on playback.",
                            "On the Limiter at the end of the Master chain, set Ceiling to -1.0 dB and switch it to True Peak mode (Live 12). Lower the Gain a little if it now pumps.", m.truePeak + 1.0));
    else if (! master && m.samplePeak > -3.0)
        out.push_back (tip (Tip::Minor, "Peaks", "Mix peaks reach " + num (m.samplePeak) + " dBFS",
                            "When mixing, a few dB of headroom keeps the Master bus clean and leaves room for mastering.",
                            "Lower every track together (select all, pull down a few dB) or put Utility first on the Master with -3 to -6 dB. Aim for peaks around -6 dBFS while mixing.", m.samplePeak + 3.0));

    // ---------------------------------------------------------------- loudness
    if (m.integrated > -70)
    {
        if (master)
        {
            const double d = m.integrated - in.loudnessGoal;
            if (d < -2.0)
                out.push_back (tip (d < -5 ? Tip::Important : Tip::Minor, "Loudness",
                                    "Quieter than your goal by " + num (-d) + " LU (" + num (m.integrated) + " vs " + num (in.loudnessGoal) + " LUFS)",
                                    "Next to other tracks it will sound smaller. Streaming services turn loud tracks down but rarely turn quiet ones up.",
                                    "Raise the Gain on the Master Limiter in 1 dB steps while watching the PLR (punch) number. If it starts to squash before you get there, use Glue Compressor (2:1, attack 10-30 ms, 1-3 dB reduction) before the limiter, or tame the loudest low end first.", -d));
            else if (d > 1.5)
                out.push_back (tip (d > 4 ? Tip::Important : Tip::Minor, "Loudness",
                                    "Louder than your goal by " + num (d) + " LU (" + num (m.integrated) + " vs " + num (in.loudnessGoal) + " LUFS)",
                                    "Streaming services will turn it down to their level, so the extra loudness only costs you punch and adds distortion.",
                                    "Lower the Gain on the Master Limiter until the integrated reading is near your goal. You'll get transients back for free.", d));
        }
        else if (m.integrated > -10)
            out.push_back (tip (Tip::Minor, "Loudness", "The mix is already loud (" + num (m.integrated) + " LUFS)",
                                "A loud mix bus usually means limiting or clipping is already happening, which makes mixing decisions harder and leaves nothing for mastering.",
                                "Bypass anything on the Master while mixing, or lower all tracks. Around -18 to -14 LUFS with peaks near -6 dBFS is a comfortable mixing level.", m.integrated + 10));
    }

    // ---------------------------------------------------------------- dynamics
    if (m.integrated > -70 && m.seconds >= 6)
    {
        if (m.plr < t.plrLo - 0.5)
        {
            const double d = t.plrLo - m.plr;
            out.push_back (tip (d > 3 ? Tip::Important : Tip::Minor, "Dynamics",
                                "Squashed: peak-to-loudness ratio is " + num (m.plr) + " dB (" + t.name + " sits around " + num (t.plrLo, 0) + "-" + num (t.plrHi, 0) + ")",
                                "Too much limiting or compression flattens the drums and makes the track tiring. It also stops sounding louder past a point.",
                                "Lower the Limiter gain 1-2 dB. On drum and mix buses, use slower attacks (10-30 ms on Glue Compressor) so transients get through, or blend compression in with the Dry/Wet knob instead of compressing harder.", d));
        }
        else if (master && m.plr > t.plrHi + 1.0)
        {
            const double d = m.plr - t.plrHi;
            out.push_back (tip (d > 4 ? Tip::Important : Tip::Minor, "Dynamics",
                                "Very dynamic for " + t.name + ": PLR is " + num (m.plr) + " dB (typical " + num (t.plrLo, 0) + "-" + num (t.plrHi, 0) + ")",
                                "Big peaks over a quieter body mean the limiter has to work hard to get loud, and the track can sound weak next to references.",
                                "Control peaks earlier: Compressor or Drum Buss on the drum bus, Glue Compressor (2:1, 1-3 dB) on the mix bus, then the Limiter. Clipping the drum bus lightly (Saturator, Hard Curve) also lowers peaks without dulling them.", d));
        }
        if (m.lra > t.lraHi + 3 && m.seconds > 30)
            out.push_back (tip (Tip::Minor, "Dynamics", "Loudness jumps between sections (range " + num (m.lra) + " LU)",
                                "A big difference between quiet and loud sections is fine on purpose, but can make verses feel lost next to the chorus.",
                                "Automate the Utility gain of quieter sections up 1-3 dB, or use more arrangement (an extra layer) instead of level.", m.lra - t.lraHi));
    }

    // ---------------------------------------------------------------- tone, broad bands
    double toneOff = 0;
    for (int g = 0; g < kNumBroad; ++g)
    {
        const double d = m.broad[(size_t) g] - t.broad[(size_t) g];
        const double over = std::abs (d) - t.broadTol;
        if (over <= 0) continue;
        toneOff += over;
        const auto& bt = kBroad[g];
        const bool much = d > 0;
        const int sev = over > 3.0 ? Tip::Important : Tip::Minor;
        out.push_back (tip (sev, g == 0 ? "Low end" : "Tone",
                            std::string (much ? bt.tooMuch : bt.tooLittle) + " (" + signedNum (d) + " dB vs " + t.name + ")",
                            much ? bt.tooMuchWhy : bt.tooLittleWhy, much ? bt.tooMuchHow : bt.tooLittleHow, over));
    }

    // ---------------------------------------------------------------- tone, problem spots (fine view)
    {
        struct Spot { int band; double over; };
        std::vector<Spot> spots;
        for (int b = 2; b < kNumBands - 2; ++b)
        {
            const double d = m.bands[(size_t) b] - t.curve[(size_t) b];
            const double over = std::abs (d) - t.tol[(size_t) b];
            if (over > 1.0) spots.push_back ({ b, d > 0 ? over : -over });
        }
        std::sort (spots.begin(), spots.end(), [] (const Spot& a, const Spot& b) { return std::abs (a.over) > std::abs (b.over); });
        int added = 0;
        std::vector<int> used;
        for (auto& s : spots)
        {
            bool near = false;
            for (int u : used) near |= std::abs (u - s.band) <= 2;
            if (near) continue;
            used.push_back (s.band);
            const bool much = s.over > 0;
            const double f = bandCentreHz (s.band);
            const double d = m.bands[(size_t) s.band] - t.curve[(size_t) s.band];
            std::string how = much
                ? "EQ Eight on the track that's loudest around " + hz (f) + ": bell, Q about 2, cut " + num (std::min (6.0, std::abs (s.over) + 1.0), 0)
                  + " dB. To find it, solo groups of tracks and watch this band in the Fine view. Cutting the source beats cutting the Master."
                : "Check whether an EQ cut or high/low-pass is removing " + hz (f) + ". If not, a wide (Q 0.7-1) boost of "
                  + num (std::min (4.0, std::abs (s.over)), 0) + " dB on the instrument that should own this range.";
            out.push_back (tip (std::abs (s.over) > 3.5 ? Tip::Important : Tip::Minor, "Tone",
                                (much ? "Peak" : "Dip") + std::string (" around ") + hz (f) + " (" + regionName (s.band, much) + ", " + signedNum (d) + " dB)",
                                much ? "A narrow build-up stands out more than a broad one: it's usually one or two instruments resonating or overlapping."
                                     : "A narrow hole often comes from EQ cuts stacking up, or from two parts cancelling each other.",
                                how, std::abs (s.over) * 0.8));
            if (++added >= 2) break;
        }
    }

    // ---------------------------------------------------------------- width and low end
    if (m.correlation < 0.0)
        out.push_back (tip (Tip::Critical, "Width", "Left and right are out of phase (correlation " + num (m.correlation, 2) + ")",
                            "Out-of-phase content cancels when played in mono (phones, club PAs, Bluetooth speakers): parts of the mix disappear.",
                            "Switch Listen to Mono to hear what drops out. Look for a stereo widener, a phase-inverted channel (Utility Phase L/R) or a sample recorded out of phase, and remove it.", 1.0 - m.correlation));

    if (m.width[0] > t.lowWidthMax || m.lowCorrelation < 0.5)
        out.push_back (tip (m.lowCorrelation < 0.2 ? Tip::Important : Tip::Minor, "Low end",
                            "Bass isn't centred (" + num (m.width[0], 0) + "% side energy below 150 Hz)",
                            "Low frequencies in the sides make the low end weaker in mono and harder to cut to vinyl or play in clubs. It also confuses limiters.",
                            "Add Utility to the Master (or the bass bus) and turn on Bass Mono at about 120 Hz. Check for wide stereo effects (chorus, wideners) on bass, 808 or kick and narrow them.", m.width[0] - t.lowWidthMax));

    if (m.widthAll < t.widthLo - 3)
        out.push_back (tip (m.widthAll < t.widthLo - 10 ? Tip::Important : Tip::Minor, "Width",
                            "The mix is narrow (" + num (m.widthAll, 0) + "% side, " + t.name + " sits around " + num (t.widthLo, 0) + "-" + num (t.widthHi, 0) + "%)",
                            "A narrow mix puts everything in the same place, so parts fight each other and the track feels small.",
                            "Pan supporting parts (doubles, guitars, percussion, pads) left and right. Use stereo reverb and delay returns, Chorus-Ensemble on pads, or Utility Width up to 120-150% on pads only. Keep kick, bass, snare and lead vocal centred.", t.widthLo - m.widthAll));
    else if (m.widthAll > t.widthHi + 3)
        out.push_back (tip (m.widthAll > t.widthHi + 12 ? Tip::Important : Tip::Minor, "Width",
                            "The mix is very wide (" + num (m.widthAll, 0) + "% side, " + t.name + " sits around " + num (t.widthLo, 0) + "-" + num (t.widthHi, 0) + "%)",
                            "Very wide mixes lose their centre: vocals and drums feel weak, and things collapse when played in mono.",
                            "Switch Listen to Mono and see what changes. Pull back stereo wideners and Utility Width on busy parts, and make sure kick, bass, snare and the lead vocal are centred.", m.widthAll - t.widthHi));

    if (std::abs (m.dcOffset) > 0.01)
        out.push_back (tip (Tip::Minor, "Peaks", "DC offset detected",
                            "A constant offset wastes headroom and can cause clicks at edits.",
                            "Turn on DC in a Utility on the affected track (it's often an old sample or a distortion plug-in).", std::abs (m.dcOffset) * 100));

    // ---------------------------------------------------------------- reference comparison
    if (in.hasReference && in.reference.valid)
    {
        const auto& r = in.reference;
        const std::string rn = in.referenceName.empty() ? std::string ("the reference") : in.referenceName;
        if (r.integrated > -70 && m.integrated > -70 && master)
        {
            const double d = r.integrated - m.integrated;
            if (std::abs (d) > 1.5)
                out.push_back (tip (Tip::Minor, "Reference", (d > 0 ? "Reference is " + num (d) + " LU louder" : "Your track is " + num (-d) + " LU louder than the reference"),
                                    "Level-matched A/B (on by default) hides this while you listen, so you can judge tone fairly, but the final masters will differ in loudness.",
                                    d > 0 ? "Compare PLR too: if the reference has more PLR at a higher level, its low end and peaks are better controlled, not just more limited."
                                          : "Back off the Limiter: being louder than a released track rarely helps after streaming normalisation.", std::abs (d)));
        }
        for (int g = 0; g < kNumBroad; ++g)
        {
            const double d = m.broad[(size_t) g] - r.broad[(size_t) g];
            if (std::abs (d) > 2.5)
                out.push_back (tip (Tip::Minor, "Reference",
                                    std::string (broadName (g)) + (d > 0 ? " is " + num (d) + " dB stronger than " : " is " + num (-d) + " dB weaker than ") + rn,
                                    "Measured on the long-term spectrum, both normalised, so loudness doesn't affect it.",
                                    d > 0 ? kBroad[g].tooMuchHow : kBroad[g].tooLittleHow, std::abs (d) - 2.5));
        }
        if (r.plr > 0 && m.plr > 0 && std::abs (r.plr - m.plr) > 2.5)
            out.push_back (tip (Tip::Minor, "Reference", m.plr < r.plr ? "Less punch than " + rn + " (PLR " + num (m.plr) + " vs " + num (r.plr) + ")"
                                                                      : "More dynamic than " + rn + " (PLR " + num (m.plr) + " vs " + num (r.plr) + ")",
                                "PLR is how far peaks stick out above the average level: higher is punchier, lower is denser.",
                                m.plr < r.plr ? "Ease off limiting and bus compression, or use slower attack times so drum hits come through."
                                              : "Add gentle bus compression or drum-bus clipping, then limit a little more.", std::abs (r.plr - m.plr) - 2.5));
        if (std::abs (r.widthAll - m.widthAll) > 10)
            out.push_back (tip (Tip::Minor, "Reference", m.widthAll < r.widthAll ? "Narrower than " + rn : "Wider than " + rn,
                                "Width here is the share of energy in the side (L minus R) signal: " + num (m.widthAll, 0) + "% for you, " + num (r.widthAll, 0) + "% for the reference.",
                                m.widthAll < r.widthAll ? "Pan supporting parts wider and use stereo returns; keep the low end centred."
                                                        : "Narrow wide effects on busy parts and check the mix in mono.", std::abs (r.widthAll - m.widthAll) / 10));
    }

    // ---------------------------------------------------------------- all good?
    bool anyAction = false;
    for (auto& x : out) anyAction |= x.severity >= Tip::Minor;
    if (! anyAction)
        out.push_back (tip (Tip::Info, "Overall", "Everything is inside the " + t.name + " target",
                            "Tone, loudness, dynamics and width all sit in the ranges for this style. Numbers can't hear taste, though: trust a level-matched A/B with a reference.",
                            "Try a stricter check: switch to Master stage, or load a reference track and compare section by section with the loop.", 0));
    else if (toneOff <= 0)
        out.push_back (tip (Tip::Info, "Tone", "Broad tonal balance matches " + t.name,
                            "All four broad bands are within range of the target.", "Use the Fine view for narrower problem spots.", 0));

    std::stable_sort (out.begin(), out.end(), [] (const Tip& a, const Tip& b)
    {
        if (a.severity != b.severity) return a.severity > b.severity;
        return a.weight > b.weight;
    });
    return out;
}

std::vector<Tip> topTips (const AdvisorInput& in, int count)
{
    auto all = advise (in);
    std::vector<Tip> top;
    for (auto& t : all)
        if (t.severity >= Tip::Minor && (int) top.size() < count) top.push_back (t);
    if (top.empty() && ! all.empty()) top.push_back (all.front());
    return top;
}

Scores score (const AdvisorInput& in)
{
    Scores s;
    const auto& m = in.mix; const auto& t = in.target;
    if (! m.valid) return s;
    auto clampScore = [] (double v) { return std::clamp (v, 0.0, 100.0); };

    double toneErr = 0;
    for (int b = 2; b < kNumBands - 1; ++b)
        toneErr += std::max (0.0, std::abs (m.bands[(size_t) b] - t.curve[(size_t) b]) - t.tol[(size_t) b]);
    for (int g = 0; g < kNumBroad; ++g)
        toneErr += 3.0 * std::max (0.0, std::abs (m.broad[(size_t) g] - t.broad[(size_t) g]) - t.broadTol);
    s.tone = clampScore (100.0 - toneErr * 2.5);

    if (m.integrated > -70)
    {
        double e = 0;
        if (in.stage == Stage::Master) e = std::max (0.0, std::abs (m.integrated - in.loudnessGoal) - 1.0) * 10.0
                                          + std::max (0.0, m.truePeak + 1.0) * 15.0;
        else e = std::max (0.0, m.integrated + 10.0) * 8.0 + std::max (0.0, m.samplePeak + 3.0) * 8.0;
        e += std::min (60.0, m.clipsPerMinute * 10.0);
        s.loudness = clampScore (100.0 - e);
        double d = 0;
        if (m.plr < t.plrLo) d = t.plrLo - m.plr;
        else if (m.plr > t.plrHi && in.stage == Stage::Master) d = m.plr - t.plrHi;
        s.dynamics = clampScore (100.0 - d * 12.0);
    }

    double w = 0;
    if (m.widthAll < t.widthLo) w += t.widthLo - m.widthAll;
    if (m.widthAll > t.widthHi) w += m.widthAll - t.widthHi;
    w += std::max (0.0, m.width[0] - t.lowWidthMax);
    w += std::max (0.0, -m.correlation) * 60.0;
    s.width = clampScore (100.0 - w * 3.0);
    return s;
}
}
