#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace {
const char* kTriggerNames[] = { "Host", "Free run", "While held", "Latch" };
const char* kWaveNames[]    = { "Sine", "Triangle", "Soft saw", "Pad" };

juce::ParameterID pid(const juce::String& s) { return juce::ParameterID { s, 1 }; }
using Float = juce::AudioParameterFloat;
using Int = juce::AudioParameterInt;
using Bool = juce::AudioParameterBool;
using Choice = juce::AudioParameterChoice;
using Attr = juce::AudioParameterFloatAttributes;

std::unique_ptr<Float> fp(const juce::String& id, const juce::String& name, float lo, float hi, float def,
                          std::function<juce::String(float, int)> text = nullptr) {
    return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, hi), def,
                                   Attr().withStringFromValueFunction(text));
}
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
juce::StringArray arr(const char* const* a, int n) { juce::StringArray s; for (int i = 0; i < n; ++i) s.add(a[i]); return s; }
}

juce::AudioProcessorValueTreeState::ParameterLayout DriftProcessor::createLayout() {
    using namespace ids;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    juce::StringArray scales, roots, rates, shapes;
    for (int i = 0; i < dg::kNumScales; ++i) scales.add(dg::scaleName(i));
    for (int i = 0; i < 12; ++i) roots.add(dg::noteName(i));
    for (int i = 0; i < dg::kNumRates; ++i) rates.add(dg::rateName(i));
    for (int i = 0; i < dg::kNumShapes; ++i) shapes.add(dg::shapeName(i));

    // host automation slots 1-8: density of each loop, scale, root, chance, transpose
    for (int i = 0; i < dg::kNumLoops; ++i)
        L.add(fp(loopId(i, key::dens), "Loop " + juce::String(i + 1) + " Density", 0.f, 1.f, dg::defaultLoop(i).density, pct));
    L.add(std::make_unique<Choice>(pid(scale), "Scale", scales, 7));
    L.add(std::make_unique<Choice>(pid(root), "Root", roots, 0));
    L.add(fp(chance, "Chance", 0.f, 1.f, 1.f, pct));
    L.add(std::make_unique<Int>(pid(transpose), "Transpose", -24, 24, 0));
    L.add(std::make_unique<Int>(pid(seed), "Seed", 1, 9999, 1));
    L.add(fp(humVel, "Humanize Velocity", 0.f, 1.f, 0.f, pct));
    L.add(fp(humTime, "Humanize Timing", 0.f, 1.f, 0.f, pct));

    juce::StringArray trig; for (auto* t : kTriggerNames) trig.add(t);
    L.add(std::make_unique<Choice>(pid(triggerMode), "Trigger Mode", trig, 0));
    L.add(std::make_unique<Bool>(pid(followMidi), "Follow MIDI Notes", true));
    L.add(std::make_unique<Int>(pid(baseNote), "Base Note", 0, 127, 60));
    L.add(std::make_unique<Bool>(pid(midiOut), "MIDI Out", true));
    L.add(std::make_unique<Int>(pid(exportBars), "Export Bars", 1, 64, 8));

    for (int i = 0; i < dg::kNumLoops; ++i) {
        const auto d = dg::defaultLoop(i);
        const juce::String n = "Loop " + juce::String(i + 1) + " ";
        L.add(std::make_unique<Bool>(pid(loopId(i, key::on)), n + "On", d.on));
        L.add(std::make_unique<Int>(pid(loopId(i, key::len)), n + "Length", 1, dg::kMaxLen, d.length));
        L.add(std::make_unique<Choice>(pid(loopId(i, key::rate)), n + "Rate", rates, d.rate));
        L.add(std::make_unique<Int>(pid(loopId(i, key::oct)), n + "Octave", -3, 3, d.octave));
        L.add(std::make_unique<Choice>(pid(loopId(i, key::shape)), n + "Field Shape", shapes, d.shape));
        L.add(fp(loopId(i, key::depth), n + "Field Depth", 0.f, 1.f, d.depth, pct));
        L.add(std::make_unique<Int>(pid(loopId(i, key::eucP)), n + "Euclid Pulses", 0, dg::kMaxLen, d.euclidPulses));
        L.add(std::make_unique<Int>(pid(loopId(i, key::eucR)), n + "Euclid Rotation", 0, dg::kMaxLen - 1, d.euclidRot));
        L.add(fp(loopId(i, key::eucMix), n + "Euclid Mix", 0.f, 1.f, d.euclidMix, pct));
        L.add(fp(loopId(i, key::noteLen), n + "Note Length", 0.1f, 16.f, d.noteLen,
                 [](float v, int) { return juce::String(v, 1) + " steps"; }));
        L.add(std::make_unique<Int>(pid(loopId(i, key::vel)), n + "Velocity", 1, 127, d.velocity));
        L.add(fp(loopId(i, key::velVar), n + "Velocity Variation", 0.f, 1.f, d.velVar, pct));
        L.add(fp(loopId(i, key::drift), n + "Drift", 0.f, 1.f, d.drift, pct));
        L.add(std::make_unique<Int>(pid(loopId(i, key::low)), n + "Low Degree", -14, 0, d.low));
        L.add(std::make_unique<Int>(pid(loopId(i, key::high)), n + "High Degree", 0, 14, d.high));
        L.add(fp(loopId(i, key::chord), n + "Chord Tone Bias", 0.f, 1.f, d.chordBias, pct));
        L.add(std::make_unique<Int>(pid(loopId(i, key::phase)), n + "Phase", 0, dg::kMaxLen - 1, d.phase));
        L.add(std::make_unique<Int>(pid(loopId(i, key::chan)), n + "MIDI Channel", 1, 16, d.channel));
    }

    L.add(std::make_unique<Bool>(pid(synthOn), "Preview Synth", true));
    L.add(fp(synthVol, "Synth Volume", 0.f, 1.f, 0.6f, pct));
    L.add(std::make_unique<Choice>(pid(synthWave), "Synth Wave", arr(kWaveNames, 4), 3));
    L.add(fp(synthAttack, "Synth Attack", 0.f, 1.f, 0.45f, pct));
    L.add(fp(synthRelease, "Synth Release", 0.f, 1.f, 0.55f, pct));
    L.add(fp(synthCutoff, "Synth Cutoff", 0.f, 1.f, 0.55f, pct));
    L.add(fp(synthSpace, "Synth Space", 0.f, 1.f, 0.4f, pct));
    return L;
}

