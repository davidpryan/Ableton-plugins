#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
juce::ParameterID pid(const juce::String& s) { return juce::ParameterID { s, 1 }; }
using Float = juce::AudioParameterFloat;
using Int = juce::AudioParameterInt;
using Bool = juce::AudioParameterBool;
using Choice = juce::AudioParameterChoice;
using Attr = juce::AudioParameterFloatAttributes;

juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
std::unique_ptr<Float> fp(const juce::String& id, const juce::String& name, float def, std::function<juce::String(float, int)> text = pct) {
    return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(0.f, 1.f), def, Attr().withStringFromValueFunction(text));
}
juce::StringArray names(int n, const char* (*f)(int)) { juce::StringArray a; for (int i = 0; i < n; ++i) a.add(f(i)); return a; }
const char* keyNames(int i) { return sc::pcName(i, false); }
const char* scaleName(int i) { return sc::scaleDef(i).name; }
const char* kindName(int i) { return sc::chordKindName(i); }
const char* genreFn(int i) { return sc::genreName(i); }
const char* secKindName(int i) { return sc::sectionKindName(i); }
const char* barsName(int i) { static const char* n[] = { "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }; return n[std::clamp(i, 0, 4)]; }
const char* contourFn(int i) { return sc::contourName(i); }
const char* spreadN(int i) { return sc::spreadName(i); }
const char* syncName(int i) { return i == 0 ? "Host" : "Internal"; }
const char* loopName(int i) { static const char* n[] = { "Whole song", "Section 1", "Section 2", "Section 3", "Section 4", "Section 5", "Section 6", "Section 7", "Section 8" }; return n[std::clamp(i, 0, 8)]; }
const char* partStyle0(int i) { return sc::styleName(0, i); }
const char* partStyle1(int i) { return sc::styleName(1, i); }
const char* partStyle2(int i) { return sc::styleName(2, i); }
const char* partStyle3(int i) { return sc::styleName(3, i); }
int barsIndex(int bars) { for (int i = 0; i < 5; ++i) if (sc::barsFromIndex(i) == bars) return i; return 2; }
// scales offered in the plug-in: everything except "Chromatic"
int numScalesShown() { return sc::numScales() - 1; }
}

juce::AudioProcessorValueTreeState::ParameterLayout SongCoachProcessor::createLayout() {
    using namespace ids;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    const auto def = sc::defaultSong();
    L.add(std::make_unique<Choice>(pid(keyRoot), "Key", names(12, keyNames), 0));
    L.add(std::make_unique<Choice>(pid(scale), "Scale", names(numScalesShown(), scaleName), 0));
    L.add(std::make_unique<Int>(pid(tempo), "Tempo", 40, 220, 100));
    L.add(std::make_unique<Choice>(pid(genre), "Genre", names(sc::numGenres(), genreFn), 1));
    L.add(fp(complexity, "Complexity", 0.35f));
    L.add(std::make_unique<Int>(pid(seed), "Progression Seed", 1, 9999, 1));
    L.add(std::make_unique<Bool>(pid(run), "Play", false));
    L.add(std::make_unique<Choice>(pid(syncMode), "Sync", names(2, syncName), 0));
    L.add(std::make_unique<Choice>(pid(loop), "Loop", names(9, loopName), 0));
    L.add(std::make_unique<Bool>(pid(followKey), "Follow Detected Key", false));
    L.add(std::make_unique<Bool>(pid(perform), "Perform (play chords from keys)", false));
    L.add(std::make_unique<Choice>(pid(kind), "Chord Size", names(sc::numChordKinds(), kindName), 0));
    L.add(fp(swing, "Swing", 0.f));
    L.add(fp(humanize, "Humanize", 0.3f));
    L.add(std::make_unique<Bool>(pid(voiceLead), "Voice Leading", true));
    L.add(std::make_unique<Choice>(pid(spread), "Chord Voicing", names(sc::numSpreads(), spreadN), 0));
    L.add(std::make_unique<Choice>(pid(contour), "Melody Contour", names(sc::numContours(), contourFn), 0));
    L.add(std::make_unique<Int>(pid(melSpan), "Melody Range", 5, 26, 14));
    L.add(std::make_unique<Bool>(pid(midiOut), "MIDI Out", true));
    L.add(std::make_unique<Bool>(pid(synthOn), "Preview Synth", true));
    L.add(fp(synthVol, "Preview Volume", 0.7f));

    const char* (*styleFns[])(int) = { partStyle0, partStyle1, partStyle2, partStyle3 };
    const char* longNames[] = { "Chords", "Melody", "Bass", "Drums" };
    for (int p = 0; p < sc::NumParts; ++p) {
        const juce::String n = longNames[p];
        const auto& ps = def.part[(size_t) p];
        L.add(std::make_unique<Bool>(pid(ids::part(p, "On")), n + " On", true));
        L.add(std::make_unique<Choice>(pid(ids::part(p, "Style")), n + " Style", names(sc::numStyles(p), styleFns[p]), ps.style));
        L.add(fp(ids::part(p, "Dens"), n + " Density", ps.density));
        L.add(fp(ids::part(p, "Var"), n + " Variation", ps.variation));
        L.add(std::make_unique<Int>(pid(ids::part(p, "Oct")), n + " Octave", -2, 2, 0));
        L.add(fp(ids::part(p, "Vel"), n + " Velocity", ps.velocity));
        L.add(std::make_unique<Int>(pid(ids::part(p, "Seed")), n + " Seed", 1, 9999, (int) ps.seed));
        L.add(fp(ids::part(p, "Vol"), n + " Preview Level", p == 2 ? 0.9f : 0.75f));
    }
    for (int i = 0; i < sc::kSections; ++i) {
        L.add(std::make_unique<Choice>(pid(secKind(i)), "Section " + juce::String(i + 1) + " Type", names(sc::NumSectionKinds, secKindName), def.sec[(size_t) i].kind));
        L.add(std::make_unique<Choice>(pid(secBars(i)), "Section " + juce::String(i + 1) + " Length", names(5, barsName), barsIndex(def.sec[(size_t) i].bars)));
    }
    for (int g = 0; g < sc::kProgs; ++g) {
        const juce::String gn = sc::progName(g);
        L.add(std::make_unique<Int>(pid(progLen(g)), gn + " Chords", 1, sc::kMaxProgSlots, def.progLen[(size_t) g]));
        for (int i = 0; i < sc::kMaxProgSlots; ++i) {
            const auto& sl = def.prog[(size_t) g][(size_t) i];
            const bool used = i < def.progLen[(size_t) g];
            const juce::String sn = gn + " Chord " + juce::String(i + 1);
            L.add(std::make_unique<Int>(pid(progRoot(g, i)), sn + " Root", 0, 11, used ? sl.rootOffset : 0));
            L.add(std::make_unique<Int>(pid(progType(g, i)), sn + " Type", 0, sc::numChordTypes() - 1, used ? sl.type : 0));
            L.add(std::make_unique<Int>(pid(progBeats(g, i)), sn + " Beats", 1, 8, 4));
            L.add(std::make_unique<Bool>(pid(progLock(g, i)), sn + " Lock", false));
        }
    }
    return L;
}

SongCoachProcessor::SongCoachProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)
                      .withInput("Audio In (key detection)", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, &undo, "SongCoach", createLayout()), presets(apvts, &undo)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { return presets.getNumFactory(); };
    programs.name  = [this] (int i) { return presets.getNames()[i]; };
    programs.load  = [this] (int i) { presets.loadIndex (i); };
    programs.currentIndex = [this] { return presets.getCurrentIndex(); };
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            allParams.push_back(r);
            allRaw.push_back(apvts.getRawParameterValue(r->paramID));
        }
    for (auto& h : histPublished) h.store(0.f);
    for (auto& h : histPending) h.store(0.f);
    {   // the rendered song depends on everything except transport / output / preview-level controls
        const std::vector<juce::String> skip { ids::run, ids::syncMode, ids::followKey, ids::perform, ids::kind, ids::midiOut,
                                               ids::synthOn, ids::synthVol, ids::genre, ids::complexity, ids::seed, ids::tempo };
        for (auto* r : allParams) {
            bool s = skip.end() != std::find(skip.begin(), skip.end(), r->paramID);
            for (int p = 0; p < sc::NumParts; ++p) if (r->paramID == ids::part(p, "Vol")) s = true;
            if (!s) hashRaw.push_back(apvts.getRawParameterValue(r->paramID));
        }
    }
    evs.reserve(kMaxEvs); directEvs.reserve(kMaxDirect); allEvs.reserve(kMaxEvs + kMaxDirect); direct.reserve(kMaxDirect);
    presets.loadByName("Neon Pop");          // a sensible starting song; a host restoring a session overwrites this
    rebuildIfNeeded(true);
    startTimerHz(30);
}

