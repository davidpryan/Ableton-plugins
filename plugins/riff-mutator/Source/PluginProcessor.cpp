#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <cmath>

namespace {
juce::ParameterID pid(const char* s) { return juce::ParameterID { s, 1 }; }
using Int = juce::AudioParameterInt;
using Bool = juce::AudioParameterBool;
using Choice = juce::AudioParameterChoice;
using Float = juce::AudioParameterFloat;

std::unique_ptr<Float> pc(const char* id, const char* name, float lo, float hi, float def) {
    return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, hi), def,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction(
            [](float v, int) { return juce::String(juce::roundToInt(v)) + "%"; }));
}
const int kEvolve[] = { 0, 1, 2, 4, 8, 16 };
const char* const kAmountIds[7] = { "rhythm", "pitch", "octave", "order", "density", "length", "accent" };
}

juce::AudioProcessorValueTreeState::ParameterLayout MutatorProcessor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    juce::StringArray scales, roots, accentChannels { "Same" };
    for (int i = 0; i < rm::kNumScales; ++i) scales.add(rm::scaleName(i));
    for (int i = 0; i < 12; ++i) roots.add(rm::noteName(i));
    for (int i = 1; i <= 16; ++i) accentChannels.add(juce::String(i));

    L.add(std::make_unique<Choice>(pid("slot"), "Pattern Slot", juce::StringArray { "1", "2", "3", "4", "5", "6", "7", "8" }, 0));
    L.add(std::make_unique<Int>(pid("seed"), "Variation Seed", 1, 9999, 1));
    L.add(pc("stray", "Stray", 0.f, 200.f, 100.f));
    L.add(pc("rhythm", "Rhythm", 0.f, 100.f, 25.f));
    L.add(pc("pitch", "Pitch", 0.f, 100.f, 30.f));
    L.add(pc("octave", "Octave", 0.f, 100.f, 10.f));
    L.add(pc("order", "Note Order", 0.f, 100.f, 20.f));
    L.add(pc("density", "Density", -100.f, 100.f, 0.f));
    L.add(pc("length", "Note Length", 0.f, 100.f, 15.f));
    L.add(pc("accent", "Accent", 0.f, 100.f, 30.f));
    L.add(std::make_unique<Choice>(pid("anchor"), "Protect", juce::StringArray { "Nothing", "First note", "Notes on the beat" }, 1));
    L.add(std::make_unique<Choice>(pid("root"), "Key", roots, 0));
    L.add(std::make_unique<Choice>(pid("scale"), "Scale Lock", scales, 0));
    L.add(std::make_unique<Choice>(pid("evolve"), "Auto Mutate",
                                   juce::StringArray { "Off", "Every loop", "Every 2 loops", "Every 4 loops", "Every 8 loops", "Every 16 loops" }, 0));
    L.add(pc("gate", "Gate Length", 10.f, 200.f, 100.f));
    L.add(pc("velocity", "Velocity Scale", 10.f, 200.f, 100.f));
    L.add(std::make_unique<Int>(pid("shift"), "Shift Steps", -32, 32, 0));
    L.add(std::make_unique<Int>(pid("transpose"), "Transpose", -36, 36, 0));
    L.add(std::make_unique<Choice>(pid("run"), "Run Mode",
                                   juce::StringArray { "Live transport", "Transport + held key", "Held key", "Free run" }, 0));
    L.add(std::make_unique<Bool>(pid("keytrans"), "Keys Transpose", false));
    L.add(std::make_unique<Bool>(pid("keyvel"), "Keys Scale Velocity", false));
    L.add(std::make_unique<Bool>(pid("quantise"), "Record Quantise", true));
    L.add(std::make_unique<Int>(pid("channel"), "MIDI Channel", 1, 16, 1));
    L.add(std::make_unique<Choice>(pid("accentch"), "Accent Channel", accentChannels, 0));
    L.add(std::make_unique<Int>(pid("cc1"), "Random CC 1", 0, 119, 0));
    L.add(std::make_unique<Int>(pid("cc2"), "Random CC 2", 0, 119, 0));
    L.add(std::make_unique<Bool>(pid("bipolar"), "Random CC Centred", false));
    L.add(std::make_unique<Bool>(pid("midiout"), "MIDI Out", true));
    L.add(std::make_unique<Int>(pid("exportloops"), "Export Loops", 1, 16, 1));
    L.add(std::make_unique<Bool>(pid("synth"), "Preview Synth", true));
    L.add(pc("synthvol", "Synth Volume", 0.f, 100.f, 60.f));
    L.add(std::make_unique<Choice>(pid("synthwave"), "Synth Wave", juce::StringArray { "Sine", "Triangle", "Soft saw", "Pad" }, 2));
    L.add(pc("synthattack", "Synth Attack", 0.f, 100.f, 2.f));
    L.add(pc("synthrelease", "Synth Release", 0.f, 100.f, 22.f));
    L.add(pc("synthcutoff", "Synth Cutoff", 0.f, 100.f, 60.f));
    L.add(pc("synthspace", "Synth Space", 0.f, 100.f, 20.f));
    return L;
}

