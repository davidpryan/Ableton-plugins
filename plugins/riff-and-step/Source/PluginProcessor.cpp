#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace {
const char* kTriggerNames[] = { "Always", "While held", "Latch" };
const char* kWaveNames[]    = { "Saw", "Square", "Pulse", "Triangle" };
const char* kRateNames[]    = { "1/4", "1/8", "1/16", "1/32" };
const char* kFeelNames[]    = { "Straight", "Triplet", "Dotted" };

juce::ParameterID pid(const juce::String& s) { return juce::ParameterID { s, 1 }; }
using Float = juce::AudioParameterFloat;
using Int = juce::AudioParameterInt;
using Bool = juce::AudioParameterBool;
using Choice = juce::AudioParameterChoice;
using Attr = juce::AudioParameterFloatAttributes;

std::unique_ptr<Float> fp(const char* id, const char* name, float lo, float hi, float def, const char* unit = "",
                          std::function<juce::String(float, int)> text = nullptr) {
    return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, hi), def,
                                   Attr().withLabel(unit).withStringFromValueFunction(text));
}
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
juce::StringArray arr(const char* const* a, int n) { juce::StringArray s; for (int i = 0; i < n; ++i) s.add(a[i]); return s; }
}

juce::AudioProcessorValueTreeState::ParameterLayout RiffStepProcessor::createLayout() {
    using namespace ids;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    juce::StringArray scales, roots, styles;
    for (int i = 0; i < rs::kNumScales; ++i) scales.add(rs::scaleName(i));
    for (int i = 0; i < 12; ++i) roots.add(rs::noteName(i));
    for (int i = 0; i < (int) rs::RiffStyle::Count; ++i) styles.add(rs::riffStyleName(i));

    // first eight = host automation slots 1-8
    L.add(std::make_unique<Choice>(pid(rate), "Rate", arr(kRateNames, 4), 2));
    L.add(std::make_unique<Choice>(pid(feel), "Feel", arr(kFeelNames, 3), 0));
    L.add(fp(swing, "Swing", 0.f, 0.75f, 0.f, "%", pct));
    L.add(fp(gate, "Gate", 0.1f, 2.f, 1.f, "x", [](float v, int) { return juce::String(v, 2) + "x"; }));
    L.add(std::make_unique<Choice>(pid(scale), "Scale", scales, 5));
    L.add(std::make_unique<Choice>(pid(root), "Root", roots, 0));
    L.add(std::make_unique<Int>(pid(octave), "Octave", -3, 3, 0));
    L.add(std::make_unique<Int>(pid(transpose), "Transpose", -24, 24, 0));
    L.add(fp(chance, "Chance", 0.f, 1.f, 1.f, "%", pct));
    L.add(fp(humVel, "Humanize Velocity", 0.f, 1.f, 0.f, "%", pct));
    L.add(fp(humTime, "Humanize Timing", 0.f, 1.f, 0.f, "%", pct));
    L.add(std::make_unique<Int>(pid(seed), "Seed", 1, 9999, 1));
    L.add(std::make_unique<Int>(pid(ccANumber), "CC A Number", 0, 127, 1));
    L.add(std::make_unique<Int>(pid(ccBNumber), "CC B Number", 0, 127, 74));
    L.add(std::make_unique<Bool>(pid(ccAOn), "CC A On", false));
    L.add(std::make_unique<Bool>(pid(ccBOn), "CC B On", false));

    juce::StringArray trig; for (auto* t : kTriggerNames) trig.add(t);
    L.add(std::make_unique<Choice>(pid(triggerMode), "Trigger Mode", trig, 0));
    L.add(std::make_unique<Bool>(pid(followMidi), "Follow MIDI Notes", true));
    L.add(std::make_unique<Int>(pid(baseNote), "Base Note", 0, 127, 60));
    L.add(std::make_unique<Bool>(pid(restart), "Restart On Note", false));
    L.add(std::make_unique<Int>(pid(outChannel), "MIDI Channel", 1, 16, 1));
    L.add(std::make_unique<Bool>(pid(midiOut), "MIDI Out", true));
    L.add(std::make_unique<Int>(pid(exportBars), "Export Bars", 1, 64, 4));

    L.add(std::make_unique<Choice>(pid(riffStyle), "Riff Style", styles, (int) rs::RiffStyle::Walk));
    L.add(std::make_unique<Int>(pid(riffLength), "Riff Length", 1, 32, 16));
    L.add(fp(riffDensity, "Riff Density", 0.f, 1.f, 0.7f, "%", pct));
    L.add(fp(riffRepeat, "Riff Repeat", 0.f, 1.f, 0.2f, "%", pct));
    L.add(fp(riffLeap, "Riff Leaps", 0.f, 1.f, 0.25f, "%", pct));
    L.add(fp(riffContour, "Riff Contour", -1.f, 1.f, 0.f));
    L.add(std::make_unique<Int>(pid(riffLow), "Riff Low Degree", -14, 0, -4));
    L.add(std::make_unique<Int>(pid(riffHigh), "Riff High Degree", 0, 14, 7));
    L.add(fp(riffOctave, "Riff Octave Jumps", 0.f, 1.f, 0.08f, "%", pct));
    L.add(fp(riffAccent, "Riff Accents", 0.f, 1.f, 0.25f, "%", pct));
    L.add(fp(riffVelVar, "Riff Velocity Spread", 0.f, 1.f, 0.3f, "%", pct));
    L.add(std::make_unique<Int>(pid(riffVel), "Riff Velocity", 1, 127, 90));
    L.add(fp(riffLenVar, "Riff Length Variation", 0.f, 1.f, 0.3f, "%", pct));
    L.add(fp(riffSlide, "Riff Slides", 0.f, 1.f, 0.1f, "%", pct));
    L.add(fp(riffTie, "Riff Ties", 0.f, 1.f, 0.08f, "%", pct));
    L.add(fp(riffRatchet, "Riff Ratchets", 0.f, 1.f, 0.08f, "%", pct));
    L.add(fp(riffChanceVar, "Riff Chance Variation", 0.f, 1.f, 0.f, "%", pct));
    L.add(std::make_unique<Bool>(pid(riffDownbeat), "Riff Force Downbeat", true));
    L.add(std::make_unique<Int>(pid(euclidPulses), "Euclid Pulses", 0, 32, 0));
    L.add(std::make_unique<Int>(pid(euclidRot), "Euclid Rotation", 0, 31, 0));

    L.add(std::make_unique<Bool>(pid(synthOn), "Preview Synth", true));
    L.add(fp(synthVol, "Synth Volume", 0.f, 1.f, 0.6f, "%", pct));
    L.add(std::make_unique<Choice>(pid(synthWave), "Synth Wave", arr(kWaveNames, 4), 0));
    L.add(fp(synthCutoff, "Synth Cutoff", 0.f, 1.f, 0.5f, "%", pct));
    L.add(fp(synthRes, "Synth Resonance", 0.f, 1.f, 0.2f, "%", pct));
    L.add(fp(synthEnv, "Synth Env Amount", 0.f, 1.f, 0.4f, "%", pct));
    L.add(fp(synthDecay, "Synth Decay", 0.f, 1.f, 0.4f, "%", pct));
    L.add(fp(synthGlide, "Synth Glide", 0.f, 1.f, 0.3f, "%", pct));
    return L;
}

