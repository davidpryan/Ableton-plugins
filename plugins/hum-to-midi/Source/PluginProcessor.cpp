#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

HumToMidiProcessor::HumToMidiProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "HumToMidi", createParameterLayout())
{
    for (auto& c : clearRequest) c.store(false);
    for (auto& c : trainCount) c.store(0);
    for (auto& c : hitCount) c.store(0);
    events.reserve(512);
    visScratch.reserve(256);

#if JUCE_MAC || JUCE_LINUX
    // The standalone app publishes a virtual MIDI port that Live (or any app) can record from.
    if (wrapperType == wrapperType_Standalone)
        virtualOut = juce::MidiOutput::createNewDevice("Hum to MIDI");
#endif
}

HumToMidiProcessor::~HumToMidiProcessor() = default;

bool HumToMidiProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

hm::EngineSettings HumToMidiProcessor::readSettings() const
{
    auto v = [this](const char* id) { return apvts.getRawParameterValue(id)->load(); };
    auto i = [&v](const char* id) { return juce::roundToInt(v(id)); };
    hm::EngineSettings s;
    s.mode = (hm::Mode) juce::jlimit(0, 2, i(ids::mode));
    s.range = i(ids::range);
    auto& n = s.notes;
    n.key = i(ids::key);
    n.scale = (hm::Scale) juce::jlimit(0, (int) hm::Scale::NumScales - 1, i(ids::scale));
    n.transpose = i(ids::octave) * 12 + i(ids::transpose);
    n.stability = v(ids::stability);
    n.minNoteMs = v(ids::minNote);
    n.releaseMs = v(ids::release);
    n.retrigger = v(ids::retrigger) > 0.5f;
    n.velSens = v(ids::velSens);
    n.bend = v(ids::bend) > 0.5f;
    n.bendRange = i(ids::bendRange);
    n.cc = v(ids::cc) > 0.5f;
    n.ccNumber = i(ids::ccNum);
    n.chord = (hm::ChordType) juce::jlimit(0, (int) hm::ChordType::NumChords - 1, i(ids::chord));
    n.channel = i(ids::channel);
    n.gateDb = v(ids::gate);
    s.beatSens = v(ids::beatSens);
    for (int c = 0; c < hm::kNumClasses; ++c) s.beatNotes[(size_t) c] = i(ids::beatNote(c));
    s.beatNoteMs = v(ids::beatLen);
    return s;
}

void HumToMidiProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    engine.setSettings(readSettings());
    engine.prepare(sampleRate, samplesPerBlock);
    synth.prepare(sampleRate);
    mono.assign((size_t) std::max(1, samplesPerBlock), 0.f);
    {
        const juce::SpinLock::ScopedLockType sl(takeLock);
        take.clear();
    }
    loadPending.store(true);   // re-apply any restored training data
    snapshotDirty.store(true);
}

void HumToMidiProcessor::handleControlRequests()
{
    if (loadPending.load()) {
        const juce::SpinLock::ScopedTryLockType tl(snapshotLock);
        if (tl.isLocked()) {
            for (int c = 0; c < hm::kNumClasses; ++c)
                if (!pendingLoad[(size_t) c].empty() || !snapshot[(size_t) c].empty())
                    engine.beatbox().setExamples(c, pendingLoad[(size_t) c].empty() ? snapshot[(size_t) c] : pendingLoad[(size_t) c]);
            for (auto& p : pendingLoad) p.clear();
            loadPending.store(false);
            snapshotDirty.store(true);
        }
    }
    for (int c = 0; c < hm::kNumClasses; ++c)
        if (clearRequest[(size_t) c].exchange(false)) {
            engine.beatbox().clearClass(c);
            snapshotDirty.store(true);
        }
    const int arm = armRequest.load();
    if (arm != engine.armedClass()) engine.armTraining(arm);
}

void HumToMidiProcessor::publishTrainingSnapshot(bool force)
{
    bool changed = force || snapshotDirty.load();
    for (int c = 0; c < hm::kNumClasses; ++c)
        if (engine.beatbox().exampleCount(c) != trainCount[(size_t) c].load()) changed = true;
    if (!changed) return;
    const juce::SpinLock::ScopedTryLockType tl(snapshotLock);
    if (!tl.isLocked()) return;   // try again next block
    for (int c = 0; c < hm::kNumClasses; ++c) {
        snapshot[(size_t) c] = engine.beatbox().model(c).examples;
        trainCount[(size_t) c].store(engine.beatbox().exampleCount(c));
    }
    snapshotDirty.store(false);
}

void HumToMidiProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    if (n <= 0) return;
    if ((int) mono.size() < n) mono.resize((size_t) n);   // hosts may exceed the announced block size

    handleControlRequests();
    engine.setSettings(readSettings());

    // Mono sum with input gain
    const float gain = juce::Decibels::decibelsToGain(apvts.getRawParameterValue(ids::inGain)->load());
    std::fill(mono.begin(), mono.begin() + n, 0.f);
    const int useCh = std::max(1, std::min(inCh, buffer.getNumChannels()));
    for (int c = 0; c < useCh && c < buffer.getNumChannels(); ++c) {
        const float* src = buffer.getReadPointer(c);
        for (int i = 0; i < n; ++i) mono[(size_t) i] += src[i];
    }
    float peak = 0.f;
    const float scale = gain / (float) useCh;
    for (int i = 0; i < n; ++i) {
        float x = mono[(size_t) i] * scale;
        if (!std::isfinite(x)) x = 0.f;
        mono[(size_t) i] = x;
        peak = std::max(peak, std::abs(x));
    }
    const float lvl = juce::Decibels::gainToDecibels(peak, -120.f);
    inLevel.store(std::max(lvl, inLevel.load() - 1.5f));

    events.clear();
    visScratch.clear();
    engine.process(mono.data(), n, events, &visScratch);

    // ---- timeline for take recording
    double bpm = lastBpm, hostBeat = -1.0;
    bool hostPlaying = false;
    if (auto* ph = getPlayHead()) {
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) bpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (hostPlaying) if (auto q = pos->getPpqPosition()) hostBeat = *q;
        }
    }
    if (!(bpm > 10.0 && bpm < 999.0)) bpm = 120.0;
    lastBpm = bpm;
    if (hostBeat >= 0.0) freeBeat = hostBeat;
    const double beatsPerSample = bpm / 60.0 / sr;
    const double blockBeat = freeBeat;

    const bool rec = recording.load();
    if (recordStartRequest.exchange(false)) {
        takeAligned.store(hostBeat >= 0.0);
        takeStartBeat = -1.0;
    }

    // ---- outgoing MIDI
    if (apvts.getRawParameterValue(ids::midiThru)->load() < 0.5f) midi.clear();
    int monitorPitchCount = 0;
    {
        const juce::SpinLock::ScopedTryLockType tl(takeLock);
        for (const auto& e : events) {
            juce::MidiMessage m;
            switch (e.type) {
                case hm::Event::NoteOn:    m = juce::MidiMessage::noteOn(e.channel, e.data1, (juce::uint8) e.data2); break;
                case hm::Event::NoteOff:   m = juce::MidiMessage::noteOff(e.channel, e.data1); break;
                case hm::Event::PitchBend: m = juce::MidiMessage::pitchWheel(e.channel, e.data2); break;
                case hm::Event::CC:        m = juce::MidiMessage::controllerEvent(e.channel, e.data1, e.data2); break;
            }
            midi.addEvent(m, e.offset);
            if (virtualOut) virtualOut->sendMessageNow(m);
            if (rec && tl.isLocked()) {
                const double beat = blockBeat + e.offset * beatsPerSample;
                if (e.type == hm::Event::NoteOn && takeStartBeat < 0.0) takeStartBeat = beat;
                if (takeStartBeat >= 0.0) {
                    take.add(e, beat);
                    takeLength.store(beat - takeStartBeat);
                }
            }
            if (e.type == hm::Event::NoteOn) {
                midiCounter.fetch_add(1);
                if (e.drum >= 0) hitCount[(size_t) e.drum].fetch_add(1);
                else ++monitorPitchCount;
            }
        }
        if (wasRecording && !rec && tl.isLocked()) take.closeAll(blockBeat);
        if (tl.isLocked()) takeNotes.store(take.noteCount());
    }
    wasRecording = rec;
    freeBeat += n * beatsPerSample;

    // ---- audio out: optional dry voice + preview synth
    const float dry = apvts.getRawParameterValue(ids::dry)->load();
    for (int c = 0; c < outCh && c < buffer.getNumChannels(); ++c) {
        float* d = buffer.getWritePointer(c);
        for (int i = 0; i < n; ++i) d[i] = mono[(size_t) i] * dry;
    }
    for (int c = outCh; c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);

    const bool previewOn = apvts.getRawParameterValue(ids::preview)->load() > 0.5f;
    synth.setParams(juce::roundToInt(apvts.getRawParameterValue(ids::previewWave)->load()),
                    apvts.getRawParameterValue(ids::previewTone)->load(),
                    apvts.getRawParameterValue(ids::previewGlide)->load(),
                    juce::roundToInt(apvts.getRawParameterValue(ids::bendRange)->load()));
    // Render the synth in slices between events so notes start sample-accurately.
    float* L = outCh > 0 ? buffer.getWritePointer(0) : nullptr;
    float* R = outCh > 1 ? buffer.getWritePointer(1) : nullptr;
    const float level = previewOn ? apvts.getRawParameterValue(ids::previewLevel)->load() : 0.f;
    int pos = 0;
    for (const auto& e : events) {
        if (L && e.offset > pos) { synth.render(L + pos, R ? R + pos : nullptr, e.offset - pos, level); pos = e.offset; }
        switch (e.type) {
            case hm::Event::NoteOn:    if (previewOn) synth.noteOn(e.data1, e.data2, e.drum); break;
            case hm::Event::NoteOff:   synth.noteOff(e.data1); break;
            case hm::Event::PitchBend: synth.pitchBend(e.data2); break;
            default: break;
        }
    }
    if (L && pos < n) synth.render(L + pos, R ? R + pos : nullptr, n - pos, level);
    (void) monitorPitchCount;

    // ---- display + training bookkeeping
    if (!visScratch.empty()) {
        const auto scope = visFifo.write((int) visScratch.size());
        int k = 0;
        for (int i = 0; i < scope.blockSize1; ++i) visBuf[(size_t) (scope.startIndex1 + i)] = visScratch[(size_t) k++];
        for (int i = 0; i < scope.blockSize2; ++i) visBuf[(size_t) (scope.startIndex2 + i)] = visScratch[(size_t) k++];
    }
    publishTrainingSnapshot(false);
}

