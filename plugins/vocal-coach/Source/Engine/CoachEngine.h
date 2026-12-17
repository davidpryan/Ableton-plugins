// Vocal Coach - engine: exercises, sequencer, scorer, range finder, mic-technique monitor, guide synth.
// No JUCE in here, so Tests/engine_test.cpp can exercise all of it.
#pragma once
#include <atomic>
#include <cstdio>
#include <initializer_list>
#include <cstdlib>
#include <sstream>
#include "Common.h"
#include "PitchTracker.h"

namespace vc {

// ------------------------------------------------------------------------------------------------ exercises
struct Step { int semi; float beats; bool rest; };       // semitones above the root note; rests have no target

struct Exercise {
    const char* name;
    int category;                 // 0 = warm-up, 1 = sing-along melody
    const char* tip;
    std::vector<Step> steps;
    int minSemi = 0, maxSemi = 0; // span of the pitched steps
    float totalBeats = 0.f;
};

inline Exercise makeExercise(const char* name, int cat, const char* tip, std::vector<Step> steps)
{
    Exercise e { name, cat, tip, std::move(steps) };
    bool first = true;
    for (auto& s : e.steps) {
        e.totalBeats += s.beats;
        if (s.rest) continue;
        if (first) { e.minSemi = e.maxSemi = s.semi; first = false; }
        e.minSemi = std::min(e.minSemi, s.semi);
        e.maxSemi = std::max(e.maxSemi, s.semi);
    }
    return e;
}

inline std::vector<Step> evenSteps(std::initializer_list<int> semis, float beats)
{
    std::vector<Step> v;
    for (int s : semis) v.push_back({ s, beats, false });
    return v;
}

inline const std::vector<Exercise>& exercises()
{
    static const std::vector<Exercise> ex = [] {
        std::vector<Exercise> e;
        // ---- warm-ups
        e.push_back(makeExercise("Lip trill: 5-note", 0, "Blow a relaxed 'brrr' with loose lips. Keep the airflow even.",
            evenSteps({ 0, 2, 4, 5, 7, 5, 4, 2, 0 }, 1.f)));
        e.push_back(makeExercise("Hum: scale up and down", 0, "Hum on 'mm' with your teeth apart. Feel the buzz in your face.",
            evenSteps({ 0, 2, 4, 5, 7, 9, 11, 12, 11, 9, 7, 5, 4, 2, 0 }, 1.f)));
        {
            std::vector<int> s;
            for (int i = 0; i <= 12; ++i) s.push_back(i);
            for (int i = 11; i >= 0; --i) s.push_back(i);
            std::vector<Step> v;
            for (int x : s) v.push_back({ x, 0.5f, false });
            e.push_back(makeExercise("Siren: slide up and down", 0, "Slide smoothly on 'ng' or 'oo' like a siren, with no steps.", std::move(v)));
        }
        e.push_back(makeExercise("Triad arpeggio on 'ah'", 0, "Open the jaw on 'ah'. Land each note without scooping.",
            [] { auto v = evenSteps({ 0, 4, 7, 12, 7, 4 }, 1.f); v.push_back({ 0, 2.f, false }); return v; }()));
        e.push_back(makeExercise("Octave jumps on 'wee'", 0, "Think the top note before you sing it. Keep the low note supported.",
            evenSteps({ 0, 12, 0, 12, 0 }, 2.f)));
        e.push_back(makeExercise("Fifth leaps", 0, "Leap cleanly. Do not slide up to the target.",
            evenSteps({ 0, 7, 0, 7, 12, 7, 0 }, 1.5f)));
        {
            std::vector<Step> v;
            for (int s : { 0, 4, 7, 12, 7, 4, 0 }) { v.push_back({ s, 0.5f, false }); v.push_back({ 0, 0.5f, true }); }
            e.push_back(makeExercise("Staccato 'ha' arpeggio", 0, "Short, light 'ha' from the diaphragm. Stay relaxed between notes.", std::move(v)));
        }
        e.push_back(makeExercise("Long tones (steady)", 0, "Hold each note with a straight, even tone. No wobble, no drift.",
            evenSteps({ 0, 7, 0 }, 4.f)));
        e.push_back(makeExercise("Descending sigh", 0, "Start light on the top note and let it fall. Keep your throat open.",
            evenSteps({ 12, 11, 9, 7, 5, 4, 2, 0 }, 1.f)));
        // ---- sing-alongs (root = the key's tonic)
        e.push_back(makeExercise("Major scale", 1, "Sing 'do re mi' up and down.",
            evenSteps({ 0, 2, 4, 5, 7, 9, 11, 12, 11, 9, 7, 5, 4, 2, 0 }, 1.f)));
        e.push_back(makeExercise("Natural minor scale", 1, "Hear the darker third, sixth and seventh.",
            evenSteps({ 0, 2, 3, 5, 7, 8, 10, 12, 10, 8, 7, 5, 3, 2, 0 }, 1.f)));
        {
            std::vector<Step> v;
            for (int s : { 0, 0, 7, 7, 9, 9 }) v.push_back({ s, 1.f, false });
            v.push_back({ 7, 2.f, false });
            for (int s : { 5, 5, 4, 4, 2, 2 }) v.push_back({ s, 1.f, false });
            v.push_back({ 0, 2.f, false });
            e.push_back(makeExercise("Twinkle, Twinkle", 1, "Easy leaps of a fifth and a whole-step stepwise fall.", std::move(v)));
        }
        {
            std::vector<Step> v;
            for (int s : { 4, 4, 5, 7, 7, 5, 4, 2, 0, 0, 2, 4 }) v.push_back({ s, 1.f, false });
            v.push_back({ 4, 1.5f, false }); v.push_back({ 2, 0.5f, false }); v.push_back({ 2, 2.f, false });
            e.push_back(makeExercise("Ode to Joy", 1, "Mostly stepwise. Keep the line smooth.", std::move(v)));
        }
        {
            std::vector<Step> v = { { 0, 1.f, false }, { 0, 1.f, false }, { 0, 0.75f, false }, { 2, 0.25f, false }, { 4, 1.f, false },
                                    { 4, 0.75f, false }, { 2, 0.25f, false }, { 4, 0.75f, false }, { 5, 0.25f, false }, { 7, 2.f, false } };
            e.push_back(makeExercise("Row, Row, Row Your Boat", 1, "Short and bouncy. Mind the quick pairs.", std::move(v)));
        }
        {
            std::vector<Step> v;
            auto line = [&v](std::initializer_list<int> notes, float last) {
                size_t i = 0, n = notes.size();
                for (int s : notes) {
                    float b = (i == 0) ? 0.75f : (i == 1) ? 0.25f : 1.f;
                    if (i == n - 1) b = last;
                    v.push_back({ s, b, false }); ++i;
                }
            };
            line({ 7, 7, 9, 7, 12, 11 }, 2.f);
            line({ 7, 7, 9, 7, 14, 12 }, 2.f);
            line({ 7, 7, 19, 16, 12, 11, 9 }, 2.f);
            line({ 17, 17, 16, 12, 14, 12 }, 2.f);
            e.push_back(makeExercise("Happy Birthday", 1, "A wide range: it climbs an octave and a fifth on line three.", std::move(v)));
        }
        return e;
    }();
    return ex;
}
inline int numExercises() { return (int) exercises().size(); }

// ------------------------------------------------------------------------------------------------ sequencer
class Sequencer {
public:
    enum Phase { Idle = 0, CountIn, Running, Done };

