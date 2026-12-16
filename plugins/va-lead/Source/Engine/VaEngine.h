// VA Lead synth engine: 16 voices x (2 parts x 2 unison oscillators), 2 filters, 4 envelopes, 3 LFOs, 12-slot
// mod matrix, pattern arpeggiator and an effects chain. JUCE-free so it can be unit tested.
#pragma once
#include "Dsp.h"
#include "Fx.h"
#include "Params.h"

namespace va
{
class VaEngine
{
public:
    static constexpr int kMaxVoices = 16;
    static constexpr int kMaxUni = 8;
    static constexpr int kCtl = 16; // control-rate block (samples)

    VaEngine();
    void prepare(double sampleRate, int maxBlock);
    void reset();
    void setParams(const float* all);                      // kNumParams floats
    void setTransport(double bpm, double ppq, bool playing);
    void noteOn(int note, float velocity);                 // velocity 0..1
    void noteOff(int note);
    void allNotesOff();
    void setSustainPedal(bool down);
    void setModWheel(float v) { modWheel = v; }
    void setPitchBend(float v) { bend = v; }                // -1..1
    void setAftertouch(float v) { aftertouch = v; }
    void render(float* L, float* R, int n);                // adds nothing, overwrites

    // read-outs for the UI
    int activeVoices() const;
    float ampEnvLevel() const { return lastAmpEnv; }
    float gainReduction() const { return fx.gainReduction(); }
    int arpStepIndex() const { return arpActive ? arpStepShown : -1; }
    const float* scope() const { return scopeBuf; }
    int scopeWritePos() const { return scopeW; }
    static constexpr int kScopeSize = 1024;
    float outputPeak = 0.f;
    float samplerate() const { return sr; }

private:
    struct Voice
    {
        bool active = false, gate = false, sustained = false;
        int note = 60; float vel = 0.8f; float cur = 60.f, target = 60.f; unsigned long long age = 0;
        Envelope env[kNumEnv];
        float ph[kNumOsc][kMaxUni] = {};
        float uniOff[kNumOsc][kMaxUni] = {};
        float lfoPh[kNumLfo] = {}, lfoVal[kNumLfo] = {}, lfoSh[kNumLfo] = {}, lfoNext[kNumLfo] = {}, lfoAge[kNumLfo] = {};
        float rnd = 0.f, drift = 0.f, driftT = 0.f;
        float envMod[3] = {};
        float ampSmooth = 0.f;
        VoiceFilter filt[kNumFilt];
        Rng rng;
        float modSyncPh = 0.f;
    };

    void startVoice(Voice& v, int note, float vel, bool legato);
    void releaseVoice(Voice& v);
    Voice* allocate();
    void renderVoice(Voice& v, int n, float* L, float* R);
    void handleNoteOn(int note, float vel);
    void handleNoteOff(int note);
    void arpTick(int n);
    void arpBuildSequence();
    void arpStopNote();

    float sr = 44100.f;
    float p[kNumParams] = {};
    Voice voices[kMaxVoices];
    FxChain fx;
    unsigned long long ageCounter = 0;
    bool envReady = false;
    float modWheel = 0.f, bend = 0.f, aftertouch = 0.f; bool sustainDown = false;
    float masterSmooth = 0.7f;
    Rng rng;
    std::vector<int> noteStack;           // mono / legato stack
    float globalLfoPh[kNumLfo] = {};
    double bpm = 120.0, hostPpq = 0.0; bool hostPlaying = false;
    float bufL[kCtl] = {}, bufR[kCtl] = {};
    std::vector<float> mixL, mixR;
    float lastAmpEnv = 0.f;
    float scopeBuf[kScopeSize] = {}; int scopeW = 0;

    // arpeggiator
    struct HeldNote { int note; float vel; };
    std::vector<HeldNote> held;           // physical notes in press order
    std::vector<HeldNote> seq;            // sequence for the current mode
    bool arpActive = false, arpWasOn = false; int arpStepShown = 0;
    double arpBeat = 0.0; long long arpStep = 0; int arpSeqPos = 0; int arpDir = 1;
    int arpPlaying[16]; int arpNumPlaying = 0; double arpOffBeat = -1.0; bool arpHeldRelease = false;
    int arpLastHeldCount = 0;
    bool prevHostPlaying = false;
    // scratch for the arp, reserved up front so arp steps never allocate on the audio thread
    std::vector<HeldNote> arpBase, arpUp, arpToPlay;
    std::vector<int> arpPrevNotes, arpNewNotes;
};
} // namespace va
