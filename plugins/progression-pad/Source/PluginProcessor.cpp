#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <cmath>

namespace {
juce::ParameterID pid(const char* s) { return { s, 1 }; }
// Set-up choices that a factory preset leaves alone.
const char* const kRouting[] = { ids::switchMode, ids::sync, ids::midiTrig, ids::extOnly, ids::velSens, ids::channel,
                                 ids::rootOut, ids::rootChannel, ids::rootOctave, ids::synthOn, ids::synthVol };
}

juce::AudioProcessorValueTreeState::ParameterLayout ProgressionProcessor::createLayout() {
    using Choice = juce::AudioParameterChoice;
    using Int = juce::AudioParameterInt;
    using Float = juce::AudioParameterFloat;
    using Bool = juce::AudioParameterBool;
    auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction(
        [](float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; });
    juce::StringArray patterns;
    for (int i = 0; i < pp::kPatterns; ++i) patterns.add(juce::String(i + 1));

    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<Choice>(pid(ids::pattern), "Pattern", patterns, 0));
    l.add(std::make_unique<Choice>(pid(ids::switchMode), "Pattern Change", juce::StringArray { "Immediately", "Next bar" }, 1));
    l.add(std::make_unique<Int>(pid(ids::chord), "Selected Chord", 1, pp::kPads, 1));
    l.add(std::make_unique<Bool>(pid(ids::trig), "Play Selected Chord", false));
    l.add(std::make_unique<Bool>(pid(ids::run), "Run Timeline", true));
    l.add(std::make_unique<Choice>(pid(ids::sync), "Clock", juce::StringArray { "Host", "Free run" }, 0));
    l.add(std::make_unique<Int>(pid(ids::octave), "Octave", -3, 3, 0));
    l.add(std::make_unique<Int>(pid(ids::velocity), "Velocity Offset", -64, 64, 0));
    l.add(std::make_unique<Bool>(pid(ids::midiTrig), "Keys Play Pads", true));
    l.add(std::make_unique<Bool>(pid(ids::extOnly), "Keys Select Only", false));
    l.add(std::make_unique<Bool>(pid(ids::velSens), "Use Key Velocity", false));
    l.add(std::make_unique<Int>(pid(ids::channel), "MIDI Channel", 1, 16, 1));
    l.add(std::make_unique<Bool>(pid(ids::rootOut), "Send Root Note", false));
    l.add(std::make_unique<Int>(pid(ids::rootChannel), "Root Channel", 1, 16, 2));
    l.add(std::make_unique<Int>(pid(ids::rootOctave), "Root Octave", 0, 4, 1));
    l.add(std::make_unique<Bool>(pid(ids::synthOn), "Preview Synth", true));
    l.add(std::make_unique<Float>(pid(ids::synthVol), "Synth Volume", juce::NormalisableRange<float>(0.f, 1.f), 0.6f, pct));
    l.add(std::make_unique<Float>(pid(ids::tone), "Synth Tone", juce::NormalisableRange<float>(0.f, 1.f), 0.4f, pct));
    l.add(std::make_unique<Float>(pid(ids::release), "Synth Release", juce::NormalisableRange<float>(0.f, 1.f), 0.3f, pct));
    return l;
}

ProgressionProcessor::ProgressionProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "ProgressionPad", createLayout()),
      events(std::make_unique<pp::EventList>())
{
    bank = pp::factoryPresets().front().bank;
    presetName = pp::factoryPresets().front().name;
    audioBank = bank;
    audioVersion = dataVersion.load();
    programs.count = [] { return (int) pp::factoryPresets().size(); };
    programs.name = [] (int i) { return juce::String(pp::factoryPresets()[(size_t) i].name); };
    programs.load = [this] (int i) { loadFactory(i); };
    programs.currentIndex = [this] { return factoryIndex; };
    startTimerHz(30);
}

void ProgressionProcessor::setParam(const char* id, float v) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
    }
}

void ProgressionProcessor::replaceBank(const pp::Bank& b) {
    { const juce::SpinLock::ScopedLockType sl(lock); bank = b; }
    ++dataVersion;
}

