#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <cmath>

namespace {
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }
}

juce::AudioProcessorValueTreeState::ParameterLayout WindsProcessor::createLayout() {
    using Choice = juce::AudioParameterChoice;
    using Int = juce::AudioParameterInt;
    using Float = juce::AudioParameterFloat;
    using Bool = juce::AudioParameterBool;
    auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction(
        [](float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; });
    auto signedInt = juce::AudioParameterIntAttributes().withStringFromValueFunction(
        [](int v, int) { return (v > 0 ? "+" : "") + juce::String(v); });
    auto noteName = juce::AudioParameterIntAttributes().withStringFromValueFunction(
        [](int v, int) { return juce::MidiMessage::getMidiNoteName(v, true, true, 3); });
    juce::StringArray rates, scales, outputs, keys { "Base" };
    for (int i = 0; i < fw::kNumRates; ++i) rates.add(fw::rateName(i));
    for (int i = 0; i < fw::kNumScales; ++i) scales.add(fw::scaleName(i));
    for (int i = 0; i < fw::kNumOutputs; ++i) outputs.add(fw::outputName(i));
    for (auto* k : { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }) keys.add(k);

    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<Choice>(pid(ids::playMode), "Play Mode", juce::StringArray { "Song", "Free run", "Keys held", "Keys latch" }, 0));
    l.add(std::make_unique<Int>(pid(ids::base), "Base Note", 0, 108, 60, noteName));
    l.add(std::make_unique<Int>(pid(ids::globalSteps), "Cycle Steps", 1, 32, 16));
    l.add(std::make_unique<Float>(pid(ids::masterVary), "Master Vary", juce::NormalisableRange<float>(0.f, 2.f), 1.f, pct));
    l.add(std::make_unique<Int>(pid(ids::variation), "Variation", 1, 999, 1));
    l.add(std::make_unique<Bool>(pid(ids::evolve), "Evolve", true));
    l.add(std::make_unique<Bool>(pid(ids::toScale), "To Scale", true));
    l.add(std::make_unique<Choice>(pid(ids::key), "Key", keys, 0));
    l.add(std::make_unique<Choice>(pid(ids::scale), "Scale", scales, 1));
    l.add(std::make_unique<Int>(pid(ids::octave), "Octave", -2, 2, 0, signedInt));
    l.add(std::make_unique<Choice>(pid(ids::output), "Output", outputs, 0));
    l.add(std::make_unique<Int>(pid(ids::channel), "MIDI Channel", 1, 16, 1));
    l.add(std::make_unique<Bool>(pid(ids::split), "Channel Per Line", false));
    l.add(std::make_unique<Bool>(pid(ids::mute), "Mute", false));
    l.add(std::make_unique<Int>(pid(ids::freezeStart), "Freeze Start", 0, 31, 0));
    l.add(std::make_unique<Int>(pid(ids::freezeLen), "Freeze Length", 0, 32, 0));
    l.add(std::make_unique<Bool>(pid(ids::synthOn), "Preview Synth", true));
    l.add(std::make_unique<Float>(pid(ids::synthVol), "Synth Volume", juce::NormalisableRange<float>(0.f, 1.f), 0.6f, pct));
    l.add(std::make_unique<Float>(pid(ids::tone), "Synth Tone", juce::NormalisableRange<float>(0.f, 1.f), 0.35f, pct));

    for (int i = 0; i < fw::kLines; ++i) {
        const auto name = juce::String(fw::lineName(i)) + " ";
        auto id = [i](int p) { return juce::String(ids::line(i, p)); };
        auto addPct = [&](int p, const char* n, float lo, float hi, float def) {
            l.add(std::make_unique<Float>(pid(id(p)), name + n, juce::NormalisableRange<float>(lo, hi), def, pct));
        };
        auto addInt = [&](int p, const char* n, int lo, int hi, int def) {
            l.add(std::make_unique<Int>(pid(id(p)), name + n, lo, hi, def));
        };
        l.add(std::make_unique<Bool>(pid(id(ids::On)), name + "On", i == 0));
        addInt(ids::Steps, "Steps", 1, 32, 16);
        l.add(std::make_unique<Choice>(pid(id(ids::Rate)), name + "Rate", rates, 7));
        l.add(std::make_unique<Int>(pid(id(ids::Shift)), name + "Shift", -4, 4, 0, signedInt));
        addInt(ids::Density, "Pattern", 1, 32, 4);
        addPct(ids::PatVary, "Pattern Vary", 0.f, 1.f, 0.f);
        addPct(ids::Bias, "Vary Bias", -1.f, 1.f, 0.f);
        addPct(ids::Length, "Note Length", 0.1f, 2.f, 0.8f);
        addPct(ids::LenVary, "Length Vary", 0.f, 1.f, 0.f);
        addInt(ids::Velocity, "Velocity", 1, 127, 100);
        addPct(ids::VelVary, "Velocity Vary", 0.f, 1.f, 0.f);
        addPct(ids::PitchVary, "Pitch Vary", 0.f, 1.f, 0.f);
        addPct(ids::Spread, "Pitch Spread", 0.f, 1.f, 0.5f);
        addInt(ids::High, "Range Up", 0, 24, 12);
        addInt(ids::Low, "Range Down", 0, 24, 0);
        l.add(std::make_unique<Int>(pid(id(ids::Offset)), name + "Offset", -24, 24, 0, signedInt));
        l.add(std::make_unique<Bool>(pid(id(ids::Freeze)), name + "Can Freeze", true));
    }
    return l;
}