    void prepare(double sampleRate) { sr_ = sampleRate > 0 ? sampleRate : 44100.0; }
    void start(const Exercise* ex, double bpm, bool loop, int countInBeats = 4)
    {
        ex_ = ex; loop_ = loop;
        bpm_ = std::clamp(bpm, 20.0, 240.0);
        beatsPerSample_ = bpm_ / 60.0 / sr_;
        beatPos_ = -(double) std::max(0, countInBeats);
        step_ = -1; finished_ = false; lastBeatIdx_ = (int) std::floor(beatPos_) - 1;
        phase_ = countInBeats > 0 ? CountIn : Running;
        starts_.clear(); float t = 0.f;
        for (auto& s : ex_->steps) { starts_.push_back(t); t += s.beats; }
        updateStep();
    }
    void stop() { phase_ = Idle; step_ = -1; ex_ = nullptr; }

    // Advances by one sample. Returns true when a count-in click is due on this sample.
    bool tick()
    {
        if (phase_ == Idle || phase_ == Done) return false;
        beatPos_ += beatsPerSample_;
        bool click = false;
        if (phase_ == CountIn) {
            const int b = (int) std::floor(beatPos_);
            if (b > lastBeatIdx_ && beatPos_ < 0.0) { lastBeatIdx_ = b; click = true; }
            if (beatPos_ >= 0.0) phase_ = Running;
        }
        if (phase_ == Running) {
            if (beatPos_ >= ex_->totalBeats) {
                if (loop_) { beatPos_ -= ex_->totalBeats; ++loops_; }
                else { phase_ = Done; step_ = -1; finished_ = true; return click; }
            }
            updateStep();
        }
        return click;
    }