MutatorProcessor::MutatorProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "RiffMutator", createLayout()),
      shared(std::make_unique<rm::Bank>()), playBank(std::make_unique<rm::Bank>()),
      events(std::make_unique<rm::EventList>()), scratch(std::make_unique<rm::EventList>())
{
    // Factory riffs as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [] { return numFactoryPresets(); };
    programs.name = [](int i) { return juce::String(factoryPreset(i).name); };
    programs.load = [this](int i) { loadPreset(i); };
    programs.currentIndex = [this] { return presetIndex; };
    loadPreset(0);
    undoStack.clear();
}

int MutatorProcessor::selectedSlot() const { return juce::roundToInt(apvts.getRawParameterValue("slot")->load()); }

void MutatorProcessor::setValue(const juce::String& id, float value) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(value));
        p->endChangeGesture();
    }
}

rm::Amounts MutatorProcessor::amounts() const {
    auto v = [this](const char* id) { return (double) apvts.getRawParameterValue(id)->load(); };
    rm::Amounts a;
    a.rhythm = v("rhythm") / 100.0;
    a.pitch = v("pitch") / 100.0;
    a.octave = v("octave") / 100.0;
    a.order = v("order") / 100.0;
    a.density = v("density") / 100.0;
    a.length = v("length") / 100.0;
    a.accent = v("accent") / 100.0;
    a.stray = v("stray") / 100.0;
    a.anchor = juce::roundToInt(v("anchor"));
    a.root = juce::roundToInt(v("root"));
    a.scale = juce::roundToInt(v("scale"));
    return a;
}

