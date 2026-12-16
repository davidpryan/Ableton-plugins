// Hum to MIDI - the complete audio-to-MIDI engine: pitch mode, beatbox mode or both.
#pragma once
#include "Beatbox.h"
#include "NoteTracker.h"
#include "PitchTracker.h"

namespace hm {

enum class Mode : int { Pitch = 0, Beatbox, Both, NumModes };

inline const char* modeName(int m)
{
    static const char* n[] = { "Pitch", "Beatbox", "Pitch + Beatbox" };
    return (m >= 0 && m < (int) Mode::NumModes) ? n[m] : "?";
}

struct EngineSettings {
    Mode mode = Mode::Pitch;
    int range = PitchTracker::Mid;
    NoteSettings notes;
    float beatSens = 0.6f;
    std::array<int, kNumClasses> beatNotes { 36, 38, 42, 39 };
    float beatNoteMs = 80.f;
};

// What the editor draws: one entry per analysis frame (pitch) or hit (beatbox).
struct VisFrame {
    float midi = -1.f;       // sung pitch after transpose, -1 = unvoiced
    int note = -1;           // output note, -1 = none
    float level = -120.f;    // dB
    int hit = -1;            // beatbox class hit at this frame, -1 = none
};

class HumEngine {
public:
    void prepare(double sampleRate, int maxBlock);
    void reset(EventList& out);
    void setSettings(const EngineSettings& s);
    const EngineSettings& settings() const { return s_; }

    // Mono input block -> MIDI events (sorted by offset). `vis` receives frames for the display.
    void process(const float* mono, int n, EventList& out, std::vector<VisFrame>* vis = nullptr);

    Beatbox& beatbox() { return beat_; }
    const Beatbox& beatbox() const { return beat_; }

    // Training: while armed, every beatbox hit is stored as an example for that class.
    void armTraining(int cls) { armed_ = cls; }
    int armedClass() const { return armed_; }

    double frameSeconds() const { return pitch_.frameSeconds(); }

private:
    EngineSettings s_;
    PitchTracker pitch_;
    NoteTracker notes_;
    Beatbox beat_;
    double sr_ = 44100.0;
    std::vector<PitchTracker::Frame> frames_;
    std::vector<Beatbox::Hit> hits_;
    struct Pending { int note; int channel; int remaining; };
    std::vector<Pending> pendingOffs_;
    struct PendingHit { Beatbox::Hit hit; int onset = 0, due = 0; bool vetoed = false; };
    std::vector<PendingHit> pendingHits_;
    int armed_ = -1;
    int stableRun_ = 0, hopGuard_ = 0;
    float stableMidi_ = 0.f;
};

// Records the MIDI that the engine produces so it can be dragged into the DAW as a clip.
class MidiCapture {
public:
    struct Rec { double beat; uint8_t status, d1, d2; };

    void clear() { recs_.clear(); open_.fill(false); }
    // `beat` is the position of the event in quarter notes (host timeline or free-running clock).
    void add(const Event& e, double beat);
    // Closes any held notes at `beat` (called when recording stops).
    void closeAll(double beat);
    bool empty() const { return recs_.empty(); }
    int noteCount() const;
    const std::vector<Rec>& records() const { return recs_; }
    void setRecords(std::vector<Rec> r) { recs_ = std::move(r); }

    // Standard MIDI file (format 0, 960 ppq). When `alignToBar` the clip starts on the bar line
    // before the first note (keeps the take in time with the song when dropped on a bar).
    std::vector<uint8_t> toMidiFile(double bpm, bool alignToBar, int beatsPerBar = 4) const;

private:
    std::vector<Rec> recs_;
    std::array<bool, 16 * 128> open_ {};
    static constexpr size_t kMaxRecs = 200000;
};

} // namespace hm