SongCoachProcessor::~SongCoachProcessor() { stopTimer(); }

bool SongCoachProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in.isDisabled() || in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void SongCoachProcessor::prepareToPlay(double sr, int samplesPerBlockHint) {
    sampleRate = sr > 0 ? sr : 44100.0;
    chroma.prepare(sampleRate);
    monoScratch.assign((size_t) std::max(samplesPerBlockHint, 16384), 0.f);
    prevToMidi = true;
    synthChords.prepare(sampleRate); synthMelody.prepare(sampleRate); synthBass.prepare(sampleRate); synthDrums.prepare(sampleRate);
    for (auto& a : active) a.fill(0);
    wasPlaying = false; internalBeat = 0.0; expectedPpq = 0.0;
    audioVersion = -1;
    for (auto& v : performNotes) v.clear();
}

// ---------------------------------------------------------------------------------------------
sc::SongSettings SongCoachProcessor::buildSettings() const {
    using namespace ids;
    sc::SongSettings s;
    s.keyRoot = getInt(keyRoot); s.scale = getInt(scale); s.tempo = getInt(tempo);
    s.swing = rawParam(swing); s.humanize = rawParam(humanize);
    s.voiceLeading = rawParam(voiceLead) > 0.5f; s.chordSpread = getInt(spread);
    s.contour = getInt(contour); s.melodySpan = getInt(melSpan);
    for (int p = 0; p < sc::NumParts; ++p) {
        auto& ps = s.part[(size_t) p];
        ps.on = rawParam(ids::part(p, "On")) > 0.5f;
        ps.style = getInt(ids::part(p, "Style"));
        ps.density = rawParam(ids::part(p, "Dens")); ps.variation = rawParam(ids::part(p, "Var"));
        ps.octave = getInt(ids::part(p, "Oct")); ps.velocity = rawParam(ids::part(p, "Vel"));
        ps.seed = (uint32_t) getInt(ids::part(p, "Seed"));
    }
    for (int i = 0; i < sc::kSections; ++i) {
        s.sec[(size_t) i].kind = getInt(secKind(i));
        s.sec[(size_t) i].bars = sc::barsFromIndex(getInt(secBars(i)));
    }
    for (int g = 0; g < sc::kProgs; ++g) {
        s.progLen[(size_t) g] = getInt(progLen(g));
        for (int i = 0; i < sc::kMaxProgSlots; ++i) {
            auto& sl = s.prog[(size_t) g][(size_t) i];
            sl.rootOffset = getInt(progRoot(g, i)); sl.type = getInt(progType(g, i));
            sl.beats = getInt(progBeats(g, i)); sl.locked = rawParam(progLock(g, i)) > 0.5f;
        }
    }
    return s;
}

