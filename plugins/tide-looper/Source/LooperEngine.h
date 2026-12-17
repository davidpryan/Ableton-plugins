#pragma once
// Tide Looper - JUCE-free looper engine (unit-testable without JUCE).
// Five tempo-locked loop tracks driven by a beat clock that follows the host transport
// (or an internal clock when the host is stopped / absent).
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace tide
{
constexpr int kTracks = 5;
constexpr int kPeakBins = 256;

enum class TState : int { Empty = 0, Recording = 1, Playing = 2, Overdubbing = 3, Stopped = 4 };
enum class Pending : int { None = 0, Rec = 1, Play = 2, Dub = 3 };
enum class Quant : int { Off = 0, Beat = 1, Bar = 2, Loop = 3 };
enum class Cmd : int { None = 0, RecDub, Stop, Clear };

struct Transport
{
    bool hostPlaying = false;   // host reports "playing" and gave a ppq position
    double ppq = 0.0;
    double bpm = 120.0;
    double beatsPerBar = 4.0;
};

struct EngineSettings
{
    int bars = 2;               // loop length for new recordings, in bars
    Quant quant = Quant::Bar;
    bool countIn = false;       // one bar count-in before the very first recording
    bool afterRecOverdub = true; // after a recording ends: overdub (true) or play (false)
    bool singleMode = false;    // only one track plays at a time
    float feedback = 1.0f;      // how much existing material is kept while overdubbing
    int speedIndex[kTracks] = { 1, 1, 1, 1, 1 }; // 0 = half, 1 = normal, 2 = double
    bool reverse[kTracks] = { false, false, false, false, false };
    int source[kTracks] = { 0, 0, 0, 0, 0 }; // 0 stereo, 1 left, 2 right, 3 mono sum, 4 resample (other tracks)
};

// One track's loop audio, for saving with the host session / restoring.
struct LoopData
{
    std::vector<float> l, r;
    double loopBeats = 0.0;
    double sampleRate = 0.0;
    bool playing = false;       // was audible when saved (resumes when the host transport starts)
};

class LooperEngine
{
public:
    bool isPreparedAt (double sampleRate) const { return maxN > 0 && sampleRate == sr; }

    void prepare (double sampleRate, double maxLoopSeconds)
    {
        sr = sampleRate;
        maxN = (int) std::ceil (sampleRate * maxLoopSeconds);
        for (auto& t : tracks)
        {
            for (int c = 0; c < 2; ++c) { t.buf[c].assign ((size_t) maxN, 0.f); t.undo[c].assign ((size_t) maxN, 0.f); }
            t.reset();
        }
        beat = 0.0; hostWasPlaying = false; lastTouched = 0; clickBeat = -1.0;
        publish();
    }

    void setSettings (const EngineSettings& s) { set = s; }

    // ---- control (call from the audio thread, or tests) ----
    void command (int t, Cmd c)
    {
        if (t < 0 || t >= kTracks) return;
        auto& tr = tracks[(size_t) t];
        tr.resumeOnHostStart = false;
        switch (c)
        {
            case Cmd::RecDub:   pressRecDub (t); break;
            case Cmd::Stop:     pressStop (t); break;
            case Cmd::Clear:    clearTrack (t); break;
            default: break;
        }
        (void) tr;
    }
    // ---- session state ----
    // Message thread, while audio runs: copies a finished loop (racy reads of the audio buffer are
    // tolerated: the buffers are never reallocated while processing, at worst a block being
    // overdubbed is half old / half new). Returns false for empty or still-recording tracks.
    bool snapshotLoop (int t, LoopData& out) const
    {
        if (t < 0 || t >= kTracks) return false;
        const auto st = (TState) uiState[t].load();
        if (st != TState::Playing && st != TState::Overdubbing && st != TState::Stopped) return false;
        const int n = uiN[t].load();
        if (n <= 0 || n > maxN) return false;
        const auto& tr = tracks[(size_t) t];
        const float* l = tr.buf[0].data(); const float* r = tr.buf[1].data();
        if (l == nullptr || r == nullptr) return false;
        out.l.assign (l, l + n); out.r.assign (r, r + n);
        out.loopBeats = uiLoopBeats[t].load();
        out.sampleRate = sr;
        out.playing = st != TState::Stopped || tr.resumeOnHostStart;
        return true;
    }

    // Only while the audio thread is NOT running (after prepare, or with processing suspended).
    // Loads a loop as Stopped; it starts with the host transport if it was playing when saved.
    bool importLoop (int t, const LoopData& d, bool resumeNow = false)
    {
        if (t < 0 || t >= kTracks || maxN <= 0 || d.l.size() < 64 || d.r.size() != d.l.size() || d.loopBeats <= 0.0) return false;
        auto& tr = tracks[(size_t) t];
        const int srcN = (int) d.l.size();
        const double ratio = d.sampleRate > 0.0 ? sr / d.sampleRate : 1.0;
        const int n = std::max (64, std::min (maxN, (int) std::lround ((double) srcN * ratio)));
        for (int c = 0; c < 2; ++c)
        {
            const auto& src = c == 0 ? d.l : d.r;
            if (n == srcN) std::copy (src.begin(), src.end(), tr.buf[c].begin());
            else
                for (int i = 0; i < n; ++i)
                {
                    const double x = (double) i * (double) srcN / (double) n;
                    const int i0 = std::min (srcN - 1, (int) x); const int i1 = std::min (srcN - 1, i0 + 1);
                    const float f = (float) (x - (double) i0);
                    tr.buf[c][(size_t) i] = src[(size_t) i0] + f * (src[(size_t) i1] - src[(size_t) i0]);
                }
            std::fill (tr.undo[c].begin(), tr.undo[c].begin() + n, 0.f);
        }
        tr.reset();
        tr.N = n; tr.loopBeats = d.loopBeats; tr.anchor = 0.0;
        tr.state = TState::Stopped; tr.bufEmpty = false; tr.resumeOnHostStart = d.playing;
        if (resumeNow && d.playing) { tr.state = TState::Playing; tr.resumeOnHostStart = false; }
        recomputePeaks (tr);
        publish();
        return true;
    }

    void stopAll()  { for (int t = 0; t < kTracks; ++t) { tracks[(size_t) t].resumeOnHostStart = false; pressStop (t); } }
    void clearAll() { for (int t = 0; t < kTracks; ++t) clearTrack (t); }
    void playAll()
    {
        for (int t = 0; t < kTracks; ++t)
            if (tracks[(size_t) t].state == TState::Stopped) { tracks[(size_t) t].resumeOnHostStart = false; armPending (t, Pending::Play); }
    }

    void undo() { doUndoRedo (true); }
    void redo() { doUndoRedo (false); }

    // ---- per block ----
    void beginBlock (const Transport& tp)
    {
        bpm = tp.bpm > 20.0 && tp.bpm < 400.0 ? tp.bpm : 120.0;
        bpb = tp.beatsPerBar >= 1.0 ? tp.beatsPerBar : 4.0;
        if (tp.hostPlaying)
        {
            if (! hostWasPlaying) onHostStart (tp.ppq);
            beat = tp.ppq;
        }
        hostWasPlaying = tp.hostPlaying;
        beatInc = bpm / (60.0 * sr);
        rampStep = (float) (1.0 / (0.004 * sr));
    }

    // Process one sample. inFx = signal to record (input FX applied), raw = unprocessed input.
    // Output: raw loop playback per track (before track FX / level / pan).
    void tick (float inL, float inR, float rawL, float rawR, float* outL, float* outR)
    {
        for (int t = 0; t < kTracks; ++t)
        {
            auto& tr = tracks[(size_t) t];
            outL[t] = outR[t] = 0.f;

            if (tr.pending != Pending::None && beat >= tr.startBeat - 1e-9)
                fireStart (t);

            float inpL = tr.useInputFx ? inL : rawL;
            float inpR = tr.useInputFx ? inR : rawR;
            switch (set.source[t])
            {
                case 1: inpR = inpL; break;
                case 2: inpL = inpR; break;
                case 3: inpL = inpR = 0.5f * (inpL + inpR); break;
                case 4:
                {
                    float sl = 0.f, sr2 = 0.f;
                    for (int o = 0; o < kTracks; ++o) if (o != t) { sl += lastOutL[o]; sr2 += lastOutR[o]; }
                    inpL = sl; inpR = sr2; break;
                }
                default: break;
            }

            if (tr.state == TState::Recording)
            {
                const int i = tr.recPos++;
                tr.buf[0][(size_t) i] = inpL; tr.buf[1][(size_t) i] = inpR;
                updatePeak (tr, i, tr.N, 0.5f * (std::fabs (inpL) + std::fabs (inpR)));
                if (tr.recPos >= tr.N) finishRecording (t); else tr.gain = 0.f;
                continue;
            }

            const bool audible = tr.state == TState::Playing || tr.state == TState::Overdubbing;
            const float target = audible ? 1.f : 0.f;
            if (tr.gain < target) tr.gain = std::min (target, tr.gain + rampStep);
            else if (tr.gain > target) tr.gain = std::max (target, tr.gain - rampStep);
            if (tr.state == TState::Empty || tr.N <= 0 || (tr.gain <= 0.f && ! audible)) continue;

            // loop phase from the beat clock
            const double speedMul = set.speedIndex[t] == 0 ? 0.5 : set.speedIndex[t] == 2 ? 2.0 : 1.0;
            const double cyc = tr.loopBeats / speedMul;
            double x = (beat - tr.anchor) / cyc;
            double ph = x - std::floor (x);
            if (set.reverse[t]) ph = 1.0 - ph;
            double pos = ph * (double) tr.N;
            int i0 = (int) pos; if (i0 >= tr.N) i0 = tr.N - 1;
            const float fr = (float) (pos - (double) i0);
            const int i1 = i0 + 1 >= tr.N ? 0 : i0 + 1;
            const float l = tr.buf[0][(size_t) i0] + fr * (tr.buf[0][(size_t) i1] - tr.buf[0][(size_t) i0]);
            const float r = tr.buf[1][(size_t) i0] + fr * (tr.buf[1][(size_t) i1] - tr.buf[1][(size_t) i0]);
            outL[t] = l * tr.gain; outR[t] = r * tr.gain;
            tr.phase = (float) ph;

            if (tr.state == TState::Overdubbing)
                overdubWrite (tr, i0, inpL, inpR);
        }
        for (int t = 0; t < kTracks; ++t) { lastOutL[t] = outL[t]; lastOutR[t] = outR[t]; }
        beat += beatInc;
    }

    void endBlock() { publish(); }

    // ---- queries ----
    TState state (int t) const { return tracks[(size_t) t].state; }
    Pending pending (int t) const { return tracks[(size_t) t].pending; }
    bool anyContent() const
    {
        for (auto& t : tracks) if (t.state != TState::Empty && t.state != TState::Recording) return true;
        return false;
    }
    bool isCountingIn() const
    {
        for (auto& t : tracks) if (t.pending == Pending::Rec && t.countIn) return true;
        return false;
    }
    double currentBeat() const { return beat; }
    int loopLength (int t) const { return tracks[(size_t) t].N; }
    double loopBeatsOf (int t) const { return tracks[(size_t) t].loopBeats; }
    const std::vector<float>& channel (int t, int c) const { return tracks[(size_t) t].buf[c]; }
    void setUseInputFx (int t, bool b) { tracks[(size_t) t].useInputFx = b; }

    // ---- published for the UI (lock-free) ----
    std::atomic<int> uiState[kTracks];
    std::atomic<int> uiPending[kTracks];
    std::atomic<float> uiPhase[kTracks];
    std::atomic<int> uiN[kTracks];
    std::atomic<double> uiLoopBeats[kTracks];
    std::atomic<bool> uiResume[kTracks];
    std::atomic<float> peaks[kTracks][kPeakBins];
    std::atomic<bool> uiCountIn { false };
    std::atomic<double> uiBeat { 0.0 };
    std::atomic<int> uiLastTouched { 0 };
    std::atomic<bool> uiCanUndo { false }, uiCanRedo { false };

    LooperEngine()
    {
        for (int t = 0; t < kTracks; ++t)
        {
            uiState[t] = 0; uiPending[t] = 0; uiPhase[t] = 0.f; uiN[t] = 0; uiLoopBeats[t] = 0.0; uiResume[t] = false;
            for (auto& p : peaks[t]) p.store (0.f, std::memory_order_relaxed);
        }
    }

private:
    struct Track
    {
        std::vector<float> buf[2], undo[2];
        TState state = TState::Empty;
        Pending pending = Pending::None;
        double startBeat = 0.0, anchor = 0.0, loopBeats = 8.0;
        int N = 0, recPos = 0, lastW = -1;
        float gain = 0.f, phase = 0.f;
        bool bufEmpty = true, undoEmpty = true, hasUndo = false, hasRedo = false;
        bool countIn = false, useInputFx = true, resumeOnHostStart = false;
        float peakLocal[kPeakBins] = {};
        void reset()
        {
            state = TState::Empty; pending = Pending::None; N = 0; recPos = 0; lastW = -1; gain = 0.f;
            bufEmpty = undoEmpty = true; hasUndo = hasRedo = false; countIn = false; resumeOnHostStart = false;
            std::fill (std::begin (peakLocal), std::end (peakLocal), 0.f);
        }
    };

    void updatePeak (Track& tr, int idx, int n, float v)
    {
        const int bin = std::min (kPeakBins - 1, (int) ((int64_t) idx * kPeakBins / std::max (1, n)));
        if (v > tr.peakLocal[bin]) tr.peakLocal[bin] = v;
    }
    void recomputePeaks (Track& tr)
    {
        std::fill (std::begin (tr.peakLocal), std::end (tr.peakLocal), 0.f);
        for (int i = 0; i < tr.N; ++i)
            updatePeak (tr, i, tr.N, 0.5f * (std::fabs (tr.buf[0][(size_t) i]) + std::fabs (tr.buf[1][(size_t) i])));
    }

    double quantisedStart (int t, bool& countedIn)
    {
        countedIn = false;
        const double now = beat;
        auto ceilTo = [] (double v, double step) { return std::ceil (v / step - 1e-9) * step; };
        switch (set.quant)
        {
            case Quant::Off: return now;
            case Quant::Beat: return ceilTo (now, 1.0);
            case Quant::Loop:
                for (int o = 0; o < kTracks; ++o)
                {
                    auto& m = tracks[(size_t) o];
                    if (o != t && (m.state == TState::Playing || m.state == TState::Overdubbing))
                        return m.anchor + ceilTo (now - m.anchor, m.loopBeats);
                }
                break;
            default: break;
        }
        double s = ceilTo (now, bpb);
        if (set.countIn && ! anyContent() && ! anyRecording()) { s += bpb; countedIn = true; }
        return s;
    }
    bool anyRecording() const { for (auto& t : tracks) if (t.state == TState::Recording) return true; return false; }

    void armPending (int t, Pending p)
    {
        auto& tr = tracks[(size_t) t];
        bool ci = false;
        tr.startBeat = quantisedStart (t, ci);
        tr.countIn = ci && p == Pending::Rec;
        tr.pending = p;
        if (set.quant == Quant::Off && ! tr.countIn) fireStart (t);
    }

    void pressRecDub (int t)
    {
        auto& tr = tracks[(size_t) t];
        lastTouched = t;
        if (tr.pending != Pending::None) { tr.pending = Pending::None; tr.countIn = false; return; } // cancel
        switch (tr.state)
        {
            case TState::Empty:       armPending (t, Pending::Rec); break;
            case TState::Recording:   finishRecording (t); break;
            case TState::Playing:     armPending (t, Pending::Dub); break;
            case TState::Overdubbing: tr.state = TState::Playing; break;
            case TState::Stopped:     armPending (t, Pending::Play); break;
        }
    }

    void pressStop (int t)
    {
        auto& tr = tracks[(size_t) t];
        if (tr.pending != Pending::None) { tr.pending = Pending::None; tr.countIn = false; return; }
        if (tr.state == TState::Recording) { zeroTrack (tr); tr.reset(); return; }
        if (tr.state == TState::Playing || tr.state == TState::Overdubbing) tr.state = TState::Stopped;
    }

    void zeroTrack (Track& tr)
    {
        for (int c = 0; c < 2; ++c) std::fill (tr.buf[c].begin(), tr.buf[c].begin() + tr.N, 0.f);
    }

    void clearTrack (int t)
    {
        auto& tr = tracks[(size_t) t];
        zeroTrack (tr);
        tr.reset();
    }

    void fireStart (int t)
    {
        auto& tr = tracks[(size_t) t];
        const Pending p = tr.pending;
        tr.pending = Pending::None; tr.countIn = false;
        if (p == Pending::None) return;
        if (set.singleMode)
            for (int o = 0; o < kTracks; ++o)
            {
                if (o == t) continue;
                auto& ot = tracks[(size_t) o];
                if (ot.state == TState::Playing || ot.state == TState::Overdubbing) ot.state = TState::Stopped;
            }
        if (p == Pending::Rec)
        {
            double lb = (double) set.bars * bpb;
            const double spb = 60.0 / bpm * sr;
            while (lb * spb > (double) maxN && lb > 1.0) lb *= 0.5;
            tr.loopBeats = lb;
            tr.N = std::max (64, std::min (maxN, (int) std::lround (lb * spb)));
            tr.recPos = 0; tr.anchor = beat; tr.state = TState::Recording; tr.lastW = -1;
            // undo snapshot: the empty track
            for (int c = 0; c < 2; ++c) std::fill (tr.undo[c].begin(), tr.undo[c].begin() + tr.N, 0.f);
            for (int c = 0; c < 2; ++c) std::fill (tr.buf[c].begin(), tr.buf[c].begin() + tr.N, 0.f);
            std::fill (std::begin (tr.peakLocal), std::end (tr.peakLocal), 0.f);
            tr.undoEmpty = true; tr.bufEmpty = false; tr.hasUndo = true; tr.hasRedo = false;
            lastTouched = t;
        }
        else if (p == Pending::Play) { if (tr.state == TState::Stopped) tr.state = TState::Playing; }
        else if (p == Pending::Dub)
        {
            if (tr.state == TState::Playing || tr.state == TState::Stopped)
            {
                beginDub (tr);
                tr.state = TState::Overdubbing;
                lastTouched = t;
            }
        }
    }

    void beginDub (Track& tr)
    {
        for (int c = 0; c < 2; ++c) std::memcpy (tr.undo[c].data(), tr.buf[c].data(), sizeof (float) * (size_t) tr.N);
        tr.undoEmpty = tr.bufEmpty; tr.hasUndo = true; tr.hasRedo = false; tr.lastW = -1;
    }

    void finishRecording (int t)
    {
        auto& tr = tracks[(size_t) t];
        // short fades at the seam so the loop point never clicks
        const int F = std::min (tr.N / 4, (int) (0.002 * sr) + 1);
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < F; ++i)
            {
                const float g = (float) i / (float) F;
                tr.buf[c][(size_t) i] *= g;
                tr.buf[c][(size_t) (tr.N - 1 - i)] *= g;
            }
        recomputePeaks (tr);
        tr.bufEmpty = false;
        tr.state = set.afterRecOverdub ? TState::Overdubbing : TState::Playing;
        tr.gain = 1.f; tr.lastW = -1;
        if (set.afterRecOverdub) { /* keep the empty-track undo snapshot made at record start */ }
    }

    void overdubWrite (Track& tr, int idx, float inL, float inR)
    {
        auto put = [&] (int i)
        {
            for (int c = 0; c < 2; ++c)
            {
                float v = tr.buf[c][(size_t) i] * set.feedback + (c == 0 ? inL : inR);
                tr.buf[c][(size_t) i] = std::max (-8.f, std::min (8.f, v));
            }
            updatePeak (tr, i, tr.N, 0.5f * (std::fabs (tr.buf[0][(size_t) i]) + std::fabs (tr.buf[1][(size_t) i])));
        };
        if (tr.lastW < 0) { put (idx); tr.lastW = idx; tr.bufEmpty = false; return; }
        int d = idx - tr.lastW;
        if (d > tr.N / 2) d -= tr.N; else if (d < -tr.N / 2) d += tr.N;
        if (d == 0) return;
        if (std::abs (d) > 16) { put (idx); }
        else
        {
            const int s = d > 0 ? 1 : -1;
            for (int k = 1; k <= std::abs (d); ++k) put (((tr.lastW + s * k) % tr.N + tr.N) % tr.N);
        }
        tr.lastW = idx;
    }

    void doUndoRedo (bool isUndo)
    {
        auto& tr = tracks[(size_t) lastTouched];
        if (tr.N <= 0) return;
        if (isUndo ? ! tr.hasUndo : ! tr.hasRedo) return;
        if (tr.state == TState::Recording) return;
        for (int c = 0; c < 2; ++c) std::swap (tr.buf[c], tr.undo[c]);
        std::swap (tr.bufEmpty, tr.undoEmpty);
        tr.hasUndo = ! isUndo; tr.hasRedo = isUndo;
        recomputePeaks (tr);
        tr.lastW = -1;
        if (tr.bufEmpty) { tr.state = TState::Empty; }
        else if (tr.state == TState::Empty) { tr.state = TState::Playing; tr.gain = 0.f; }
    }

    void onHostStart (double ppq)
    {
        // when the host transport starts, realign the loops to the bar grid so they restart together
        const double bar = std::floor (ppq / bpb) * bpb;
        for (auto& tr : tracks)
        {
            if (tr.state == TState::Playing || tr.state == TState::Overdubbing || tr.state == TState::Stopped)
                tr.anchor = bar;
            if (tr.resumeOnHostStart && tr.state == TState::Stopped && tr.pending == Pending::None) tr.state = TState::Playing;
            tr.resumeOnHostStart = false;
        }
    }

    void publish()
    {
        for (int t = 0; t < kTracks; ++t)
        {
            auto& tr = tracks[(size_t) t];
            uiState[t].store ((int) tr.state, std::memory_order_relaxed);
            uiPending[t].store ((int) tr.pending, std::memory_order_relaxed);
            uiN[t].store (tr.N, std::memory_order_relaxed);
            uiLoopBeats[t].store (tr.loopBeats, std::memory_order_relaxed);
            uiResume[t].store (tr.resumeOnHostStart, std::memory_order_relaxed);
            uiPhase[t].store (tr.state == TState::Recording && tr.N > 0 ? (float) tr.recPos / (float) tr.N : tr.phase, std::memory_order_relaxed);
            for (int b = 0; b < kPeakBins; ++b) peaks[t][b].store (tr.peakLocal[b], std::memory_order_relaxed);
        }
        uiCountIn.store (isCountingIn(), std::memory_order_relaxed);
        uiBeat.store (beat, std::memory_order_relaxed);
        uiLastTouched.store (lastTouched, std::memory_order_relaxed);
        auto& lt = tracks[(size_t) lastTouched];
        uiCanUndo.store (lt.hasUndo && lt.N > 0, std::memory_order_relaxed);
        uiCanRedo.store (lt.hasRedo && lt.N > 0, std::memory_order_relaxed);
    }

    Track tracks[kTracks];
    float lastOutL[kTracks] = {}, lastOutR[kTracks] = {};
    EngineSettings set;
    double sr = 44100.0, beat = 0.0, bpm = 120.0, bpb = 4.0, beatInc = 0.0, clickBeat = -1.0;
    float rampStep = 0.01f;
    int maxN = 0, lastTouched = 0;
    bool hostWasPlaying = false;
};
} // namespace tide