void ProgressionProcessor::beginEdit() {
    undoStack.push_back(std::make_unique<pp::Bank>(bank));
    if (undoStack.size() > 100) undoStack.pop_front();
    redoStack.clear();
}

void ProgressionProcessor::editBank(const std::function<void(pp::Bank&)>& fn) {
    { const juce::SpinLock::ScopedLockType sl(lock); fn(bank); }
    ++dataVersion;
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}
void ProgressionProcessor::edit(const std::function<void(pp::Pattern&)>& fn) {
    editBank([&](pp::Bank& b) { fn(b[(size_t) currentPattern()]); });
}

void ProgressionProcessor::undo() {
    if (undoStack.empty()) return;
    redoStack.push_back(std::make_unique<pp::Bank>(bank));
    replaceBank(*undoStack.back());
    undoStack.pop_back();
}
void ProgressionProcessor::redo() {
    if (redoStack.empty()) return;
    undoStack.push_back(std::make_unique<pp::Bank>(bank));
    replaceBank(*redoStack.back());
    redoStack.pop_back();
}

void ProgressionProcessor::pasteChord() {
    if (clipboard.empty()) return;
    beginEdit();
    edit([this](pp::Pattern& p) { p.pads[(size_t) selectedPad()] = clipboard; p.pads[(size_t) selectedPad()].edited = true; });
}

void ProgressionProcessor::pushCommand(int c) {
    const auto w = commandFifo.write(1);
    if (w.blockSize1 > 0) commands[(size_t) w.startIndex1] = c;
}
void ProgressionProcessor::padDown(int pad) {
    setParam(ids::chord, (float) (pad + 1));
    pushCommand(pad);
}
void ProgressionProcessor::padUp() { pushCommand(-1); }

void ProgressionProcessor::pushCapture(const Capture& c) {
    const auto w = captureFifo.write(1);
    if (w.blockSize1 > 0) captures[(size_t) w.startIndex1] = c;
}

void ProgressionProcessor::collect() {
    while (captureFifo.getNumReady() > 0) {
        Capture c {};
        { const auto r = captureFifo.read(1); c = captures[(size_t) r.startIndex1]; }
        beginEdit();
        editBank([&](pp::Bank& b) {
            auto& p = b[(size_t) c.pattern];
            if (c.type == 0) pp::addEvent(p, c.start, c.len, c.pad);
            else {
                pp::Chord ch;
                for (int i = 0; i < c.n; ++i) ch.add(c.note[(size_t) i], c.vel[(size_t) i]);
                ch.root = ch.note[0] % 12;
                // Keep the old root when it is still among the notes, so inversions keep their name.
                const int old = p.pads[(size_t) c.pad].root;
                for (int i = 0; i < ch.n; ++i) if (ch.note[(size_t) i] % 12 == old && !p.pads[(size_t) c.pad].empty()) ch.root = old;
                ch.edited = true;
                p.pads[(size_t) c.pad] = ch;
            }
        });
    }
}

void ProgressionProcessor::loadFactory(int index) {
    const auto& all = pp::factoryPresets();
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

std::unique_ptr<juce::XmlElement> ProgressionProcessor::stateXml() {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return nullptr;
    xml->setAttribute("presetName", presetName);
    xml->setAttribute("factoryIndex", factoryIndex);
    auto* pats = xml->createNewChildElement("Patterns");
    const juce::SpinLock::ScopedLockType sl(lock);
    for (int i = 0; i < pp::kPatterns; ++i) {
        juce::StringArray nums;
        for (int v : pp::encode(bank[(size_t) i])) nums.add(juce::String(v));
        auto* e = pats->createNewChildElement("P");
        e->setAttribute("i", i);
        e->setAttribute("d", nums.joinIntoString(" "));
    }
    return xml;
}

bool ProgressionProcessor::applyXml(const juce::XmlElement& xml) {
    if (!xml.hasTagName(apvts.state.getType())) return false;
    auto copy = std::make_unique<juce::XmlElement>(xml);
    if (auto* pats = copy->getChildByName("Patterns")) {
        auto loaded = std::make_unique<pp::Bank>(bank);
        for (auto* e : pats->getChildIterator()) {
            const int i = e->getIntAttribute("i", -1);
            if (i < 0 || i >= pp::kPatterns) continue;
            std::vector<int> v;
            for (const auto& t : juce::StringArray::fromTokens(e->getStringAttribute("d"), " ", "")) v.push_back(t.getIntValue());
            pp::decode((*loaded)[(size_t) i], v);
        }
        replaceBank(*loaded);
        copy->removeChildElement(pats, true);
    }
    presetName = copy->getStringAttribute("presetName", "Init");
    factoryIndex = copy->getIntAttribute("factoryIndex", 0);
    apvts.replaceState(juce::ValueTree::fromXml(*copy));
    return true;
}

void ProgressionProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = stateXml()) copyXmlToBinary(*xml, dest);
}
void ProgressionProcessor::setStateInformation(const void* d, int size) {
    if (auto xml = getXmlFromBinary(d, size)) applyXml(*xml);
}

