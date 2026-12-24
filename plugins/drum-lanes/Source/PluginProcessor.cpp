// Parameter IDs and Bank state format must never change after release (they are saved in Live Sets).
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
    auto amount = [&](const char* id, const char* name, float lo, float hi, float def) {
        return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, hi), def, percent);
    };

    juce::AudioProcessorValueTreeState::ParameterLayout L;
    L.add(std::make_unique<Choice>(pid("pattern"), "Pattern", juce::StringArray { "A", "B", "C", "D", "E", "F", "G", "H" }, 0));
    L.add(amount("shuffle", "Shuffle", 0.f, 1.f, 0.f));
    L.add(amount("gate", "Gate", 0.05f, 1.f, 0.5f));
    L.add(amount("chance", "Chance", 0.f, 1.f, 1.f));
    L.add(amount("velocity", "Velocity", 0.1f, 1.5f, 1.f));
    for (int i = 0; i < dl::kLanes; ++i)
        L.add(std::make_unique<Bool>(pid("mute" + juce::String(i + 1)), juce::String(dl::laneName(i)) + " Mute", false));
    for (int i = 0; i < dl::kLanes; ++i)
        L.add(std::make_unique<Bool>(pid("solo" + juce::String(i + 1)), juce::String(dl::laneName(i)) + " Solo", false));
    L.add(std::make_unique<Choice>(pid("patSwitch"), "Pattern Change", juce::StringArray { "Instant", "Next beat", "Next bar" }, 2));
    L.add(std::make_unique<Choice>(pid("sync"), "Play", juce::StringArray { "With Live", "Free run" }, 0));
    L.add(std::make_unique<Int>(pid("channel"), "MIDI Channel", 1, 16, 1));
    L.add(std::make_unique<Bool>(pid("midiOut"), "MIDI Out", true));
    L.add(std::make_unique<Bool>(pid("keys"), "Keys Select Patterns", true));
    L.add(std::make_unique<Bool>(pid("synth"), "Preview Kit", true));
    L.add(amount("volume", "Preview Volume", 0.f, 1.f, 0.7f));
    L.add(std::make_unique<Int>(pid("bars"), "Export Bars", 1, 16, 2));
    return L;
}
constexpr int kFirstPatternKey = 24;   // notes 24..31 pick patterns A..H
constexpr size_t kUndoLimit = 100;
} // namespace

DrumLanesProcessor::DrumLanesProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "DrumLanes", createLayout())
{
    auto raw = [this](const juce::String& id) { return apvts.getRawParameterValue(id); };
    pPattern = raw("pattern"); pSwitch = raw("patSwitch"); pSync = raw("sync"); pShuffle = raw("shuffle");
    pGate = raw("gate"); pChance = raw("chance"); pVelocity = raw("velocity"); pChannel = raw("channel");
    pMidiOut = raw("midiOut"); pKeys = raw("keys"); pSynth = raw("synth"); pVolume = raw("volume"); pBars = raw("bars");
    for (int i = 0; i < dl::kLanes; ++i) {
        pMute[i] = raw("mute" + juce::String(i + 1));
        pSolo[i] = raw("solo" + juce::String(i + 1));
    }
    hits.resize(2048);

    programs.count = [] { return dlp::numFactory(); };
    programs.name = [](int i) { return dlp::factoryName(i); };
    programs.load = [this](int i) { loadFactoryPreset(i); };
    programs.currentIndex = [this] { return currentFactory.load(); };
    startTimerHz(30);
}

DrumLanesProcessor::~DrumLanesProcessor() { stopTimer(); }

// ---- bank ------------------------------------------------------------------------------------
dl::Bank DrumLanesProcessor::bank() const {
    const juce::SpinLock::ScopedLockType lock(bankLock);
    return shared;
}

void DrumLanesProcessor::publish(const dl::Bank& b) {
    const juce::SpinLock::ScopedLockType lock(bankLock);
    shared = b;
    ++version;
}

void DrumLanesProcessor::pushUndo() {
    undoStack.push_back(bank());
    if (undoStack.size() > kUndoLimit) undoStack.erase(undoStack.begin());
    redoStack.clear();
}

void DrumLanesProcessor::edit(const std::function<void(dl::Bank&)>& change, bool undoable) {
    if (undoable) pushUndo();
    auto b = bank();
    change(b);
    publish(b);
}

void DrumLanesProcessor::undo() {
    if (undoStack.empty()) return;
    redoStack.push_back(bank());
    publish(undoStack.back());
    undoStack.pop_back();
}

void DrumLanesProcessor::redo() {
    if (redoStack.empty()) return;
    undoStack.push_back(bank());
    publish(redoStack.back());
    redoStack.pop_back();
}

void DrumLanesProcessor::setParam(const juce::String& id, float v) {
    if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(v));
}