// ---------------------------------------------------------------------------------------------
RiffStepProcessor::RiffStepProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undo, "RiffAndStep", createLayout()),
      presets(apvts, *this, &undo)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { return presets.getNumFactory(); };
    programs.name  = [this] (int i) { return presets.getNames()[i]; };
    programs.load  = [this] (int i) { presets.loadIndex (i); };
    programs.currentIndex = [this] { return presets.getCurrentIndex(); };
    using namespace ids;
    pTrigger = apvts.getRawParameterValue(triggerMode);
    pFollow = apvts.getRawParameterValue(followMidi);
    pBase = apvts.getRawParameterValue(baseNote);
    pRestart = apvts.getRawParameterValue(restart);
    pChan = apvts.getRawParameterValue(outChannel);
    pMidiOut = apvts.getRawParameterValue(midiOut);
    pSynthOn = apvts.getRawParameterValue(synthOn);
    pSynthVol = apvts.getRawParameterValue(synthVol);
    pSynthWave = apvts.getRawParameterValue(synthWave);
    pSynthCutoff = apvts.getRawParameterValue(synthCutoff);
    pSynthRes = apvts.getRawParameterValue(synthRes);
    pSynthEnv = apvts.getRawParameterValue(synthEnv);
    pSynthDecay = apvts.getRawParameterValue(synthDecay);
    pSynthGlide = apvts.getRawParameterValue(synthGlide);
    for (auto& a : lanePlayPos) a.store(-1);
    events.reserve(1024);
    undoStack.reserve(128);
    redoStack.reserve(128);
}