int HumToMidiProcessor::readVis(hm::VisFrame* dest, int max)
{
    const auto scope = visFifo.read(std::min(max, visFifo.getNumReady()));
    int k = 0;
    for (int i = 0; i < scope.blockSize1; ++i) dest[k++] = visBuf[(size_t) (scope.startIndex1 + i)];
    for (int i = 0; i < scope.blockSize2; ++i) dest[k++] = visBuf[(size_t) (scope.startIndex2 + i)];
    return k;
}

// ---------------------------------------------------------------- take

void HumToMidiProcessor::setRecording(bool on)
{
    if (on && !recording.load()) {
        clearTake();
        recordStartRequest.store(true);
    }
    recording.store(on);
}

void HumToMidiProcessor::clearTake()
{
    const juce::SpinLock::ScopedLockType sl(takeLock);
    take.clear();
    takeNotes.store(0);
    takeLength.store(0.0);
    takeStartBeat = -1.0;
}

juce::File HumToMidiProcessor::writeTakeToMidiFile()
{
    std::vector<uint8_t> bytes;
    {
        const juce::SpinLock::ScopedLockType sl(takeLock);
        if (take.noteCount() == 0) return {};
        hm::MidiCapture copy = take;
        bytes = copy.toMidiFile(lastBpm, takeAligned.load());
    }
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("HumToMidi");
    dir.createDirectory();
    auto f = dir.getChildFile("Hum to MIDI take " + juce::Time::getCurrentTime().formatted("%H-%M-%S") + ".mid");
    if (!f.replaceWithData(bytes.data(), bytes.size())) return {};
    return f;
}

// ---------------------------------------------------------------- presets

int HumToMidiProcessor::getNumPrograms() { return (int) hm::factoryPresets().size(); }

const juce::String HumToMidiProcessor::getProgramName(int index)
{
    const auto& p = hm::factoryPresets();
    return juce::isPositiveAndBelow(index, (int) p.size()) ? juce::String(p[(size_t) index].name) : juce::String();
}

void HumToMidiProcessor::setCurrentProgram(int index) { applyPreset(index); }

void HumToMidiProcessor::applyPreset(int index)
{
    const auto& presets = hm::factoryPresets();
    if (!juce::isPositiveAndBelow(index, (int) presets.size())) return;
    currentPreset = index;
    // Reset sound-shaping parameters to defaults, but keep the input setup and MIDI routing the user chose.
    static const juce::StringArray keep { ids::inGain, ids::gate, ids::channel, ids::midiThru, ids::preview, ids::previewLevel, ids::dry };
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p))
            if (!keep.contains(rp->getParameterID()))
                rp->setValueNotifyingHost(rp->getDefaultValue());
    for (const auto& [id, value] : presets[(size_t) index].values)
        if (auto* rp = apvts.getParameter(id))
            rp->setValueNotifyingHost(rp->convertTo0to1(value));
}

