// Parameter IDs must never change after release (they are saved in Live Sets).
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"
#include <cmath>

namespace {
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout() {
    using Choice = juce::AudioParameterChoice;
    using Float = juce::AudioParameterFloat;
    using Int = juce::AudioParameterInt;
    using Bool = juce::AudioParameterBool;
    const auto percent = juce::AudioParameterFloatAttributes().withStringFromValueFunction(
        [](float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; });
    auto amount = [&](const juce::String& id, const juce::String& name, float def) {
        return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(0.f, 1.f), def, percent);
    };

    juce::AudioProcessorValueTreeState::ParameterLayout L;
    juce::StringArray maps, rates;
    for (int i = 0; i < dt::kMaps; ++i) maps.add(dt::mapName(i));
    for (int i = 0; i < dt::kNumRates; ++i) rates.add(dt::rateName(i));
    L.add(std::make_unique<Choice>(pid("map"), "Map", maps, 0));
    L.add(amount("x", "Map X", 0.2f));
    L.add(amount("y", "Map Y", 0.2f));
    const dt::Settings defaults;
    static const float density[dt::kParts] = { 0.5f, 0.5f, 0.5f, 0.4f };
    for (int i = 0; i < dt::kParts; ++i) {
        const juce::String n(i + 1), name = dt::partName(i);
        L.add(amount("density" + n, name + " Density", density[i]));
        L.add(amount("accent" + n, name + " Accent", 0.5f));
        L.add(amount("random" + n, name + " Random", 0.f));
        L.add(amount("echo" + n, name + " Echo Level", 0.f));
        L.add(std::make_unique<Bool>(pid("mute" + n), name + " Mute", false));
        L.add(std::make_unique<Bool>(pid("lock" + n), name + " Lock Position", false));
        L.add(amount("lockx" + n, name + " Locked X", 0.5f));
        L.add(amount("locky" + n, name + " Locked Y", 0.5f));
    }
    for (int i = 0; i < dt::kOutputs; ++i)
        L.add(std::make_unique<Int>(pid("note" + juce::String(i + 1)),
                                    juce::String(dt::partName(i % dt::kParts)) + (i < dt::kParts ? " Note" : " Echo Note"),
                                    0, 127, defaults.notes[(size_t) i]));
    L.add(std::make_unique<Choice>(pid("rate"), "Rate", rates, dt::kDefaultRate));
    L.add(std::make_unique<Int>(pid("length"), "Reset Step", 1, dt::kMaxLength, dt::kMaxLength));
    L.add(std::make_unique<Float>(pid("swing"), "Shuffle", juce::NormalisableRange<float>(50.f, 75.f, 1.f), 50.f));
    L.add(std::make_unique<Float>(pid("gate"), "Gate", juce::NormalisableRange<float>(0.05f, 1.f), 0.5f, percent));
    L.add(std::make_unique<Int>(pid("seed"), "Random Seed", 1, 999, 1));
    L.add(std::make_unique<Bool>(pid("on"), "On", true));
    L.add(std::make_unique<Choice>(pid("sync"), "Play", juce::StringArray { "With Live", "Free run" }, 0));
    L.add(std::make_unique<Int>(pid("channel"), "MIDI Channel", 1, 16, 1));
    L.add(std::make_unique<Bool>(pid("midiOut"), "MIDI Out", true));
    L.add(std::make_unique<Bool>(pid("synth"), "Preview Kit", true));
    L.add(amount("volume", "Preview Volume", 0.7f));
    L.add(std::make_unique<Int>(pid("bars"), "Export Bars", 1, 16, 4));
    L.add(std::make_unique<Bool>(pid("resetKey"), "Note 24 Restarts Beat", true));
    return L;
}
constexpr int kResetNote = 24;
constexpr size_t kUndoLimit = 100;
// Loading a preset leaves the routing set-up (notes, channel, sync, preview) as the user had it.
const char* const kPresetIds[] = { "map", "x", "y", "rate", "length", "swing", "gate", "seed" };
} // namespace