// ---------------------------------------------------------------------------------------------
DriftProcessor::DriftProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undo, "DriftGenerator", createLayout()),
      presets(apvts, *this, &undo),
      events(std::make_unique<dg::EventList>())
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { return presets.getNumFactory(); };
    programs.name  = [this] (int i) { return presets.getNames()[i]; };
    programs.load  = [this] (int i) { presets.loadIndex (i); };
    programs.currentIndex = [this] { return presets.getCurrentIndex(); };
    using namespace ids;
    for (int i = 0; i < dg::kNumLoops; ++i)
        for (int k = 0; k < kNumKeys; ++k)
            lp[(size_t) i][(size_t) k] = apvts.getRawParameterValue(loopId(i, kKeys[k]));
    pScale = apvts.getRawParameterValue(scale);
    pRoot = apvts.getRawParameterValue(root);
    pChance = apvts.getRawParameterValue(chance);
    pTranspose = apvts.getRawParameterValue(transpose);
    pSeed = apvts.getRawParameterValue(seed);
    pHumVel = apvts.getRawParameterValue(humVel);
    pHumTime = apvts.getRawParameterValue(humTime);
    pTrigger = apvts.getRawParameterValue(triggerMode);
    pFollow = apvts.getRawParameterValue(followMidi);
    pBase = apvts.getRawParameterValue(baseNote);
    pMidiOut = apvts.getRawParameterValue(midiOut);
    pExportBars = apvts.getRawParameterValue(exportBars);
    pSynthOn = apvts.getRawParameterValue(synthOn);
    pSynthVol = apvts.getRawParameterValue(synthVol);
    pSynthWave = apvts.getRawParameterValue(synthWave);
    pSynthAttack = apvts.getRawParameterValue(synthAttack);
    pSynthRelease = apvts.getRawParameterValue(synthRelease);
    pSynthCutoff = apvts.getRawParameterValue(synthCutoff);
    pSynthSpace = apvts.getRawParameterValue(synthSpace);
    for (int i = 0; i < dg::kNumLoops; ++i) { loopPos[(size_t) i].store(-1); loopHitStep[(size_t) i].store(-1); loopHitTick[(size_t) i].store(0); }
}

DriftProcessor::~DriftProcessor() = default;