uint64_t SongCoachProcessor::paramHash() const {
    uint64_t h = 1469598103934665603ull;
    for (auto* a : hashRaw) {
        const float v = a->load();
        uint32_t bits; std::memcpy(&bits, &v, 4);
        h = (h ^ bits) * 1099511628211ull;
    }
    return h;
}

void SongCoachProcessor::rebuildIfNeeded(bool force) {
    const auto h = paramHash();
    if (!force && h == lastHash) return;
    lastHash = h;
    auto r = std::make_shared<Rendered>();
    r->settings = buildSettings();
    r->loopSel = getInt(ids::loop);
    r->notes = sc::renderLoop(r->settings, r->loopSel, &r->loopBeats);
    double t = 0;
    for (int i = 0; i < sc::kSections; ++i) {
        const auto& sec = r->settings.sec[(size_t) i];
        if (sec.kind == sc::SecOff) continue;
        if (r->loopSel >= 1 && r->loopSel != i + 1) continue;
        r->secs.push_back({ i, t, sc::sectionBeats(sec), sec.kind });
        t += sc::sectionBeats(sec);
    }
    {
        const juce::SpinLock::ScopedLockType l(renderLock);
        pendingRender = std::move(r);
        renderVersion.fetch_add(1);
    }
}

std::shared_ptr<const SongCoachProcessor::Rendered> SongCoachProcessor::getRendered() const {
    const juce::SpinLock::ScopedLockType l(renderLock);
    return pendingRender;
}