// ---- presets ---------------------------------------------------------------------------------
void DrumLanesProcessor::loadFactoryPreset(int index) {
    index = juce::jlimit(0, dlp::numFactory() - 1, index);
    dl::Bank b;
    float shuffle = 0.f;
    dlp::loadFactory(index, b, shuffle);
    pushUndo();
    publish(b);
    currentFactory = index;
    setParam("shuffle", shuffle);
    setParam("pattern", 0.f);
}

bool DrumLanesProcessor::loadUserPreset(const juce::File& f) {
    dl::Bank b;
    float shuffle = 0.f;
    if (!dlp::loadUser(f, b, shuffle)) return false;
    pushUndo();
    publish(b);
    {
        const juce::SpinLock::ScopedLockType lock(bankLock);
        userName = f.getFileNameWithoutExtension();
    }
    currentFactory = -1;
    setParam("shuffle", shuffle);
    return true;
}

bool DrumLanesProcessor::saveUserPreset(const juce::String& name) {
    if (!dlp::saveUser(name, bank(), value(pShuffle))) return false;
    const juce::SpinLock::ScopedLockType lock(bankLock);
    userName = juce::File::createLegalFileName(name.trim());
    currentFactory = -1;
    return true;
}

juce::String DrumLanesProcessor::presetName() const {
    const int i = currentFactory.load();
    if (i >= 0) return dlp::factoryName(i);
    const juce::SpinLock::ScopedLockType lock(bankLock);
    return userName;
}

// ---- playback --------------------------------------------------------------------------------
int DrumLanesProcessor::editPattern() const { return juce::jlimit(0, dl::kPatterns - 1, juce::roundToInt(value(pPattern))); }

void DrumLanesProcessor::selectPattern(int index) {
    keyPattern = -1;
    setParam("pattern", (float) index);
}

dl::Settings DrumLanesProcessor::settings() const {
    dl::Settings s;
    s.shuffle = value(pShuffle);
    s.gate = value(pGate);
    s.chance = value(pChance);
    s.velocity = value(pVelocity);
    for (int i = 0; i < dl::kLanes; ++i) {
        if (value(pMute[i]) > 0.5f) s.muteMask |= (uint8_t) (1 << i);
        if (value(pSolo[i]) > 0.5f) s.soloMask |= (uint8_t) (1 << i);
    }
    return s;
}

juce::File DrumLanesProcessor::createMidiExportFile() const {
    const int pattern = editPattern();
    const auto data = dl::exportMidiFile(bank(), pattern, settings(), juce::roundToInt(value(pBars)),
                                         lastBpm.load(), juce::roundToInt(value(pChannel)));
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("DrumLanes");
    dir.createDirectory();
    auto file = dir.getChildFile("DrumLanes_" + juce::String::charToString((juce::juce_wchar) ('A' + pattern)) + ".mid");
    file.replaceWithData(data.data(), data.size());
    return file;
}

void DrumLanesProcessor::timerCallback() {
    int k = keyPattern.load();
    if (k >= 0) {
        setParam("pattern", (float) k);
        keyPattern.compare_exchange_strong(k, -1);
    }
}

void DrumLanesProcessor::prepareToPlay(double sampleRate, int) {
    sr = sampleRate;
    kit.prepare(sampleRate);
    freePosition = 0.0;
    lastEnd = -1.0;
    running = false;
    pending.fill({});
}

bool DrumLanesProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DrumLanesProcessor::flushNotes(juce::MidiBuffer& midi, int sample) {
    for (auto& p : pending) {
        if (p.note >= 0) midi.addEvent(juce::MidiMessage::noteOff(p.channel, p.note), sample);
        p.note = -1;
    }
}

void DrumLanesProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();

    if (version.load() != audioVersion) {
        const juce::SpinLock::ScopedTryLockType lock(bankLock);
        if (lock.isLocked()) { audioBank = shared; audioVersion = version.load(); }
    }

    if (value(pKeys) > 0.5f)
        for (const auto meta : midi) {
            const auto m = meta.getMessage();
            const int key = m.getNoteNumber() - kFirstPatternKey;
            if (m.isNoteOn() && key >= 0 && key < dl::kPatterns) keyPattern = key;
        }
    midi.clear();       // input is only used for pattern keys
    if (n <= 0) return;

    // ---- position ----
    bool hostPlaying = false;
    double bpm = lastBpm.load(), hostPpq = 0.0, barStart = 0.0, barLength = 4.0;
    bool haveBarStart = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm = bpm; }
            if (auto p = pos->getPpqPosition()) { hostPpq = *p; hostPlaying = pos->getIsPlaying(); }
            if (auto s = pos->getPpqPositionOfLastBarStart()) { barStart = *s; haveBarStart = true; }
            if (auto t = pos->getTimeSignature())
                if (t->numerator > 0 && t->denominator > 0) barLength = t->numerator * 4.0 / t->denominator;
        }
    const bool freeRun = value(pSync) > 0.5f || wrapperType == wrapperType_Standalone;
    const bool play = hostPlaying || freeRun;
    const double beatsPerSample = bpm / 60.0 / sr;
    const int key = keyPattern.load();
    const int target = key >= 0 ? key : editPattern();

    if (!play) {
        flushNotes(midi, 0);
        running = false;
        lastEnd = -1.0;
        freePosition = 0.0;
        activePattern = target;
        playPosition = -1.0;
        playingPattern = activePattern;
        kit.render(buffer.getWritePointer(0), buffer.getWritePointer(1), n, value(pVolume));
        return;
    }

    double start = hostPlaying ? hostPpq : freePosition;
    const bool continuous = running && std::abs(start - lastEnd) < 0.001;
    if (continuous) start = lastEnd;          // exact hand-over, so no hit is lost or doubled
    else { flushNotes(midi, 0); activePattern = target; }
    const double end = (hostPlaying ? hostPpq : freePosition) + n * beatsPerSample;
    running = true;
    lastEnd = end;
    freePosition = end;

    // ---- pattern changes, then hits ----
    double switchAt = end;
    if (target != activePattern) {
        const int mode = juce::roundToInt(value(pSwitch));
        if (mode == 0) activePattern = target;
        else {
            const double unit = mode == 1 ? 1.0 : barLength;
            const double origin = (mode == 2 && haveBarStart && hostPlaying) ? barStart : 0.0;
            const double boundary = origin + std::ceil((start - origin) / unit - 1.0e-9) * unit;
            if (boundary < end) switchAt = juce::jmax(start, boundary);
        }
    }
    const auto s = settings();
    int count = dl::collectHits(audioBank, activePattern, s, start, switchAt, hits.data(), (int) hits.size());
    if (switchAt < end) {
        activePattern = target;
        count += dl::collectHits(audioBank, activePattern, s, switchAt, end, hits.data() + count, (int) hits.size() - count);
    }

    // ---- events in time order ----
    const bool midiOut = value(pMidiOut) > 0.5f;
    const bool synth = value(pSynth) > 0.5f;
    const int channel = juce::jlimit(1, 16, juce::roundToInt(value(pChannel)));
    const float volume = value(pVolume);
    if (!midiOut) flushNotes(midi, 0);
    auto sampleFor = [&](double t) { return juce::jlimit(0, n - 1, (int) ((t - start) / (end - start) * n)); };
    auto releaseUpTo = [&](double t) {
        for (auto& p : pending)
            if (p.note >= 0 && p.off <= t) {
                midi.addEvent(juce::MidiMessage::noteOff(p.channel, p.note), sampleFor(p.off));
                p.note = -1;
            }
    };

    float* left = buffer.getWritePointer(0);
    float* right = buffer.getWritePointer(1);
    int rendered = 0;
    for (int i = 0; i < count; ++i) {
        const auto& h = hits[(size_t) i];
        const int at = sampleFor(h.time);
        if (at > rendered) { kit.render(left + rendered, right + rendered, at - rendered, volume); rendered = at; }
        releaseUpTo(h.time);
        ++flash[h.lane];
        if (synth) kit.hit(h.lane, h.velocity);
        if (!midiOut) continue;

        Pending* slot = nullptr;
        for (auto& p : pending) {
            if (p.note == h.note && p.channel == channel) {   // retrigger: release first
                midi.addEvent(juce::MidiMessage::noteOff(channel, p.note), at);
                p.note = -1;
            }
            if (slot == nullptr && p.note < 0) slot = &p;
        }
        if (slot == nullptr) continue;
        midi.addEvent(juce::MidiMessage::noteOn(channel, h.note, (juce::uint8) h.velocity), at);
        *slot = { h.time + h.length, h.note, channel };
    }
    if (rendered < n) kit.render(left + rendered, right + rendered, n - rendered, volume);
    releaseUpTo(end - 1.0e-9);

    for (int c = 0; c < buffer.getNumChannels(); ++c)
        juce::FloatVectorOperations::clip(buffer.getWritePointer(c), buffer.getReadPointer(c), -1.f, 1.f, n);

    playPosition = start;
    playingPattern = activePattern;
}

// ---- state -----------------------------------------------------------------------------------
void DrumLanesProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    xml->setAttribute("bank", juce::String(dl::bankToString(bank())));
    xml->setAttribute("factory", currentFactory.load());
    xml->setAttribute("userName", presetName());
    copyXmlToBinary(*xml, dest);
}

void DrumLanesProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    dl::Bank b;
    if (dl::bankFromString(xml->getStringAttribute("bank").toStdString(), b)) publish(b);
    currentFactory = juce::jlimit(-1, dlp::numFactory() - 1, xml->getIntAttribute("factory", 0));
    {
        const juce::SpinLock::ScopedLockType lock(bankLock);
        userName = xml->getStringAttribute("userName");
    }
    for (auto* a : { "bank", "factory", "userName" }) xml->removeAttribute(a);
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    keyPattern = -1;
}

juce::AudioProcessorEditor* DrumLanesProcessor::createEditor() { return new DrumLanesEditor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DrumLanesProcessor(); }