    Phase phase() const { return phase_; }
    int step() const { return step_; }
    bool running() const { return phase_ == Running; }
    bool targetActive() const { return phase_ == Running && step_ >= 0 && !ex_->steps[(size_t) step_].rest; }
    int targetSemi() const { return step_ >= 0 ? ex_->steps[(size_t) step_].semi : 0; }
    float stepAgeSec() const
    {
        if (step_ < 0) return 0.f;
        return (float) ((beatPos_ - starts_[(size_t) step_]) * 60.0 / bpm_);
    }
    // 0..1 progress through the exercise, -1 during the count-in.
    float progress() const
    {
        if (!ex_) return 0.f;
        if (beatPos_ < 0) return -1.f;
        return (float) std::min(1.0, beatPos_ / ex_->totalBeats);
    }
    int countInBeatsLeft() const { return beatPos_ < 0 ? (int) std::ceil(-beatPos_) : 0; }
    bool consumeFinished() { const bool f = finished_; finished_ = false; return f; }
    int loops() const { return loops_; }
    const Exercise* exercise() const { return ex_; }

private:
    void updateStep()
    {
        if (!ex_ || beatPos_ < 0) { step_ = -1; return; }
        int s = std::max(step_, 0);
        const int n = (int) ex_->steps.size();
        if (s >= n || beatPos_ < starts_[(size_t) s]) s = 0;     // wrapped by looping
        while (s + 1 < n && beatPos_ >= starts_[(size_t) s + 1]) ++s;
        step_ = s;
    }

