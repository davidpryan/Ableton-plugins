#pragma once
// Granular Mist DSP engine. Plain C++17, no JUCE dependency, so it can be unit-tested standalone.
//
// Three engines share one I/O path:
//   Cloud    - granular clouds from a live-input history buffer or a loaded sample (Portal / Granulator III style)
//   Echo     - granular reverse/pitch echo with recycle (Crystallizer style)
//   Spectral - STFT freeze, blur, frequency shift, tuned resonator and tilt (Spectral Time / Blur / Resonator style)
// followed by a shared wet chain: low/high cut, width, FDN reverb tail, ducking, dry/wet mix and output gain.

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace mist
{
enum Mode { Cloud = 0, Echo = 1, Spectral = 2, NumModes = 3 };

enum Window { WinHann = 0, WinGauss, WinTriangle, WinTrapezoid, WinPerc, WinReversePerc, NumWindows };

enum PitchQuant { QuantOff = 0, QuantSemitone, QuantOctave, QuantOctFifth, QuantMajor, QuantMinor, QuantPentatonic, NumQuant };

enum GrainFilter { GFOff = 0, GFLowPass, GFBandPass, GFHighPass, NumGrainFilters };

enum Chord { ChordSingle = 0, ChordOctave, ChordFifth, ChordMajor, ChordMinor, ChordSus4, ChordMaj7, ChordMin7, NumChords };

// ---- 1.1 (wave 2) ----
/** Spectral bin effects, applied per FFT bin after freeze and before the resonator and tilt. */
enum BinFx { BinOff = 0, BinScramble, BinDelay, BinComb, BinRobot, BinWhisper, BinCrush, NumBinFx };
/** Order in which the fragment sequencer steps through the source fragments. */
enum FragOrder { FragForward = 0, FragBackward, FragPingPong, FragRandom, FragShuffle, FragDrunk, NumFragOrders };
/** Per-step pitch pattern of the fragment sequencer. */
enum FragPitch { FPFlat = 0, FPOctaves, FPFifths, FPArpUp, FPArpDown, FPRandom, NumFragPitch };
/** Where the spectral sampler gets its frames: captured from the live input, or analysed from the loaded sample file. */
enum SpSource { SpLive = 0, SpFile = 1 };

/** Note divisions used for tempo sync, in quarter notes. Index into this table from the plug-in. */
inline constexpr int numSyncDivs = 12;
inline constexpr double syncDivQuarters[numSyncDivs] = {
    1.0 / 16.0, 1.0 / 12.0, 1.0 / 8.0, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 0.75, 1.0, 1.5, 2.0, 4.0 };
inline constexpr const char* syncDivNames[numSyncDivs] = {
    "1/64", "1/32T", "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1 bar" };

/** Decoded audio file for Cloud's sample mode. Built off the audio thread. */
struct SampleData
{
    std::vector<float> L, R;   // R may equal L for mono files
    double sampleRate = 44100.0;
    int length() const { return (int) L.size(); }
};

struct MistParams
{
    int mode = Cloud;

    // ---- global ----
    float inputDb = 0.0f;     // -24..+24
    float outputDb = 0.0f;    // -24..+24
    float mix = 0.5f;         // 0..1
    bool  freeze = false;     // Cloud: stop recording; Echo: hold the loop; Spectral: freeze the spectrum
    float width = 1.0f;       // 0..2 (wet stereo width)
    float lowCutHz = 20.0f;   // wet high-pass 20..2000
    float highCutHz = 20000.0f; // wet low-pass 500..20000
    float reverb = 0.25f;     // 0..1 reverb tail amount on the wet
    float reverbSize = 0.6f;  // 0..1
    float reverbDecay = 3.0f; // seconds 0.3..20
    float duck = 0.0f;        // 0..1 duck the wet while the input is loud

    // ---- Cloud ----
    int   source = 0;            // 0 live input, 1 loaded sample
    float grainSizeMs = 120.0f;  // 5..500
    float density = 20.0f;       // grains per second 0.5..200
    bool  densitySync = false;
    int   densityDiv = 4;        // index into syncDivQuarters
    float position = 0.2f;       // 0..1. Live: delay back into the history (0 = now, 1 = 4 s ago). Sample: file position.
    float spray = 0.15f;         // 0..1 random position scatter (up to 2 s)
    float pitch = 0.0f;          // semitones -24..+24
    float pitchScatter = 0.0f;   // semitones 0..24
    int   pitchQuant = QuantOff;
    float reverseProb = 0.0f;    // 0..1 chance a grain plays backwards
    int   window = WinHann;
    float stereoSpread = 0.5f;   // 0..1 random pan per grain
    float scan = 0.0f;           // sample mode: playhead speed -2..+2 (x real time)
    float feedback = 0.0f;       // 0..0.95 wet fed back into the history buffer
    float timingJitter = 0.3f;   // 0..1 randomness of grain onsets (0 = regular, 1 = fully random)
    int   grainFilter = GFOff;   // per-grain filter type
    float grainCutoffHz = 2000.0f; // 40..18000
    float grainFilterRand = 0.0f;  // 0..1, up to +/-3 octaves of random cutoff per grain
    float grainResonance = 0.3f;   // 0..1
    float grainDrive = 0.0f;       // 0..1 per-grain saturation
    float grainDetuneCents = 0.0f; // 0..100 random fine detune per grain

    // ---- Echo ----
    float echoTimeMs = 400.0f;   // 10..2000
    bool  echoSync = false;
    int   echoDiv = 6;           // index into syncDivQuarters
    float spliceMs = 150.0f;     // 10..500 splice (grain) length
    float echoPitch = 12.0f;     // semitones -24..+24
    bool  echoReverse = true;
    float recycle = 0.4f;        // 0..1 feedback
    float echoTone = 0.5f;       // 0..1 dark..bright (feedback filter)
    float echoSpread = 0.5f;     // 0..1 ping-pong amount
    float echoJitter = 0.0f;     // 0..1 random splice length/offset
    float echoDrift = 0.0f;      // 0..1 random pitch drift per splice (up to +/-50 cents)
    float echoPitch2 = 0.0f;     // semitones: second (harmony) splicer voice
    float echoPitch2Mix = 0.0f;  // 0..1 level of the harmony voice

    // ---- Spectral ----
    float blur = 0.3f;           // 0..1 smear of magnitudes over time (up to ~4 s)
    float specShift = 0.0f;      // semitones -24..+24 (frequency scaling)
    float resonance = 0.0f;      // 0..1 tuned-resonator amount
    int   resRoot = 48;          // MIDI note 24..96
    int   resChord = ChordSingle;
    float resSharpness = 0.5f;   // 0..1 width of the resonant peaks
    float tilt = 0.0f;           // -1..+1 dark..bright spectral tilt
    float freezeFadeMs = 300.0f; // 10..4000 crossfade into and out of the frozen spectrum
    float drift = 0.2f;          // 0..1 gentle movement in the frozen spectrum
    float specGate = 0.0f;       // 0..1 removes quiet bins (spectral gate)

    // ---- Spectral bin FX (1.1) ----
    int   binFx = BinOff;
    float binMix = 0.5f;         // 0..1 depth / wet of the bin effect
    float binChar = 0.5f;        // 0..1 per effect: scramble range, delay time, comb spacing, smoothing, crush steps
    float binMotion = 0.3f;      // 0..1 per effect: scramble rate, delay slope, comb sweep, crush frequency hold
    float binFeedback = 0.3f;    // 0..0.9 spectral delay feedback

    // ---- Spectral sampler (1.1) ----
    bool  spCapture = false;     // live source: records spectral frames while on
    int   spSource = SpLive;
    bool  spPlay = false;        // replaces the input spectrum with the spectral sample
    float spSpeed = 1.0f;        // -2..+2 playback speed (time stretch, pitch is independent)
    float spStart = 0.0f;        // 0..1 loop start in the spectral sample
    float spLength = 1.0f;       // 0..1 loop length (fraction of what is left after the start)
    float spScatter = 0.0f;      // 0..1 random per-bin read offset (spectral smear)
    float spCross = 0.0f;        // 0..1 imposes the live input's spectral envelope on the sample (cross-synthesis)

    // ---- Cloud fragment sequencer (1.1) ----
    bool  fragOn = false;
    int   fragSteps = 8;         // 2..16 steps per pattern
    int   fragDiv = 4;           // index into syncDivQuarters (step length)
    int   fragOrder = FragForward;
    int   fragSlices = 8;        // 2..16 fragments the source region is cut into
    float fragRange = 0.5f;      // 0..1 region the fragments cover, from Position (live: x 4 s, sample: x file length)
    int   fragPitch = FPFlat;
    float fragPitchDepth = 1.0f; // 0..1 scales the step pitch pattern
    float fragProb = 1.0f;       // 0..1 chance a step plays
    float fragGate = 0.8f;       // 0.05..1 part of each step in which grains are spawned
    float fragSwing = 0.0f;      // 0..1 delays every second step by up to half a step

    // ---- host ----
    double bpm = 120.0;
    double ppq = 0.0;            // host position in quarter notes at the start of the block
    bool   playing = false;      // host transport running (the fragment sequencer follows ppq, else it free-runs)
};

/** Snapshot of one live grain for the visualizer. pos is 0..1 on the same axis as the waveform overview. */
struct GrainViz { float pos = 0, amp = 0, pan = 0; bool reverse = false; };

inline constexpr int maxGrains = 96;
inline constexpr int overviewBins = 256;
inline constexpr int spectrumBins = 128;
inline constexpr int fftSize = 2048;
inline constexpr double liveHistorySeconds = 4.0;   // span of Cloud's position control in live mode
inline constexpr int maxSpFrames = 1200;            // spectral sampler length in hops (12.8 s at 48 kHz)
inline constexpr int maxFragSteps = 16;

/** Spectral sampler state for the display. */
enum SpState { SpEmpty = 0, SpCapturing, SpAnalysing, SpReady };

class MistEngine
{
public:
    MistEngine();
    ~MistEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** in/out may alias. n may be any size (internally sub-blocked). */
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const MistParams& p);

    /** Latency the plug-in should report for a given mode (Spectral = fftSize, others 0). */
    static int latencyForMode (int mode) { return mode == Spectral ? fftSize : 0; }

    /** Audio thread only. The previous sample is handed back through takeRetiredSample() so it can be freed elsewhere. */
    void setSample (std::shared_ptr<const SampleData> s);
    std::shared_ptr<const SampleData> takeRetiredSample();
    bool hasSample() const { return sampleLoaded.load (std::memory_order_relaxed); }

    // ----- visualizer feeds, safe to read from the message thread -----
    int   copyGrains (GrainViz* dst, int maxCount) const;       // returns count
    void  copyOverview (float* dst) const;                      // overviewBins values 0..1 (source waveform)
    void  copySpectrum (float* dst) const;                      // spectrumBins values 0..1 (wet spectrum, Spectral mode)
    float getInputPeak() const  { return inPeak.load (std::memory_order_relaxed); }
    float getOutputPeak() const { return outPeak.load (std::memory_order_relaxed); }
    float getScanPosition() const { return scanPosViz.load (std::memory_order_relaxed); } // 0..1, sample mode
    int   getActiveGrainCount() const { return activeGrainsViz.load (std::memory_order_relaxed); }

    // fragment sequencer: current step (-1 = off), the fragment it plays, and whether the step is sounding
    int   getFragStep() const  { return fragStepViz.load (std::memory_order_relaxed); }
    int   getFragSlice() const { return fragSliceViz.load (std::memory_order_relaxed); }
    bool  getFragStepOn() const { return fragOnViz.load (std::memory_order_relaxed); }
    // spectral sampler: fill (frames / maxSpFrames), playhead (0..1 of the filled length) and SpState
    float getSpFill() const { return spFillViz.load (std::memory_order_relaxed); }
    float getSpPlayhead() const { return spPosViz.load (std::memory_order_relaxed); }
    int   getSpState() const { return spStateViz.load (std::memory_order_relaxed); }

    struct Impl;
private:
    std::unique_ptr<Impl> impl;
    std::atomic<bool>  sampleLoaded { false };
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, scanPosViz { 0 };
    std::atomic<int>   activeGrainsViz { 0 };
    std::atomic<int>   fragStepViz { -1 }, fragSliceViz { -1 }, spStateViz { SpEmpty };
    std::atomic<bool>  fragOnViz { false };
    std::atomic<float> spFillViz { 0 }, spPosViz { 0 };
    friend struct Impl;
};
} // namespace mist
