#include "HumEngine.h"

namespace hm {

void HumEngine::prepare(double sampleRate, int maxBlock)
{
    sr_ = sampleRate > 0 ? sampleRate : 44100.0;
    pitch_.prepare(sr_);
    pitch_.setRange(s_.range);
    notes_.prepare(pitch_.frameSeconds());
    notes_.setSettings(s_.notes);
    beat_.prepare(sr_);
    frames_.reserve(64);
    hits_.reserve(16);
    pendingOffs_.reserve(64);
    (void) maxBlock;
}

void HumEngine::reset(EventList& out)
{
    notes_.releaseAll(0, out);
    for (auto& p : pendingOffs_) out.push_back({ Event::NoteOff, 0, p.channel, p.note, 0 });
    pendingOffs_.clear();
    pendingHits_.clear();
    pitch_.reset();
    beat_.reset();
}

void HumEngine::setSettings(const EngineSettings& s)
{
    const bool modeChanged = s.mode != s_.mode;
    s_ = s;
    pitch_.setRange(s_.range);
    pitch_.setGateDb(s_.notes.gateDb);
    notes_.setSettings(s_.notes);
    beat_.setSensitivity(s_.beatSens);
    beat_.setGateDb(s_.notes.gateDb + 3.f);
    beat_.setVelSens(s_.notes.velSens);
    (void) modeChanged;
}

void HumEngine::process(const float* mono, int n, EventList& out, std::vector<VisFrame>* vis)
{
    const size_t firstOut = out.size();

    const bool doPitch = s_.mode != Mode::Beatbox;
    const bool doBeat = s_.mode != Mode::Pitch || armed_ >= 0;

    frames_.clear();
    pitch_.process(mono, n, frames_);
    if (doPitch) {
        for (const auto& f : frames_) notes_.processFrame(f, out);
    } else if (notes_.isActive()) {
        notes_.releaseAll(0, out);
    }

    hits_.clear();
    if (doBeat) beat_.process(mono, n, hits_);

    // In "Both" a hit waits a moment: if the voice turns out to be pitched (a sung note) it is dropped.
    const bool both = s_.mode == Mode::Both && armed_ < 0;
    const int decide = both ? (int) (0.04 * sr_) : 0;
    hopGuard_ = pitch_.hopNative() * 2;
    for (const auto& h : hits_) {
        if (armed_ >= 0 && armed_ < kNumClasses) beat_.addExample(armed_, h.features);
        if (s_.mode == Mode::Pitch && armed_ < 0) continue;
        PendingHit p;
        p.hit = h;
        p.hit.cls = armed_ >= 0 ? armed_ : h.cls;
        p.onset = h.offset;
        p.due = h.offset + decide;
        pendingHits_.push_back(p);
    }
    if (both) {
        // A steady pitch (several voiced frames within half a semitone) means singing, not a drum
        // sound; pitch sweeps such as a lip-kick thump don't count.
        for (const auto& f : frames_) {
            if (f.voiced && stableMidi_ > 0.f && std::abs(f.midi - stableMidi_) < 0.5f) ++stableRun_;
            else stableRun_ = f.voiced ? 1 : 0;
            stableMidi_ = f.voiced ? f.midi : 0.f;
            if (stableRun_ >= 4)
                for (auto& p : pendingHits_)
                    if (f.offset >= p.onset - hopGuard_ && f.offset <= p.due) p.vetoed = true;
        }
        if (notes_.isActive())
            for (auto& p : pendingHits_) p.vetoed = true;
    }

    const int ch = s_.notes.channel;
    for (auto it = pendingHits_.begin(); it != pendingHits_.end();) {
        if (it->due >= n) { ++it; continue; }
        const PendingHit p = *it;
        it = pendingHits_.erase(it);
        if (p.vetoed) continue;
        const int at = std::max(0, p.due);
        const int cls = p.hit.cls;
        const int note = std::clamp(s_.beatNotes[(size_t) cls], 0, 127);
        // retrigger cleanly if the same drum note is still held
        for (auto o = pendingOffs_.begin(); o != pendingOffs_.end();) {
            if (o->note == note && o->channel == ch) {
                out.push_back({ Event::NoteOff, std::clamp(o->remaining, 0, at), o->channel, note, 0, cls });
                o = pendingOffs_.erase(o);
            } else ++o;
        }
        out.push_back({ Event::NoteOn, at, ch, note, p.hit.velocity, cls });
        pendingOffs_.push_back({ note, ch, at + std::max(1, (int) (s_.beatNoteMs * 0.001 * sr_)) });
        if (vis) { VisFrame v; v.hit = cls; vis->push_back(v); }
    }
    for (auto& p : pendingHits_) { p.due -= n; p.onset -= n; }

    // Scheduled beatbox note-offs (positions relative to this block's start)
    for (auto it = pendingOffs_.begin(); it != pendingOffs_.end();) {
        if (it->remaining < n) {
            out.push_back({ Event::NoteOff, std::max(0, it->remaining), it->channel, it->note, 0 });
            it = pendingOffs_.erase(it);
        } else {
            it->remaining -= n;
            ++it;
        }
    }

    if (vis) {
        for (const auto& f : frames_) {
            VisFrame v;
            v.level = f.rmsDb;
            v.midi = (doPitch && f.voiced) ? f.midi + (float) s_.notes.transpose : -1.f;
            v.note = doPitch ? notes_.currentNote() : -1;
            vis->push_back(v);
        }
    }

    // Stable sort by offset; note-offs before note-ons at the same offset.
    std::stable_sort(out.begin() + (long) firstOut, out.end(), [](const Event& a, const Event& b) {
        if (a.offset != b.offset) return a.offset < b.offset;
        return a.type == Event::NoteOff && b.type != Event::NoteOff;
    });
    for (size_t i = firstOut; i < out.size(); ++i) out[i].offset = std::clamp(out[i].offset, 0, std::max(0, n - 1));
}

// ---------------------------------------------------------------- MidiCapture

void MidiCapture::add(const Event& e, double beat)
{
    if (recs_.size() >= kMaxRecs) return;
    const int ch = std::clamp(e.channel, 1, 16) - 1;
    Rec r { beat, 0, 0, 0 };
    switch (e.type) {
        case Event::NoteOn:
            r.status = (uint8_t) (0x90 | ch); r.d1 = (uint8_t) (e.data1 & 127); r.d2 = (uint8_t) std::clamp(e.data2, 1, 127);
            open_[(size_t) (ch * 128 + r.d1)] = true;
            break;
        case Event::NoteOff:
            if (!open_[(size_t) (ch * 128 + (e.data1 & 127))]) return;   // ignore offs for notes we never saw start
            r.status = (uint8_t) (0x80 | ch); r.d1 = (uint8_t) (e.data1 & 127); r.d2 = 0;
            open_[(size_t) (ch * 128 + r.d1)] = false;
            break;
        case Event::PitchBend:
            r.status = (uint8_t) (0xE0 | ch); r.d1 = (uint8_t) (e.data2 & 127); r.d2 = (uint8_t) ((e.data2 >> 7) & 127);
            break;
        case Event::CC:
            r.status = (uint8_t) (0xB0 | ch); r.d1 = (uint8_t) (e.data1 & 127); r.d2 = (uint8_t) (e.data2 & 127);
            break;
    }
    recs_.push_back(r);
}

void MidiCapture::closeAll(double beat)
{
    for (int i = 0; i < 16 * 128; ++i) {
        if (!open_[(size_t) i]) continue;
        recs_.push_back({ beat, (uint8_t) (0x80 | (i / 128)), (uint8_t) (i % 128), 0 });
        open_[(size_t) i] = false;
    }
}

int MidiCapture::noteCount() const
{
    int c = 0;
    for (const auto& r : recs_) if ((r.status & 0xF0) == 0x90) ++c;
    return c;
}

std::vector<uint8_t> MidiCapture::toMidiFile(double bpm, bool alignToBar, int beatsPerBar) const
{
    constexpr int ppq = 960;
    bpm = (bpm > 10 && bpm < 999) ? bpm : 120.0;
    std::vector<Rec> rs = recs_;
    std::stable_sort(rs.begin(), rs.end(), [](const Rec& a, const Rec& b) { return a.beat < b.beat; });
    // Close dangling notes one beat after the last event.
    std::array<bool, 16 * 128> open {};
    double last = rs.empty() ? 0.0 : rs.back().beat;
    for (const auto& r : rs) {
        const int ch = r.status & 0x0F;
        if ((r.status & 0xF0) == 0x90) open[(size_t) (ch * 128 + r.d1)] = true;
        if ((r.status & 0xF0) == 0x80) open[(size_t) (ch * 128 + r.d1)] = false;
    }
    for (int i = 0; i < 16 * 128; ++i)
        if (open[(size_t) i]) rs.push_back({ last + 1.0, (uint8_t) (0x80 | (i / 128)), (uint8_t) (i % 128), 0 });

    double start = 0;
    for (const auto& r : rs) if ((r.status & 0xF0) == 0x90) { start = r.beat; break; }
    if (rs.empty()) start = 0;
    else if (alignToBar) start = std::floor(start / beatsPerBar + 1e-9) * beatsPerBar;

    std::vector<uint8_t> trk;
    auto vlq = [&trk](uint32_t v) {
        uint8_t buf[5]; int k = 0;
        buf[k++] = (uint8_t) (v & 0x7F);
        while ((v >>= 7) != 0) buf[k++] = (uint8_t) (0x80 | (v & 0x7F));
        while (k > 0) trk.push_back(buf[--k]);
    };
    // tempo + track name
    const uint32_t uspq = (uint32_t) std::lround(60000000.0 / bpm);
    vlq(0); trk.insert(trk.end(), { 0xFF, 0x51, 0x03, (uint8_t) (uspq >> 16), (uint8_t) (uspq >> 8), (uint8_t) uspq });
    const char name[] = "Hum to MIDI";
    vlq(0); trk.insert(trk.end(), { 0xFF, 0x03, (uint8_t) (sizeof(name) - 1) });
    trk.insert(trk.end(), name, name + sizeof(name) - 1);
    int64_t prev = 0;
    for (const auto& r : rs) {
        int64_t t = (int64_t) std::llround((r.beat - start) * ppq);
        if (t < 0) t = 0;
        if (t < prev) t = prev;
        vlq((uint32_t) (t - prev));
        prev = t;
        trk.push_back(r.status); trk.push_back(r.d1); trk.push_back(r.d2);
    }
    vlq(0); trk.insert(trk.end(), { 0xFF, 0x2F, 0x00 });

    std::vector<uint8_t> f = { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, (uint8_t) (ppq >> 8), (uint8_t) (ppq & 0xFF),
                               'M', 'T', 'r', 'k' };
    const uint32_t len = (uint32_t) trk.size();
    f.push_back((uint8_t) (len >> 24)); f.push_back((uint8_t) (len >> 16)); f.push_back((uint8_t) (len >> 8)); f.push_back((uint8_t) len);
    f.insert(f.end(), trk.begin(), trk.end());
    return f;
}

} // namespace hm