juce::File HumToMidiProcessor::userPresetFolder() const
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Hum to MIDI").getChildFile("Presets");
}

bool HumToMidiProcessor::saveUserPreset(const juce::String& name)
{
    auto dir = userPresetFolder();
    if (!dir.createDirectory()) return false;
    auto state = apvts.copyState();
    auto xml = state.createXml();
    if (!xml) return false;
    return xml->writeTo(dir.getChildFile(juce::File::createLegalFileName(name) + ".humpreset"));
}

bool HumToMidiProcessor::loadUserPreset(const juce::File& f)
{
    auto xml = juce::XmlDocument::parse(f);
    if (!xml || !xml->hasTagName(apvts.state.getType())) return false;
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    return true;
}

// ---------------------------------------------------------------- state

void HumToMidiProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    juce::ValueTree training("Training");
    {
        const juce::SpinLock::ScopedLockType sl(snapshotLock);
        for (int c = 0; c < hm::kNumClasses; ++c) {
            const auto& ex = loadPending.load() && !pendingLoad[(size_t) c].empty() ? pendingLoad[(size_t) c] : snapshot[(size_t) c];
            juce::ValueTree cls("Class");
            cls.setProperty("index", c, nullptr);
            juce::String data;
            for (const auto& f : ex) {
                for (float v : f) data << juce::String(v, 5) << ' ';
                data << ';';
            }
            cls.setProperty("examples", data, nullptr);
            training.appendChild(cls, nullptr);
        }
    }
    state.removeChild(state.getChildWithName("Training"), nullptr);
    state.appendChild(training, nullptr);
    state.setProperty("preset", currentPreset, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void HumToMidiProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary(data, sizeInBytes);
    if (!xml || !xml->hasTagName(apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);
    auto training = state.getChildWithName("Training");
    currentPreset = (int) state.getProperty("preset", 0);
    if (training.isValid()) {
        const juce::SpinLock::ScopedLockType sl(snapshotLock);
        for (auto cls : training) {
            const int c = (int) cls.getProperty("index", -1);
            if (c < 0 || c >= hm::kNumClasses) continue;
            std::vector<hm::Features> ex;
            juce::StringArray rows;
            rows.addTokens(cls.getProperty("examples").toString(), ";", "");
            for (auto& row : rows) {
                juce::StringArray vals;
                vals.addTokens(row, " ", "");
                vals.removeEmptyStrings();
                if (vals.size() != hm::kNumFeatures) continue;
                hm::Features f {};
                for (int k = 0; k < hm::kNumFeatures; ++k) f[(size_t) k] = juce::jlimit(-50.f, 50.f, vals[k].getFloatValue());
                ex.push_back(f);
            }
            pendingLoad[(size_t) c] = ex;
            snapshot[(size_t) c] = ex;
            trainCount[(size_t) c].store((int) ex.size());
        }
        loadPending.store(true);
    }
    state.removeChild(training, nullptr);
    apvts.replaceState(state);
    // replaceState skips a parameter whose stored value already matches its cached plain value
    // (e.g. a bool sitting at a normalised 0.19 reads back as "off"), so set every one explicitly.
    for (auto child : state) {
        if (!child.hasType("PARAM")) continue;
        if (auto* p = apvts.getParameter(child.getProperty("id").toString()))
            p->setValueNotifyingHost(p->convertTo0to1((float) child.getProperty("value")));
    }
}

juce::String HumToMidiProcessor::routingHint() const
{
    if (wrapperType == wrapperType_Standalone) {
#if JUCE_MAC || JUCE_LINUX
        return "Standalone: in Live, enable the \"Hum to MIDI\" MIDI input (Track and Remote) and arm a MIDI track.";
#else
        return "Standalone: pick a MIDI output (e.g. loopMIDI) in Options > Audio/MIDI Settings, then record it in Live.";
#endif
    }
    return "In Live: on a MIDI track set MIDI From to this track, choose \"Hum to MIDI\" below it, and set Monitor to In.";
}

juce::AudioProcessorEditor* HumToMidiProcessor::createEditor() { return new HumToMidiEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HumToMidiProcessor(); }
