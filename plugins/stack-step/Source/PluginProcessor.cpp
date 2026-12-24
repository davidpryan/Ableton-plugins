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
template <typename Fn> juce::StringArray names(int n, Fn f) {
    juce::StringArray a;
    for (int i = 0; i < n; ++i) a.add(f(i));
    return a;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout StackProcessor::createLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    L.add(std::make_unique<Choice>(pid("pattern"), "Pattern", juce::StringArray { "1", "2", "3", "4", "5", "6", "7", "8" }, 0));
    L.add(std::make_unique<Choice>(pid("variation"), "Variation", juce::StringArray { "A", "B", "C", "D" }, 0));
    L.add(std::make_unique<Choice>(pid("auto"), "Auto Switch", names(ss::kNumSwitches, ss::switchName), 0));
    L.add(std::make_unique<Choice>(pid("rate"), "Rate", names(ss::kNumRates, ss::rateName), 5));
    L.add(pc("swing", "Swing", 0.f, 100.f, 0.f));
    L.add(pc("gate", "Gate Scale", 10.f, 200.f, 100.f));
    L.add(pc("velocity", "Velocity Scale", 10.f, 200.f, 100.f));
    L.add(pc("density", "Density", 0.f, 100.f, 100.f));
    L.add(std::make_unique<Int>(pid("transpose"), "Transpose", -36, 36, 0));
    L.add(std::make_unique<Choice>(pid("run"), "Run Mode", juce::StringArray { "Live transport", "While keys held", "Free run" }, 0));
    L.add(std::make_unique<Choice>(pid("keys"), "Key Transpose", juce::StringArray { "Off", "While held", "Latch" }, 0));
    L.add(std::make_unique<Choice>(pid("keystyle"), "Transpose Style", juce::StringArray { "Semitones", "In key" }, 0));
    L.add(std::make_unique<Bool>(pid("legato"), "Legato", false));
    L.add(std::make_unique<Int>(pid("channel"), "MIDI Channel", 1, 16, 1));
    L.add(pc("humanvel", "Humanize Velocity", 0.f, 100.f, 0.f));
    L.add(pc("humantime", "Humanize Timing", 0.f, 100.f, 0.f));
    L.add(std::make_unique<Int>(pid("seed"), "Seed", 1, 9999, 1));
    L.add(std::make_unique<Bool>(pid("midiout"), "MIDI Out", true));
    L.add(std::make_unique<Int>(pid("exportloops"), "Export Loops", 1, 16, 2));
    L.add(std::make_unique<Bool>(pid("synth"), "Preview Synth", true));
    L.add(pc("synthvol", "Synth Volume", 0.f, 100.f, 60.f));
    L.add(std::make_unique<Choice>(pid("synthwave"), "Synth Wave", juce::StringArray { "Sine", "Triangle", "Soft saw", "Pad" }, 2));
    L.add(pc("synthattack", "Synth Attack", 0.f, 100.f, 5.f));
    L.add(pc("synthrelease", "Synth Release", 0.f, 100.f, 30.f));
    L.add(pc("synthcutoff", "Synth Cutoff", 0.f, 100.f, 60.f));
    L.add(pc("synthspace", "Synth Space", 0.f, 100.f, 25.f));
    return L;
}

StackProcessor::StackProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "StackStep", createLayout()),
      shared(std::make_unique<ss::Bank>()), playBank(std::make_unique<ss::Bank>()),
      events(std::make_unique<ss::EventList>())
{
    // Factory riffs as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [] { return numFactoryPresets(); };
    programs.name = [](int i) { return juce::String(factoryPreset(i).name); };
    programs.load = [this](int i) { loadPreset(i); };
    programs.currentIndex = [this] { return presetIndex; };
    loadPreset(0);
    undoStack.clear();
}

int StackProcessor::selectedPattern() const { return juce::roundToInt(apvts.getRawParameterValue("pattern")->load()); }
int StackProcessor::selectedVariation() const { return juce::roundToInt(apvts.getRawParameterValue("variation")->load()); }

void StackProcessor::setChoice(const juce::String& id, int index) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1((float) index));
        p->endChangeGesture();
    }
}