DrumTerrainProcessor::DrumTerrainProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "DrumTerrain", createLayout())
{
    auto raw = [this](const juce::String& id) { return apvts.getRawParameterValue(id); };
    for (int i = 0; i < dt::kParts; ++i) {
        const juce::String n(i + 1);
        pParts[(size_t) i] = { raw("density" + n), raw("accent" + n), raw("random" + n), raw("echo" + n),
                               raw("mute" + n), raw("lock" + n), raw("lockx" + n), raw("locky" + n) };
    }
    for (int i = 0; i < dt::kOutputs; ++i) pNotes[(size_t) i] = raw("note" + juce::String(i + 1));
    pMap = raw("map"); pX = raw("x"); pY = raw("y"); pRate = raw("rate"); pLength = raw("length");
    pSwing = raw("swing"); pGate = raw("gate"); pSeed = raw("seed"); pOn = raw("on"); pSync = raw("sync");
    pChannel = raw("channel"); pMidiOut = raw("midiOut"); pSynth = raw("synth"); pVolume = raw("volume");
    pBars = raw("bars"); pResetKey = raw("resetKey");
    hits.resize(4096);

    programs.count = [] { return dtp::numFactory(); };
    programs.name = [](int i) { return dtp::factoryName(i); };
    programs.load = [this](int i) { loadFactoryPreset(i); };
    programs.currentIndex = [this] { return currentFactory.load(); };
    startTimerHz(30);
}

DrumTerrainProcessor::~DrumTerrainProcessor() { stopTimer(); }

// ---- parameters ------------------------------------------------------------------------------
dt::Settings DrumTerrainProcessor::settings() const {
    dt::Settings s;
    auto whole = [](const std::atomic<float>* p) { return juce::roundToInt(p->load()); };
    auto flag = [](const std::atomic<float>* p) { return p->load() > 0.5f; };
    s.map = whole(pMap); s.x = pX->load(); s.y = pY->load();
    for (int i = 0; i < dt::kParts; ++i) {
        const auto& r = pParts[(size_t) i];
        s.parts[(size_t) i] = { r.density->load(), r.accent->load(), r.random->load(), r.echo->load(),
                                flag(r.mute), flag(r.lock), r.lockX->load(), r.lockY->load() };
    }
    for (int i = 0; i < dt::kOutputs; ++i) s.notes[(size_t) i] = whole(pNotes[(size_t) i]);
    s.rate = whole(pRate); s.length = whole(pLength); s.swing = pSwing->load() / 100.f;
    s.gate = pGate->load(); s.seed = (uint32_t) whole(pSeed);
    s.resetTick = resetTick.load();
    return s;
}

float DrumTerrainProcessor::param(const juce::String& id) const {
    const auto* v = apvts.getRawParameterValue(id);
    return v != nullptr ? v->load() : 0.f;
}

void DrumTerrainProcessor::setParam(const juce::String& id, float v) {
    if (auto* p = apvts.getParameter(id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(v));
        p->endChangeGesture();
    }
}

// ---- undo ------------------------------------------------------------------------------------
juce::ValueTree DrumTerrainProcessor::snapshot() const {
    juce::ValueTree t("Snapshot");
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) t.setProperty(r->paramID, r->getValue(), nullptr);
    return t;
}

void DrumTerrainProcessor::restore(const juce::ValueTree& t) {
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            const float v = (float) t.getProperty(r->paramID, r->getValue());
            if (std::abs(v - r->getValue()) > 1.0e-6f) r->setValueNotifyingHost(v);
        }
}

void DrumTerrainProcessor::pushUndo() {
    undoStack.push_back(snapshot());
    if (undoStack.size() > kUndoLimit) undoStack.erase(undoStack.begin());
    redoStack.clear();
}

void DrumTerrainProcessor::undo() {
    if (undoStack.empty()) return;
    redoStack.push_back(snapshot());
    restore(undoStack.back());
    undoStack.pop_back();
}

void DrumTerrainProcessor::redo() {
    if (redoStack.empty()) return;
    undoStack.push_back(snapshot());
    restore(redoStack.back());
    redoStack.pop_back();
}

// ---- actions ---------------------------------------------------------------------------------
void DrumTerrainProcessor::spawnPosition() {
    pushUndo();
    auto& r = juce::Random::getSystemRandom();
    setParam("x", r.nextFloat());
    setParam("y", r.nextFloat());
}

void DrumTerrainProcessor::randomDensity() {
    pushUndo();
    auto& r = juce::Random::getSystemRandom();
    for (int i = 0; i < dt::kParts; ++i) setParam("density" + juce::String(i + 1), 0.2f + 0.7f * r.nextFloat());
}

void DrumTerrainProcessor::reseed() {
    pushUndo();
    setParam("seed", (float) (1 + juce::Random::getSystemRandom().nextInt(999)));
}

void DrumTerrainProcessor::setLock(int part, bool shouldLock) {
    const juce::String n(part + 1);
    pushUndo();
    if (shouldLock) {
        setParam("lockx" + n, param("x"));
        setParam("locky" + n, param("y"));
    }
    setParam("lock" + n, shouldLock ? 1.f : 0.f);
}

// ---- presets ---------------------------------------------------------------------------------
void DrumTerrainProcessor::loadFactoryPreset(int index) {
    index = juce::jlimit(0, dtp::numFactory() - 1, index);
    pushUndo();
    for (const auto& [id, v] : dtp::factoryValues(index)) setParam(id, v);
    setParam("gate", 0.5f);
    setParam("seed", 1.f);
    currentFactory = index;
}