    double sr_ = 44100.0, bpm_ = 80.0, beatsPerSample_ = 0.0, beatPos_ = 0.0;
    const Exercise* ex_ = nullptr;
    std::vector<float> starts_;
    Phase phase_ = Idle;
    int step_ = -1, lastBeatIdx_ = -1, loops_ = 0;
    bool loop_ = false, finished_ = false;
};

// ------------------------------------------------------------------------------------------------ scoring
struct ScoreSummary {
    int frames = 0;           // scored frames (a target was active)
    float accuracy = 0.f;     // 0..1 of scored frames within tolerance
    float biasCents = 0.f;    // mean signed error while singing (negative = flat)
    float wobbleCents = 0.f;  // standard deviation of the error while singing
    float voicedFrac = 0.f;   // share of scored frames where a pitch was detected
};

inline int starsFor(float accuracy, int frames)
{
    if (frames < 30) return 0;
    return accuracy >= 0.90f ? 3 : accuracy >= 0.75f ? 2 : accuracy >= 0.55f ? 1 : 0;
}

class Scorer {
public:
    static constexpr int MaxSteps = 256;
    void reset()
    {
        frames_ = hits_ = voiced_ = 0; sum_ = sumSq_ = 0.0;
        stepFrames_.fill(0); stepHits_.fill(0);
    }
    void add(int step, bool voiced, float cents, float toleranceCents)
    {
        ++frames_;
        const int s = std::clamp(step, 0, MaxSteps - 1);
        ++stepFrames_[(size_t) s];
        if (!voiced) return;
        ++voiced_; sum_ += cents; sumSq_ += (double) cents * cents;
        if (std::abs(cents) <= toleranceCents) { ++hits_; ++stepHits_[(size_t) s]; }
    }
    ScoreSummary summary() const
    {
        ScoreSummary r; r.frames = frames_;
        if (frames_ > 0) { r.accuracy = (float) hits_ / frames_; r.voicedFrac = (float) voiced_ / frames_; }
        if (voiced_ > 0) {
            const double m = sum_ / voiced_;
            r.biasCents = (float) m;
            r.wobbleCents = (float) std::sqrt(std::max(0.0, sumSq_ / voiced_ - m * m));
        }
        return r;
    }
    // Accuracy of one step; -1 if nothing was scored there.
    float stepAccuracy(int step) const
    {
        const int s = std::clamp(step, 0, MaxSteps - 1);
        return stepFrames_[(size_t) s] > 0 ? (float) stepHits_[(size_t) s] / stepFrames_[(size_t) s] : -1.f;
    }
private:
    int frames_ = 0, hits_ = 0, voiced_ = 0;
    double sum_ = 0, sumSq_ = 0;
    std::array<int, MaxSteps> stepFrames_ {}, stepHits_ {};
};

// One line of coaching from a finished run.
inline std::string coachTip(const ScoreSummary& s)
{
    if (s.frames < 30) return "Not enough singing yet. Sing along with the guide tone.";
    if (s.voicedFrac < 0.5f) return "Many notes were not picked up. Sing a little louder or move closer to the mic.";
    if (s.biasCents <= -15.f) return "You tend to sing flat. Lift the pitch: think 'up and over' each note and keep the breath supported.";
    if (s.biasCents >= 15.f) return "You tend to sing sharp. Relax the throat and jaw, and ease off the pressure.";
    if (s.wobbleCents > 40.f) return "Your pitch wobbles. Steady the airflow and aim for a straight tone before adding vibrato.";
    if (s.accuracy >= 0.90f) return "Excellent. Try a faster tempo, a tighter tolerance or turn off the guide tone.";
    if (s.accuracy >= 0.75f) return "Good work. Listen to each note before you sing it and aim for the middle of the pitch.";
    return "Slow the tempo down and sing each note on 'oo' first. Accuracy grows with repetition.";
}

// ------------------------------------------------------------------------------------------------ range finder
class RangeFinder {
public:
    static constexpr int LowNote = 28, HighNote = 96, N = HighNote - LowNote + 1;   // E1 .. C7

    void reset() { secs_.fill(0.f); stable_ = 0; last_ = -100.f; }

    // One analysis frame. Only steady notes count, so glides and scoops do not stretch the range.
    void feed(bool voiced, float midi, float dt)
    {
        if (!voiced) { stable_ = 0; last_ = -100.f; return; }
        if (stable_ == 0 || std::abs(midi - last_) >= 0.45f) { stable_ = 0; last_ = midi; }   // anchor on where the note began
        ++stable_;
        if (stable_ < 8) return;
        const int n = (int) std::lround(midi);
        if (n < LowNote || n > HighNote) return;
        secs_[(size_t) (n - LowNote)] += dt;
    }

    struct Info { bool valid = false; int low = 0, high = 0, comfLow = 0, comfHigh = 0; int voice = -1; };
    static constexpr float MinSeconds = 0.35f;     // time on a note before it counts toward the range

    Info info() const
    {
        Info r;
        double total = 0; int lo = -1, hi = -1;
        for (int i = 0; i < N; ++i) {
            if (secs_[(size_t) i] < MinSeconds) continue;
            total += secs_[(size_t) i];
            if (lo < 0) lo = i;
            hi = i;
        }
        if (lo < 0) return r;
        r.valid = true; r.low = lo + LowNote; r.high = hi + LowNote;
        // Comfortable range: 10th to 90th percentile of the time spent on counted notes.
        double acc = 0; int cl = lo, ch = hi;
        bool gotLow = false;
        for (int i = lo; i <= hi; ++i) {
            if (secs_[(size_t) i] < MinSeconds) continue;
            acc += secs_[(size_t) i];
            if (!gotLow && acc >= 0.10 * total) { cl = i; gotLow = true; }
            if (acc >= 0.90 * total) { ch = i; break; }
        }
        r.comfLow = cl + LowNote; r.comfHigh = std::max(ch, cl) + LowNote;
        r.voice = classify(r.low, r.high);
        return r;
    }

