#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <cmath>

namespace {
juce::ParameterID pid(const char* s) { return { s, 1 }; }
const char* const kRouting[] = { ids::trigger, ids::followKeys, ids::keySelect, ids::channel, ids::synthOn, ids::synthVol };
}

juce::AudioProcessorValueTreeState::ParameterLayout GridProcessor::createLayout() {
    using Choice = juce::AudioParameterChoice;
    using Int = juce::AudioParameterInt;
    using Float = juce::AudioParameterFloat;
    using Bool = juce::AudioParameterBool;
    auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction(
        [](float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; });
    juce::StringArray patterns, scales;
    for (int i = 0; i < gr::kPatterns; ++i) patterns.add(juce::String::charToString((juce::juce_wchar) ('A' + i / 8)) + juce::String(i % 8 + 1));
    for (int i = 0; i < gr::kNumScales; ++i) scales.add(gr::scaleName(i));

    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<Choice>(pid(ids::pattern), "Pattern", patterns, 0));
    l.add(std::make_unique<Int>(pid(ids::transpose), "Transpose", -24, 24, 0));
    l.add(std::make_unique<Float>(pid(ids::gate), "Gate Length", juce::NormalisableRange<float>(0.05f, 1.f), 0.6f, pct));
    l.add(std::make_unique<Float>(pid(ids::swing), "Swing", juce::NormalisableRange<float>(0.f, 1.f), 0.f, pct));
    l.add(std::make_unique<Int>(pid(ids::accent), "Velocity Offset", -64, 64, 0));
    l.add(std::make_unique<Bool>(pid(ids::mute), "Mute Notes", false));
    l.add(std::make_unique<Int>(pid(ids::root), "Root Note", 0, 72, 36,
        juce::AudioParameterIntAttributes().withStringFromValueFunction(
            [](int v, int) { return juce::MidiMessage::getMidiNoteName(v, true, true, 3); })));
    l.add(std::make_unique<Choice>(pid(ids::scale), "Scale", scales, 2));
    l.add(std::make_unique<Choice>(pid(ids::switchMode), "Pattern Change", juce::StringArray { "Immediately", "Next beat", "Pattern end" }, 2));
    l.add(std::make_unique<Choice>(pid(ids::trigger), "Run Mode", juce::StringArray { "Host", "Free run", "While held", "Latch" }, 0));
    l.add(std::make_unique<Bool>(pid(ids::followKeys), "Keys Transpose", true));
    l.add(std::make_unique<Bool>(pid(ids::keySelect), "Low Keys Pick Pattern", false));
    l.add(std::make_unique<Bool>(pid(ids::curveOn), "Send Curve", true));
    l.add(std::make_unique<Int>(pid(ids::cc), "Curve CC", 0, 119, 74));
    l.add(std::make_unique<Int>(pid(ids::channel), "MIDI Channel", 1, 16, 1));
    l.add(std::make_unique<Bool>(pid(ids::synthOn), "Preview Synth", true));
    l.add(std::make_unique<Float>(pid(ids::synthVol), "Synth Volume", juce::NormalisableRange<float>(0.f, 1.f), 0.6f, pct));
    l.add(std::make_unique<Float>(pid(ids::tone), "Synth Tone", juce::NormalisableRange<float>(0.f, 1.f), 0.4f, pct));
    l.add(std::make_unique<Float>(pid(ids::release), "Synth Release", juce::NormalisableRange<float>(0.f, 1.f), 0.25f, pct));
    return l;
}

GridProcessor::GridProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "GridRunner", createLayout()),
      events(std::make_unique<gr::EventList>())
{
    bank = gr::factoryPresets().front().bank;
    audioBank = bank;
    audioVersion = dataVersion.load();
    programs.count = [] { return (int) gr::factoryPresets().size(); };
    programs.name = [] (int i) { return juce::String(gr::factoryPresets()[(size_t) i].name); };
    programs.load = [this] (int i) { loadFactory(i); };
    programs.currentIndex = [this] { return factoryIndex; };
}