WindsProcessor::WindsProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "FourWinds", createLayout()),
      sched(std::make_unique<fw::Scheduler>()),
      events(std::make_unique<fw::EventList>())
{
    for (int i = 0; i < fw::kLines; ++i)
        for (int p = 0; p < ids::kNumLineParams; ++p)
            lineRaw[(size_t) i][(size_t) p] = apvts.getRawParameterValue(juce::String(ids::line(i, p)));
    programs.count = [] { return (int) fw::factoryPresets().size(); };
    programs.name = [] (int i) { return juce::String(fw::factoryPresets()[(size_t) i].name); };
    programs.load = [this] (int i) { loadFactory(i); };
    programs.currentIndex = [this] { return factoryIndex; };
}

void WindsProcessor::setParam(const juce::String& id, float v) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
    }
}

fw::Settings WindsProcessor::buildSettings() const {
    fw::Settings s;
    for (int i = 0; i < fw::kLines; ++i) {
        auto get = [&](int p) { return lineRaw[(size_t) i][(size_t) p]->load(); };
        auto geti = [&](int p) { return juce::roundToInt(get(p)); };
        auto& l = s.line[(size_t) i];
        l.on = get(ids::On) > 0.5f;
        l.steps = geti(ids::Steps);
        l.rate = geti(ids::Rate);
        l.shift = geti(ids::Shift);
        l.density = geti(ids::Density);
        l.patVary = get(ids::PatVary);
        l.bias = get(ids::Bias);
        l.length = get(ids::Length);
        l.lenVary = get(ids::LenVary);
        l.velocity = geti(ids::Velocity);
        l.velVary = get(ids::VelVary);
        l.pitchVary = get(ids::PitchVary);
        l.spread = get(ids::Spread);
        l.high = geti(ids::High);
        l.low = geti(ids::Low);
        l.offset = geti(ids::Offset);
        l.freezable = get(ids::Freeze) > 0.5f;
    }
    auto geti = [this](const char* id) { return juce::roundToInt(value(id)); };
    const int lead = keyBase.load();
    s.base = geti(ids::playMode) >= 2 && lead >= 0 ? lead : geti(ids::base);
    s.globalSteps = geti(ids::globalSteps);
    s.masterVary = value(ids::masterVary);
    s.variation = geti(ids::variation);
    s.evolve = value(ids::evolve) > 0.5f;
    s.toScale = value(ids::toScale) > 0.5f;
    s.key = geti(ids::key) - 1;
    s.scale = geti(ids::scale);
    s.octave = geti(ids::octave);
    s.output = geti(ids::output);
    s.channel = geti(ids::channel);
    s.split = value(ids::split) > 0.5f;
    s.mute = value(ids::mute) > 0.5f;
    s.freezeStart = geti(ids::freezeStart);
    s.freezeLen = geti(ids::freezeLen);
    return s;
}

fw::Take WindsProcessor::currentTake() const {
    const juce::SpinLock::ScopedLockType sl(takeLock);
    return take;
}

void WindsProcessor::newVariation() {
    const int now = juce::roundToInt(value(ids::variation));
    int next = 1 + juce::Random::getSystemRandom().nextInt(999);
    if (next == now) next = next % 999 + 1;
    setParam(ids::variation, (float) next);
}

