// Sub Swell DSP engine: mono sub / 808 voice + tempo-synced ducker. No JUCE dependency (unit-testable).
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace ss {

constexpr int kDuckTable = 256;      // resolution of the duck curve lookup (x in 0..1 -> amount 1..0)
constexpr int kCurvePoints = 9;      // editable curve points (the last one is pinned to 0)
constexpr int kMaxSteps = 16;
constexpr int kScope = 512;
constexpr int kSeqSteps = 16;

enum Wave { Sine = 0, Triangle, Saw, Square, Warm, kNumWaves };
enum DriveType { Soft = 0, Tube, Fold, Hard, kNumDrives };
enum GlideMode { GlideOff = 0, GlideLegato, GlideAlways };
enum DuckTrigger { DuckOff = 0, DuckBeat, DuckMidi };

const char* waveName(int i);
const char* driveName(int i);

// Duck curve shapes. Fills pts[kCurvePoints] with the duck amount (1 = fully ducked) at x = i/(kCurvePoints-1).
enum CurveShape { Pump = 0, Linear, Pluck, SwellShape, Gate, SCurve, Custom, kNumShapes };
const char* shapeName(int i);
void shapePoints(int shape, float* pts);
// Builds the lookup table used by the engine from editable points (Catmull-Rom, clamped to 0..1).
void buildDuckTable(const float* pts, float* table);

struct Params {
    // oscillator
    int   wave = Sine;
    float transpose = 0.f;       // semitones
    float fine = 0.f;            // cents
    float bendRange = 2.f;       // semitones (pitch wheel)
    bool  phaseReset = true;     // restart the oscillator at 0 when the voice is silent (consistent punch)
    // glide
    int   glideMode = GlideLegato;
    float glideMs = 60.f;
    bool  legatoEnv = false;     // overlapping notes do not retrigger the envelopes
    // pitch envelope (the 808 "punch")
    float pitchAmt = 12.f;       // semitones
    float pitchTimeMs = 60.f;
    float pitchCurve = 0.5f;     // 0 gentle .. 1 sharp
    // amp envelope
    float attackMs = 1.f;
    float decayMs = 900.f;
    float sustain = 0.f;
    float releaseMs = 120.f;
    // character
    float click = 0.f;           // transient noise burst
    float clickTone = 0.5f;
    float harm = 0.f;            // added 2nd/3rd harmonics (small-speaker translation)
    int   driveType = Soft;
    float drive = 0.f;           // 0..1
    float driveMix = 1.f;
    float toneHz = 8000.f;       // low-pass after the drive
    float hpHz = 20.f;           // subsonic filter
    // dynamics
    float levelDb = -3.f;
    float velLevel = 0.6f;
    float velPunch = 0.5f;
    // ducker
    int   duckTrig = DuckOff;
    float duckDepth = 0.8f;
    float duckStepBeats = 1.f;   // length of one pattern step in quarter notes
    int   duckSteps = 4;
    uint32_t duckMask = 0xF;     // which steps trigger
    float duckLen = 1.f;         // length of the duck in steps (0.1 .. 4)
    float duckAttackMs = 2.f;
    int   duckMidiChannel = 10;  // MIDI trigger channel (0 = any)
    bool  duckFreeRun = false;   // run the beat clock while the host is stopped (preview)
    // 808 glide sequencer (drill style). The held key is the root; each step plays root + semitone offset.
    bool  seqOn = false;
    float seqStepBeats = 0.25f;  // step length in quarter notes
    int   seqSteps = 16;
    float seqGate = 0.6f;        // note length as a fraction of a step (tied slides ignore it)
    float seqSlideMs = 180.f;    // glide time on slide steps
    float seqAccent = 1.f;       // velocity of accented steps (others play at seqNormal)
    float seqNormal = 0.7f;
    bool  seqPreview = false;    // run the clock while the host is stopped
    uint32_t seqOnMask = 0;      // step plays
    uint32_t seqSlideMask = 0;   // step slides in from the previous note (tied, no retrigger)
    uint32_t seqAccMask = 0;     // accented step
    int8_t seqNote[kSeqSteps] = {};   // semitone offset from the root
};

class SubEngine {
public:
    void prepare(double sampleRate);
    void reset();
    void setParams(const Params& p) { P = p; }
    void setDuckTable(const float* table256);
    void setTransport(bool playing, double ppqAtBlockStart, double bpm);
    void noteOn(int note, float velocity);
    void noteOff(int note);
    void allNotesOff();
    void sustainPedal(bool down);
    void setPitchBend(float v);               // -1..1
    void duckTrigger();                       // MIDI-triggered duck, starts now
    void process(float* out, int numSamples); // mono output (the plug-in copies it to both channels)

    // read by the UI (written from the audio thread)
    std::atomic<float> duckPos { 1.f };       // 0..1 position inside the current duck, 1 = idle
    std::atomic<float> duckGainOut { 1.f };
    std::atomic<float> level { 0.f };
    std::atomic<float> currentNote { -1.f };
    std::array<std::atomic<float>, kScope> scope {};
    std::atomic<int> scopeWrite { 0 };

    bool isActive() const { return env > 1e-6f || gate; }
    int  heldCount() const { return (int) held.size(); }
    std::atomic<int> seqPlayStep { -1 };      // step being played, -1 = idle

private:
    float renderOsc(float phase);
    float shape(float x);
    void  updateFilters();
    float duckGainAt(double ppq, double bpm, bool beatMode);
    void  seqTrigger(long long idx);
    void  seqRelease();

    Params P;
    double sr = 44100.0;
    uint32_t counter = 0;

    // voice
    std::vector<int> held;
    std::vector<float> heldVel;
    std::vector<int> deferred;               // notes released while the pedal was down
    std::vector<int> pendingScratch;         // pedal-up scratch (reserved: no audio-thread allocation)
    bool pedal = false;
    bool gate = false;
    int   targetNote = 36;
    float curNote = 36.f;                    // smoothed pitch in semitones (glide)
    float velocity = 1.f;
    double phase = 0.0;
    float bend = 0.f;
    // envelopes
    enum Stage { Idle, Attack, Decay, Sustain, Release } stage = Idle;
    float env = 0.f;
    float pitchT = 1e9f;                     // seconds since the pitch envelope started
    float punchAmt = 0.f;
    float clickEnv = 0.f, clickNoise = 0.f, clickLp = 0.f;
    uint32_t rng = 12345u;
    // drive / filters
    float xPrev = 0.f;
    float lpHzSm = 8000.f, hpHzSm = 20.f;
    float lpIc1 = 0, lpIc2 = 0, hpIc1 = 0, hpIc2 = 0;
    float lpG = 0, lpK = 1.414f, hpG = 0, hpK = 1.414f;
    float dcX = 0.f, dcY = 0.f;
    float levelSm = 0.7f;
    // ducker
    std::array<float, kDuckTable> duckTable {};
    double transportPpq = 0.0, bpm = 120.0;
    bool playing = false;
    double freePpq = 0.0;
    double midiDuckT = 1e9;                  // beats since the MIDI trigger
    float duckSm = 1.f;
    bool tableSet = false;
    // glide sequencer
    double seqFreePpq = 0.0;
    long long seqLastIdx = -1000000000LL;
    bool seqVoice = false;                   // the sequencer is holding the voice gate
    bool seqTiedNext = false;                // next step slides in, so keep the gate open
};

} // namespace ss
