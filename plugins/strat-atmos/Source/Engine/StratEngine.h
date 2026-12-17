// Strat Atmos engine: gate -> drive pedal -> pedalboard (fuzz, OD, chorus) -> amp (4x oversampled)
// -> cabinet IR -> tremolo -> chorus -> delay -> shoegaze wall -> reverb. Pure C++ so the tests can
// run it without JUCE.
#pragma once
#include <array>
#include <atomic>
#include <string>
#include <vector>
#include "Amp.h"
#include "Cabinet.h"
#include "Dsp.h"
#include "Effects.h"
#include "Params.h"
#include "Pedalboard.h"
#include "Wall.h"

namespace sa
{
struct EngineParams
{
    float inputDb = 0;
    bool gateOn = false;
    float gateThreshDb = -65;
    int pedalType = PD_Off;
    float pedalDrive = 5, pedalTone = 5, pedalLevelDb = 0;
    AmpSettings amp;
    int cabType = C_1x12Open;
    float cabMic = 0.25f, cabDistance = 0.15f, cabLowCut = 60, cabHighCut = 12000;
    bool tremOn = false;
    float tremRate = 4.5f, tremDepth = 0.5f;
    bool chorusOn = false;
    float chorusRate = 0.6f, chorusDepth = 0.45f, chorusMix = 0.5f;
    bool delayOn = false;
    float delayMs = 380;
    int delaySync = 0;
    float delayFeedback = 0.35f, delayTone = 0.55f, delayMod = 0.2f;
    bool delayPingPong = false;
    float delayMix = 0.25f;
    bool reverbOn = true;
    float reverbDecay = 2.2f, reverbSize = 0.55f, reverbPredelay = 20, reverbTone = 0.5f, reverbMix = 0.18f;
    float outputDb = 0;
    bool tunerMute = false;
    PedalboardSettings board; // 1.1
    WallSettings wall;        // 1.1

    static EngineParams fromValues(const float* v);
};

class StratEngine
{
public:
    StratEngine();

    // audio thread (or before playback)
    void prepare(double sampleRate, int maxBlock);
    void reset();
    void setParams(const EngineParams& p) { params = p; }
    void setTempo(double bpm) { if (bpm > 20 && bpm < 999) tempo = bpm; }
    void process(float* left, float* right, int numSamples);
    int getLatency() const { return os.latency() + PartitionedConvolver::kBlock; }

    // message thread: rebuilds the cabinet IR when the cabinet settings changed.
    // immediate = true swaps without a crossfade (only when audio is not running).
    void updateCabinet(bool immediate = false);
    // message thread: hands over a user IR (mono samples at srcRate)
    void setUserIR(const std::vector<float>& samples, double srcRate, const std::string& name);
    const std::string& getUserIRName() const { return userName; }
    bool hasUserIR() const { return !userRaw.empty(); }
    // message thread: response of the current cabinet, in dB at responseFreqs()
    const std::vector<float>& cabinetResponse() const { return response; }
    static const std::vector<float>& responseFreqs();
    bool cabinetSwapPending() const { return cabState.load() != 0; }

    // meters (any thread)
    float inputPeak() const { return inPeak.load(); }
    float outputPeak() const { return outPeak.load(); }
    float ampDrive() const { return drive.load(); }
    bool gateOpen() const { return gateIsOpen.load(); }
    double sampleRate() const { return fs; }

private:
    struct CabKey
    {
        int type = -1, mic = -1, dist = -1, userVersion = -1;
        double fs = 0;
        bool operator==(const CabKey& o) const { return type == o.type && mic == o.mic && dist == o.dist && userVersion == o.userVersion && fs == o.fs; }
    };
    CabKey currentKey() const;
    std::vector<float> buildIR(const CabKey& k) const;
    void updateControls();

    double fs = 48000;
    double tempo = 120;
    EngineParams params;

    Oversampler4x os;
    Pedal pedal;
    Pedalboard board;
    AmpSim amp;
    PartitionedConvolver conv[2];
    std::atomic<int> activeConv { 0 };
    std::atomic<int> cabState { 0 }; // 0 idle, 1 new IR ready in the inactive convolver, 2 crossfading (audio thread)
    int fadePos = 0, fadeLen = 2048;
    CabKey loadedKey, pendingKey;

    Biquad lowCut, highCut;
    float lowCutHz = -1, highCutHz = -1;
    Tremolo trem;
    Chorus chorus;
    StereoDelay delay;
    ShoegazeWall wall;
    Reverb reverb;

    // gate
    float gateEnv = 0, gateGain = 1, gateAtt = 0, gateRel = 0, gateGainAtt = 0, gateGainRel = 0;
    int gateHold = 0, gateHoldLen = 0;
    bool gateState = true;

    Smoother inGain, outGain, muteGain;
    AmpSettings ampSmoothed;
    bool ampFirst = true;

    // user IR (message thread)
    std::vector<float> userRaw;
    double userRate = 48000;
    int userVersion = 0;
    std::string userName;
    std::vector<float> response;

    std::atomic<float> inPeak { 0 }, outPeak { 0 }, drive { 0 };
    std::atomic<bool> gateIsOpen { true };
    float inPeakHold = 0, outPeakHold = 0, peakDecay = 0.999f;
    int controlCounter = 0;
};
} // namespace sa
