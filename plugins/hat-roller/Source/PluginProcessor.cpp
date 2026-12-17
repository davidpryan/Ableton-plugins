#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr int kCycleBeatsTable[5] = { 1, 2, 4, 8, 16 };
constexpr int kNumSteps = hat::kGridSteps;
const char* kTriggerNames[] = { "Held notes", "Fixed note", "Latch" };
const char* kSynthNames[]   = { "Closed", "Open", "Shaker", "Click" };

juce::String idn(const char* base, int i) { return juce::String(base) + juce::String(i); }
juce::ParameterID pid(const juce::String& s) { return juce::ParameterID { s, 1 }; }

using Float = juce::AudioParameterFloat;
using Int = juce::AudioParameterInt;
using Bool = juce::AudioParameterBool;
using Choice = juce::AudioParameterChoice;
using Attr = juce::AudioParameterFloatAttributes;

std::unique_ptr<Float> fp(const char* id, const char* name, float lo, float hi, float def, const char* unit = "",
                          std::function<juce::String(float, int)> text = nullptr, float interval = 0.f) {
    return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, hi, interval), def,
        Attr().withLabel(unit).withStringFromValueFunction(text));
}
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
juce::String semis(float v, int) { return juce::String(v, 1) + " st"; }
}

juce::AudioProcessorValueTreeState::ParameterLayout HatRollerProcessor::createLayout() {
    using namespace ids;
    juce::AudioProcessorValueTreeState::ParameterLayout L;

    juce::StringArray patterns, rates, feels, cycles, trig, synthTypes;
    for (int i = 0; i < (int) hat::PatternType::Count; ++i) patterns.add(hat::patternName((hat::PatternType) i));
    for (int i = 0; i < hat::kNumRates; ++i) rates.add(hat::rateName(i));
    for (int i = 0; i < hat::kNumFeels; ++i) feels.add(hat::feelName(i));
    for (int b : kCycleBeatsTable) cycles.add(juce::String(b) + (b == 1 ? " beat" : " beats"));
    for (auto* t : kTriggerNames) trig.add(t);
    for (auto* t : kSynthNames) synthTypes.add(t);

    // The first eight are the most important ones (host automation lists show them first).
    L.add(std::make_unique<Choice>(pid(pattern), "Pattern", patterns, (int) hat::PatternType::TrapRoll));
    L.add(std::make_unique<Choice>(pid(rate), "Rate", rates, 2));
    L.add(std::make_unique<Choice>(pid(feel), "Feel", feels, 0));
    L.add(std::make_unique<Choice>(pid(cycle), "Cycle", cycles, 2));
    L.add(std::make_unique<Int>(pid(velStart), "Velocity Start", 1, 127, 100));
    L.add(std::make_unique<Int>(pid(velEnd), "Velocity End", 1, 127, 100));
    L.add(fp(swing, "Swing", 0.f, 0.75f, 0.f, "%", pct));
    L.add(fp(gate, "Gate", 0.05f, 2.f, 0.5f, "x", [](float v, int) { return juce::String(v, 2) + "x"; }));

    L.add(std::make_unique<Int>(pid(ratchet), "Ratchet Count", 1, 6, 2));
    L.add(fp(gateRamp, "Gate Ramp", -1.f, 1.f, 0.f));
    L.add(fp(velCurve, "Velocity Curve", -1.f, 1.f, 0.f));
    L.add(fp(accent, "Accent", 0.f, 1.f, 0.f, "%", pct));
    L.add(fp(humVel, "Humanize Velocity", 0.f, 1.f, 0.f, "%", pct));
    L.add(fp(humTime, "Humanize Timing", 0.f, 1.f, 0.f, "%", pct));
    L.add(fp(pitchStart, "Pitch Start", -24.f, 24.f, 0.f, "st", semis));
    L.add(fp(pitchEnd, "Pitch End", -24.f, 24.f, 0.f, "st", semis));
    L.add(fp(pitchCurve, "Pitch Curve", -1.f, 1.f, 0.f));
    L.add(std::make_unique<Bool>(pid(pitchQuant), "Pitch Quantize", true));
    L.add(fp(prob, "Probability", 0.f, 1.f, 1.f, "%", pct));
    L.add(fp(density, "Density", 0.f, 1.f, 1.f, "%", pct));
    L.add(std::make_unique<Int>(pid(seed), "Seed", 1, 9999, 1));
    L.add(std::make_unique<Int>(pid(baseNote), "Base Note", 0, 127, 42));
    L.add(std::make_unique<Choice>(pid(triggerMode), "Trigger Mode", trig, 0));
    L.add(std::make_unique<Int>(pid(outChannel), "MIDI Channel", 1, 16, 1));
    L.add(std::make_unique<Bool>(pid(retrigger), "Retrigger", false));
    L.add(std::make_unique<Bool>(pid(midiOut), "MIDI Out", true));
    L.add(std::make_unique<Int>(pid(exportBars), "Export Bars", 1, 32, 4));

    L.add(std::make_unique<Bool>(pid(synthOn), "Preview Synth", true));
    L.add(fp(synthVol, "Synth Volume", 0.f, 1.f, 0.7f, "%", pct));
    L.add(fp(synthTone, "Synth Tone", 0.f, 1.f, 0.5f, "%", pct));
    L.add(fp(synthDecay, "Synth Decay", 0.f, 1.f, 0.4f, "%", pct));
    L.add(std::make_unique<Choice>(pid(synthType), "Synth Type", synthTypes, 0));

    for (int i = 0; i < kNumSteps; ++i) {
        const auto n = juce::String(i + 1);
        L.add(std::make_unique<Bool>(pid(idn("gOn", i)), "Step " + n + " On", true));
        L.add(std::make_unique<Float>(pid(idn("gVel", i)), "Step " + n + " Velocity",
                                      juce::NormalisableRange<float>(0.f, 1.f), 1.f, Attr().withStringFromValueFunction(pct)));
        L.add(std::make_unique<Int>(pid(idn("gRat", i)), "Step " + n + " Ratchet", 1, 6, 1));
    }
    return L;
}