void WindsProcessor::loadFactory(int index) {
    const auto& all = fw::factoryPresets();
    if (index < 0 || index >= (int) all.size()) return;
    const auto& s = all[(size_t) index].settings;
    for (int i = 0; i < fw::kLines; ++i) {
        const auto& l = s.line[(size_t) i];
        const float v[ids::kNumLineParams] = {
            l.on ? 1.f : 0.f, (float) l.steps, (float) l.rate, (float) l.shift, (float) l.density, l.patVary, l.bias,
            l.length, l.lenVary, (float) l.velocity, l.velVary, l.pitchVary, l.spread, (float) l.high, (float) l.low,
            (float) l.offset, l.freezable ? 1.f : 0.f };
        for (int p = 0; p < ids::kNumLineParams; ++p) setParam(juce::String(ids::line(i, p)), v[p]);
    }
    // play mode, channel routing and the preview synth are left as the user set them
    setParam(ids::base, (float) s.base);
    setParam(ids::globalSteps, (float) s.globalSteps);
    setParam(ids::masterVary, s.masterVary);
    setParam(ids::variation, (float) s.variation);
    setParam(ids::evolve, s.evolve ? 1.f : 0.f);
    setParam(ids::toScale, s.toScale ? 1.f : 0.f);
    setParam(ids::key, (float) (s.key + 1));
    setParam(ids::scale, (float) s.scale);
    setParam(ids::octave, (float) s.octave);
    setParam(ids::output, (float) s.output);
    setParam(ids::mute, 0.f);
    setParam(ids::freezeStart, 0.f);
    setParam(ids::freezeLen, 0.f);
    { const juce::SpinLock::ScopedLockType sl(takeLock); take = {}; }
    factoryIndex = index;
    presetName = all[(size_t) index].name;
}

namespace {
juce::String lineToString(const fw::Line& l) {
    juce::StringArray a;
    for (int v : { (int) l.on, l.steps, l.rate, l.shift, l.density, l.velocity, l.high, l.low, l.offset, (int) l.freezable }) a.add(juce::String(v));
    for (float v : { l.patVary, l.bias, l.length, l.lenVary, l.velVary, l.pitchVary, l.spread }) a.add(juce::String(v, 6));
    return a.joinIntoString(" ");
}
bool lineFromString(fw::Line& l, const juce::String& s) {
    const auto a = juce::StringArray::fromTokens(s, " ", "");
    if (a.size() != 17) return false;
    auto i = [&](int k) { return a[k].getIntValue(); };
    auto f = [&](int k) { return a[k].getFloatValue(); };
    l.on = i(0) != 0; l.steps = i(1); l.rate = i(2); l.shift = i(3); l.density = i(4); l.velocity = i(5);
    l.high = i(6); l.low = i(7); l.offset = i(8); l.freezable = i(9) != 0;
    l.patVary = f(10); l.bias = f(11); l.length = f(12); l.lenVary = f(13); l.velVary = f(14); l.pitchVary = f(15); l.spread = f(16);
    return true;
}
}

std::unique_ptr<juce::XmlElement> WindsProcessor::stateXml() {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return nullptr;
    xml->setAttribute("presetName", presetName);
    xml->setAttribute("factoryIndex", factoryIndex);
    const auto t = currentTake();
    if (t.valid) {
        auto* e = xml->createNewChildElement("Take");
        e->setAttribute("steps", t.globalSteps);
        e->setAttribute("vary", (double) t.masterVary);
        e->setAttribute("variation", t.variation);
        e->setAttribute("cycle", juce::String((juce::int64) t.cycle));
        for (int i = 0; i < fw::kLines; ++i) e->setAttribute("l" + juce::String(i), lineToString(t.line[(size_t) i]));
    }
    return xml;
}

bool WindsProcessor::applyXml(const juce::XmlElement& xml) {
    if (!xml.hasTagName(apvts.state.getType())) return false;
    auto copy = std::make_unique<juce::XmlElement>(xml);
    fw::Take loaded;
    if (auto* e = copy->getChildByName("Take")) {
        loaded.valid = true;
        loaded.globalSteps = e->getIntAttribute("steps", 16);
        loaded.masterVary = (float) e->getDoubleAttribute("vary", 1.0);
        loaded.variation = e->getIntAttribute("variation", 1);
        loaded.cycle = e->getStringAttribute("cycle").getLargeIntValue();
        for (int i = 0; i < fw::kLines; ++i)
            loaded.valid = lineFromString(loaded.line[(size_t) i], e->getStringAttribute("l" + juce::String(i))) && loaded.valid;
        copy->removeChildElement(e, true);
    }
    presetName = copy->getStringAttribute("presetName", "Init");
    factoryIndex = copy->getIntAttribute("factoryIndex", 0);
    apvts.replaceState(juce::ValueTree::fromXml(*copy));
    { const juce::SpinLock::ScopedLockType sl(takeLock); take = loaded; }
    return true;
}

void WindsProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = stateXml()) copyXmlToBinary(*xml, dest);
}
void WindsProcessor::setStateInformation(const void* d, int size) {
    if (auto xml = getXmlFromBinary(d, size)) applyXml(*xml);
}

juce::File WindsProcessor::userFolder() {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("FourWinds").getChildFile("Presets");
}
bool WindsProcessor::saveUser(const juce::File& f) {
    f.getParentDirectory().createDirectory();
    presetName = f.getFileNameWithoutExtension();
    auto xml = stateXml();
    return xml != nullptr && xml->writeTo(f);
}
bool WindsProcessor::loadUser(const juce::File& f) {
    auto xml = juce::parseXML(f);
    if (xml == nullptr || !applyXml(*xml)) return false;
    presetName = f.getFileNameWithoutExtension();
    return true;
}

// One cycle of what is on screen (four when the lines evolve), for dragging into a clip.
juce::File WindsProcessor::createMidiExportFile() const {
    auto s = buildSettings();
    s.mute = false;
    const auto t = currentTake();
    const int cycles = s.evolve ? 4 : 1;
    const double beats = cycles * fw::cycleBeats(s.globalSteps);
    constexpr int tpq = 960, block = 4096;
    const double bps = 1.0 / tpq;                      // one "sample" per tick
    const int total = juce::roundToInt(beats * tpq);

    auto sc = std::make_unique<fw::Scheduler>();
    auto ev = std::make_unique<fw::EventList>();
    juce::MidiMessageSequence seq;
    auto collect = [&](int at) {
        for (int i = 0; i < ev->n; ++i) {
            const auto& e = ev->e[(size_t) i];
            const double time = at + e.sampleOffset;
            if (e.type == fw::Event::NoteOn) seq.addEvent(juce::MidiMessage::noteOn((int) e.channel, (int) e.data1, (juce::uint8) e.data2), time);
            else seq.addEvent(juce::MidiMessage::noteOff((int) e.channel, (int) e.data1), time);
        }
    };
    for (int at = 0; at < total; at += block) {
        ev->clear();
        sc->process(s, t, at * bps, bps, juce::jmin(block, total - at), *ev);
        collect(at);
    }
    ev->clear(); sc->allOff(0, *ev); collect(total);
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(tpq);
    mf.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("FourWinds");
    dir.createDirectory();
    auto f = dir.getChildFile("FourWinds_" + juce::String(s.variation) + ".mid");
    f.deleteFile();
    juce::FileOutputStream os(f);
    if (os.openedOk()) mf.writeTo(os);
    return f;
}

void WindsProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    events->clear();
    sched->allOff(0, *events);
    events->clear();
    internalPpq = 0.0; expectedPpq = -1.0; origin = 0.0; wasRunning = false; keysActive = false;
    numHeld = 0; latched = -1;
    keyBase.store(-1);
}

void WindsProcessor::emit(int offset, juce::MidiBuffer& out) {
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int at = offset + e.sampleOffset;
        if (e.type == fw::Event::NoteOn) {
            out.addEvent(juce::MidiMessage::noteOn((int) e.channel, (int) e.data1, (juce::uint8) e.data2), at);
            hits[(size_t) (e.line % fw::kLines)].fetch_add(1);
        } else out.addEvent(juce::MidiMessage::noteOff((int) e.channel, (int) e.data1), at);
    }
    events->clear();
}