    // Closest classical voice type by range centre (needs a span of at least a fifth to say anything).
    static int classify(int low, int high)
    {
        if (high - low < 7) return -1;
        const float centre = 0.5f * (low + high);
        int best = 0; float bd = 1e9f;
        for (int i = 0; i < 6; ++i) {
            const float c = 0.5f * (kVoiceLow[i] + kVoiceHigh[i]);
            const float d = std::abs(centre - c);
            if (d < bd) { bd = d; best = i; }
        }
        return best;
    }
    static const char* voiceName(int v)
    {
        static const char* n[] = { "Bass", "Baritone", "Tenor", "Alto", "Mezzo-soprano", "Soprano" };
        return (v >= 0 && v < 6) ? n[v] : "Keep singing to find your voice type";
    }

    // Root note that puts an exercise inside the comfortable range, centred in it.
    static int fitRoot(const Info& r, const Exercise& ex)
    {
        const int span = ex.maxSemi - ex.minSemi;
        const int room = (r.comfHigh - r.comfLow) - span;
        int lowest = r.comfLow + std::max(0, room / 2);
        if (room < 0) lowest = r.comfLow + room / 2;      // wider than the range: spill evenly
        return lowest - ex.minSemi;
    }

    std::string toString() const
    {
        std::ostringstream o;
        for (int i = 0; i < N; ++i) if (secs_[(size_t) i] > 0.f) o << (i + LowNote) << ':' << secs_[(size_t) i] << ',';
        return o.str();
    }
    void fromString(const std::string& s)
    {
        reset();
        std::istringstream in(s); std::string tok;
        while (std::getline(in, tok, ',')) {
            const auto c = tok.find(':');
            if (c == std::string::npos) continue;
            const int n = std::atoi(tok.substr(0, c).c_str());
            const float v = (float) std::atof(tok.substr(c + 1).c_str());
            if (n >= LowNote && n <= HighNote && std::isfinite(v) && v > 0.f) secs_[(size_t) (n - LowNote)] = std::min(v, 600.f);
        }
    }

private:
    static constexpr int kVoiceLow[6]  = { 40, 45, 48, 53, 57, 60 };   // E2 A2 C3 F3 A3 C4
    static constexpr int kVoiceHigh[6] = { 64, 69, 72, 77, 81, 84 };   // E4 A4 C5 F5 A5 C6
    std::array<float, N> secs_ {};
    int stable_ = 0; float last_ = -100.f;
};

// ------------------------------------------------------------------------------------------------ mic technique
class TechniqueMonitor {
public:
    enum Alert { Clip = 0, TooQuiet, Plosive, Sibilance, Boomy, NoisyRoom, NumAlerts };
    static const char* name(int a)
    {
        static const char* n[] = { "Clipping", "Too quiet", "Plosives", "Harsh S", "Proximity boom", "Noisy room" };
        return (a >= 0 && a < NumAlerts) ? n[a] : "?";
    }
    static const char* advice(int a)
    {
        static const char* t[] = {
            "Peaks are touching 0 dB. Lower the input gain or sing a little further from the mic.",
            "Your voice is very low in the signal. Move closer or raise the input gain.",
            "Low-frequency pops from P and B sounds. Use a pop filter or sing slightly off-axis.",
            "Sharp S and T sounds are strong. Angle the mic a little off your mouth or soften your S.",
            "Bass is building up from being too close. Back off the mic by a hand's width.",
            "The noise floor is high or your voice sits close to it. Quiet the room and sing closer to the mic." };
        return (a >= 0 && a < NumAlerts) ? t[a] : "";
    }

