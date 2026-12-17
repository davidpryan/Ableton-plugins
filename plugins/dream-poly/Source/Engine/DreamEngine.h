// Dream Poly - JUCE-free synth engine: Juno-style DCO voices, 24 dB ZDF ladder filter,
// ADSR envelopes, global LFO, voice allocator (poly / unison / mono), arpeggiator and BBD-style chorus.
// Version 1.1 adds four classic voice models (Jupiter, Prophet, OB and CS style), each a two-oscillator
// voice with its own modulation path and filter, selected by Settings::voiceModel.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace dream {

constexpr int kMaxVoices = 8;
constexpr int kNumArpRates = 6;
constexpr double kPi = 3.14159265358979323846;

enum class PlayMode { Poly = 0, Unison, Mono };
enum class LfoWave { Triangle = 0, Sine, Square, SampleHold, RampDown };
enum class ChorusMode { Off = 0, I, II, IandII };
enum class HpfMode { Boost = 0, Flat, Mid, High };
enum class OscModel { DCO = 0, VCO, Sync, DigitalFM };
enum class FilterModel { Ladder24 = 0, Diode18, OTA12, SVF, MS20 };
enum class ArpMode { Up = 0, Down, UpDown, Random, AsPlayed, Chord };
// Dream is the original 1.0 voice (osc model + filter model). The others replace both with a fixed architecture:
//  Jupiter: VCO1 + VCO2 with cross-mod (VCO2 -> VCO1 FM), IR3109-style OTA filter with a 12 to 24 dB slope.
//  Prophet: Osc A + Osc B with Poly-Mod (Osc B and filter env -> Osc A freq / PW / filter), CEM-style 24 dB ladder.
//  OB:      two VCOs with cross-mod into a 12 dB SEM-style state-variable filter with an LP-notch-BP-HP mode.
//  CS:      two oscillators with a ring modulator into a series resonant HPF + LPF, touch (velocity/aftertouch) brilliance.
enum class VoiceModel { Dream = 0, Jupiter, Prophet, OB, CS };
enum class Osc2Wave { Saw = 0, Pulse, Triangle, Sine, Noise };

// Arp step lengths in beats (quarter notes): 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32
inline double arpStepBeats (int rateIndex)
{
    static const double v[kNumArpRates] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    return v[rateIndex < 0 ? 0 : (rateIndex >= kNumArpRates ? kNumArpRates - 1 : rateIndex)];
}

// Every control of the engine as plain values; the plug-in fills this from its parameters.
struct Settings
{
    // voices
    int mode = 0;               // PlayMode
    int voices = 6;             // 1..8
    float unisonDetune = 12.f;  // cents spread across the stack
    float stereoSpread = 0.6f;  // 0..1
    float glide = 0.f;          // seconds
    bool monoLegato = true;
    float bendRange = 2.f;      // semitones
    float drift = 0.3f;         // analog instability 0..1
    // DCO
    int range = 1;              // 0 = 16', 1 = 8', 2 = 4'
    float saw = 0.8f, pulse = 0.f, sub = 0.3f, noise = 0.f;
    float pulseWidth = 0.5f;    // 0.05..0.95
    float pwmDepth = 0.f;       // LFO -> pulse width
    float tuneCents = 0.f;
    int oscModel = 0;           // OscModel
    float oscShape = 0.f;       // model-specific 0..1 (DCO: 2nd saw, VCO: triangle, Sync: ratio, FM: index)
    // LFO
    float lfoRate = 4.f;        // Hz
    float lfoDelay = 0.f;       // seconds fade-in
    int lfoWave = 0;
    float lfoPitch = 0.f;       // semitones
    float lfoFilter = 0.f;      // octaves
    float lfoAmp = 0.f;         // tremolo 0..1
    // HPF
    int hpf = 1;
    // VCF
    float cutoff = 4000.f, resonance = 0.2f, filterEnv = 0.3f; // env in -1..1 (x 5 octaves)
    float keyTrack = 0.5f, velFilter = 0.3f, drive = 0.2f;
    int filterModel = 0;        // FilterModel
    float filterMorph = 0.f;    // SVF: LP -> BP -> HP
    int oversample = 1;         // 0 = 1x, 1 = 2x, 2 = 4x
    // MPE
    bool mpe = false;
    float mpeBendRange = 48.f;  // semitones for per-note bend
    float mpePressure = 1.f;    // octaves of cutoff at full pressure
    float mpeSlide = 1.5f;      // octaves of cutoff across the slide (CC74) range
    float fA = 0.01f, fD = 0.4f, fS = 0.4f, fR = 0.3f;
    // VCA
    bool gateMode = false;
    float aA = 0.01f, aD = 0.4f, aS = 0.8f, aR = 0.3f;
    float velAmp = 0.5f;
    // chorus
    int chorus = 1;
    float chorusMix = 0.5f;
    // arpeggiator
    bool arpOn = false, arpHold = false;
    int arpMode = 0, arpRate = 3, arpOctaves = 1;
    float arpGate = 0.6f, arpSwing = 0.f;
    // master
    float volume = 0.7f; // linear
    // classic voice models (1.1). All ignored when voiceModel == Dream.
    int voiceModel = 0;         // VoiceModel
    int osc2Wave = 0;           // Osc2Wave
    float osc2Level = 0.6f;     // 0..1
    float osc2Semi = 0.f;       // -24..24 semitones
    float osc2Fine = 7.f;       // -50..50 cents
    bool osc1Sync = false;      // osc 1 hard-synced to osc 2
    float xmod = 0.f;           // Jupiter/OB: cross-mod depth, Prophet: Poly-Mod from Osc B, CS: ring mod blend
    float modEnv = 0.f;         // -1..1 filter env -> osc 1 pitch (+-2 oct); Prophet: Poly-Mod filter env amount
    float modelChar = 0.5f;     // Jupiter: slope 12..24 dB, Prophet: PM dest Freq->PW->Filter, OB: LP->notch->BP->HP, CS: HPF cutoff
    float touch = 0.5f;         // aftertouch (and CS velocity) brilliance
    float vintage = 0.3f;       // per-voice-card component spread (cutoff, envelope, tuning, level)
};

