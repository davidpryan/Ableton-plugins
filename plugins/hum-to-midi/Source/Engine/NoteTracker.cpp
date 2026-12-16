#include "NoteTracker.h"

namespace hm {

void NoteTracker::prepare(double frameSeconds)
{
    frameSec_ = frameSeconds > 0 ? frameSeconds : 0.005;
    note_ = -1;
    sounding_.clear();
    voicedRun_ = unvoicedRun_ = changeRun_ = 0;
    pendingNote_ = -1;
    lastBend_ = 8192;
    lastCc_ = -1;
    ccSmooth_ = 0.f;
}

void NoteTracker::setSettings(const NoteSettings& s)
{
    s_ = s;
    s_.channel = std::clamp(s_.channel, 1, 16);
    s_.bendRange = std::clamp(s_.bendRange, 1, 48);
    s_.ccNumber = std::clamp(s_.ccNumber, 0, 119);
}

int NoteTracker::velocityFor(float db) const
{
    // -50 dBFS..-6 dBFS of voice maps to velocity 20..127.
    const float t = std::clamp((db - std::max(s_.gateDb, -60.f)) / (-6.f - std::max(s_.gateDb, -60.f)), 0.f, 1.f);
    const float lv = 20.f + t * 107.f;
    const float v = 100.f + (lv - 100.f) * std::clamp(s_.velSens, 0.f, 1.f);
    return std::clamp((int) std::lround(v), 1, 127);
}

void NoteTracker::chordNotes(int root, std::vector<int>& notes) const
{
    notes.clear();
    notes.push_back(root);
    switch (s_.chord) {
        case ChordType::Octave: notes.push_back(root + 12); break;
        case ChordType::Power:  notes.push_back(root + 7); notes.push_back(root + 12); break;
        case ChordType::Triad:
        case ChordType::Seventh: {
            const bool chromatic = s_.scale == Scale::Chromatic || !inScale(root, s_.key, s_.scale);
            if (chromatic) {
                notes.push_back(root + 4); notes.push_back(root + 7);
                if (s_.chord == ChordType::Seventh) notes.push_back(root + 10);
            } else {
                notes.push_back(scaleStep(root, 2, s_.key, s_.scale));
                notes.push_back(scaleStep(root, 4, s_.key, s_.scale));
                if (s_.chord == ChordType::Seventh) notes.push_back(scaleStep(root, 6, s_.key, s_.scale));
            }
            break;
        }
        default: break;
    }
    notes.erase(std::remove_if(notes.begin(), notes.end(), [](int n) { return n < 0 || n > 127; }), notes.end());
}

void NoteTracker::startNote(int note, int vel, int offset, EventList& out)
{
    note = std::clamp(note, 0, 127);
    if (s_.bend) {
        // Centre the bend before the note so the synth starts in tune.
        out.push_back({ Event::PitchBend, offset, s_.channel, 0, 8192 });
        lastBend_ = 8192;
    }
    chordNotes(note, sounding_);
    for (int n : sounding_) out.push_back({ Event::NoteOn, offset, s_.channel, n, vel });
    note_ = note;
    velocity_ = vel;
}

void NoteTracker::stopNote(int offset, EventList& out)
{
    for (int n : sounding_) out.push_back({ Event::NoteOff, offset, s_.channel, n, 0 });
    sounding_.clear();
    note_ = -1;
    changeRun_ = 0;
    pendingNote_ = -1;
}

void NoteTracker::releaseAll(int offset, EventList& out)
{
    if (note_ >= 0) stopNote(offset, out);
    if (s_.bend && lastBend_ != 8192) { out.push_back({ Event::PitchBend, offset, s_.channel, 0, 8192 }); lastBend_ = 8192; }
    if (s_.cc && lastCc_ > 0) { out.push_back({ Event::CC, offset, s_.channel, s_.ccNumber, 0 }); lastCc_ = 0; }
    voicedRun_ = 0;
}

void NoteTracker::processFrame(const PitchTracker::Frame& f, EventList& out)
{
    const int minFrames = std::max(1, (int) std::lround(s_.minNoteMs * 0.001 / frameSec_));
    const int relFrames = std::max(1, (int) std::lround(s_.releaseMs * 0.001 / frameSec_));
    const bool voiced = f.voiced && f.rmsDb >= s_.gateDb;

    // Level-to-CC follows the voice whether or not the pitch is stable.
    if (s_.cc) {
        const float t = f.rmsDb < s_.gateDb ? 0.f
                       : std::clamp((f.rmsDb - s_.gateDb) / (-6.f - s_.gateDb), 0.f, 1.f);
        ccSmooth_ += (t - ccSmooth_) * 0.35f;
        const int v = std::clamp((int) std::lround(ccSmooth_ * 127.f), 0, 127);
        if (lastCc_ < 0 || std::abs(v - lastCc_) >= 2 || (v == 0 && lastCc_ != 0)) {
            out.push_back({ Event::CC, f.offset, s_.channel, s_.ccNumber, v });
            lastCc_ = v;
        }
    }

    if (!voiced) {
        voicedRun_ = 0;
        if (note_ >= 0 && s_.retrigger && f.rmsDb < dipDb_) { dipDb_ = std::max(f.rmsDb, -100.f); sinceDip_ = 0; }
        if (note_ >= 0 && ++unvoicedRun_ >= relFrames) stopNote(f.offset, out);
        return;
    }
    unvoicedRun_ = 0;

    const float target = f.midi + (float) s_.transpose;
    lastTarget_ = target;
    const int cand = quantizeToScale(target, s_.key, s_.scale);

    if (note_ < 0) {
        if (voicedRun_ == 0) onsetPeakDb_ = f.rmsDb;
        onsetPeakDb_ = std::max(onsetPeakDb_, f.rmsDb);
        // Require the pitch to settle on one note before starting.
        if (cand != pendingNote_) { pendingNote_ = cand; voicedRun_ = 1; }
        else ++voicedRun_;
        if (voicedRun_ >= minFrames) {
            startNote(cand, velocityFor(onsetPeakDb_), f.offset, out);
            noteLevelDb_ = f.rmsDb;
            dipDb_ = f.rmsDb;
            sinceDip_ = 1000;
            pendingNote_ = -1;
            changeRun_ = 0;
        }
        return;
    }

    // Syllable retrigger: a fresh attack after a dip of 10 dB or more restarts the same note.
    if (s_.retrigger) {
        if (f.rmsDb < dipDb_) { dipDb_ = f.rmsDb; sinceDip_ = 0; }
        else ++sinceDip_;
        noteLevelDb_ = std::max(noteLevelDb_ - 0.15f, f.rmsDb);   // slow-decaying peak
        if (noteLevelDb_ - dipDb_ >= 10.f && f.rmsDb - dipDb_ >= 10.f && sinceDip_ <= (int) std::lround(0.12 / frameSec_)) {
            const int root = note_;
            stopNote(f.offset, out);
            startNote(cand != root ? cand : root, velocityFor(f.rmsDb), f.offset, out);
            dipDb_ = f.rmsDb;
            noteLevelDb_ = f.rmsDb;
            sinceDip_ = 1000;
            return;
        }
        if (sinceDip_ > (int) std::lround(0.12 / frameSec_)) dipDb_ = f.rmsDb;
    }

    // Note change with hysteresis: the target must sit clearly closer to the new note.
    if (cand != note_) {
        const float hyst = 0.08f + 0.5f * std::clamp(s_.stability, 0.f, 1.f);
        const bool clearly = std::abs(target - (float) cand) + hyst < std::abs(target - (float) note_);
        if (clearly) {
            if (cand != pendingNote_) { pendingNote_ = cand; changeRun_ = 1; }
            else ++changeRun_;
            if (changeRun_ >= minFrames) {
                const int vel = velocity_;
                stopNote(f.offset, out);
                startNote(cand, vel, f.offset, out);
                return;
            }
        } else {
            changeRun_ = 0;
            pendingNote_ = -1;
        }
    } else {
        changeRun_ = 0;
        pendingNote_ = -1;
    }

    if (s_.bend) {
        const float dev = std::clamp(target - (float) note_, (float) -s_.bendRange, (float) s_.bendRange);
        const int b = std::clamp((int) std::lround(8192.0f + dev / (float) s_.bendRange * 8191.0f), 0, 16383);
        if (std::abs(b - lastBend_) >= 24) {
            out.push_back({ Event::PitchBend, f.offset, s_.channel, 0, b });
            lastBend_ = b;
        }
    }
}

} // namespace hm