// ---------------------------------------------------------------------------------------------
void SongCoachProcessor::setParam(const juce::String& id, float v) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
    }
}

void SongCoachProcessor::regenerateProgression(int prog, bool newSeed) {
    if (newSeed) setParam(ids::seed, (float) (1 + juce::Random::getSystemRandom().nextInt(9999)));
    auto s = buildSettings();
    sc::regenerateProgression(s, prog, getInt(ids::genre), rawParam(ids::complexity), (uint32_t) getInt(ids::seed));
    for (int i = 0; i < sc::kMaxProgSlots; ++i) {
        const auto& sl = s.prog[(size_t) prog][(size_t) i];
        if (i < s.progLen[(size_t) prog] && !sl.locked) {
            setParam(ids::progRoot(prog, i), (float) sl.rootOffset);
            setParam(ids::progType(prog, i), (float) std::max(0, sl.type));
            setParam(ids::progBeats(prog, i), (float) sl.beats);
        }
    }
}

void SongCoachProcessor::rerollPart(int part) {
    setParam(ids::part(part, "Seed"), (float) (1 + juce::Random::getSystemRandom().nextInt(9999)));
}

void SongCoachProcessor::setProgSlot(int prog, int slot, int off, int type, int beats) {
    setParam(ids::progRoot(prog, slot), (float) (((off % 12) + 12) % 12));
    setParam(ids::progType(prog, slot), (float) type);
    if (beats > 0) setParam(ids::progBeats(prog, slot), (float) beats);
}

void SongCoachProcessor::appendChord(int prog, int off, int type) {
    const int len = getInt(ids::progLen(prog));
    int slot = len;
    if (len >= sc::kMaxProgSlots) slot = sc::kMaxProgSlots - 1;
    else setParam(ids::progLen(prog), (float) (len + 1));
    setProgSlot(prog, slot, off, type, 4);
}

void SongCoachProcessor::auditionChord(const std::vector<int>& notes, bool on) {
    for (int n : notes) {
        const auto w = auditionFifo.write(1);
        if (w.blockSize1 > 0) auditionBuf[(size_t) w.startIndex1] = { n, on };
        else if (w.blockSize2 > 0) auditionBuf[(size_t) w.startIndex2] = { n, on };
    }
}

// ---------------------------------------------------------------------------------------------
sc::KeyGuess SongCoachProcessor::getDetectedKey() const {
    std::array<float, 12> h {};
    for (size_t i = 0; i < 12; ++i) h[i] = histPublished[i].load();
    return sc::detectKey(h);
}