    void prepare(double sampleRate)
    {
        sr_ = sampleRate > 0 ? sampleRate : 44100.0;
        winLen_ = std::max(64, (int) (sr_ * 0.05));
        lfA_ = 1.0f - std::exp(-6.2831853f * 120.f / (float) sr_);
        hfA_ = 1.0f - std::exp(-6.2831853f * std::min(5000.f, (float) sr_ * 0.4f) / (float) sr_);
        reset();
    }
    void reset()
    {
        lf1_ = lf2_ = hp1_ = hp2_ = 0.f;
        accTot_ = accLf_ = accHf_ = 0.0; accN_ = 0; accPeak_ = 0.f; accVoiced_ = 0; accF0_ = 0.f; clipRun_ = 0;
        win_ = 0; until_.fill(0); active_.store(0);
        voicedEma_ = -90.f; voicedWins_ = 0; quiet_ = false; noisy_ = false; boomRun_ = 0;
        floorHist_.fill(0.f); floorFill_ = floorPos_ = 0;
        peakDb_.store(-120.f); rmsDb_.store(-120.f); noiseFloorDb_.store(-120.f);
    }

    // Mono samples. `voiced` and `f0Hz` come from the pitch tracker (updated by the caller as frames arrive).
    void process(const float* x, int n, bool voiced, float f0Hz)
    {
        for (int i = 0; i < n; ++i) {
            const float s = std::isfinite(x[i]) ? x[i] : 0.f;
            lf1_ += lfA_ * (s - lf1_); lf2_ += lfA_ * (lf1_ - lf2_);
            hp1_ += hfA_ * (s - hp1_); const float h1 = s - hp1_;
            hp2_ += hfA_ * (h1 - hp2_); const float h2 = h1 - hp2_;
            accTot_ += (double) s * s; accLf_ += (double) lf2_ * lf2_; accHf_ += (double) h2 * h2;
            const float a = std::abs(s);
            accPeak_ = std::max(accPeak_, a);
            clipRun_ = a >= 0.99f ? clipRun_ + 1 : 0;
            if (clipRun_ >= 3) clipHit_ = true;
            if (++accN_ >= winLen_) { endWindow(); }
        }
        if (voiced) { ++accVoiced_; accF0_ = std::max(accF0_, f0Hz); }
    }

    uint32_t activeMask() const { return active_.load(); }
    bool isActive(int a) const { return (active_.load() >> a) & 1u; }
    float peakDb() const { return peakDb_.load(); }
    float rmsDb() const { return rmsDb_.load(); }
    float noiseFloorDb() const { return noiseFloorDb_.load(); }

private:
    void endWindow()
    {
        const float tot = (float) (accTot_ / accN_);
        const float rmsDb = gainToDb(std::sqrt(tot));
        const float peakDb = gainToDb(accPeak_);
        const float lfRatio = tot > 1e-12f ? (float) (accLf_ / accN_) / tot : 0.f;
        const float hfRatio = tot > 1e-12f ? (float) (accHf_ / accN_) / tot : 0.f;
        const bool voiced = accVoiced_ > 0;
        const float f0 = accF0_;
        ++win_;

        // Meters (peak falls slowly).
        const float pk = peakDb_.load();
        peakDb_.store(peakDb > pk ? peakDb : pk - 1.5f);
        rmsDb_.store(rmsDb);

        // Noise floor: the quietest of the last ~4 seconds of windows where nobody was singing.
        if (!voiced) {
            floorHist_[(size_t) floorPos_] = rmsDb;
            floorPos_ = (floorPos_ + 1) % (int) floorHist_.size();
            floorFill_ = std::min(floorFill_ + 1, (int) floorHist_.size());
        }
        float fl = -120.f;
        for (int i = 0; i < floorFill_; ++i) fl = i == 0 ? floorHist_[0] : std::min(fl, floorHist_[(size_t) i]);
        noiseFloorDb_.store(fl);

        if (clipHit_ || peakDb >= -1.0f) set(Clip, 60);
        clipHit_ = false;

        if (rmsDb > -35.f && peakDb > -22.f && lfRatio > 0.5f && (!voiced || f0 > 300.f)) set(Plosive, 40);
        if (rmsDb > -38.f && hfRatio > 0.1f) set(Sibilance, 30);

        // Proximity boom is a sustained excess of low end under a pitch well above it.
        if (voiced && f0 > 300.f && lfRatio > 0.3f && rmsDb > -45.f) ++boomRun_; else boomRun_ = 0;
        if (boomRun_ >= 6) set(Boomy, 20);

        if (voiced && rmsDb > -80.f) {
            voicedEma_ = voicedWins_ == 0 ? rmsDb : voicedEma_ + 0.1f * (rmsDb - voicedEma_);
            ++voicedWins_;
        }
        if (voicedWins_ >= 20) {
            if (voicedEma_ < -38.f) quiet_ = true; else if (voicedEma_ > -34.f) quiet_ = false;
            // Too far from the mic, or a loud room: little gap between the voice and the floor.
            const bool haveFloor = floorFill_ >= 20;     // a second of gaps between phrases
            const bool bad = haveFloor && (fl > -50.f || voicedEma_ - fl < 15.f);
            if (bad) noisy_ = true; else if (!haveFloor || (fl < -54.f && voicedEma_ - fl > 20.f)) noisy_ = false;
        }
        if (quiet_) set(TooQuiet, 2);
        if (noisy_) set(NoisyRoom, 2);

        uint32_t m = 0;
        for (int a = 0; a < NumAlerts; ++a) if (until_[(size_t) a] > win_) m |= 1u << a;
        active_.store(m);

        accTot_ = accLf_ = accHf_ = 0.0; accN_ = 0; accPeak_ = 0.f; accVoiced_ = 0; accF0_ = 0.f;
    }
    void set(int a, int holdWindows) { until_[(size_t) a] = win_ + holdWindows; }