RiffStepProcessor::~RiffStepProcessor() = default;

float RiffStepProcessor::raw(const char* id) const { return apvts.getRawParameterValue(id)->load(); }

// ---- pattern store ----
rs::Pattern RiffStepProcessor::getPattern() const {
    const juce::SpinLock::ScopedLockType l(patternLock);
    return pattern;
}
void RiffStepProcessor::pushUndoSnapshot() {
    undoStack.push_back(getPattern());
    if (undoStack.size() > 100) undoStack.erase(undoStack.begin());
    redoStack.clear();
}
void RiffStepProcessor::setPattern(const rs::Pattern& p, bool addUndo) {
    if (addUndo) pushUndoSnapshot();
    { const juce::SpinLock::ScopedLockType l(patternLock); pattern = p; }
    patternVersion.fetch_add(1);
}
bool RiffStepProcessor::undoPattern() {
    if (undoStack.empty()) return false;
    redoStack.push_back(getPattern());
    auto p = undoStack.back(); undoStack.pop_back();
    setPattern(p, false);
    return true;
}
bool RiffStepProcessor::redoPattern() {
    if (redoStack.empty()) return false;
    undoStack.push_back(getPattern());
    auto p = redoStack.back(); redoStack.pop_back();
    setPattern(p, false);
    return true;
}
bool RiffStepProcessor::canUndoPattern() const { return !undoStack.empty(); }
bool RiffStepProcessor::canRedoPattern() const { return !redoStack.empty(); }

// ---- settings ----
rs::Settings RiffStepProcessor::buildSettings() const {
    using namespace ids;
    rs::Settings s;
    s.rate = juce::jlimit(0, 3, juce::roundToInt(raw(rate)));
    s.feel = juce::jlimit(0, 2, juce::roundToInt(raw(feel)));
    s.swing = raw(swing);
    s.gate = raw(gate);
    s.scale = juce::jlimit(0, rs::kNumScales - 1, juce::roundToInt(raw(scale)));
    s.root = juce::jlimit(0, 11, juce::roundToInt(raw(root)));
    s.octaveOffset = juce::roundToInt(raw(octave));
    s.transpose = juce::roundToInt(raw(transpose));
    s.chance = raw(chance);
    s.humanizeVel = raw(humVel);
    s.humanizeTime = raw(humTime);
    s.seed = (uint32_t) juce::jmax(1, juce::roundToInt(raw(seed)));
    s.ccANumber = juce::roundToInt(raw(ccANumber));
    s.ccBNumber = juce::roundToInt(raw(ccBNumber));
    s.ccAOn = raw(ccAOn) > 0.5f;
    s.ccBOn = raw(ccBOn) > 0.5f;
    s.baseMidi = 60;
    return s;
}