int GridProcessor::currentPattern() const { return juce::jlimit(0, gr::kPatterns - 1, juce::roundToInt(value(ids::pattern))); }

void GridProcessor::setParam(const char* id, float v) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
    }
}

void GridProcessor::replaceBank(const gr::Bank& b) {
    { const juce::SpinLock::ScopedLockType sl(lock); bank = b; }
    ++dataVersion;
}

void GridProcessor::beginEdit() {
    undoStack.push_back(std::make_unique<gr::Bank>(bank));
    if (undoStack.size() > 100) undoStack.pop_front();
    redoStack.clear();
}

void GridProcessor::edit(const std::function<void(gr::Pattern&)>& fn) {
    { const juce::SpinLock::ScopedLockType sl(lock); fn(bank.p[(size_t) currentPattern()]); }
    ++dataVersion;
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void GridProcessor::undo() {
    if (undoStack.empty()) return;
    redoStack.push_back(std::make_unique<gr::Bank>(bank));
    replaceBank(*undoStack.back());
    undoStack.pop_back();
}
void GridProcessor::redo() {
    if (redoStack.empty()) return;
    undoStack.push_back(std::make_unique<gr::Bank>(bank));
    replaceBank(*redoStack.back());
    redoStack.pop_back();
}
bool GridProcessor::copyPattern() { clipboard = std::make_unique<gr::Pattern>(bank.p[(size_t) currentPattern()]); return true; }
void GridProcessor::pastePattern() {
    if (clipboard == nullptr) return;
    beginEdit();
    edit([this](gr::Pattern& p) { p = *clipboard; });
}

void GridProcessor::loadFactory(int index) {
    const auto& all = gr::factoryPresets();
    if (index < 0 || index >= (int) all.size()) return;
    const auto& f = all[(size_t) index];
    beginEdit();
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*>(param)) {
            bool routing = false;
            for (auto* r : kRouting) routing = routing || p->getParameterID() == r;
            if (!routing) p->setValueNotifyingHost(p->getDefaultValue());
        }
    for (const auto& [id, v] : f.params) setParam(id, v);
    replaceBank(f.bank);
    factoryIndex = index;
    presetName = f.name;
}

std::unique_ptr<juce::XmlElement> GridProcessor::stateXml() {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return nullptr;
    xml->setAttribute("presetName", presetName);
    xml->setAttribute("factoryIndex", factoryIndex);
    auto* pats = xml->createNewChildElement("Patterns");
    const juce::SpinLock::ScopedLockType sl(lock);
    for (int i = 0; i < gr::kPatterns; ++i) {
        juce::StringArray nums;
        for (int v : gr::encode(bank.p[(size_t) i])) nums.add(juce::String(v));
        auto* e = pats->createNewChildElement("P");
        e->setAttribute("i", i);
        e->setAttribute("d", nums.joinIntoString(" "));
    }
    return xml;
}

bool GridProcessor::applyXml(const juce::XmlElement& xml) {
    if (!xml.hasTagName(apvts.state.getType())) return false;
    auto copy = std::make_unique<juce::XmlElement>(xml);
    if (auto* pats = copy->getChildByName("Patterns")) {
        auto loaded = std::make_unique<gr::Bank>();
        for (auto* e : pats->getChildIterator()) {
            const int i = e->getIntAttribute("i", -1);
            if (i < 0 || i >= gr::kPatterns) continue;
            std::vector<int> v;
            for (const auto& t : juce::StringArray::fromTokens(e->getStringAttribute("d"), " ", "")) v.push_back(t.getIntValue());
            gr::decode(loaded->p[(size_t) i], v);
        }
        replaceBank(*loaded);
        copy->removeChildElement(pats, true);
    }
    presetName = copy->getStringAttribute("presetName", "Init");
    factoryIndex = copy->getIntAttribute("factoryIndex", 0);
    apvts.replaceState(juce::ValueTree::fromXml(*copy));
    return true;
}

void GridProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = stateXml()) copyXmlToBinary(*xml, dest);
}
void GridProcessor::setStateInformation(const void* d, int size) {
    if (auto xml = getXmlFromBinary(d, size)) applyXml(*xml);
}