    double sr_ = 44100.0;
    int winLen_ = 2205;
    float lfA_ = 0.f, hfA_ = 0.f, lf1_ = 0.f, lf2_ = 0.f, hp1_ = 0.f, hp2_ = 0.f;
    double accTot_ = 0, accLf_ = 0, accHf_ = 0;
    int accN_ = 0, accVoiced_ = 0, clipRun_ = 0;
    float accPeak_ = 0.f, accF0_ = 0.f;
    bool clipHit_ = false;
    long win_ = 0;
    std::array<long, NumAlerts> until_ {};
    float voicedEma_ = -90.f; int voicedWins_ = 0; bool quiet_ = false, noisy_ = false; int boomRun_ = 0;
    std::array<float, 80> floorHist_ {}; int floorFill_ = 0, floorPos_ = 0;
    std::atomic<uint32_t> active_ { 0 };
    std::atomic<float> peakDb_ { -120.f }, rmsDb_ { -120.f }, noiseFloorDb_ { -120.f };
};

// ------------------------------------------------------------------------------------------------ guide tone
class GuideSynth {
public:
    void prepare(double sampleRate) { sr_ = sampleRate > 0 ? sampleRate : 44100.0; reset(); }
    void reset() { phase_ = 0.0; freq_ = 220.f; gain_ = 0.f; target_ = -1.f; clickPos_ = -1; }
    void setTarget(float midi) { target_ = midi; if (midi >= 0 && gain_ < 1e-4f) freq_ = midiToFreq(midi); }
    void click() { clickPos_ = 0; }
    float tick()
    {
        const float wantGain = target_ >= 0 ? 1.f : 0.f;
        const float ga = wantGain > gain_ ? 1.f - std::exp(-1.f / (0.004f * (float) sr_)) : 1.f - std::exp(-1.f / (0.04f * (float) sr_));
        gain_ += ga * (wantGain - gain_);
        if (target_ >= 0) {
            const float tf = midiToFreq(target_);
            freq_ += (1.f - std::exp(-1.f / (0.012f * (float) sr_))) * (tf - freq_);
        }
        phase_ += (double) freq_ / sr_;
        phase_ -= std::floor(phase_);
        const float p = (float) (phase_ * 6.283185307179586);
        float y = 0.28f * gain_ * (std::sin(p) + 0.35f * std::sin(2.f * p) + 0.12f * std::sin(3.f * p));
        if (clickPos_ >= 0) {
            const float t = (float) clickPos_ / (float) sr_;
            y += 0.3f * std::exp(-t * 90.f) * std::sin(6.2831853f * 1100.f * t);
            if (++clickPos_ > (int) (0.08 * sr_)) clickPos_ = -1;
        }
        return y;
    }
private:
    double sr_ = 44100.0, phase_ = 0.0;
    float freq_ = 220.f, gain_ = 0.f, target_ = -1.f;
    int clickPos_ = -1;
};

} // namespace vc
