// Chord Engine - playback engine (JUCE-free). Turns incoming MIDI notes (or the host transport) into chords,
// strums, arpeggios and chord grooves. Everything here is real-time safe after prepare().
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>
#include "Theory.h"
#include "Harmony.h"

namespace ce {

constexpr int kSteps = 16;

enum Source { SrcManual = 0, SrcScale, SrcProgression, kNumSources };
enum Style { StyleBlock = 0, StyleStrum, StyleArp, StyleGroove, kNumStyles };
enum ArpPattern { ApUp = 0, ApDown, ApUpDown, ApDownUp, ApUpDownIncl, ApConverge, ApDiverge, ApRandom, ApWalk, ApChord,
                  ApThumbUp, ApPinkyUp, ApCascade, kNumArpPatterns };
const char* sourceName(int);
const char* styleName(int);
const char* arpPatternName(int);
const char* rateName(int);       // 0..3 : 1/4 1/8 1/16 1/32
const char* feelName(int);       // 0 straight, 1 triplet, 2 dotted
const char* strumDirName(int);   // 0 up, 1 down, 2 alternate, 3 random
double stepBeatsFor(int rate, int feel);

// A chord stored in the manual map: note offsets relative to the trigger key.
struct MapChord { int n = 0; std::array<int8_t, kMaxChordNotes> off {}; };
struct ChordMap {
    std::array<MapChord, 128> c {};
    bool wrap = true;     // keys without their own entry reuse the entry of the same note name in the octave starting at wrapBase
    int wrapBase = 48;
};

struct Settings {
    int source = SrcScale, style = StyleBlock;
    // key / scale / chord kind (Scale + Progression sources)
    int keyRoot = 0, scale = 0, chordKind = 0, chordOct = 2;
    // voicing
    int inversion = 0, spread = 0, octave = 0, bass = 0; bool voiceLead = true;
    int voiceMode = 0;                 // VoiceMode: 0 off, 1 gospel, 2 future bass
    // dynamics
    bool fixedVel = false; int velFixed = 100; float humVel = 0.f, humTime = 0.f;
    // strum
    float strumMs = 60.f; int strumDir = 0; float strumCurve = 0.f;
    // triggering
    int trigLow = 36, trigHigh = 96; bool passThru = false, scaleLock = false;
    bool hold = false;
    bool ksOn = false; int ksBase = 24;
    // arp
    int arpPattern = ApUp, arpRate = 2, arpFeel = 0, arpOctaves = 1, arpLen = 16;
    float arpGate = 0.6f, arpSwing = 0.f, arpHum = 0.f; bool arpRetrig = true;
    std::array<bool, kSteps> aOn {}; std::array<int, kSteps> aOct {}, aIdx {};
    std::array<float, kSteps> aVel {}, aGate {};
    // groove
    int gvRate = 2, gvFeel = 0, gvLen = 16; float gvGate = 0.9f, gvSwing = 0.f;
    std::array<bool, kSteps> gOn {}; std::array<float, kSteps> gVel {}; std::array<int, kSteps> gLen {};
    // progression
    int progMode = 0;                  // 0 follows the transport, 1 slots are played from keys
    int progLen = 4; bool audition = false;
    std::array<ProgSlot, kMaxProgSlots> prog {};
    uint32_t seed = 1;

    Settings() {
        aOn.fill(true); aOct.fill(0); aIdx.fill(0); aVel.fill(1.f); aGate.fill(1.f);
        gOn.fill(false); gVel.fill(1.f); gLen.fill(1);
        gOn[0] = gOn[4] = gOn[8] = gOn[12] = true;
        const int types[4] = { 0, 7, 1, 8 };      // I V vi IV style default (C G Am F)
        const int offs[4] = { 0, 7, 9, 5 };
        const int tp[4] = { 0, 0, 1, 0 };
        (void) types;
        for (int i = 0; i < kMaxProgSlots; ++i) { prog[(size_t) i].rootOffset = offs[i % 4]; prog[(size_t) i].type = tp[i % 4]; prog[(size_t) i].beats = 4; }
    }
};

struct InEvent  { int sample; int note; int vel; bool on; };
struct OutEvent { int sample; int note; int vel; bool on; };
struct Transport { bool playing = false; bool hasPpq = false; double ppq = 0.0; double bpm = 120.0; };

// Resolved chord for a trigger: used by the engine and by the UI for display.
struct ResolvedChord {
    std::vector<int> iv;        // intervals relative to rootNote (unvoiced)
    std::vector<int> notes;     // voiced notes (filled by previewChord)
    int rootNote = 60, rootPc = 0, type = -1, extraInv = 0; bool valid = false;
};

class Engine {
public:
    Engine();
    void prepare(double sampleRate);
    void reset();
    void setSettings(const Settings&);
    void setMap(const ChordMap&);
    const Settings& settings() const { return s_; }
    void process(const InEvent* in, int numIn, const Transport&, int numSamples, std::vector<OutEvent>& out);
    void releaseAll(std::vector<OutEvent>& out, int sample);
    void panic(std::vector<OutEvent>& out, int sample);       // all notes off + forget held keys / latched chords

