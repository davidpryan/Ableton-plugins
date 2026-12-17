#pragma once

#include "params/Parameters.h"
#include "Wavetable.h"
#include "Oscillator.h"
#include "Filter.h"
#include "Envelope.h"
#include "Lfo.h"
#include "Modulation.h"
#include "Arpeggiator.h"
#include "fx/FxRack.h"
#include <array>
#include <vector>

namespace tessera
{

struct HostInfo
{
    double bpm = 120.0;
    bool isPlaying = false;
    double ppqPosition = 0.0;
};

/** Values shared by all voices for one control block. */
struct BlockContext
{
    const float* basePlain = nullptr;     // kNumParams plain values
    const float* baseNorm = nullptr;      // kNumParams normalised values
    const std::vector<ModMatrix::Route>* routes = nullptr;
    const float* globalSources = nullptr; // kNumModSources values for global sources (macros, wheel, ...)
    const LfoShapeBank::AudioTables* lfoTables = nullptr;
    const std::array<double, kNumLfos>* freeLfoPhase = nullptr;
    const std::array<const WavetableData*, kNumOscs>* tables = nullptr;
    const std::array<const SampleData*, kNumOscs>* samples = nullptr;
    const ParamCache* cache = nullptr;
    double bpm = 120.0;
    float globalBend = 0.0f;              // semitones
    bool highQuality = false;
};

//==============================================================================
class Voice
{
public:
    static constexpr int kMaxBlock = 64;

    void prepare (double sampleRate);
    void start (int note, float velocity, int midiChannel, float glideFromNote, bool glide, bool legato,
                juce::uint32 seed, bool alternate, const BlockContext& ctx);
    void release (float releaseVelocity = 0.5f) noexcept;
    void steal() noexcept;        // very fast fade, then the voice frees itself
    void kill() noexcept;

    /** Add this voice's output into outL/outR for n samples (n <= kMaxBlock). */
    void render (float* outL, float* outR, int n, const BlockContext& ctx) noexcept;

    bool isActive() const noexcept     { return active; }
    bool isReleased() const noexcept   { return released; }
    bool isStolen() const noexcept     { return stolen; }
    int getNote() const noexcept       { return note; }
    int getChannel() const noexcept    { return channel; }
    juce::uint64 getAge() const noexcept { return startOrder; }

    void setTargetNote (int newNote, bool glide) noexcept;   // mono legato
    void setMpeBend (float semis) noexcept     { mpeBend = semis; }
    void setSlide (float v) noexcept           { slide = v; }
    void setPressure (float v) noexcept        { pressure = v; }

    // values for UI feedback (valid after render)
    const float* getValues() const noexcept    { return values.data(); }
    const float* getSources() const noexcept   { return sources.data(); }
    bool isTouched (int p) const noexcept      { return touched[(size_t) p] != 0; }
    float getLfoPhase (int i) const noexcept   { return (float) lfo[(size_t) i].phase; }

    juce::uint64 startOrder = 0;

private:
    void computeModulation (const BlockContext& ctx, float dt) noexcept;
    float lfoValue (int i, const BlockContext& ctx, float dt) noexcept;
    float pitchFor (int osc, const BlockContext& ctx) const noexcept;

    double sr = 48000.0;
    bool active = false, released = false, stolen = false;
    int note = 60, channel = 1;
    float velocity = 1.0f, randomValue = 0.0f, alternateValue = 0.0f;
    float random2 = 0.0f, random3 = 0.0f, liftValue = 0.5f, voiceAge = 0.0f;
    float mpeBend = 0.0f, slide = 0.0f, pressure = 0.0f;
    float drift = 0.0f, driftTarget = 0.0f;
    juce::uint32 rng = 1;

    // glide
    float glideStart = 60.0f, glideTarget = 60.0f, glideProgress = 1.0f, currentPitch = 60.0f, prevPitch = 60.0f;

    std::array<Envelope, kNumEnvs> env;
    std::array<LfoState, kNumLfos> lfo;
    std::array<Oscillator, kNumOscs> osc;
    SubOscillator sub;
    NoiseGenerator noise;
    std::array<MultiFilter, kNumFilters> filter;
    std::array<FilterType, kNumFilters> filterType { FilterType::LP24, FilterType::LP24 };

    std::array<float, kNumParams> values {};       // plain values after modulation
    std::array<float, kNumParams> prevValues {};   // previous block (for interpolation)
    std::array<float, kNumParams> modAccum {};
    std::array<juce::uint8, kNumParams> touched {};
    std::array<int, kNumModSlots> touchedList {};
    int numTouched = 0;
    std::array<float, kNumModSources> sources {};