// ---------------------------------------------------------------------------------------------
HatRollerProcessor::HatRollerProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undo, "HatRoller", createLayout()),
      presets(apvts, &undo)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { return presets.getNumFactory(); };
    programs.name  = [this] (int i) { return presets.getNames()[i]; };
    programs.load  = [this] (int i) { presets.loadIndex (i); };
    programs.currentIndex = [this] { return presets.getCurrentIndex(); };
    using namespace ids;
    pTrigger = apvts.getRawParameterValue(triggerMode);
    pBase = apvts.getRawParameterValue(baseNote);
    pChan = apvts.getRawParameterValue(outChannel);
    pRetrig = apvts.getRawParameterValue(retrigger);
    pSynthOn = apvts.getRawParameterValue(synthOn);
    pSynthVol = apvts.getRawParameterValue(synthVol);
    pSynthTone = apvts.getRawParameterValue(synthTone);
    pSynthDecay = apvts.getRawParameterValue(synthDecay);
    pSynthType = apvts.getRawParameterValue(synthType);
    pMidiOut = apvts.getRawParameterValue(midiOut);
    pCycle = apvts.getRawParameterValue(cycle);

    const juce::StringArray skip { synthOn, synthVol, synthTone, synthDecay, synthType, midiOut, outChannel,
                                   triggerMode, retrigger, baseNote, exportBars };
    for (auto* p : getParameters())
        if (auto* wp = dynamic_cast<juce::RangedAudioParameter*>(p))
            if (!skip.contains(wp->paramID))
                engineParams.push_back(apvts.getRawParameterValue(wp->paramID));
    lastEngineValues.assign(engineParams.size(), -12345.f);

    events.reserve(2048);
    sched = makeScheduler();
    for (size_t i = 0; i < engineParams.size(); ++i) lastEngineValues[i] = engineParams[i]->load();
    startTimerHz(30);
}

HatRollerProcessor::~HatRollerProcessor() {
    stopTimer();
    delete pendingSched.exchange(nullptr);
    delete retiredSched.exchange(nullptr);
}

float HatRollerProcessor::raw(const char* id) const { return apvts.getRawParameterValue(id)->load(); }

hat::Settings HatRollerProcessor::buildSettings() const {
    using namespace ids;
    hat::Settings s;
    s.pattern = (hat::PatternType) juce::jlimit(0, (int) hat::PatternType::Count - 1, juce::roundToInt(raw(pattern)));
    s.rate = juce::jlimit(0, hat::kNumRates - 1, juce::roundToInt(raw(rate)));
    s.feel = juce::jlimit(0, hat::kNumFeels - 1, juce::roundToInt(raw(feel)));
    s.cycleBeats = kCycleBeatsTable[juce::jlimit(0, 4, juce::roundToInt(raw(cycle)))];
    s.ratchetCount = juce::jlimit(1, 6, juce::roundToInt(raw(ratchet)));
    s.swing = raw(swing);
    s.gate = raw(gate);
    s.gateRamp = raw(gateRamp);
    s.velStart = juce::jlimit(1, 127, juce::roundToInt(raw(velStart)));
    s.velEnd = juce::jlimit(1, 127, juce::roundToInt(raw(velEnd)));
    s.velCurve = raw(velCurve);
    s.accent = raw(accent);
    s.humanizeVel = raw(humVel);
    s.humanizeTime = raw(humTime);
    s.pitchStart = raw(pitchStart);
    s.pitchEnd = raw(pitchEnd);
    s.pitchCurve = raw(pitchCurve);
    s.pitchQuantize = raw(pitchQuant) > 0.5f;
    s.probability = raw(prob);
    s.density = raw(density);
    s.seed = (uint32_t) juce::jmax(1, juce::roundToInt(raw(seed)));
    for (int i = 0; i < kNumSteps; ++i) {
        s.gridOn[(size_t) i] = raw(idn("gOn", i).toRawUTF8()) > 0.5f;
        s.gridVel[(size_t) i] = raw(idn("gVel", i).toRawUTF8());
        s.gridRatchet[(size_t) i] = juce::jlimit(1, 6, juce::roundToInt(raw(idn("gRat", i).toRawUTF8())));
    }
    return s;
}