bool DrumTerrainProcessor::loadUserPreset(const juce::File& f) {
    auto xml = juce::parseXML(f);
    if (xml == nullptr || !xml->hasTagName("DrumTerrainPreset")) return false;
    pushUndo();
    auto apply = [this, &xml](const juce::String& id) {
        if (xml->hasAttribute(id)) setParam(id, (float) xml->getDoubleAttribute(id));
    };
    for (auto* id : kPresetIds) apply(id);
    for (int i = 1; i <= dt::kParts; ++i)
        for (auto* id : { "density", "accent", "random", "echo", "mute", "lock", "lockx", "locky" })
            apply(id + juce::String(i));
    currentFactory = -1;
    const juce::SpinLock::ScopedLockType lock(nameLock);
    userName = f.getFileNameWithoutExtension();
    return true;
}

bool DrumTerrainProcessor::saveUserPreset(const juce::String& name) {
    const auto legal = juce::File::createLegalFileName(name.trim());
    if (legal.isEmpty() || !dtp::userDirectory().createDirectory()) return false;
    juce::XmlElement xml("DrumTerrainPreset");
    for (auto* id : kPresetIds) xml.setAttribute(id, (double) param(id));
    for (int i = 1; i <= dt::kParts; ++i)
        for (auto* id : { "density", "accent", "random", "echo", "mute", "lock", "lockx", "locky" })
            xml.setAttribute(id + juce::String(i), (double) param(id + juce::String(i)));
    if (!xml.writeTo(dtp::userDirectory().getChildFile(legal + ".dtpreset"))) return false;
    currentFactory = -1;
    const juce::SpinLock::ScopedLockType lock(nameLock);
    userName = legal;
    return true;
}

juce::String DrumTerrainProcessor::presetName() const {
    const int i = currentFactory.load();
    if (i >= 0) return dtp::factoryName(i);
    const juce::SpinLock::ScopedLockType lock(nameLock);
    return userName;
}

juce::File DrumTerrainProcessor::createMidiExportFile() const {
    const auto s = settings();
    const auto data = dt::exportMidiFile(s, juce::roundToInt(param("bars")), lastBpm.load(),
                                         juce::roundToInt(param("channel")));
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("DrumTerrain");
    dir.createDirectory();
    auto file = dir.getChildFile("DrumTerrain_" + juce::String(dt::mapName(s.map)) + ".mid");
    file.replaceWithData(data.data(), data.size());
    return file;
}

void DrumTerrainProcessor::timerCallback() {
    const int output = learnOutput.load();
    const int note = learnedNote.exchange(-1);
    if (output >= 0 && note >= 0) {
        setParam("note" + juce::String(output + 1), (float) note);
        learnOutput = output + 1 < dt::kOutputs ? output + 1 : -1;   // move on to the next box
    }
}

// ---- playback --------------------------------------------------------------------------------
void DrumTerrainProcessor::prepareToPlay(double sampleRate, int) {
    sr = sampleRate;
    kit.prepare(sampleRate);
    freePosition = idleClock = 0.0;
    lastEnd = -1.0;
    running = false;
    resetTick = 0;
    pending.fill({});
}

bool DrumTerrainProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DrumTerrainProcessor::flushNotes(juce::MidiBuffer& midi, int sample) {
    for (auto& p : pending) {
        if (p.note >= 0) midi.addEvent(juce::MidiMessage::noteOff(p.channel, p.note), sample);
        p.note = -1;
    }
}

void DrumTerrainProcessor::noteOn(juce::MidiBuffer& midi, int note, int velocity, int channel, int sample, double off) {
    Pending* slot = nullptr;
    for (auto& p : pending) {
        if (p.note == note && p.channel == channel) {   // retrigger: release first
            midi.addEvent(juce::MidiMessage::noteOff(channel, note), sample);
            p.note = -1;
        }
        if (slot == nullptr && p.note < 0) slot = &p;
    }
    if (slot == nullptr) return;
    midi.addEvent(juce::MidiMessage::noteOn(channel, note, (juce::uint8) velocity), sample);
    *slot = { off, note, channel };
}

void DrumTerrainProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    bool resetAsked = false;
    const bool resetKey = pResetKey->load() > 0.5f;
    for (const auto meta : midi) {
        const auto m = meta.getMessage();
        if (!m.isNoteOn()) continue;
        if (learnOutput.load() >= 0) learnedNote = m.getNoteNumber();
        else if (resetKey && m.getNoteNumber() == kResetNote) resetAsked = true;
    }
    midi.clear();       // input is only used for learning notes and restarting the beat
    if (n <= 0) return;

    double bpm = lastBpm.load(), hostPpq = 0.0;
    bool hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm = bpm; }
            if (auto p = pos->getPpqPosition()) { hostPpq = *p; hostPlaying = pos->getIsPlaying(); }
        }
    const bool freeRun = pSync->load() > 0.5f || wrapperType == wrapperType_Standalone;
    const bool play = (hostPlaying || freeRun) && pOn->load() > 0.5f;
    const double beatsPerSample = bpm / 60.0 / sr;
    const auto s0 = settings();
    const int channel = juce::jlimit(1, 16, juce::roundToInt(pChannel->load()));
    const bool midiOut = pMidiOut->load() > 0.5f;
    const bool synth = pSynth->load() > 0.5f;
    const float volume = pVolume->load();
    if (!midiOut) flushNotes(midi, 0);

    double start = hostPlaying ? hostPpq : freePosition;
    double end = start + n * beatsPerSample;
    if (play) {
        const bool continuous = running && std::abs(start - lastEnd) < 0.001;
        if (continuous) start = lastEnd;      // exact hand-over, so no hit is lost or doubled
        else { flushNotes(midi, 0); resetTick = 0; }
        running = true;
        lastEnd = end;
        freePosition = end;
    } else {
        if (running) flushNotes(midi, 0);
        running = false;
        lastEnd = -1.0;
        freePosition = 0.0;
        resetTick = 0;
        // a clock for note-offs of auditioned sounds while the sequencer is stopped
        start = idleClock;
        end = idleClock = start + n * beatsPerSample;
    }

    if (play && resetAsked)     // the beat starts again on the next step
        resetTick = (long long) std::ceil(start / dt::rateBeats(s0.rate) - 1.0e-6);

    auto s = s0;
    s.resetTick = resetTick.load();
    const int count = play ? dt::collectHits(s, start, end, hits.data(), (int) hits.size()) : 0;

    auto sampleFor = [&](double t) { return juce::jlimit(0, n - 1, (int) ((t - start) / (end - start) * n)); };
    auto releaseUpTo = [&](double t) {
        for (auto& p : pending)
            if (p.note >= 0 && p.off <= t) {
                midi.addEvent(juce::MidiMessage::noteOff(p.channel, p.note), sampleFor(p.off));
                p.note = -1;
            }
    };
    // Note-offs from the idle clock and the song clock do not mix.
    if (!play)
        for (auto& p : pending)
            if (p.note >= 0 && (p.off < start || p.off > start + 1.0)) p.off = start;

    if (const unsigned bits = auditionBits.exchange(0))
        for (int o = 0; o < dt::kOutputs; ++o)
            if (bits & (1u << o)) {
                ++flash[o];
                if (synth) kit.hit(o, 100);
                if (midiOut) noteOn(midi, s.notes[(size_t) o], 100, channel, 0, start + 0.25);
            }

    float* left = buffer.getWritePointer(0);
    float* right = buffer.getWritePointer(1);
    int rendered = 0;
    for (int i = 0; i < count; ++i) {
        const auto& h = hits[(size_t) i];
        const int at = sampleFor(h.time);
        if (at > rendered) { kit.render(left + rendered, right + rendered, at - rendered, volume); rendered = at; }
        releaseUpTo(h.time);
        ++flash[h.output];
        if (synth) kit.hit(h.output, h.velocity);
        if (midiOut) noteOn(midi, h.note, h.velocity, channel, at, h.time + h.length);
    }
    if (rendered < n) kit.render(left + rendered, right + rendered, n - rendered, volume);
    releaseUpTo(end - 1.0e-9);

    for (int c = 0; c < buffer.getNumChannels(); ++c)
        juce::FloatVectorOperations::clip(buffer.getWritePointer(c), buffer.getReadPointer(c), -1.f, 1.f, n);

    playPosition = play ? start : -1.0;
}

// ---- state -----------------------------------------------------------------------------------
void DrumTerrainProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    xml->setAttribute("factory", currentFactory.load());
    xml->setAttribute("userName", presetName());
    copyXmlToBinary(*xml, dest);
}

void DrumTerrainProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    currentFactory = juce::jlimit(-1, dtp::numFactory() - 1, xml->getIntAttribute("factory", 0));
    {
        const juce::SpinLock::ScopedLockType lock(nameLock);
        userName = xml->getStringAttribute("userName");
    }
    for (auto* a : { "factory", "userName" }) xml->removeAttribute(a);
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessorEditor* DrumTerrainProcessor::createEditor() { return new DrumTerrainEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DrumTerrainProcessor(); }