// Generates samples [from, to) of the block with the current key state.
void WindsProcessor::runSegment(int from, int to, double ppq, double bps, bool hostPlaying, juce::MidiBuffer& out) {
    if (to <= from) return;
    const int mode = juce::roundToInt(value(ids::playMode));
    const bool running = mode == 0 ? hostPlaying : mode == 1 ? true : keysActive;
    if (!running) {
        if (wasRunning) { sched->allOff(0, *events); emit(from, out); }
        wasRunning = false;
        playBeat.store(-1.0);
        return;
    }
    const double beat = ppq + from * bps - (mode >= 2 ? origin : 0.0);
    const auto s = buildSettings();
    {
        const juce::SpinLock::ScopedTryLockType sl(takeLock);
        if (sl.isLocked()) {
            const bool again = recapture.exchange(false);
            if (s.freezeLen <= 0) take.valid = false;
            else if (!take.valid || again)
                take = fw::captureTake(s, (int64_t) std::floor(std::max(0.0, beat) / fw::cycleBeats(s.globalSteps)));
            audioTake = take;
        }
    }
    sched->process(s, audioTake, beat, bps, to - from, *events);
    emit(from, out);
    wasRunning = true;
    playBeat.store(std::max(0.0, beat + (to - from) * bps));
}

void WindsProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int num = buffer.getNumSamples();
    buffer.clear();

    bool hostPlaying = false, havePpq = false;
    double bpm = lastBpm.load(), hostPpq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            hostPlaying = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm.store(bpm); }
            if (auto pp = pos->getPpqPosition()) { hostPpq = *pp; havePpq = true; }
        }
    const bool hostClock = hostPlaying && havePpq;
    const double ppq = hostClock ? hostPpq : internalPpq;
    const double bps = bpm / 60.0 / sampleRate;
    const int mode = juce::roundToInt(value(ids::playMode));

    juce::MidiBuffer out;
    // a loop, a locate or a clock change: drop what is sounding
    if (wasRunning && expectedPpq >= 0.0 && std::abs(ppq - expectedPpq) > 0.02) {
        events->clear();
        sched->allOff(0, *events);
        emit(0, out);
        if (mode >= 2) origin = std::ceil(ppq * 4.0 - 0.12) / 4.0;
    }
    if (mode != 3) latched = -1;
    if (mode < 2) { keysActive = false; keyBase.store(-1); }

    // key modes: the newest held (or latched) note leads; playback starts on the sixteenth grid
    auto updateKeys = [&](int at) {
        const int lead = mode == 3 ? latched : (numHeld > 0 ? held[numHeld - 1] : -1);
        const bool active = mode >= 2 && lead >= 0;
        if (active && !keysActive) origin = std::ceil((ppq + at * bps) * 4.0 - 0.12) / 4.0;
        keysActive = active;
        if (active) keyBase.store(lead);
    };
    updateKeys(0);

    int done = 0;
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        const int at = juce::jlimit(0, juce::jmax(0, num - 1), meta.samplePosition);
        const bool on = m.isNoteOn(), off = m.isNoteOff(), panic = m.isAllNotesOff() || m.isAllSoundOff();
        if (!on && !off && !panic) continue;
        runSegment(done, at, ppq, bps, hostPlaying, out);
        done = juce::jmax(done, at);
        const int n = m.getNoteNumber();
        if (on || off)
            for (int i = 0; i < numHeld; ++i) if (held[i] == n) {
                for (int j = i; j < numHeld - 1; ++j) held[j] = held[j + 1];
                --numHeld; break;
            }
        if (on) {
            if (numHeld < 32) held[numHeld++] = n;
            if (mode == 3) latched = latched == n ? -1 : n;
        }
        if (panic) { numHeld = 0; latched = -1; }
        updateKeys(at);
    }
    runSegment(done, num, ppq, bps, hostPlaying, out);

    expectedPpq = ppq + num * bps;
    internalPpq = ppq + num * bps;
    midi.swapWith(out);

    const bool synthOn = value(ids::synthOn) > 0.5f;
    const float vol = value(ids::synthVol), tone = value(ids::tone);
    float* l = buffer.getWritePointer(0);
    float* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    auto renderTo = [&](int to) {
        if (synthOn && to > pos) synth.render(l + pos, r ? r + pos : nullptr, to - pos, vol, tone);
        pos = juce::jmax(pos, to);
    };
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        renderTo(meta.samplePosition);
        if (m.isNoteOn()) synth.noteOn(m.getNoteNumber(), m.getVelocity(), m.getChannel() - 1);
        else if (m.isNoteOff()) synth.noteOff(m.getNoteNumber());
    }
    renderTo(num);
    if (!synthOn) synth.allOff();
}

juce::AudioProcessorEditor* WindsProcessor::createEditor() { return new WindsEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WindsProcessor(); }