class Engine
{
public:
    Engine();
    void prepare (double sampleRate);
    void reset();

    void setSettings (const Settings& s) { st = s; }
    // host transport (beats). If !haveHost the arp runs on bpm alone.
    void setTransport (double bpm, double ppq, bool playing, bool haveHost);

    void noteOn (int note, float velocity01, int channel = 0);
    void noteOff (int note);
    // MPE per-channel expression (channel index 0..15; channel 0 is the master channel)
    void setNoteBend (int channel, float v);      // -1..1
    void setNotePressure (int channel, float v);  // 0..1
    void setNoteSlide (int channel, float v);     // 0..1
    static constexpr int kLatencySamples = 12;    // fixed so the host sees a constant latency
    void allNotesOff();
    void pitchBend (float v);   // -1..1
    void modWheel (float v);    // 0..1
    void sustainPedal (bool down);
    void aftertouch (float v);                    // channel pressure 0..1 (non-MPE)
    void polyPressure (int note, float v);        // polyphonic aftertouch 0..1

    // Renders n samples, ADDING nothing: writes to out buffers (overwrites).
    void render (float* left, float* right, int n);

    int activeVoices() const;
    float lastPeak() const { return peak; }

    // exposed for tests / UI
    struct HeldNote { int note; float vel; };

private:
    // ---------------------------------------------------------------------------------------------
    struct Env
    {
        enum Stage { Idle, Attack, Decay, Sustain, Release } stage = Idle;
        float v = 0.f;
        void gateOn() { stage = Attack; }
        void gateOff() { if (stage != Idle) stage = Release; }
        void kill() { stage = Idle; v = 0.f; }
    };

    struct Filt
    {
        float s[4] = { 0, 0, 0, 0 };
        float ic1 = 0.f, ic2 = 0.f, hpState = 0.f, h1 = 0.f, h2 = 0.f;
        void reset() { s[0] = s[1] = s[2] = s[3] = ic1 = ic2 = hpState = h1 = h2 = 0.f; }
        float process (float x, float g, float res, float drive, int model, float morph);
        // classic voice-model filters; gHp is the CS series high-pass coefficient
        float processClassic (float x, float g, float res, float drive, int voiceModel, float character, float gHp);
    };

    // half-band FIR decimator (2x -> 1x), 33 taps
    struct HalfBand
    {
        float buf[64] = {};
        int pos = 0; bool phase = false;
        void reset() { for (auto& v : buf) v = 0.f; pos = 0; phase = false; }
        bool push (float x, float& out);
    };