ss::Settings StackProcessor::buildSettings() const {
    auto v = [this](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    auto i = [&v](const char* id) { return juce::roundToInt(v(id)); };
    ss::Settings s;
    s.pattern = i("pattern");
    s.variation = i("variation");
    s.autoSwitch = i("auto");
    s.rate = i("rate");
    s.swing = v("swing") / 100.0;
    s.gateScale = v("gate") / 100.0;
    s.velocityScale = v("velocity") / 100.0;
    s.density = v("density") / 100.0;
    s.transpose = i("transpose");
    s.keyShiftInScale = i("keystyle") == 1;
    s.legato = v("legato") > 0.5f;
    s.channel = i("channel");
    s.seed = (uint32_t) i("seed");
    s.humanVelocity = v("humanvel") / 100.0;
    s.humanTiming = v("humantime") / 100.0;
    return s;
}

// ---- pattern data ----
std::unique_ptr<ss::Bank> StackProcessor::snapshot() const {
    auto b = std::make_unique<ss::Bank>();
    const juce::SpinLock::ScopedLockType sl(lock);
    *b = *shared;
    return b;
}
void StackProcessor::checkpoint() {
    undoStack.push_back(snapshot());
    if (undoStack.size() > 64) undoStack.erase(undoStack.begin());
    redoStack.clear();
}
void StackProcessor::modify(const std::function<void(ss::Bank&)>& fn) {
    auto b = snapshot();
    fn(*b);
    const juce::SpinLock::ScopedLockType sl(lock);
    *shared = *b;
    ++version;
}
void StackProcessor::undo() {
    if (undoStack.empty()) return;
    redoStack.push_back(snapshot());
    auto b = std::move(undoStack.back());
    undoStack.pop_back();
    modify([&b](ss::Bank& dst) { dst = *b; });
}
void StackProcessor::redo() {
    if (redoStack.empty()) return;
    undoStack.push_back(snapshot());
    auto b = std::move(redoStack.back());
    redoStack.pop_back();
    modify([&b](ss::Bank& dst) { dst = *b; });
}

// ---- recording ----
void StackProcessor::setRecordMode(int mode) {
    if (mode != RecordOff && recMode.load() == RecordOff) checkpoint();    // one undo removes the whole take
    const juce::SpinLock::ScopedLockType sl(lock);
    recorder.reset();
    recorder.setCursor(cursor.load());
    recMode = mode;
}
void StackProcessor::setRecordCursor(int step) {
    const juce::SpinLock::ScopedLockType sl(lock);
    recorder.setCursor(step);
    cursor = step;
}
void StackProcessor::recordRest() {
    const int p = selectedPattern(), v = selectedVariation();
    const juce::SpinLock::ScopedLockType sl(lock);
    recorder.rest(shared->patterns[(size_t) p].vars[(size_t) v]);
    cursor = recorder.getCursor();
    ++version;
}
void StackProcessor::recordTie() {
    const int p = selectedPattern(), v = selectedVariation();
    const juce::SpinLock::ScopedLockType sl(lock);
    recorder.tie(shared->patterns[(size_t) p].vars[(size_t) v]);
    cursor = recorder.getCursor();
    ++version;
}

// Audio thread. Notes are queued and written as soon as the lock is free.
void StackProcessor::handleRecording(const juce::MidiBuffer& input, const ss::Settings& s, double beat, double bps) {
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
    const bool live = mode == RecordLive && seq.playingPattern() >= 0 && running.load();
    for (int i = 0; i < recQueued; ++i) {
        const auto& e = recQueue[(size_t) i];
        if (mode == RecordStep) {
            auto& var = shared->patterns[(size_t) s.pattern].vars[(size_t) s.variation];
            if (e.on) recorder.stepNoteOn(var, e.note, e.velocity);
            else recorder.stepNoteOff(var, e.note);
            cursor = recorder.getCursor();
        } else if (live) {
            auto& var = shared->patterns[(size_t) seq.playingPattern()].vars[(size_t) seq.playingVariation()];
            double pos = 0.0;
            const double at = beat + e.offset * bps;
            if (seq.indexAt(s, var, at, &pos) < 0) continue;
            if (e.on) {     // quantise to the nearest step
                const int index = seq.indexAt(s, var, at + 0.5 * ss::rateBeats(s.rate));
                recorder.liveNoteOn(var, index, pos, e.note, e.velocity);
            } else recorder.liveNoteOff(var, pos, e.note);
        }
    }
    recQueued = 0;
    ++version;
}

// ---- audio ----
void StackProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    seq.reset();
    events->clear();
    internalBeat = 0.0; expectedBeat = -1.0; wasActive = false;
    numHeld = 0; latched = -1; recQueued = 0;
    thruOn.fill(false);
}