dg::Settings DriftProcessor::buildSettings() const {
    dg::Settings s;
    s.scale = juce::jlimit(0, dg::kNumScales - 1, juce::roundToInt(pScale->load()));
    s.root = juce::jlimit(0, 11, juce::roundToInt(pRoot->load()));
    s.transpose = juce::roundToInt(pTranspose->load());
    s.seed = (uint32_t) juce::jmax(1, juce::roundToInt(pSeed->load()));
    s.chance = pChance->load();
    s.humVel = pHumVel->load();
    s.humTime = pHumTime->load();
    for (int i = 0; i < dg::kNumLoops; ++i) {
        const auto& p = lp[(size_t) i];
        auto& l = s.loops[(size_t) i];
        auto f = [&](int k) { return p[(size_t) k]->load(); };
        auto n = [&](int k) { return juce::roundToInt(p[(size_t) k]->load()); };
        l.on = f(ids::kOn) > 0.5f;
        l.length = juce::jlimit(1, dg::kMaxLen, n(ids::kLen));
        l.rate = juce::jlimit(0, dg::kNumRates - 1, n(ids::kRate));
        l.octave = juce::jlimit(-3, 3, n(ids::kOct));
        l.density = f(ids::kDens);
        l.shape = juce::jlimit(0, dg::kNumShapes - 1, n(ids::kShape));
        l.depth = f(ids::kDepth);
        l.euclidPulses = n(ids::kEucP);
        l.euclidRot = n(ids::kEucR);
        l.euclidMix = f(ids::kEucMix);
        l.noteLen = f(ids::kNoteLen);
        l.velocity = juce::jlimit(1, 127, n(ids::kVel));
        l.velVar = f(ids::kVelVar);
        l.drift = f(ids::kDrift);
        l.low = n(ids::kLow);
        l.high = n(ids::kHigh);
        l.chordBias = f(ids::kChord);
        l.phase = juce::jlimit(0, dg::kMaxLen - 1, n(ids::kPhase));
        l.channel = juce::jlimit(1, 16, n(ids::kChan));
    }
    return s;
}

static uint32_t freshSeed() { return (uint32_t) (juce::Random::getSystemRandom().nextInt(9998) + 1); }

void DriftProcessor::rerollSeed() {
    if (auto* p = apvts.getParameter(ids::seed)) {
        undo.beginNewTransaction("Reseed");
        p->setValueNotifyingHost(p->convertTo0to1((float) freshSeed()));
    }
}

void DriftProcessor::reseedLoop(int loop) {
    loop = juce::jlimit(0, dg::kNumLoops - 1, loop);
    undo.beginNewTransaction("Reseed loop");
    // A loop's phrase is a function of (seed, loop, step). Shifting its phase by a random amount and bumping its
    // drift re-presents the same seed from a different place, without touching the other three loops.
    if (auto* p = apvts.getParameter(ids::loopId(loop, ids::key::phase)))
        p->setValueNotifyingHost(p->convertTo0to1((float) juce::Random::getSystemRandom().nextInt(dg::kMaxLen)));
}

juce::File DriftProcessor::createMidiExportFile() const {
    const auto s = buildSettings();
    const int bars = juce::jlimit(1, 64, juce::roundToInt(pExportBars->load()));
    const auto data = dg::exportMidi(s, bars, lastBpm.load());
    juce::String scaleName = juce::String(dg::scaleName(s.scale)).retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ");
    juce::String name = "DriftGenerator_" + juce::String(dg::noteName(s.root)).replace("#", "s") + "_" + scaleName + "_"
                      + juce::String((int) s.seed) + ".mid";
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("DriftGenerator");
    dir.createDirectory();
    auto f = dir.getChildFile(name);
    f.replaceWithData(data.data(), data.size());
    return f;
}

// ---- audio ----
void DriftProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    internalPpq = 0; expectedPpq = -1; wasPlaying = false; wasRunning = false;
    numHeld = 0; latchNote = -1;
    events->clear();
    sched.reset();
}