juce::File ProgressionProcessor::userFolder() {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("ProgressionPad").getChildFile("Presets");
}
bool ProgressionProcessor::saveUser(const juce::File& f) {
    f.getParentDirectory().createDirectory();
    presetName = f.getFileNameWithoutExtension();
    auto xml = stateXml();
    return xml != nullptr && xml->writeTo(f);
}
bool ProgressionProcessor::loadUser(const juce::File& f) {
    auto xml = juce::parseXML(f);
    if (xml == nullptr) return false;
    beginEdit();
    if (!applyXml(*xml)) return false;
    presetName = f.getFileNameWithoutExtension();
    return true;
}

pp::Globals ProgressionProcessor::buildGlobals() const {
    pp::Globals g;
    g.pattern = currentPattern();
    g.switchMode = juce::roundToInt(value(ids::switchMode));
    g.octave = juce::roundToInt(value(ids::octave));
    g.velocity = juce::roundToInt(value(ids::velocity));
    g.channel = juce::roundToInt(value(ids::channel));
    g.rootOut = value(ids::rootOut) > 0.5f;
    g.rootChannel = juce::roundToInt(value(ids::rootChannel));
    g.rootOctave = juce::roundToInt(value(ids::rootOctave));
    return g;
}

juce::File ProgressionProcessor::createMidiExportFile() const {
    constexpr int tpq = 960, block = 4096;
    const int pi = currentPattern();
    auto copy = std::make_unique<pp::Bank>(bank);
    auto& p = (*copy)[(size_t) pi];
    p.s.humanTime = 0;                                        // clips are easier to edit on the grid
    auto g = buildGlobals();
    g.switchMode = 0;
    const int total = p.s.bars * 4 * tpq;

    auto pl = std::make_unique<pp::Player>();
    pl->prepare((double) tpq);
    auto ev = std::make_unique<pp::EventList>();
    juce::MidiMessageSequence seq;
    auto add = [&](int at) {
        for (int i = 0; i < ev->n; ++i) {
            const auto& e = ev->e[(size_t) i];
            const double t = at + e.offset;
            if (e.on) seq.addEvent(juce::MidiMessage::noteOn((int) e.channel, (int) e.note, (juce::uint8) e.vel), t);
            else seq.addEvent(juce::MidiMessage::noteOff((int) e.channel, (int) e.note), t);
        }
    };
    for (int at = 0; at < total; at += block) {
        const int n = juce::jmin(block, total - at);
        ev->clear();
        pl->sequence(*copy, g, (double) at / tpq, 1.0 / tpq, 0, n, true, *ev);
        pl->endBlock(n, *ev);
        add(at);
    }
    ev->clear(); pl->allOff(0, *ev); add(total);
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(tpq);
    mf.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ProgressionPad");
    dir.createDirectory();
    auto f = dir.getChildFile("ProgressionPad_" + juce::String(pi + 1) + ".mid");
    f.deleteFile();
    juce::FileOutputStream os(f);
    if (os.openedOk()) mf.writeTo(os);
    return f;
}

void ProgressionProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    player.prepare(sr);
    events->clear();
    outMidi.ensureSize(16384);
    internalPpq = 0.0; expectedPpq = -1.0; wasRunning = false; wasHostClock = false; lastTrig = false;
    liveKey = -1; recFrom = -1.0;
    learnHeld.fill(false);
    learned = {};
}

void ProgressionProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int num = buffer.getNumSamples();
    buffer.clear();
    events->clear();
    outMidi.clear();

    bool playing = false, havePpq = false;
    double bpm = 120.0, hostPpq = 0.0, barQuarters = 4.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) bpm = *b;
            if (auto pq = pos->getPpqPosition()) { hostPpq = *pq; havePpq = true; }
            if (auto ts = pos->getTimeSignature()) if (ts->denominator > 0) barQuarters = 4.0 * ts->numerator / ts->denominator;
        }
    juce::ignoreUnused(barQuarters);                          // the timeline counts 4/4 bars

    const bool free = value(ids::sync) > 0.5f;
    const bool running = value(ids::run) > 0.5f && (free || playing);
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

    if (running && wasRunning && (hostClock != wasHostClock || (expectedPpq >= 0.0 && std::abs(ppq - expectedPpq) > 0.02)))
        player.stopSequence(0, *events);

    auto g = buildGlobals();
    int done = 0;
    auto advance = [&](int to) {
        if (to > done) {
            player.sequence(audioBank, g, std::max(0.0, ppq), bps, done, to, running && ppq > -0.001, *events);
            done = to;
        }
    };
    auto finishRecording = [&](int offset) {
        if (recFrom < 0.0) return;
        const int length = audioBank[(size_t) recPattern].s.bars * pp::kBarSteps;
        const double now = (ppq + offset * bps) * 4.0;
        const int start = (int) std::llround(recFrom);
        Capture c {};
        c.type = 0; c.pattern = recPattern; c.pad = recPad;
        c.start = ((start % length) + length) % length;
        c.len = juce::jlimit(1, length - c.start, (int) std::llround(now - recFrom));
        pushCapture(c);
        recFrom = -1.0;
    };
    auto liveOn = [&](int pad, int velocity, int offset) {
        finishRecording(offset);
        player.liveOn(audioBank, g, pad, value(ids::velSens) > 0.5f ? velocity : 0, offset, *events);
        if (recording.load() && running) {
            recFrom = std::floor((ppq + offset * bps) * 4.0 + 0.5);
            recPad = pad;
            recPattern = juce::jmax(0, player.playingPattern());
        }
    };
    auto liveOff = [&](int offset) {
        finishRecording(offset);
        player.liveOff(offset, *events);
        liveKey = -1;
    };
    auto select = [&](int pad) {
        if (auto* p = apvts.getParameter(ids::chord)) p->setValueNotifyingHost(p->convertTo0to1((float) (pad + 1)));
        lastChordParam = pad + 1;
    };

    advance(0);
    // pads pressed in the editor
    while (commandFifo.getNumReady() > 0) {
        const auto r = commandFifo.read(1);
        const int c = commands[(size_t) r.startIndex1];
        if (c >= 0) { lastChordParam = c + 1; liveKey = -1; liveOn(c, 0, 0); }
        else if (player.livePad() >= 0 && liveKey < 0) liveOff(0);
    }

    // automated gate and chord select
    const bool trig = value(ids::trig) > 0.5f;
    const int chordNow = juce::roundToInt(value(ids::chord));
    if (trig && (!lastTrig || chordNow != lastChordParam)) liveOn(chordNow - 1, 0, 0);
    else if (!trig && lastTrig) liveOff(0);
    lastTrig = trig;
    lastChordParam = chordNow;

    const bool learn = learning.load();
    const bool keysPlay = value(ids::midiTrig) > 0.5f, selectOnly = value(ids::extOnly) > 0.5f;
    if (!learn) { learnHeld.fill(false); learned.n = 0; }

    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        const int at = juce::jlimit(0, juce::jmax(0, num - 1), meta.samplePosition);
        const int n = m.getNoteNumber();
        if (learn && m.isNoteOnOrOff()) {
            if (m.isNoteOn()) {
                bool any = false;
                for (bool h : learnHeld) any = any || h;
                if (!any) learned.n = 0;                      // a fresh chord replaces the last one
                learnHeld[(size_t) n] = true;
                if (learned.n < pp::kMaxNotes) { learned.note[(size_t) learned.n] = n; learned.vel[(size_t) learned.n] = m.getVelocity(); ++learned.n; }
            } else {
                learnHeld[(size_t) n] = false;
                bool any = false;
                for (bool h : learnHeld) any = any || h;
                if (!any && learned.n > 0) {
                    learned.type = 1; learned.pattern = currentPattern(); learned.pad = chordNow - 1;
                    pushCapture(learned);
                    learned.n = 0;
                }
            }
            outMidi.addEvent(m, at);
            continue;
        }
        if (keysPlay && m.isNoteOnOrOff()) {
            int pad = -1;
            for (int base : { 36, 60, 84 }) if (n >= base && n < base + pp::kPads) pad = n - base;
            const bool retrigger = n == 35 || n == 59 || n == 83;
            if (pad >= 0 || retrigger) {
                advance(at);
                if (m.isNoteOn()) {
                    if (pad >= 0) select(pad);
                    if (retrigger || !selectOnly) {
                        liveKey = n;
                        liveOn(retrigger ? juce::roundToInt(value(ids::chord)) - 1 : pad, m.getVelocity(), at);
                    }
                } else if (n == liveKey) liveOff(at);
                continue;
            }
        }
        if (m.isAllNotesOff() || m.isAllSoundOff()) { advance(at); liveOff(at); synth.allOff(); }
        outMidi.addEvent(m, at);
    }
    advance(num);
    player.endBlock(num, *events);
    if (!running) recFrom = -1.0;

    wasRunning = running;
    wasHostClock = hostClock;
    expectedPpq = ppq + num * bps;
    if (!hostClock) internalPpq = ppq + num * bps;
    playSeqPad.store(running ? player.sequencePad() : -1);
    playLivePad.store(player.livePad());
    playPattern.store(running ? player.playingPattern() : -1);
    playPos.store(player.position());

    // Events are already in order per source; MidiBuffer keeps equal positions in insertion order.
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int off = juce::jlimit(0, juce::jmax(0, num - 1), e.offset);
        if (e.on) outMidi.addEvent(juce::MidiMessage::noteOn((int) e.channel, (int) e.note, (juce::uint8) e.vel), off);
        else outMidi.addEvent(juce::MidiMessage::noteOff((int) e.channel, (int) e.note), off);
    }
    midi.swapWith(outMidi);

    const bool synthOn = value(ids::synthOn) > 0.5f;
    const float vol = value(ids::synthVol), tone = value(ids::tone), rel = value(ids::release);
    float* l = buffer.getWritePointer(0);
    float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    auto renderTo = [&](int to) {
        if (to > pos) synth.render(l + pos, r ? r + pos : nullptr, to - pos, synthOn ? vol : 0.f, tone, rel);
        pos = juce::jmax(pos, to);
    };
    uint64_t lo = soundingNotes[0].load(), hi = soundingNotes[1].load();
    auto bit = [&](int n, bool on) {
        auto& w = n < 64 ? lo : hi;
        const uint64_t b = uint64_t(1) << (n & 63);
        w = on ? w | b : w & ~b;
    };
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        if (!m.isNoteOnOrOff()) continue;
        if (g.rootOut && g.rootChannel != g.channel && m.getChannel() == g.rootChannel) continue;
        renderTo(meta.samplePosition);
        if (m.isNoteOn()) synth.noteOn(m.getNoteNumber(), m.getVelocity());
        else synth.noteOff(m.getNoteNumber());
        bit(m.getNoteNumber(), m.isNoteOn());
    }
    renderTo(num);
    soundingNotes[0].store(lo);
    soundingNotes[1].store(hi);
}

juce::AudioProcessorEditor* ProgressionProcessor::createEditor() { return new ProgressionEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ProgressionProcessor(); }