bool StackProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void StackProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    juce::MidiBuffer input;
    input.swapWith(midi);

    auto v = [this](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    const bool midiOut = v("midiout") > 0.5f;
    const bool synthOn = v("synth") > 0.5f;
    const int run = juce::roundToInt(v("run"));
    const int keys = juce::roundToInt(v("keys"));
    auto s = buildSettings();

    bool playing = false;
    double bpm = lastBpm.load(), hostBeat = 0.0;
    bool haveHostBeat = false;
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
    const bool transposing = !recording && keys != KeysOff;
    bool panic = false;
    for (const auto meta : input) {
        const auto m = meta.getMessage();
        const int n = m.isNoteOnOrOff() ? m.getNoteNumber() : 0;
        if (m.isNoteOn()) {
            for (int i = 0; i < numHeld; ++i) if (held[(size_t) i] == n) {
                for (int j = i; j < numHeld - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
                --numHeld; break;
            }
            if (numHeld < (int) held.size()) held[(size_t) numHeld++] = n;
            latched = n;
            // notes that are not steering the sequencer pass through, so you hear what you play or record
            if (!transposing && (recording || run != RunKeys)) {
                thruOn[(size_t) n] = true;
                if (midiOut) midi.addEvent(m, meta.samplePosition);
                if (synthOn) synth.noteOn(n, m.getVelocity());
            }
        } else if (m.isNoteOff()) {
            for (int i = 0; i < numHeld; ++i) if (held[(size_t) i] == n) {
                for (int j = i; j < numHeld - 1; ++j) held[(size_t) j] = held[(size_t) j + 1];
                --numHeld; break;
            }
            if (thruOn[(size_t) n]) {
                thruOn[(size_t) n] = false;
                midi.addEvent(m, meta.samplePosition);
                synth.noteOff(n);
            }
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
            numHeld = 0; latched = -1; panic = true;
            midi.addEvent(m, meta.samplePosition);
        } else if (midiOut)
            midi.addEvent(m, meta.samplePosition);
    }
    if (keys != KeysLatch) latched = -1;

    // ---- clock ----
    bool active = false;
    double beat = internalBeat;
    if (run == RunTransport) {
        active = playing && haveHostBeat && hostBeat > -0.02;
        if (active) beat = juce::jmax(0.0, hostBeat);
    } else if (run == RunKeys) {
        active = numHeld > 0 && !recording;
        if (active && !wasActive) internalBeat = beat = 0.0;
    } else active = true;

    const bool jumped = active && wasActive && expectedBeat >= 0.0 && std::abs(beat - expectedBeat) > 0.02;
    if (jumped || panic || (!active && wasActive) || run != lastRun || (prevMidiOut && !midiOut))
        seq.stop(*events, 0);
    lastRun = run;
    prevMidiOut = midiOut;
    if (active && !wasActive && run == RunFree) internalBeat = beat = 0.0;
    wasActive = active;
    running = active;

    // keyboard transposition, measured from the pattern's root note above middle C
    int key = -1;
    if (!recording) {
        if (keys == KeysLatch) key = latched;
        else if (keys == KeysHeld && numHeld > 0) key = held[(size_t) numHeld - 1];
    }

    // pick up edits without ever waiting for the message thread
    if (playVersion != version.load()) {
        const juce::SpinLock::ScopedTryLockType sl(lock);
        if (sl.isLocked()) { *playBank = *shared; playVersion = version.load(); }
    }
    if (key >= 0) s.keyShift = key - (60 + playBank->patterns[(size_t) seq.playingPattern()].root);

    if (active) seq.process(*playBank, s, beat, bps, numSamples, *events);
    handleRecording(input, s, beat, bps);

    // ---- output ----
    synth.setParams(juce::roundToInt(v("synthwave")), v("synthattack") / 100.f, v("synthrelease") / 100.f,
                    v("synthcutoff") / 100.f, v("synthspace") / 100.f, v("synthvol") / 100.f);
    float* L = buffer.getNumChannels() > 0 ? buffer.getWritePointer(0) : nullptr;
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.offset);
        if (synthOn && L != nullptr && off > pos) { synth.render(L + pos, R != nullptr ? R + pos : nullptr, off - pos); pos = off; }
        juce::MidiMessage m;
        switch (e.type) {
            case ss::Event::NoteOn:
                m = juce::MidiMessage::noteOn(e.channel, e.data1, (juce::uint8) e.value);
                if (synthOn) synth.noteOn(e.data1, e.value);
                break;
            case ss::Event::NoteOff:
                m = juce::MidiMessage::noteOff(e.channel, e.data1);
                synth.noteOff(e.data1);
                break;
            case ss::Event::Control: m = juce::MidiMessage::controllerEvent(e.channel, e.data1, e.value); break;
            case ss::Event::Bend: m = juce::MidiMessage::pitchWheel(e.channel, e.value); break;
            default: m = juce::MidiMessage::channelPressureChange(e.channel, e.value); break;
        }
        // releases are always sent, so switching MIDI Out off cannot leave notes hanging
        if (midiOut || e.type == ss::Event::NoteOff) midi.addEvent(m, off);
    }
    if (synthOn && L != nullptr && pos < numSamples) synth.render(L + pos, R != nullptr ? R + pos : nullptr, numSamples - pos);
    if (!synthOn) synth.allNotesOff();

    // ---- UI feedback ----
    if (active) {
        const int pat = seq.playingPattern(), var = seq.playingVariation();
        playPattern = pat;
        playVariation = var;
        playStep = seq.indexAt(s, playBank->patterns[(size_t) pat].vars[(size_t) var], beat);
    } else playStep = -1;

    const double adv = numSamples * bps;
    expectedBeat = beat + adv;
    if (active && run != RunTransport) internalBeat = beat + adv;
}