rm::PlaySettings MutatorProcessor::playSettings() const {
    auto v = [this](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    auto i = [&v](const char* id) { return juce::roundToInt(v(id)); };
    rm::PlaySettings s;
    s.gate = v("gate") / 100.0;
    s.velocityScale = v("velocity") / 100.0;
    s.shift = i("shift");
    s.transpose = i("transpose");
    s.channel = i("channel");
    s.accentChannel = i("accentch");
    s.cc1 = i("cc1");
    s.cc2 = i("cc2");
    s.bipolar = v("bipolar") > 0.5f;
    s.evolve = kEvolve[juce::jlimit(0, 5, i("evolve"))];
    s.seed = (uint32_t) i("seed");
    return s;
}

uint32_t MutatorProcessor::shownSeed() const {
    return running.load() ? playSeed.load() : (uint32_t) juce::roundToInt(apvts.getRawParameterValue("seed")->load());
}

// ---- pattern data ----
std::unique_ptr<rm::Bank> MutatorProcessor::snapshot() const {
    auto b = std::make_unique<rm::Bank>();
    const juce::SpinLock::ScopedLockType sl(lock);
    *b = *shared;
    return b;
}
void MutatorProcessor::checkpoint() {
    undoStack.push_back(snapshot());
    if (undoStack.size() > 64) undoStack.erase(undoStack.begin());
    redoStack.clear();
}
void MutatorProcessor::modify(const std::function<void(rm::Bank&)>& fn) {
    auto b = snapshot();
    fn(*b);
    const juce::SpinLock::ScopedLockType sl(lock);
    *shared = *b;
    ++version;
}
void MutatorProcessor::editSlot(const std::function<void(rm::Pattern&)>& fn) {
    const int slot = selectedSlot();
    edit([&](rm::Bank& b) { fn(b.slot[(size_t) slot]); });
}
void MutatorProcessor::undo() {
    if (undoStack.empty()) return;
    redoStack.push_back(snapshot());
    auto b = std::move(undoStack.back());
    undoStack.pop_back();
    modify([&b](rm::Bank& dst) { dst = *b; });
}
void MutatorProcessor::redo() {
    if (redoStack.empty()) return;
    undoStack.push_back(snapshot());
    auto b = std::move(redoStack.back());
    redoStack.pop_back();
    modify([&b](rm::Bank& dst) { dst = *b; });
}

// ---- mutation ----
void MutatorProcessor::setMutating(bool on) {
    const int slot = selectedSlot();
    if (snapshot()->slot[(size_t) slot].mutate == on) return;
    modify([slot, on](rm::Bank& b) { b.slot[(size_t) slot].mutate = on; });
}
void MutatorProcessor::stepSeed(int delta) {
    const int seed = juce::roundToInt(apvts.getRawParameterValue("seed")->load());
    setValue("seed", (float) ((seed - 1 + delta + 9999) % 9999 + 1));
}
void MutatorProcessor::mutateAgain() {
    if (!snapshot()->slot[(size_t) selectedSlot()].mutate) setMutating(true);
    else stepSeed(1);
}
int MutatorProcessor::nextFreeSlot() const {
    const auto b = snapshot();
    const int from = selectedSlot();
    for (int i = 1; i < rm::kSlots; ++i)
        if (b->slot[(size_t) ((from + i) % rm::kSlots)].notes.n == 0) return (from + i) % rm::kSlots;
    return -1;
}
void MutatorProcessor::keepInSlot(int slot) {
    if (slot < 0 || slot >= rm::kSlots) return;
    const int from = selectedSlot();
    const auto seed = shownSeed();
    const auto a = amounts();
    edit([&](rm::Bank& b) {
        rm::Pattern kept = b.slot[(size_t) from];
        auto notes = std::make_unique<rm::NoteList>();
        rm::mutate(kept, a, seed, *notes);
        kept.notes = *notes;
        kept.mutate = false;
        b.slot[(size_t) slot] = kept;
    });
}

// ---- recording ----
void MutatorProcessor::setRecordMode(int mode) {
    if (mode != RecordOff && recMode.load() == RecordOff) {
        checkpoint();                                   // one undo removes the whole take
        setMutating(false);                             // hear exactly what you play
    }
    const juce::SpinLock::ScopedLockType sl(lock);
    recorder.reset();
    cursor = 0;
    recMode = mode;
}
void MutatorProcessor::recordRest() {
    const int slot = selectedSlot();
    const juce::SpinLock::ScopedLockType sl(lock);
    recorder.rest(shared->slot[(size_t) slot]);
    cursor = recorder.cursor();
    ++version;
}
void MutatorProcessor::recordTie() {
    const int slot = selectedSlot();
    const juce::SpinLock::ScopedLockType sl(lock);
    recorder.tie(shared->slot[(size_t) slot]);
    cursor = recorder.cursor();
    ++version;
}
void MutatorProcessor::recordDelete() {
    const int slot = selectedSlot();
    const juce::SpinLock::ScopedLockType sl(lock);
    recorder.deleteLast(shared->slot[(size_t) slot]);
    cursor = recorder.cursor();
    ++version;
}
void MutatorProcessor::clearSlot() {
    editSlot([](rm::Pattern& p) { p.notes.clear(); p.mutate = false; });
    const juce::SpinLock::ScopedLockType sl(lock);
    recorder.reset();
    cursor = 0;
}

// Audio thread. Notes are queued and written as soon as the lock is free.
void MutatorProcessor::handleRecording(const juce::MidiBuffer& input, double beat, double bps) {
    const int mode = recMode.load();
    if (mode != RecordOff)
        for (const auto meta : input) {
            const auto m = meta.getMessage();
            if ((m.isNoteOn() || m.isNoteOff()) && recQueued < (int) recQueue.size())
                recQueue[(size_t) recQueued++] = { m.getNoteNumber(), m.getVelocity(), meta.samplePosition, m.isNoteOn() };
        }
    if (mode == RecordOff) recQueued = 0;
    if (recQueued == 0) return;
    const juce::SpinLock::ScopedTryLockType sl(lock);
    if (!sl.isLocked()) return;
    const bool quantise = apvts.getRawParameterValue("quantise")->load() > 0.5f;
    for (int i = 0; i < recQueued; ++i) {
        const auto& e = recQueue[(size_t) i];
        if (mode == RecordStep) {
            auto& p = shared->slot[(size_t) selectedSlot()];
            if (e.on) recorder.stepOn(p, e.note, e.velocity);
            else recorder.stepOff(p, e.note);
            cursor = recorder.cursor();
        } else if (running.load()) {
            auto& p = shared->slot[(size_t) activeSlot];
            const int loop = rm::loopTicks(p);
            const auto tick = (int) std::fmod(std::llround((beat + e.offset * bps) * rm::kTicks), (double) loop);
            if (e.on) recorder.liveOn(p, tick, e.note, e.velocity, quantise);
            else recorder.liveOff(p, tick, e.note);
        }
    }
    recQueued = 0;
    ++version;
}

// ---- audio ----
void MutatorProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    player.reset();
    events->clear();
    internalBeat = 0.0; expectedBeat = -1.0; wasActive = false;
    numHeld = 0; recQueued = 0; keyVelocity = 100;
    thruOn.fill(false);
}