std::vector<int> SongCoachProcessor::heldNotes() const {
    std::vector<int> v;
    const auto lo = heldLo.load(), hi = heldHi.load();
    for (int n = 0; n < 128; ++n) if (n < 64 ? ((lo >> n) & 1u) : ((hi >> (n - 64)) & 1u)) v.push_back(n);
    return v;
}

void SongCoachProcessor::applyKeyGuess(const sc::KeyGuess& g) {
    if (!g.valid) return;
    if (getInt(ids::keyRoot) != g.rootPc) setParam(ids::keyRoot, (float) g.rootPc);
    if (g.minor != sc::scaleIsMinorish(getInt(ids::scale))) setParam(ids::scale, g.minor ? 1.f : 0.f);
}

bool SongCoachProcessor::analyseMidiFile(const juce::File& f) {
    juce::FileInputStream in(f);
    if (!in.openedOk()) return false;
    juce::MidiFile mf;
    if (!mf.readFrom(in)) return false;
    const int ppq = mf.getTimeFormat() > 0 ? mf.getTimeFormat() : 480;
    sc::KeyTracker t;
    int count = 0;
    for (int tr = 0; tr < mf.getNumTracks(); ++tr) {
        juce::MidiMessageSequence seq(*mf.getTrack(tr));
        seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); ++i) {
            auto* e = seq.getEventPointer(i);
            if (!e->message.isNoteOn() || e->message.getChannel() == 10) continue;
            const double endTs = e->noteOffObject ? e->noteOffObject->message.getTimeStamp() : e->message.getTimeStamp() + ppq;
            const double beats = std::clamp((endTs - e->message.getTimeStamp()) / (double) ppq, 0.1, 4.0);
            t.addWeighted(e->message.getNoteNumber(), (float) (beats * (0.3 + e->message.getVelocity() / 127.0)));
            ++count;
        }
    }
    if (count == 0) return false;
    const auto g = t.guess();
    for (size_t i = 0; i < 12; ++i) histPending[i].store(t.histogram()[i]);
    histPendingFlag.store(true);
    applyKeyGuess(g);
    return g.valid;
}

// ---------------------------------------------------------------------------------------------
void SongCoachProcessor::timerCallback() {
    rebuildIfNeeded(false);
    if (++timerTicks % 3 != 0) return;
    if (rawParam(ids::followKey) < 0.5f) { followTicks = 0; return; }
    const auto g = getDetectedKey();
    if (!g.valid || g.confidence < 0.7f) { followTicks = 0; return; }
    if (g.rootPc == lastFollowRoot && g.minor == lastFollowMinor) followTicks.fetch_add(1);
    else { lastFollowRoot = g.rootPc; lastFollowMinor = g.minor; followTicks = 0; }
    if (followTicks.load() >= 6) { applyKeyGuess(g); followTicks = 0; }
}

// ---------------------------------------------------------------------------------------------
void SongCoachProcessor::pushEv(int sample, int part, int note, int vel, bool on, int n) {
    sample = std::clamp(sample, 0, std::max(0, n - 1));
    if (evs.size() >= kMaxEvs) return;                // full: drop before touching the active counts so nothing is left hanging
    auto& cnt = active[(size_t) part][(size_t) note];
    if (on) ++cnt;
    else { if (cnt <= 0) return; --cnt; }
    evs.push_back({ sample, part, note, vel, on });
}

void SongCoachProcessor::flushActive(int sample) {
    for (int p = 0; p < sc::NumParts; ++p)
        for (int n = 0; n < 128; ++n)
            while (active[(size_t) p][(size_t) n] > 0 && evs.size() < kMaxEvs) { --active[(size_t) p][(size_t) n]; evs.push_back({ sample, p, n, 0, false }); }
}