    float ampPrev = 0.0f;
    float dcX[2] {}, dcY[2] {}, dcR = 0.999f;   // DC blocker on the voice output
    float filterCutoffPrev[kNumFilters] { 1000.0f, 1000.0f };
    bool firstBlock = true;

    // scratch
    std::array<float, kMaxBlock> f1L, f1R, f2L, f2R, dirL, dirR;
    std::array<std::array<float, kMaxBlock>, 5> mono;   // A, B, C, Sub, Noise mono signals (FM sources)
};

//==============================================================================
/** Lock-free single-producer ring buffer of the output, for the oscilloscope / spectrum. */
class ScopeBuffer
{
public:
    static constexpr int kSize = 4096;
    void push (const float* l, const float* r, int n) noexcept
    {
        int w = writePos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) { data[(size_t) w] = 0.5f * (l[i] + r[i]); w = (w + 1) & (kSize - 1); }
        writePos.store (w, std::memory_order_release);
    }
    /** Copies the most recent `n` samples (n <= kSize) into dest. */
    void read (float* dest, int n) const noexcept
    {
        const int w = writePos.load (std::memory_order_acquire);
        for (int i = 0; i < n; ++i) dest[i] = data[(size_t) ((w - n + i) & (kSize - 1))];
    }
private:
    std::array<float, kSize> data {};
    std::atomic<int> writePos { 0 };
};

//==============================================================================
class SynthEngine
{
public:
    static constexpr int kMaxVoices = 32;
    static constexpr int kVoicePool = 40;   // spare voices let stolen notes fade out

    SynthEngine (ParamCache& params, ModMatrix& matrix, LfoShapeBank& lfoShapes,
                 std::array<WavetableSlot, kNumOscs>& wavetables, std::array<SampleSlot, kNumOscs>& samples, FxRack& fx);

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi, const HostInfo& host);
    void allNotesOff();

    // ---- feedback for the UI (written by the audio thread) ----
    std::array<std::atomic<float>, kNumParams> modulatedNorm;   // normalised value incl. modulation (newest voice)
    std::array<std::atomic<float>, kNumLfos> lfoPhaseDisplay;
    std::array<std::atomic<float>, kNumModSources> sourceDisplay;
    std::atomic<int> activeVoiceCount { 0 };
    std::atomic<float> outputPeakL { 0.0f }, outputPeakR { 0.0f };
    ScopeBuffer scope;
    Arpeggiator arp;

private:
    void handleMidi (const juce::MidiMessage& m, const BlockContext& ctx);
    void noteOn (int note, float vel, int channel, const BlockContext& ctx);
    void noteOff (int note, int channel);
    Voice* findFreeVoice();
    void renderControlBlock (float* l, float* r, int n, BlockContext& ctx);
    void publishFeedback();

    ParamCache& params;
    ModMatrix& matrix;
    LfoShapeBank& lfoShapes;
    std::array<WavetableSlot, kNumOscs>& wavetableSlots;
    std::array<SampleSlot, kNumOscs>& sampleSlots;
    FxRack& fxRack;

    double sr = 48000.0;
    int maxBlock = 512;
    std::array<Voice, kVoicePool> voices;
    juce::uint64 voiceCounter = 0;

    std::vector<ModMatrix::Route> routes;
    int routesVersion = -1;
    LfoShapeBank::AudioTables lfoTables;

    std::array<float, kNumParams> basePlain {}, baseNorm {}, globalValues {};
    std::array<float, kNumModSources> globalSources {};
    std::array<double, kNumLfos> freeLfoPhase {};
    std::array<const WavetableData*, kNumOscs> tablePtrs {};
    std::array<const SampleData*, kNumOscs> samplePtrs {};

    // performance state
    float modWheel = 0.0f, pitchBendNorm = 0.0f, aftertouch = 0.0f, expression = 1.0f;
    bool sustainDown = false;
    std::array<bool, 128> sustainedNotes {};
    std::array<int, 128> noteStack {}; int noteStackSize = 0;
    std::array<float, 16> channelBend {}, channelSlide {}, channelPressure {};
    float lastNote = -1.0f;
    float releaseVelocity = 0.5f;
    double wanderPhase = 0.0;
    float wanderA = 0.0f, wanderB = 0.0f;
    juce::uint32 wanderRng = 12345u;
    bool alternate = false;
    juce::uint32 seedCounter = 1;
    float masterGainPrev = 0.5f;

    juce::MidiBuffer arpOut;
    juce::AudioBuffer<float> work;
    Voice* newestVoice = nullptr;
    HostInfo hostInfo;
    double ppqAtControlBlock = 0.0;
};

} // namespace tessera