rs::RiffSettings RiffStepProcessor::buildRiffSettings() const {
    using namespace ids;
    rs::RiffSettings r;
    r.style = juce::jlimit(0, (int) rs::RiffStyle::Count - 1, juce::roundToInt(raw(riffStyle)));
    r.length = juce::jlimit(1, rs::kMaxSteps, juce::roundToInt(raw(riffLength)));
    r.density = raw(riffDensity);
    r.repeat = raw(riffRepeat);
    r.leap = raw(riffLeap);
    r.contour = raw(riffContour);
    r.rangeLow = juce::roundToInt(raw(riffLow));
    r.rangeHigh = juce::roundToInt(raw(riffHigh));
    r.octaveJump = raw(riffOctave);
    r.accent = raw(riffAccent);
    r.velVar = raw(riffVelVar);
    r.velBase = juce::roundToInt(raw(riffVel));
    r.lengthVar = raw(riffLenVar);
    r.slide = raw(riffSlide);
    r.tie = raw(riffTie);
    r.ratchet = raw(riffRatchet);
    r.chanceVar = raw(riffChanceVar);
    r.downbeat = raw(riffDownbeat) > 0.5f;
    r.seed = 1;
    return r;
}

static uint32_t freshSeed() { return (uint32_t) juce::Random::getSystemRandom().nextInt() | 1u; }

void RiffStepProcessor::rollAll() {
    auto p = getPattern(); auto r = buildRiffSettings(); r.seed = freshSeed();
    rs::generateRiff(p, r, buildSettings());
    setPattern(p, true);
}
void RiffStepProcessor::rollLane(int lane) {
    auto p = getPattern(); auto r = buildRiffSettings(); r.seed = freshSeed();
    rs::randomizeLane(p, lane, r, buildSettings());
    setPattern(p, true);
}
void RiffStepProcessor::evolve(float amount) {
    auto p = getPattern(); auto r = buildRiffSettings(); r.seed = freshSeed();
    rs::evolveRiff(p, r, buildSettings(), amount);
    setPattern(p, true);
}
void RiffStepProcessor::applyEuclidFromParams() {
    auto p = getPattern();
    rs::applyEuclid(p, juce::roundToInt(raw(ids::euclidPulses)), juce::roundToInt(raw(ids::euclidRot)));
    setPattern(p, true);
}
void RiffStepProcessor::applyScaleChange(int oldScale, int newScale) {
    auto p = getPattern();
    rs::quantizePitchLane(p, oldScale, newScale);
    setPattern(p, true);
}

juce::File RiffStepProcessor::createMidiExportFile() const {
    const auto s = buildSettings();
    const int bars = juce::jlimit(1, 64, juce::roundToInt(raw(ids::exportBars)));
    const auto data = rs::exportMidiFile(s, getPattern(), bars, lastBpm.load(), juce::roundToInt(raw(ids::outChannel)));
    juce::String name = "RiffAndStep_" + juce::String(rs::noteName(s.root)).replace("#", "s") + "_"
                      + juce::String(rs::scaleName(s.scale)).retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ") + ".mid";
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("RiffAndStep");
    dir.createDirectory();
    auto f = dir.getChildFile(name);
    f.replaceWithData(data.data(), data.size());
    return f;
}

// ---- audio ----
void RiffStepProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    internalPpq = 0; expectedPpq = -1; wasPlaying = false;
    numHeld = 0; latchNote = -1; prevHeldTop = -1; prevActive = false;
    sounding.fill(0);
    events.clear();
    sched.reset();
    audioPatternVersion = -1;
}

bool RiffStepProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void RiffStepProcessor::sendAllOff(juce::MidiBuffer& midi, int sample, int channel, bool send) {
    for (int n = 0; n < 128; ++n)
        if (sounding[(size_t) n] > 0) {
            if (send) midi.addEvent(juce::MidiMessage::noteOff(channel, n), sample);
            sounding[(size_t) n] = 0;
        }
    synth.allNotesOff();
    sched.reset();
}

void RiffStepProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    juce::MidiBuffer input;
    input.swapWith(midi);

    const bool midiOut = pMidiOut->load() > 0.5f;
    const int channel = juce::jlimit(1, 16, juce::roundToInt(pChan->load()));
    const int mode = juce::jlimit(0, 2, juce::roundToInt(pTrigger->load()));
    const bool follow = pFollow->load() > 0.5f;
    const bool restartOn = pRestart->load() > 0.5f;
    const int baseNote = juce::jlimit(0, 127, juce::roundToInt(pBase->load()));

    if (channel != soundingChannel || (!midiOut && prevMidiOut)) {
        sendAllOff(midi, 0, soundingChannel, prevMidiOut);
        soundingChannel = channel;
    }
    prevMidiOut = midiOut;

    // pattern snapshot (try-lock: never blocks the audio thread)
    const int ver = patternVersion.load();
    if (ver != audioPatternVersion) {
        const juce::SpinLock::ScopedTryLockType l(patternLock);
        if (l.isLocked()) { audioPattern = pattern; sched.setPattern(audioPattern); audioPatternVersion = ver; }
    }

    // host position
    bool playing = false, hostClock = false;
    double bpm = lastBpm.load(), ppq = internalPpq;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm.store(bpm); }
            if (playing)
                if (auto pp = pos->getPpqPosition()) { ppq = *pp; hostClock = true; }
        }
    hostPlaying.store(playing);
    const double beatsPerSample = bpm / 60.0 / sampleRate;

    const bool jumped = expectedPpq >= 0.0 && std::abs(ppq - expectedPpq) > 0.02;
    if (playing != wasPlaying || (hostClock && jumped)) {
        sendAllOff(midi, 0, soundingChannel, midiOut);
    }
    wasPlaying = playing;

    // input MIDI
    for (const auto meta : input) {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) {
            const int n = m.getNoteNumber(), v = m.getVelocity();
            if (mode == 2) { latchNote = (latchNote == n) ? -1 : n; }
            else {
                for (int i = 0; i < numHeld; ++i) if (heldNotes[i] == n) {
                    for (int j = i; j < numHeld - 1; ++j) { heldNotes[j] = heldNotes[j + 1]; heldVel[j] = heldVel[j + 1]; }
                    --numHeld; break;
                }
                if (numHeld < 32) { heldNotes[numHeld] = n; heldVel[numHeld] = v; ++numHeld; }
            }
            if (restartOn) restartOriginPpq = ppq + meta.samplePosition * beatsPerSample;
        } else if (m.isNoteOff()) {
            const int n = m.getNoteNumber();
            for (int i = 0; i < numHeld; ++i) if (heldNotes[i] == n) {
                for (int j = i; j < numHeld - 1; ++j) { heldNotes[j] = heldNotes[j + 1]; heldVel[j] = heldVel[j + 1]; }
                --numHeld; break;
            }
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) { numHeld = 0; latchNote = -1; }
    }
    if (mode != 2) latchNote = -1;

    int top = -1;
    if (mode == 2) top = latchNote; else if (numHeld > 0) top = heldNotes[numHeld - 1];
    const bool keysActive = top >= 0;
    bool active = mode == 0 ? (playing || keysActive) : keysActive;
    if (mode == 0 && !playing && !keysActive) active = false;
    if (top != prevHeldTop && top >= 0 && restartOn && prevHeldTop < 0) restartOriginPpq = ppq;
    prevHeldTop = top;

    int transposeLiveV = 0;
    if (follow && top >= 0) transposeLiveV = top - baseNote;
    transposeLive.store(transposeLiveV);

    if (prevActive && !active) { /* pending note-offs still fire naturally */ }
    prevActive = active;
    sequencerActive.store(active);

    auto st = buildSettings();
    st.transpose = juce::jlimit(-48, 48, st.transpose + transposeLiveV);
    sched.setSettings(st);

    const double beatPos = restartOn ? std::max(0.0, ppq - restartOriginPpq) : std::max(0.0, ppq);
    events.clear();
    sched.process(beatPos, beatsPerSample, numSamples, active, events);
    for (size_t i = 1; i < events.size(); ++i) {     // stable insertion sort (std::stable_sort allocates on the audio thread)
        const auto e = events[i]; size_t j = i;
        auto before = [](const rs::ScheduledEvent& a, const rs::ScheduledEvent& b) {
            if (a.sampleOffset != b.sampleOffset) return a.sampleOffset < b.sampleOffset;
            return a.type == rs::ScheduledEvent::NoteOff && b.type != rs::ScheduledEvent::NoteOff;
        };
        while (j > 0 && before(e, events[j - 1])) { events[j] = events[j - 1]; --j; }
        events[j] = e;
    }

    const bool synthOnV = pSynthOn->load() > 0.5f;
    synth.setParams(juce::roundToInt(pSynthWave->load()), pSynthCutoff->load(), pSynthRes->load(), pSynthEnv->load(),
                    pSynthDecay->load(), pSynthGlide->load(), pSynthVol->load());
    float* L = buffer.getNumChannels() > 0 ? buffer.getWritePointer(0) : nullptr;
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    float hit = lastHitLevel.load() * std::exp(-(float) numSamples / (0.12f * (float) sampleRate));
    auto renderTo = [&](int end) {
        end = juce::jlimit(pos, numSamples, end);
        if (synthOnV && L && end > pos) synth.render(L + pos, R ? R + pos : nullptr, end - pos);
        pos = end;
    };
    for (const auto& e : events) {
        renderTo(e.sampleOffset);
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.sampleOffset);
        if (e.type == rs::ScheduledEvent::Cc) {
            if (midiOut) midi.addEvent(juce::MidiMessage::controllerEvent(channel, juce::jlimit(0, 127, e.a), juce::jlimit(0, 127, e.b)), off);
            continue;
        }
        const int n = juce::jlimit(0, 127, e.a);
        if (e.type == rs::ScheduledEvent::NoteOn) {
            const int v = juce::jlimit(1, 127, e.b);
            if (midiOut) midi.addEvent(juce::MidiMessage::noteOn(channel, n, (juce::uint8) v), off);
            if (synthOnV) synth.noteOn(n, v, e.slide);
            ++sounding[(size_t) n];
            lastNoteOnStep.store(e.step);
            lastNoteOnTick.fetch_add(1);
            hit = juce::jmax(hit, (float) v / 127.0f);
        } else {
            if (sounding[(size_t) n] > 0) {
                if (midiOut) midi.addEvent(juce::MidiMessage::noteOff(channel, n), off);
                --sounding[(size_t) n];
                if (sounding[(size_t) n] == 0) synth.noteOff(n);
            }
        }
    }
    renderTo(numSamples);
    lastHitLevel.store(hit);

    // UI feedback
    playBeat.store(beatPos);
    for (int l = 0; l < rs::NumLanes; ++l) {
        if (!active) { lanePlayPos[(size_t) l].store(-1); continue; }
        const auto c = rs::laneCounterAt(st, audioPattern, l, beatPos);
        lanePlayPos[(size_t) l].store(rs::mapLaneIndex(audioPattern, l, c, st.seed));
    }

    const double adv = numSamples * beatsPerSample;
    expectedPpq = ppq + adv;
    if (!hostClock) internalPpq = ppq + adv;
}

// ---------------------------------------------------------------------------------------------
juce::AudioProcessorEditor* RiffStepProcessor::createEditor() { return new RiffStepEditor(*this); }

void RiffStepProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    auto* pe = xml->createNewChildElement("RSPATTERN");
    pe->setAttribute("data", juce::String(getPattern().toString()));
    presets.writeExtra(*xml);
    copyXmlToBinary(*xml, dest);
}

void RiffStepProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr) return;
    presets.readExtra(*xml);
    if (auto* pe = xml->getChildByName("RSPATTERN")) {
        rs::Pattern p;
        if (p.fromString(pe->getStringAttribute("data").toStdString())) setPattern(p, false);
        xml->removeChildElement(pe, true);
    }
    if (xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RiffStepProcessor(); }