bool DriftProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DriftProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    juce::MidiBuffer input;
    input.swapWith(midi);

    const bool midiOut = pMidiOut->load() > 0.5f;
    const int mode = juce::jlimit(0, 3, juce::roundToInt(pTrigger->load()));
    const bool follow = pFollow->load() > 0.5f;
    const int baseNote = juce::jlimit(0, 127, juce::roundToInt(pBase->load()));
    const bool synthOnV = pSynthOn->load() > 0.5f;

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

    events->clear();

    // Turning MIDI out off, or a transport jump / start / stop, releases everything that is sounding.
    const bool jumped = expectedPpq >= 0.0 && hostClock && std::abs(ppq - expectedPpq) > 0.02;
    bool needOff = (!midiOut && prevMidiOut) || playing != wasPlaying || jumped || mode != lastMode;
    prevMidiOut = midiOut;
    lastMode = mode;
    wasPlaying = playing;
    if (needOff) sched.allOff(0, *events);

    // input MIDI: held notes / latch
    for (const auto meta : input) {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) {
            const int n = m.getNoteNumber();
            if (mode == 3) { latchNote = (latchNote == n) ? -1 : n; }
            else {
                for (int i = 0; i < numHeld; ++i) if (heldNotes[i] == n) {
                    for (int j = i; j < numHeld - 1; ++j) heldNotes[j] = heldNotes[j + 1];
                    --numHeld; break;
                }
                if (numHeld < 32) heldNotes[numHeld++] = n;
            }
        } else if (m.isNoteOff()) {
            const int n = m.getNoteNumber();
            for (int i = 0; i < numHeld; ++i) if (heldNotes[i] == n) {
                for (int j = i; j < numHeld - 1; ++j) heldNotes[j] = heldNotes[j + 1];
                --numHeld; break;
            }
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) { numHeld = 0; latchNote = -1; }
    }
    if (mode != 3) latchNote = -1;

    int top = -1;
    if (mode == 3) top = latchNote; else if (numHeld > 0) top = heldNotes[numHeld - 1];
    const bool keysActive = top >= 0;
    bool active;
    switch (mode) {
        case 0:  active = playing || keysActive; break;     // Host
        case 1:  active = true; break;                       // Free run
        default: active = keysActive; break;                 // While held / Latch
    }
    if (!active && wasRunning) sched.allOff(0, *events);     // release the held notes when playing stops
    wasRunning = active;
    running.store(active);

    const int transposeLiveV = (follow && top >= 0) ? top - baseNote : 0;
    transposeLive.store(transposeLiveV);

    auto st = buildSettings();
    st.transpose = juce::jlimit(-48, 48, st.transpose + transposeLiveV);

    const double beatPos = std::max(0.0, ppq);
    sched.process(st, beatPos, beatsPerSample, numSamples, active, *events);

    synth.setParams(juce::roundToInt(pSynthWave->load()), pSynthAttack->load(), pSynthRelease->load(), pSynthCutoff->load(),
                    pSynthSpace->load(), pSynthVol->load());
    // The preview synth must follow every event at its sample position, so render in slices between events.
    float* L = buffer.getNumChannels() > 0 ? buffer.getWritePointer(0) : nullptr;
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    // MIDI first (cheap), then synth events interleaved with rendering.
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[i];
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.sampleOffset);
        if (synthOnV && L != nullptr && off > pos) { synth.render(L + pos, R ? R + pos : nullptr, off - pos); pos = off; }
        if (e.type == dg::Event::NoteOn) {
            if (midiOut) midi.addEvent(juce::MidiMessage::noteOn((int) e.channel, (int) e.note, (juce::uint8) e.velocity), off);
            if (synthOnV) synth.noteOn(e.note, e.velocity);
            const auto l = (size_t) juce::jlimit(0, dg::kNumLoops - 1, (int) e.loop);
            loopHitStep[l].store(e.step);
            loopHitTick[l].fetch_add(1);
        } else {
            if (midiOut) midi.addEvent(juce::MidiMessage::noteOff((int) e.channel, (int) e.note), off);
            synth.noteOff(e.note);
        }
    }
    if (synthOnV && L != nullptr && pos < numSamples) synth.render(L + pos, R ? R + pos : nullptr, numSamples - pos);
    if (!synthOnV) synth.allNotesOff();

    // UI feedback
    playBeat.store(beatPos);
    for (int i = 0; i < dg::kNumLoops; ++i) {
        const auto& l = st.loops[(size_t) i];
        if (!active || !l.on) { loopPos[(size_t) i].store(-1); continue; }
        const double sb = dg::rateBeats(l.rate);
        const int64_t idx = (int64_t) std::floor(beatPos / sb) + l.phase;
        loopPos[(size_t) i].store((int) (idx % l.length));
    }

    const double adv = numSamples * beatsPerSample;
    expectedPpq = ppq + adv;
    if (!hostClock) internalPpq = ppq + adv;
}

// ---------------------------------------------------------------------------------------------
juce::AudioProcessorEditor* DriftProcessor::createEditor() { return new DriftEditor(*this); }

void DriftProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    presets.writeExtra(*xml);
    copyXmlToBinary(*xml, dest);
}

void DriftProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr) return;
    presets.readExtra(*xml);
    if (xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DriftProcessor(); }