bool MutatorProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

// Plays the current slot; a newly chosen slot takes over at the end of the loop.
void MutatorProcessor::runPlayer(const rm::Amounts& a, const rm::PlaySettings& s, double beat, double bps, int numSamples) {
    const int wanted = selectedSlot();
    int split = numSamples;
    if (wanted != activeSlot) {
        const auto& current = playBank->slot[(size_t) activeSlot];
        const double loop = (double) rm::loopTicks(current) / rm::kTicks;
        const double boundary = std::ceil(beat / loop - 1e-9) * loop;
        if (current.notes.n == 0) { activeSlot = wanted; player.invalidate(); }
        else if (boundary < beat + numSamples * bps)
            split = juce::jlimit(0, numSamples, (int) std::llround((boundary - beat) / bps));
    }
    if (split > 0) player.process(playBank->slot[(size_t) activeSlot], a, s, beat, bps, split, *events);
    if (split < numSamples) {
        activeSlot = wanted;
        player.invalidate();
        scratch->clear();
        player.process(playBank->slot[(size_t) activeSlot], a, s, beat + split * bps, bps, numSamples - split, *scratch);
        for (int i = 0; i < scratch->n; ++i) {
            auto e = scratch->e[(size_t) i];
            e.offset += split;
            events->add(e);
        }
    }
}

void MutatorProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    juce::MidiBuffer input;
    input.swapWith(midi);

    auto v = [this](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    const bool midiOut = v("midiout") > 0.5f;
    const bool synthOn = v("synth") > 0.5f;
    const int run = juce::roundToInt(v("run"));
    const bool keyTranspose = v("keytrans") > 0.5f;
    const bool keyVel = v("keyvel") > 0.5f;
    auto s = playSettings();
    const auto a = amounts();

    bool playing = false, haveHostBeat = false;
    double bpm = lastBpm.load(), hostBeat = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm = bpm; }
            if (auto q = pos->getPpqPosition()) { hostBeat = *q; haveHostBeat = true; }
        }
    const double bps = bpm / 60.0 / sampleRate;
    events->clear();

    // ---- incoming MIDI ----
    const bool recording = recMode.load() != RecordOff;
    const bool steering = !recording && (keyTranspose || keyVel || run == RunTransportKeys || run == RunKeys);
    bool panic = false;
    juce::MidiBuffer output;
    for (const auto meta : input) {
        const auto m = meta.getMessage();
        const int n = m.isNoteOnOrOff() ? m.getNoteNumber() : 0;
        auto forget = [this](int note) {
            for (int i = 0; i < numHeld; ++i) if (held[(size_t) i] == note) {
                for (int j = i; j < numHeld - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
                --numHeld; break;
            }
        };
        if (m.isNoteOn()) {
            forget(n);
            if (numHeld < (int) held.size()) held[(size_t) numHeld++] = n;
            keyVelocity = m.getVelocity();
            // notes that are not steering the pattern pass through, so you hear what you play or record
            if (!steering) {
                thruOn[(size_t) n] = true;
                if (midiOut) output.addEvent(m, meta.samplePosition);
                if (synthOn) synth.noteOn(n, m.getVelocity());
            }
        } else if (m.isNoteOff()) {
            forget(n);
            if (thruOn[(size_t) n]) {
                thruOn[(size_t) n] = false;
                output.addEvent(m, meta.samplePosition);
                synth.noteOff(n);
            }
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
            numHeld = 0; panic = true;
            synth.allNotesOff();
            output.addEvent(m, meta.samplePosition);
        } else if (midiOut)
            output.addEvent(m, meta.samplePosition);
    }

    // ---- clock ----
    bool active = false;
    double beat = internalBeat;
    if (run == RunTransport || run == RunTransportKeys) {
        active = playing && haveHostBeat && hostBeat > -0.02 && (run == RunTransport || numHeld > 0 || recording);
        if (active) beat = juce::jmax(0.0, hostBeat);
    } else {
        active = run == RunFree || numHeld > 0;
        if (recording && run == RunKeys) active = true;
        if (active && !wasActive) internalBeat = beat = 0.0;
    }

    const bool jumped = active && wasActive && expectedBeat >= 0.0 && std::abs(beat - expectedBeat) > 0.02;
    if (jumped || panic || (!active && wasActive) || run != lastRun || (prevMidiOut && !midiOut))
        player.stop(*events, 0);
    lastRun = run;
    prevMidiOut = midiOut;
    wasActive = active;
    running = active;

    if (keyTranspose && !recording && numHeld > 0) s.transpose += held[(size_t) numHeld - 1] - 60;
    if (keyVel && !recording) s.velocityScale *= keyVelocity / 100.0;

    // pick up edits without ever waiting for the message thread
    if (playVersion != version.load()) {
        const juce::SpinLock::ScopedTryLockType sl(lock);
        if (sl.isLocked()) { *playBank = *shared; playVersion = version.load(); player.invalidate(); }
    }
    auto differs = [](double x, double y) { return ! juce::exactlyEqual(x, y); };
    if (differs(a.rhythm, lastAmounts.rhythm) || differs(a.pitch, lastAmounts.pitch) || differs(a.octave, lastAmounts.octave)
        || differs(a.order, lastAmounts.order) || differs(a.length, lastAmounts.length) || differs(a.accent, lastAmounts.accent)
        || differs(a.density, lastAmounts.density) || differs(a.stray, lastAmounts.stray) || a.anchor != lastAmounts.anchor
        || a.root != lastAmounts.root || a.scale != lastAmounts.scale) {
        lastAmounts = a;
        player.invalidate();
    }

    if (active) runPlayer(a, s, beat, bps, numSamples);
    else activeSlot = selectedSlot();
    handleRecording(input, beat, bps);

    // ---- output ----
    juce::MidiBuffer generated;                        // a MidiBuffer keeps events in time order
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.offset);
        if (e.type == rm::Event::NoteOff) generated.addEvent(juce::MidiMessage::noteOff(e.channel, e.data1), off);
        else if (e.type == rm::Event::NoteOn) generated.addEvent(juce::MidiMessage::noteOn(e.channel, e.data1, (juce::uint8) e.value), off);
        else generated.addEvent(juce::MidiMessage::controllerEvent(e.channel, e.data1, e.value), off);
    }
    synth.setParams(juce::roundToInt(v("synthwave")), v("synthattack") / 100.f, v("synthrelease") / 100.f,
                    v("synthcutoff") / 100.f, v("synthspace") / 100.f, v("synthvol") / 100.f);
    float* L = buffer.getNumChannels() > 0 ? buffer.getWritePointer(0) : nullptr;
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    auto renderTo = [&](int end) {
        if (synthOn && L != nullptr && end > pos) { synth.render(L + pos, R != nullptr ? R + pos : nullptr, end - pos); pos = end; }
    };
    for (const auto meta : generated) {
        const auto m = meta.getMessage();
        if (!m.isNoteOnOrOff()) continue;
        renderTo(meta.samplePosition);
        if (m.isNoteOff()) synth.noteOff(m.getNoteNumber());
        else if (synthOn) synth.noteOn(m.getNoteNumber(), m.getVelocity());
    }
    renderTo(numSamples);
    if (!synthOn) synth.allNotesOff();

    // releases are always sent, so switching MIDI Out off cannot leave notes hanging
    output.addEvents(generated, 0, -1, 0);
    if (midiOut) midi.swapWith(output);
    else for (const auto meta : output)
        if (meta.getMessage().isNoteOff() || meta.getMessage().isAllNotesOff()) midi.addEvent(meta.getMessage(), meta.samplePosition);

    // ---- UI feedback ----
    playStep = active ? player.playingStep() : -1;
    playSlot = activeSlot;
    playSeed = active ? player.playingSeed() : s.seed;

    const double adv = numSamples * bps;
    expectedBeat = beat + adv;
    if (active && (run == RunKeys || run == RunFree)) internalBeat = beat + adv;
}