// ---- presets, state, export ----
void StackProcessor::loadPreset(int index) {
    index = juce::jlimit(0, numFactoryPresets() - 1, index);
    const auto& f = factoryPreset(index);
    const int slot = selectedPattern();
    edit([&f, slot](ss::Bank& bank) {
        ss::Pattern p;
        p.root = f.root;
        p.scale = f.scale;
        auto a = ss::parseRiff(f.riff, f.root, f.scale);
        a.direction = f.direction;
        p.vars[0] = a;
        if (f.answer != nullptr) p.vars[1] = ss::parseRiff(f.answer, f.root, f.scale);
        else { p.vars[1] = a; ss::alterPitches(p.vars[1], f.root, f.scale, 3); }
        p.vars[1].direction = f.direction;
        p.vars[2] = a;                                  // C: the same notes, other way round
        p.vars[2].direction = a.direction == ss::Reverse ? ss::Forward : ss::Reverse;
        p.vars[3] = p.vars[1];                          // D: thinner answer
        for (int i = 1; i < p.vars[3].length; i += 2) p.vars[3].steps[(size_t) i].chance = 3;
        for (auto& lane : p.lanes) lane.lag = 20;
        bank.patterns[(size_t) slot] = p;
    });
    auto set = [this](const char* id, float value) {
        if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(value));
    };
    set("rate", (float) f.rate);
    set("swing", (float) f.swing);
    set("gate", 100.f);
    set("velocity", 100.f);
    set("density", 100.f);
    presetIndex = index;
    currentPreset = f.name;
}

void StackProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    xml->setAttribute("preset", currentPreset);
    xml->setAttribute("presetIndex", presetIndex);
    xml->createNewChildElement("Bank")->addTextElement(juce::String(ss::writeBank(*snapshot())));
    copyXmlToBinary(*xml, dest);
}

void StackProcessor::applyState(const juce::XmlElement& source) {
    auto xml = std::make_unique<juce::XmlElement>(source);
    if (!xml->hasTagName(apvts.state.getType())) return;
    if (auto* b = xml->getChildByName("Bank")) {
        const auto text = b->getAllSubText().toStdString();
        modify([&text](ss::Bank& bank) { ss::Bank fresh; if (ss::readBank(text, fresh)) bank = fresh; });
        xml->removeChildElement(b, true);
    }
    currentPreset = xml->getStringAttribute("preset", "Init");
    presetIndex = juce::jlimit(0, numFactoryPresets() - 1, xml->getIntAttribute("presetIndex", 0));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

void StackProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size)) applyState(*xml);
}

bool StackProcessor::saveFile(const juce::File& f) {
    currentPreset = f.getFileNameWithoutExtension();
    juce::MemoryBlock mb;
    getStateInformation(mb);
    auto xml = getXmlFromBinary(mb.getData(), (int) mb.getSize());
    return xml != nullptr && xml->writeTo(f);
}
bool StackProcessor::loadFile(const juce::File& f) {
    auto xml = juce::parseXML(f);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return false;
    checkpoint();
    applyState(*xml);
    currentPreset = f.getFileNameWithoutExtension();
    return true;
}

juce::File StackProcessor::createMidiExportFile() const {
    const auto s = buildSettings();
    const int loops = juce::roundToInt(apvts.getRawParameterValue("exportloops")->load());
    const auto data = ss::exportMidi(*snapshot(), s, loops, lastBpm.load());
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("StackStep");
    dir.createDirectory();
    auto f = dir.getChildFile("StackStep_P" + juce::String(s.pattern + 1) + "ABCD"[s.variation] + ".mid");
    f.replaceWithData(data.data(), data.size());
    return f;
}

juce::AudioProcessorEditor* StackProcessor::createEditor() { return new StackEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StackProcessor(); }