std::unique_ptr<hat::Scheduler> HatRollerProcessor::makeScheduler() const {
    auto s = std::make_unique<hat::Scheduler>();
    s->setSettings(buildSettings());
    return s;
}

void HatRollerProcessor::timerCallback() {
    delete retiredSched.exchange(nullptr);
    bool changed = false;
    for (size_t i = 0; i < engineParams.size(); ++i) {
        const float v = engineParams[i]->load();
        if (v != lastEngineValues[i]) { changed = true; break; }
    }
    if (!changed || pendingSched.load() != nullptr) return;
    for (size_t i = 0; i < engineParams.size(); ++i) lastEngineValues[i] = engineParams[i]->load();
    pendingSched.store(makeScheduler().release());
}

juce::File HatRollerProcessor::createMidiExportFile() const {
    using namespace ids;
    const auto s = buildSettings();
    const int base = juce::jlimit(0, 127, juce::roundToInt(raw(baseNote)));
    const int bars = juce::jlimit(1, 32, juce::roundToInt(raw(exportBars)));
    const int cycles = juce::jmax(1, (int) std::ceil(bars * 4.0 / s.cycleBeats));
    const auto data = hat::exportMidiFile(s, base, cycles, lastBpm.load());
    auto clean = [](juce::String t) { return t.replaceCharacters("/ .", "-__").retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_"); };
    const juce::String name = "HatRoller_" + clean(hat::patternName(s.pattern)) + "_" + clean(hat::rateName(s.rate)) + ".mid";
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("HatRoller");
    dir.createDirectory();
    auto f = dir.getChildFile(name);
    f.replaceWithData(data.data(), data.size());
    return f;
}

void HatRollerProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    internalPpq = 0; expectedPpq = -1; wasPlaying = false;
    numHeld = 0; latchNote = -1; prevHeld = -1;
    sounding.fill(0);
    events.clear();
    if (sched) sched->reset();
}

bool HatRollerProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void HatRollerProcessor::sendAllOff(juce::MidiBuffer& midi, int sample, int channel, bool send) {
    for (int n = 0; n < 128; ++n) {
        if (sounding[(size_t) n] > 0) {
            if (send) midi.addEvent(juce::MidiMessage::noteOff(channel, n), sample);
            synth.noteOff(n);
            sounding[(size_t) n] = 0;
        }
    }
    activeNote.store(-1);
}

void HatRollerProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    juce::MidiBuffer input;            // note: swap is allocation-free (just exchanges storage)
    input.swapWith(midi);

    const bool midiOut = pMidiOut->load() > 0.5f;
    const int channel = juce::jlimit(1, 16, juce::roundToInt(pChan->load()));
    const int mode = juce::jlimit(0, 2, juce::roundToInt(pTrigger->load()));
    const bool retrig = pRetrig->load() > 0.5f;
    const bool emit = midiOut;

    // channel change or MIDI out toggled off: release what we have outstanding on the old settings
    if (channel != soundingChannel || (!midiOut && prevMidiOut)) {
        sendAllOff(midi, 0, soundingChannel, prevMidiOut);
        soundingChannel = channel;
    }
    prevMidiOut = midiOut;

    // swap in a freshly generated scheduler (built on the message thread)
    if (auto* p = pendingSched.exchange(nullptr)) {
        sendAllOff(midi, 0, soundingChannel, emit);
        auto* old = sched.release();
        sched.reset(p);
        retiredSched.store(old);
    }

    // ---- host position ----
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
    const double bps = bpm / 60.0;
    const double beatsPerSample = bps / sampleRate;

    const bool jumped = expectedPpq >= 0.0 && std::abs(ppq - expectedPpq) > 0.02;
    if (playing != wasPlaying || (hostClock && jumped)) {
        sendAllOff(midi, 0, soundingChannel, emit);
        sched->reset();
        prevHeld = -1;
    }
    wasPlaying = playing;

    // ---- input MIDI ----
    for (const auto meta : input) {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) {
            const int n = m.getNoteNumber(), v = m.getVelocity();
            if (mode == 2) {
                if (latchNote == n) latchNote = -1; else { latchNote = n; latchVel = v; }
            } else {
                for (int i = 0; i < numHeld; ++i) if (heldNotes[i] == n) { // move to top
                    for (int j = i; j < numHeld - 1; ++j) { heldNotes[j] = heldNotes[j + 1]; heldVel[j] = heldVel[j + 1]; }
                    --numHeld; break;
                }
                if (numHeld < 32) { heldNotes[numHeld] = n; heldVel[numHeld] = v; ++numHeld; }
            }
            if (retrig) cycleOriginPpq = ppq + meta.samplePosition * beatsPerSample;
        } else if (m.isNoteOff()) {
            const int n = m.getNoteNumber();
            for (int i = 0; i < numHeld; ++i) if (heldNotes[i] == n) {
                for (int j = i; j < numHeld - 1; ++j) { heldNotes[j] = heldNotes[j + 1]; heldVel[j] = heldVel[j + 1]; }
                --numHeld; break;
            }
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
            numHeld = 0; latchNote = -1;
        }
    }
    if (mode != 2) latchNote = -1;

    int held = -1, vel = 100;
    if (mode == 0 || (mode == 1 && !playing)) { if (numHeld > 0) { held = heldNotes[numHeld - 1]; vel = heldVel[numHeld - 1]; } }
    else if (mode == 1) { held = juce::jlimit(0, 127, juce::roundToInt(pBase->load())); vel = 100; }
    else if (latchNote >= 0) { held = latchNote; vel = latchVel; }
    if (held != prevHeld && retrig && held >= 0) cycleOriginPpq = ppq;
    prevHeld = held;

    // ---- generate ----
    events.clear();
    sched->process(ppq, beatsPerSample, numSamples, held, vel, retrig, events);
    std::sort(events.begin(), events.end(), [](const hat::ScheduledNote& a, const hat::ScheduledNote& b) {
        if (a.sampleOffset != b.sampleOffset) return a.sampleOffset < b.sampleOffset;
        return !a.noteOn && b.noteOn; // note-offs first
    });

    // ---- render ----
    const bool synthOn = pSynthOn->load() > 0.5f;
    synth.setParams(juce::roundToInt(pSynthType->load()), pSynthTone->load(), pSynthDecay->load(), pSynthVol->load());
    float* L = buffer.getNumChannels() > 0 ? buffer.getWritePointer(0) : nullptr;
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    float hit = lastHitLevel.load();
    hit *= std::exp(-(float) numSamples / (0.12f * (float) sampleRate));
    auto renderTo = [&](int end) {
        end = juce::jlimit(pos, numSamples, end);
        if (synthOn && L && end > pos) synth.render(L + pos, R ? R + pos : nullptr, end - pos);
        pos = end;
    };
    for (const auto& e : events) {
        renderTo(e.sampleOffset);
        const int n = juce::jlimit(0, 127, e.note);
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.sampleOffset);
        if (e.noteOn) {
            const int v = juce::jlimit(1, 127, e.velocity);
            if (emit) midi.addEvent(juce::MidiMessage::noteOn(channel, n, (juce::uint8) v), off);
            if (synthOn) synth.noteOn(n, v);
            ++sounding[(size_t) n];
            activeNote.store(n);
            hit = juce::jmax(hit, v / 127.0f);
        } else {
            if (emit) midi.addEvent(juce::MidiMessage::noteOff(channel, n), off);
            synth.noteOff(n);
            if (sounding[(size_t) n] > 0) --sounding[(size_t) n];
            if (activeNote.load() == n && sounding[(size_t) n] == 0) activeNote.store(-1);
        }
    }
    renderTo(numSamples);
    lastHitLevel.store(hit);

    // ---- UI position ----
    const double cb = kCycleBeatsTable[juce::jlimit(0, 4, juce::roundToInt(pCycle->load()))];
    double rel = ppq - (retrig ? cycleOriginPpq : 0.0);
    rel = std::fmod(rel, cb); if (rel < 0) rel += cb;
    cyclePosition.store((float) (rel / cb));

    // ---- advance clocks ----
    const double adv = numSamples * beatsPerSample;
    expectedPpq = ppq + adv;
    if (!hostClock) internalPpq = ppq + adv;
}

// ---------------------------------------------------------------------------------------------
juce::AudioProcessorEditor* HatRollerProcessor::createEditor() { return new HatRollerEditor(*this); }

void HatRollerProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    presets.writeExtra(*xml);
    copyXmlToBinary(*xml, dest);
}

void HatRollerProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr) return;
    presets.readExtra(*xml);   // also strips our meta children
    if (xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
    timerCallback();           // pick up new settings right away
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HatRollerProcessor(); }