    struct Voice
    {
        bool active = false, gate = false, sustained = false;
        int note = 60;
        float vel = 0.8f;
        uint64_t age = 0;
        double phase = 0.0;
        bool subState = true;
        float curSemis = 60.f;     // glided pitch in semitones
        float driftOffset = 0.f;   // static + slow random, cents
        float driftTarget = 0.f, driftNow = 0.f;
        float detuneCents = 0.f;   // unison
        float pan = 0.f;           // -1..1
        float lfoFade = 0.f;
        float lfoFadeInc = 0.f;
        Env fEnv, aEnv;
        Filt filt;
        double phase2 = 0.0;      // second oscillator (DCO osc2, sync slave, FM modulator)
        int channel = 0;
        float hpState = 0.f;
        float pwSmooth = 0.5f;
        // classic voice models
        double phaseB = 0.0;      // oscillator 2 / Osc B
        float polyPress = 0.f;    // polyphonic aftertouch
        float cardCut = 0.f, cardEnv = 0.f, cardDet = 0.f, cardDet2 = 0.f, cardGain = 0.f; // voice card spread -1..1
    };

    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1[2] = { 0, 0 }, z2[2] = { 0, 0 };
        void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
        void setHighPass (double sr, double fc, double q);
        void setLowShelf (double sr, double fc, double gainDb);
        void setIdentity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
        float process (int ch, float x)
        {
            float y = b0 * x + z1[ch];
            z1[ch] = b1 * x - a1 * y + z2[ch];
            z2[ch] = b2 * x - a2 * y;
            return y;
        }
    };

    struct Chorus
    {
        std::vector<float> buf;
        int mask = 0, w = 0;
        double ph1 = 0, ph2 = 0;
        float lpL[2] = { 0, 0 }, lpR[2] = { 0, 0 };
        float rate1 = 0.513f, depth1 = 0.f, rate2 = 0.863f, depth2 = 0.f, fast = 0.f, mixSm = 0.f;
        void prepare (double sr);
        void clear();
    } chorus;

    // note helpers
    int pendingChannel = 0;
    float chBend[16] = {}, chPress[16] = {}, chSlide[16] = {};
    void startVoice (Voice& v, int note, float vel, bool retrigger, float detune, float pan, bool glideFromLast);
    Voice* allocate (int note);
    void releaseVoice (Voice& v);
    void arpNoteOn (int note, float vel);
    void arpNoteOff (int note);
    void userNoteOn (int note, float vel);
    void userNoteOff (int note);
    void synthNoteOn (int note, float vel);
    void synthNoteOffRaw (int note);
    void monoRetarget (bool retrigger);
    void clearArpSounding();

    // arp
    void arpTick (double beatNow);
    void rebuildArpSequence();
    void arpStart (double beatNow);
    void arpStop();

    // dsp
    static float polyBlep (double t, double dt);
    static float envCoef (float seconds, double sr);
    void updateEnv (Env& e, float a, float d, float s, float r, bool gateOverride = false);
    void renderClassicVoice (Voice& v, size_t vi, int pos, int sub, int os, double srO, float nyqO, float* vl, float* vr,
                             float cFA, float cFD, float cFR, float cAA, float cAD, float cAR, float aSus, float res);
    float lfoStep (double dt);
    void processChorus (float& l, float& r);
    void updateHpf();
    uint32_t rnd() { rngState = rngState * 1664525u + 1013904223u; return rngState; }
    float rndBi() { return (float) (rnd() >> 8) / 8388608.f - 1.f; } // -1..1

    Settings st;
    double sr = 44100.0;
    std::array<Voice, kMaxVoices> voice;
    uint64_t ageCounter = 0;
    uint32_t rngState = 12345u;

    // performance state
    float bend = 0.f, wheel = 0.f, chanPress = 0.f;
    float lfoPhase = 0.f, lfoValue = 0.f, shValue = 0.f;
    bool sustainDown = false;
    float lastNoteSemis = 60.f;
    std::vector<HeldNote> monoStack;      // mono / unison note stack (sounding notes, in press order)
    std::vector<int> pedalHeld;           // notes released while pedal down

    // smoothed controls
    float cutoffSm = 4000.f, resSm = 0.2f, volSm = 0.7f;
    float noiseState = 0.f;

    // HPF
    Biquad hpfL;
    int hpfCurrent = -1;

    // arp state
    std::vector<HeldNote> keysDown;       // physical keys (press order)
    std::vector<HeldNote> arpHeld;        // keys the arp plays (keysDown, or latched when Hold is on)
    bool lastArpOn = false, lastArpHold = false;
    std::vector<HeldNote> arpSeq;
    std::vector<int> arpSounding;
    bool arpRunning = false;
    bool arpLatched = false;              // hold: notes kept after release
    int arpIndex = 0, arpDir = 1;
    long arpStepCount = 0;
    double nextTrigBeat = 0.0, gateOffBeat = -1.0;
    bool arpGateOpen = false;
    int arpLastMode = -1, arpLastOct = -1;

    // transport
    double bpm = 120.0, beatPos = 0.0;
    bool hostPlaying = false, hostPresent = false;
    bool prevPlaying = false;
    double lastHostPpq = 0.0;

    // oversampling + latency alignment
    HalfBand hbA[2], hbB[2];
    float delayBuf[2][32] = {};
    int delayPos = 0, lastOs = -1;
    float peak = 0.f;
    int ctrlCounter = 0;
    float gCache[kMaxVoices] = {}, cutoffHzCache[kMaxVoices] = {};
};

} // namespace dream
