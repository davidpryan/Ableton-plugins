// Hum to MIDI - turns pitch frames into notes: scale lock, stability, syllable retrigger,
// pitch bend, level-to-CC and chord mode.
#pragma once
#include "Common.h"
#include "PitchTracker.h"

namespace hm {

enum class ChordType : int { Off = 0, Octave, Power, Triad, Seventh, NumChords };

inline const char* chordName(int c)
{
    static const char* n[] = { "Single notes", "Octaves", "Power chord", "Triad", "Seventh" };
    return (c >= 0 && c < (int) ChordType::NumChords) ? n[c] : "?";
}

struct NoteSettings {
    int key = 0;                    // 0 = C
    Scale scale = Scale::Chromatic;
    int transpose = 0;              // semitones, applied before scale lock (octave shift folded in)
    float stability = 0.5f;         // 0..1: how far past the boundary the voice must go to change note
    float minNoteMs = 45.f;         // voice must hold a pitch this long before a note starts or changes
    float releaseMs = 60.f;         // silence this long ends the note
    bool retrigger = true;          // new syllable (level jump) restarts the note
    float velSens = 0.7f;           // 0 = fixed velocity 100, 1 = fully level driven
    bool bend = false;
    int bendRange = 2;              // semitones, must match the receiving synth
    bool cc = false;
    int ccNumber = 11;
    ChordType chord = ChordType::Off;
    int channel = 1;
    float gateDb = -48.f;
};

class NoteTracker {
public:
    void prepare(double frameSeconds);
    void setSettings(const NoteSettings& s);
    // Handles one analysis frame; appends MIDI events with the frame's sample offset.
    void processFrame(const PitchTracker::Frame& f, EventList& out);
    // Ends any sounding note (e.g. on reset or mode change).
    void releaseAll(int offset, EventList& out);

    int currentNote() const { return note_; }        // root note being output, -1 if none
    bool isActive() const { return note_ >= 0; }
    float lastTarget() const { return lastTarget_; } // transposed pitch the singer is aiming at

private:
    void startNote(int note, int vel, int offset, EventList& out);
    void stopNote(int offset, EventList& out);
    int velocityFor(float db) const;
    void chordNotes(int root, std::vector<int>& notes) const;

    NoteSettings s_;
    double frameSec_ = 0.005;
    int note_ = -1, velocity_ = 100;
    std::vector<int> sounding_;
    int voicedRun_ = 0, unvoicedRun_ = 0, changeRun_ = 0, pendingNote_ = -1;
    float onsetPeakDb_ = -120.f, dipDb_ = 0.f, noteLevelDb_ = -120.f;
    int sinceDip_ = 1000;
    int lastBend_ = 8192, lastCc_ = -1;
    float ccSmooth_ = 0.f, lastTarget_ = 0.f;
};

} // namespace hm