juce::File GridProcessor::userFolder() {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("GridRunner").getChildFile("Presets");
}
bool GridProcessor::saveUser(const juce::File& f) {
    f.getParentDirectory().createDirectory();
    presetName = f.getFileNameWithoutExtension();
    auto xml = stateXml();
    return xml != nullptr && xml->writeTo(f);
}
bool GridProcessor::loadUser(const juce::File& f) {
    auto xml = juce::parseXML(f);
    if (xml == nullptr) return false;
    beginEdit();
    if (!applyXml(*xml)) return false;
    presetName = f.getFileNameWithoutExtension();
    return true;
}

gr::Settings GridProcessor::buildSettings() const {
    gr::Settings s;
    s.pattern = currentPattern();
    s.switchMode = juce::roundToInt(value(ids::switchMode));
    s.root = juce::roundToInt(value(ids::root));
    s.transpose = juce::roundToInt(value(ids::transpose));
    s.swing = value(ids::swing);
    s.gateLen = value(ids::gate);
    s.accent = juce::roundToInt(value(ids::accent));
    s.mute = value(ids::mute) > 0.5f;
    s.curveOn = value(ids::curveOn) > 0.5f;
    s.cc = juce::roundToInt(value(ids::cc));
    s.channel = juce::roundToInt(value(ids::channel));
    return s;
}

juce::File GridProcessor::createMidiExportFile() const {
    const int pi = currentPattern();
    const auto& p = bank.p[(size_t) pi];
    auto s = buildSettings();
    s.switchMode = 0;
    const int period = p.direction == 2 && p.length > 1 ? 2 * p.length - 2 : p.length;
    const double beats = period * gr::rateBeats(p.rate);
    constexpr int tpq = 960, block = 4096;
    const double bps = 1.0 / tpq;                      // render one "sample" per tick
    const int total = juce::roundToInt(beats * tpq);

    gr::Scheduler sc;
    auto ev = std::make_unique<gr::EventList>();
    juce::MidiMessageSequence seq;
    auto collect = [&](int at) {
        for (int i = 0; i < ev->n; ++i) {
            const auto& e = ev->e[(size_t) i];
            const double t = at + e.sampleOffset;
            if (e.type == gr::Event::NoteOn) seq.addEvent(juce::MidiMessage::noteOn((int) e.channel, (int) e.data1, (juce::uint8) e.data2), t);
            else if (e.type == gr::Event::NoteOff) seq.addEvent(juce::MidiMessage::noteOff((int) e.channel, (int) e.data1), t);
            else seq.addEvent(juce::MidiMessage::controllerEvent((int) e.channel, (int) e.data1, (int) e.data2), t);
        }
    };
    for (int at = 0; at < total; at += block) {
        ev->clear();
        sc.process(bank, s, at * bps, bps, juce::jmin(block, total - at), true, *ev);
        collect(at);
    }
    ev->clear(); sc.allOff(0, *ev); collect(total);
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(tpq);
    mf.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("GridRunner");
    dir.createDirectory();
    auto f = dir.getChildFile("GridRunner_" + juce::String::charToString((juce::juce_wchar) ('A' + pi / 8)) + juce::String(pi % 8 + 1) + ".mid");
    f.deleteFile();
    juce::FileOutputStream os(f);
    if (os.openedOk()) mf.writeTo(os);
    return f;
}

void GridProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    sched.reset();
    events->clear();
    internalPpq = 0.0; expectedPpq = -1.0; wasRunning = false; wasHostClock = false;
    numHeld = 0; latched = -1;
}

void GridProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int num = buffer.getNumSamples();
    buffer.clear();
    events->clear();

    const int mode = juce::roundToInt(value(ids::trigger));
    const bool keysPick = value(ids::keySelect) > 0.5f;

    // incoming notes: transpose / run keys, and optionally low notes that pick patterns
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        const int n = m.getNoteNumber();
        auto release = [&] {
            for (int i = 0; i < numHeld; ++i) if (held[i] == n) {
                for (int j = i; j < numHeld - 1; ++j) held[j] = held[j + 1];
                --numHeld; return;
            }
        };
        if (m.isNoteOn()) {
            if (keysPick && n < gr::kPatterns) {
                if (auto* p = apvts.getParameter(ids::pattern)) p->setValueNotifyingHost(p->convertTo0to1((float) n));
                continue;
            }
            release();
            if (numHeld < 32) held[numHeld++] = n;
            if (mode == 3) latched = latched == n ? -1 : n;
        } else if (m.isNoteOff()) release();
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { numHeld = 0; latched = -1; }
    }
    midi.clear();
    if (mode != 3) latched = -1;
    const int key = mode == 3 ? latched : (numHeld > 0 ? held[numHeld - 1] : -1);

    bool playing = false;
    double bpm = lastBpm.load(), hostPpq = 0.0;
    bool havePpq = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm.store(bpm); }
            if (auto pp = pos->getPpqPosition()) { hostPpq = *pp; havePpq = true; }
        }

    bool running;
    switch (mode) {
        case 1:  running = true; break;
        case 2: case 3: running = key >= 0; break;
        default: running = playing; break;
    }
    const bool hostClock = playing && havePpq;
    if (running && !wasRunning && !hostClock) internalPpq = 0.0;
    const double ppq = hostClock ? hostPpq : internalPpq;
    const double bps = bpm / 60.0 / sampleRate;

    // copy edited patterns across without ever blocking the audio thread
    const int v = dataVersion.load();
    if (v != audioVersion) {
        const juce::SpinLock::ScopedTryLockType sl(lock);
        if (sl.isLocked()) { audioBank = bank; audioVersion = v; }
    }

    const bool jumped = running && wasRunning && (hostClock != wasHostClock || (expectedPpq >= 0.0 && std::abs(ppq - expectedPpq) > 0.02));
    if ((!running && wasRunning) || jumped) {
        sched.allOff(0, *events);
        if (!running) sched.reset();
    }

    auto s = buildSettings();
    if (value(ids::followKeys) > 0.5f && key >= 0) s.transpose += key - 60;

    sched.process(audioBank, s, std::max(0.0, ppq), bps, num, running && ppq > -0.001, *events);

    wasRunning = running;
    wasHostClock = hostClock;
    expectedPpq = ppq + num * bps;
    if (!hostClock) internalPpq = ppq + num * bps;
    playStep.store(sched.playingStep());
    playPattern.store(running ? sched.playingPattern() : -1);

    const bool synthOn = value(ids::synthOn) > 0.5f;
    const float vol = value(ids::synthVol), tone = value(ids::tone), rel = value(ids::release);
    float* l = buffer.getWritePointer(0);
    float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    auto renderTo = [&](int to) {
        if (synthOn && to > pos) synth.render(l + pos, r ? r + pos : nullptr, to - pos, vol, tone, rel, s.curveOn ? curveNow : -1.f);
        pos = juce::jmax(pos, to);
    };
    // Smooth-curve CCs are generated after the notes, so merge by time (MidiBuffer sorts; the synth needs order too).
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int off = juce::jlimit(0, juce::jmax(0, num - 1), e.sampleOffset);
        if (e.type == gr::Event::NoteOn) midi.addEvent(juce::MidiMessage::noteOn((int) e.channel, (int) e.data1, (juce::uint8) e.data2), off);
        else if (e.type == gr::Event::NoteOff) midi.addEvent(juce::MidiMessage::noteOff((int) e.channel, (int) e.data1), off);
        else midi.addEvent(juce::MidiMessage::controllerEvent((int) e.channel, (int) e.data1, (int) e.data2), off);
    }
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        renderTo(meta.samplePosition);
        if (m.isNoteOn()) synth.noteOn(m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff()) synth.noteOff(m.getNoteNumber());
        else if (m.isController()) curveNow = (float) m.getControllerValue() / 127.f;
    }
    renderTo(num);
    if (!synthOn) synth.allOff();
}

juce::AudioProcessorEditor* GridProcessor::createEditor() { return new GridEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GridProcessor(); }