    // chord the given trigger key would produce with the current settings (no state change)
    ResolvedChord previewChord(int key) const;
    // voiced notes (bass included) of progression slots [0, progLen), chained through voice leading like playback does
    std::vector<std::vector<int>> voicedProgression() const;

    // ---- information for the UI (written by the audio thread) ----
    std::atomic<uint64_t> soundingMask[2] { {0}, {0} };
    std::atomic<uint64_t> inputMask[2] { {0}, {0} };
    std::atomic<int> activeSlot { -1 };
    std::atomic<int> keyswitchStyle { -1 }, keyswitchRhythm { -1 };
    std::atomic<float> hist[12];
    std::atomic<int> uiArpStep { -1 }, uiGrooveStep { -1 };
    std::atomic<int> uiChordRoot { -1 }, uiChordType { -1 };

private:
    struct Trig { int id = 0; int key = -1; int vel = 100; bool physical = true; bool blockNotes = false; int n = 0; std::array<int, 24> notes {}; };
    struct Pend { int64_t t; int note, vel, trig; bool on; };
    struct Item { double pos; int kind; int a; };   // kind 0 slot start, 1 input, 2 grid step

    ResolvedChord resolveKey(int key) const;
    ResolvedChord resolveManual(int key) const;
    ResolvedChord resolveScale(int key) const;
    ResolvedChord resolveSlot(int slot) const;
    std::vector<int> voiceFor(const ResolvedChord&, const std::vector<int>* prev, int* nBassOut = nullptr) const;
    Trig makeTrig(const ResolvedChord&, int key, int vel, bool physical);
    void startTrig(Trig&, int64_t at);
    void releaseTrig(const Trig&, int64_t at);
    void schedule(int64_t t, int note, int vel, int trig, bool on);
    void emitDue(int64_t blockEnd, std::vector<OutEvent>& out);
    void handleInput(const InEvent&, int64_t at);
    void arpStep(const Trig&, int64_t at, double stepSamples);
    void grooveStep(const Trig&, int64_t at, long long stepIndex, double stepSamples);
    void strumOffsets(int n, std::array<int64_t, 24>& offs);
    void slotStart(int slot, int64_t at);
    void clearVirtual(int64_t at);
    int  keyToSlot(int key) const;
    const Trig* topTrig() const;
    float rnd();
    float jitter(float amount);
    void updateMasks();
    int baseVel(const Trig&) const;

    Settings s_;
    ChordMap map_;
    double sr_ = 44100.0;
    int64_t now_ = 0;
    std::vector<Pend> pend_;
    std::array<int, 128> sounding_ {}, stale_ {}, passOut_ {};
    std::vector<Trig> trigs_;
    int nextId_ = 1;
    int physicalHeld_ = 0;
    std::array<bool, 128> heldIn_ {};
    std::vector<int> prevVoiced_;
    // grid state
    bool wasPlaying_ = false; double internalPpq_ = 0.0, expectedPpq_ = -1.0, audOrigin_ = 0.0;
    bool audWas_ = false;
    int arpCounter_ = 0, walkPos_ = 0; uint32_t rng_ = 1;
    int strumToggle_ = 0;
    int virtId_ = -1;                  // trig id of the progression's virtual trigger
    int lastSlot_ = -1;
    double curBpm_ = 120.0;
    std::array<float, 12> histLocal_ {};
    std::vector<Item> items_;
    std::vector<long long> gridIdx_;
    double lastBoundary_ = -1e18; long long lastStepN_ = INT64_MIN; double lastStepBeats_ = 0;
    int prevStyle_ = -1, prevSource_ = -1, prevProgMode_ = -1; bool prevHold_ = false;
};

// Offline render of the progression through the current style to a Standard MIDI File (type 0).
std::vector<uint8_t> exportMidiFile(const Settings&, const ChordMap&, int bars, double bpm, const char* trackName = "Chord Engine");
// Same, but returns note events (tick, note, vel, on) for tests.
struct NoteTick { long tick; int note, vel; bool on; };
std::vector<NoteTick> renderProgression(const Settings&, const ChordMap&, int bars, double bpm);

} // namespace ce