// ---- presets, state, files ----
void MutatorProcessor::loadPreset(int index) {
    index = juce::jlimit(0, numFactoryPresets() - 1, index);
    const auto& f = factoryPreset(index);
    const auto pattern = makePattern(f);
    editSlot([&pattern](rm::Pattern& p) { p = pattern; });
    for (int i = 0; i < 7; ++i) setValue(kAmountIds[i], (float) f.amount[i]);
    setValue("root", (float) f.root);
    setValue("scale", (float) f.scale);
    setValue("stray", 100.f);
    setValue("seed", 1.f);
    setValue("gate", 100.f);
    setValue("velocity", 100.f);
    setValue("shift", 0.f);
    presetIndex = index;
    currentPreset = f.name;
}

void MutatorProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    xml->setAttribute("preset", currentPreset);
    xml->setAttribute("presetIndex", presetIndex);
    xml->createNewChildElement("Bank")->addTextElement(juce::String(rm::writeBank(*snapshot())));
    copyXmlToBinary(*xml, dest);
}

void MutatorProcessor::applyState(const juce::XmlElement& source) {
    auto xml = std::make_unique<juce::XmlElement>(source);
    if (!xml->hasTagName(apvts.state.getType())) return;
    if (auto* b = xml->getChildByName("Bank")) {
        const auto text = b->getAllSubText().toStdString();
        modify([&text](rm::Bank& bank) {
            auto fresh = std::make_unique<rm::Bank>();
            if (rm::readBank(text, *fresh)) bank = *fresh;
        });
        xml->removeChildElement(b, true);
    }
    currentPreset = xml->getStringAttribute("preset", "Init");
    presetIndex = juce::jlimit(0, numFactoryPresets() - 1, xml->getIntAttribute("presetIndex", 0));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

void MutatorProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size)) applyState(*xml);
}

bool MutatorProcessor::saveFile(const juce::File& f) {
    currentPreset = f.getFileNameWithoutExtension();
    juce::MemoryBlock mb;
    getStateInformation(mb);
    auto xml = getXmlFromBinary(mb.getData(), (int) mb.getSize());
    return xml != nullptr && xml->writeTo(f);
}
bool MutatorProcessor::loadFile(const juce::File& f) {
    auto xml = juce::parseXML(f);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return false;
    checkpoint();
    applyState(*xml);
    currentPreset = f.getFileNameWithoutExtension();
    return true;
}