void SongCoachProcessor::emitWindow(double w0, double w1, int base, double spb, int n) {
    if (!audioRender) return;
    for (const auto& nt : audioRender->notes) {
        if (nt.start >= w0 && nt.start < w1) pushEv(base + (int) ((nt.start - w0) * spb), nt.part, nt.pitch, nt.vel, true, n);
        const double e = nt.start + nt.len;
        if (e >= w0 && e < w1) pushEv(base + (int) ((e - w0) * spb), nt.part, nt.pitch, 0, false, n);
    }
}

void SongCoachProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0) return;
    // key detection from audio: use the input bus when the host has connected one, then clear the buffer for our own output
    {
        auto* inBus = getBus(true, 0);
        const int inCh = (inBus != nullptr && inBus->isEnabled()) ? inBus->getNumberOfChannels() : 0;
        if (inCh > 0) {
            if ((int) monoScratch.size() < n) monoScratch.resize((size_t) n);
            for (int i = 0; i < n; ++i) monoScratch[(size_t) i] = 0.f;
            for (int ch = 0; ch < inCh; ++ch) {
                const float* src = buffer.getReadPointer(ch);
                for (int i = 0; i < n; ++i) monoScratch[(size_t) i] += src[i] / (float) inCh;
            }
            chroma.process(monoScratch.data(), n, tracker);
            audioInLevel.store(chroma.level());
        } else audioInLevel.store(0.f);
    }
    buffer.clear();
    evs.clear();

    // ---- hand-over of a freshly rendered song ----
    {
        const juce::SpinLock::ScopedTryLockType l(renderLock);
        if (l.isLocked() && audioVersion != renderVersion.load()) {
            audioRender = pendingRender;
            audioVersion = renderVersion.load();
            flushActive(0);                        // the old notes may no longer exist: never leave a note hanging
        }
    }
    if (resetKeyRequest.exchange(false)) tracker.reset();
    if (histPendingFlag.exchange(false)) {
        std::array<float, 12> h {};
        for (size_t i = 0; i < 12; ++i) h[i] = histPending[i].load();
        tracker.setHistogram(h);
    }

    // ---- incoming MIDI: key tracking, monitoring and chord performance ----
    auto addDirect = [this](Direct d) { if (direct.size() < kMaxDirect) direct.push_back(d); };
    direct.clear();                                // notes sent straight to out/preview (monitor, perform, audition)
    const bool perform = rawParam(ids::perform) > 0.5f;
    if (prevPerform && !perform)
        for (auto& v : performNotes) { for (int nn : v) addDirect({ 0, nn, 0, false }); v.clear(); }
    prevPerform = perform;
    const int chOct = getInt(ids::part(sc::PartChords, "Oct"));
    uint64_t lo = heldLo.load(), hi = heldHi.load();
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        const int pos = std::clamp(meta.samplePosition, 0, n - 1);
        if (m.isNoteOn()) {
            const int note = m.getNoteNumber();
            tracker.noteOn(note, m.getVelocity());
            if (note < 64) lo |= (1ull << note); else hi |= (1ull << (note - 64));
            if (perform) {
                const auto kc = sc::chordForKeyPc(note % 12, getInt(ids::scale), getInt(ids::kind));
                sc::VoicingOpts vo; vo.spread = getInt(ids::spread);
                const int root = sc::placeRoot((getInt(ids::keyRoot) + kc.rootOffset) % 12, 48 + 12 * chOct);
                auto notes = sc::voiceChord(kc.iv, root, vo);
                for (int nn : performNotes[(size_t) note]) addDirect({ pos, nn, 0, false });
                performNotes[(size_t) note] = notes;
                for (int nn : notes) addDirect({ pos, nn, m.getVelocity(), true });
            } else addDirect({ pos, note, m.getVelocity(), true });
        } else if (m.isNoteOff()) {
            const int note = m.getNoteNumber();
            if (note < 64) lo &= ~(1ull << note); else hi &= ~(1ull << (note - 64));
            if (perform) { for (int nn : performNotes[(size_t) note]) addDirect({ pos, nn, 0, false }); performNotes[(size_t) note].clear(); }
            else addDirect({ pos, note, 0, false });
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
            lo = hi = 0;
            for (auto& v : performNotes) { for (int nn : v) addDirect({ pos, nn, 0, false }); v.clear(); }
        }
    }
    heldLo.store(lo); heldHi.store(hi);
    midi.clear();
    {   // audition notes from the UI
        const int num = auditionFifo.getNumReady();
        if (num > 0) {
            const auto r = auditionFifo.read(num);
            for (int i = 0; i < r.blockSize1; ++i) { auto a = auditionBuf[(size_t) (r.startIndex1 + i)]; addDirect({ 0, a.note, a.on ? 90 : 0, a.on }); }
            for (int i = 0; i < r.blockSize2; ++i) { auto a = auditionBuf[(size_t) (r.startIndex2 + i)]; addDirect({ 0, a.note, a.on ? 90 : 0, a.on }); }
        }
    }
    tracker.hold(lo, hi, (double) n / sampleRate);
    tracker.decay((double) n / sampleRate);
    for (size_t i = 0; i < 12; ++i) histPublished[i].store(tracker.histogram()[i]);

    // ---- transport ----
    double bpm = 100.0, ppq = 0.0; bool playing = false;
    const bool hostSync = getInt(ids::syncMode) == 0;
    if (hostSync) {
        bpm = 120.0;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition()) {
                playing = pos->getIsPlaying();
                if (auto b = pos->getBpm()) bpm = *b;
                if (auto p = pos->getPpqPosition()) ppq = *p; else playing = false;
            }
    } else {
        bpm = (double) getInt(ids::tempo);
        playing = rawParam(ids::run) > 0.5f;
        ppq = internalBeat;
    }
    bpm = std::clamp(bpm, 20.0, 400.0);
    lastBpm.store(bpm);
    const double spb = sampleRate * 60.0 / bpm;
    const double blockBeats = (double) n / spb;
    const double loopBeats = audioRender ? audioRender->loopBeats : 0.0;

    if (playing && loopBeats > 0.0) {
        if (!wasPlaying || std::fabs(ppq - expectedPpq) > 0.02) flushActive(0);
        const double a = std::fmod(std::max(0.0, ppq), loopBeats), b = a + blockBeats;
        playBeat.store(a);
        if (b <= loopBeats) emitWindow(a, b, 0, spb, n);
        else { emitWindow(a, loopBeats, 0, spb, n); emitWindow(0.0, b - loopBeats, (int) ((loopBeats - a) * spb), spb, n); }
        expectedPpq = ppq + blockBeats;
        if (!hostSync) internalBeat += blockBeats;
    } else {
        if (wasPlaying) flushActive(0);
        if (!hostSync && !playing) internalBeat = 0.0;
    }
    wasPlaying = playing && loopBeats > 0.0;
    transportRunning.store(wasPlaying);

    // direct notes (not tracked as transport notes)
    directEvs.clear();
    for (auto& d : direct) directEvs.push_back({ d.sample, sc::PartChords, d.note, d.vel, d.on });

    // ---- output ----
    const bool toMidi = rawParam(ids::midiOut) > 0.5f, toSynth = rawParam(ids::synthOn) > 0.5f;
    auto& all = allEvs; all.clear();
    all.insert(all.end(), evs.begin(), evs.end());
    all.insert(all.end(), directEvs.begin(), directEvs.end());
    for (size_t i = 1; i < all.size(); ++i) {       // stable insertion sort (std::stable_sort allocates); note-offs before note-ons at the same sample
        const Ev e = all[i];
        size_t j = i;
        while (j > 0 && (all[j - 1].sample != e.sample ? all[j - 1].sample > e.sample : (int) all[j - 1].on > (int) e.on)) { all[j] = all[j - 1]; --j; }
        all[j] = e;
    }
    if (prevToMidi && !toMidi)                      // MIDI Out switched off mid-song: release anything still sounding downstream
        for (int p = 0; p < sc::NumParts; ++p) midi.addEvent(juce::MidiMessage::allNotesOff(sc::partChannel(p) + 1), 0);
    prevToMidi = toMidi;
    if (toMidi)
        for (auto& e : all) {
            const int ch = sc::partChannel(e.part) + 1;
            midi.addEvent(e.on ? juce::MidiMessage::noteOn(ch, e.note, (juce::uint8) std::clamp(e.vel, 1, 127)) : juce::MidiMessage::noteOff(ch, e.note), e.sample);
        }

    const float master = rawParam(ids::synthVol);
    synthChords.setParams(0, 0.55f, 0.06f, 0.3f, master * rawParam(ids::part(0, "Vol")) * (toSynth ? 1.f : 0.f));
    synthMelody.setParams(2, 0.8f, 0.02f, 0.25f, master * rawParam(ids::part(1, "Vol")) * (toSynth ? 1.f : 0.f));
    synthBass.setParams(0, 0.22f, 0.01f, 0.15f, master * rawParam(ids::part(2, "Vol")) * (toSynth ? 1.f : 0.f));
    synthDrums.setVolume(master * rawParam(ids::part(3, "Vol")) * (toSynth ? 1.f : 0.f));
    if (toSynth) {
        float* L = buffer.getWritePointer(0);
        float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : buffer.getWritePointer(0);
        int pos = 0;
        auto renderTo = [&](int end) {
            const int len = end - pos;
            if (len <= 0) return;
            synthChords.render(L + pos, R + pos, len); synthMelody.render(L + pos, R + pos, len);
            synthBass.render(L + pos, R + pos, len); synthDrums.render(L + pos, R + pos, len);
            pos = end;
        };
        for (auto& e : all) {
            renderTo(e.sample);
            switch (e.part) {
                case sc::PartChords: if (e.on) synthChords.noteOn(e.note, e.vel); else synthChords.noteOff(e.note); break;
                case sc::PartMelody: if (e.on) synthMelody.noteOn(e.note, e.vel); else synthMelody.noteOff(e.note); break;
                case sc::PartBass:   if (e.on) synthBass.noteOn(e.note, e.vel); else synthBass.noteOff(e.note); break;
                default:             if (e.on) synthDrums.noteOn(e.note, e.vel); break;
            }
        }
        renderTo(n);
    }
    const float peak = buffer.getMagnitude(0, n);
    outLevel.store(std::max(outLevel.load() * 0.9f, peak));
}

// ---------------------------------------------------------------------------------------------
juce::File SongCoachProcessor::createMidiExportFile(unsigned mask, bool whole) const {
    auto s = buildSettings();
    double total = 0;
    const auto notes = sc::renderLoop(s, whole ? 0 : getInt(ids::loop), &total);
    if (notes.empty()) return {};
    juce::String name = "Song Coach";
    if (mask != 0xF) for (int p = 0; p < sc::NumParts; ++p) if (mask == (1u << p)) name += " " + juce::String(sc::partName(p));
    const auto bytes = sc::exportMidi(notes, (double) getInt(ids::tempo), mask, name.toRawUTF8());
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("SongCoach");
    dir.createDirectory();
    auto f = dir.getChildFile(name + ".mid");
    if (f.replaceWithData(bytes.data(), bytes.size())) return f;
    return {};
}

// ---------------------------------------------------------------------------------------------
void SongCoachProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto state = apvts.copyState();
    state.setProperty("preset", presets.getCurrentName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void SongCoachProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) {
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
            lastHash = 0;
            rebuildIfNeeded(true);
        }
}

juce::AudioProcessorEditor* SongCoachProcessor::createEditor() { return new SongCoachEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SongCoachProcessor(); }