bool MutatorProcessor::importMidi(const juce::File& file) {
    juce::FileInputStream in(file);
    juce::MidiFile midi;
    if (!in.openedOk() || !midi.readFrom(in)) return false;
    const int ppq = midi.getTimeFormat();
    if (ppq <= 0) return false;                        // SMPTE-timed files have no beat grid

    struct In { double start, length; int pitch, velocity; };
    std::vector<In> found;
    for (int t = 0; t < midi.getNumTracks(); ++t) {
        juce::MidiMessageSequence seq(*midi.getTrack(t));
        seq.updateMatchedPairs();
        for (const auto* e : seq) {
            const auto& m = e->message;
            if (!m.isNoteOn()) continue;
            const double start = m.getTimeStamp() / ppq;
            const double end = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() / ppq : start + 0.25;
            found.push_back({ start, juce::jmax(0.02, end - start), m.getNoteNumber(), m.getVelocity() });
        }
    }
    if (found.empty()) return false;
    std::sort(found.begin(), found.end(), [](const In& x, const In& y) { return x.start < y.start; });
    const double origin = std::floor(found.front().start / 4.0 + 1e-6) * 4.0;   // drop empty leading bars

    double end = 0.0;
    bool fine = false;
    for (const auto& n : found) {
        end = juce::jmax(end, n.start - origin + 0.01);
        if (std::abs(n.start * 4.0 - std::round(n.start * 4.0)) > 0.2) fine = true;
    }
    // 1/16 steps; 1/32 for busy timing, 1/8 or 1/4 for long clips
    int rate = 7;
    if (fine && end <= 16.0) rate = 9;
    if (end > 32.0) rate = 5;
    if (end > 64.0) rate = 2;

    rm::Pattern p;
    p.rate = rate;
    const double stepBeats = (double) rm::rateTicks(rate) / rm::kTicks;
    const int perBeat = juce::jmax(1, juce::roundToInt(1.0 / stepBeats));
    const int steps = (int) std::ceil(end / stepBeats);
    p.steps = juce::jlimit(1, rm::kMaxSteps, ((steps + perBeat * 4 - 1) / (perBeat * 4)) * perBeat * 4);
    p.mutate = false;                                   // hear the original first
    for (const auto& n : found) {
        rm::Note note;
        note.start = juce::roundToInt((n.start - origin) * rm::kTicks);
        note.length = juce::jmax(30, juce::roundToInt(n.length * rm::kTicks));
        note.pitch = n.pitch;
        note.velocity = n.velocity;
        if (note.start < rm::loopTicks(p)) p.notes.add(note);
    }
    rm::tidy(p.notes, rm::loopTicks(p));
    editSlot([&p](rm::Pattern& dst) { dst = p; });
    currentPreset = file.getFileNameWithoutExtension();
    return true;
}

juce::File MutatorProcessor::createMidiExportFile() const {
    const int slot = selectedSlot();
    const int loops = juce::roundToInt(apvts.getRawParameterValue("exportloops")->load());
    const auto bank = snapshot();
    const auto& p = bank->slot[(size_t) slot];
    const auto s = playSettings();
    const double loopBeats = (double) rm::loopTicks(p) / rm::kTicks;

    // run the same player as the audio thread, one tick per "sample"
    auto pl = std::make_unique<rm::Player>();
    auto ev = std::make_unique<rm::EventList>();
    const auto a = amounts();
    juce::MidiMessageSequence track;
    track.addEvent(juce::MidiMessage::tempoMetaEvent(juce::roundToInt(60000000.0 / lastBpm.load())), 0.0);
    const int total = rm::loopTicks(p) * loops, block = 60;
    for (int t = 0; t < total; t += block) {
        ev->clear();
        const int n = juce::jmin(block, total - t);
        pl->process(p, a, s, (double) t / rm::kTicks, 1.0 / rm::kTicks, n, *ev);
        if (t + n >= total) pl->stop(*ev, n - 1);
        for (int i = 0; i < ev->n; ++i) {
            const auto& e = ev->e[(size_t) i];
            const double at = t + e.offset;
            if (e.type == rm::Event::NoteOn) track.addEvent(juce::MidiMessage::noteOn(e.channel, e.data1, (juce::uint8) e.value), at);
            else if (e.type == rm::Event::NoteOff) track.addEvent(juce::MidiMessage::noteOff(e.channel, e.data1), at);
            else track.addEvent(juce::MidiMessage::controllerEvent(e.channel, e.data1, e.value), at);
        }
    }
    track.addEvent(juce::MidiMessage::endOfTrack(), loopBeats * loops * rm::kTicks);
    juce::MidiFile file;
    file.setTicksPerQuarterNote(rm::kTicks);
    file.addTrack(track);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("RiffMutator");
    dir.createDirectory();
    auto f = dir.getChildFile("RiffMutator_P" + juce::String(slot + 1) + "_v" + juce::String((int) s.seed) + ".mid");
    f.deleteFile();
    juce::FileOutputStream out(f);
    if (out.openedOk()) file.writeTo(out);
    return f;
}

juce::AudioProcessorEditor* MutatorProcessor::createEditor() { return new MutatorEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MutatorProcessor(); }
