#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <cmath>

namespace {
juce::ParameterID pid(const juce::String& s) { return { s, 1 }; }
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
}

juce::AudioProcessorValueTreeState::ParameterLayout TrailsProcessor::createLayout() {
    using Float = juce::AudioParameterFloat;
    using Int = juce::AudioParameterInt;
    using Bool = juce::AudioParameterBool;
    using Choice = juce::AudioParameterChoice;
    using Attr = juce::AudioParameterFloatAttributes;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    auto choice = [&](const juce::String& id, const juce::String& name, juce::StringArray items, int def) {
        L.add(std::make_unique<Choice>(pid(id), name, items, def));
    };
    auto integer = [&](const juce::String& id, const juce::String& name, int lo, int hi, int def) {
        L.add(std::make_unique<Int>(pid(id), name, lo, hi, def));
    };
    auto boolean = [&](const juce::String& id, const juce::String& name, bool def) {
        L.add(std::make_unique<Bool>(pid(id), name, def));
    };
    auto percent = [&](const juce::String& id, const juce::String& name, float lo, float def) {
        L.add(std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, 1.f), def,
                                      Attr().withStringFromValueFunction(pct)));
    };
    juce::StringArray rateNames, scaleNames, rootNames;
    for (auto* n : rates::names) rateNames.add(n);
    for (auto* n : scales::names) scaleNames.add(n);
    for (auto* n : scales::roots) rootNames.add(n);

    boolean(ids::echoOn, "Echo On", true);
    boolean(ids::sync, "Tempo Sync", true);
    choice(ids::rate, "Delay", rateNames, rates::kDefault);
    L.add(std::make_unique<Float>(pid(ids::freeMs), "Free Delay", juce::NormalisableRange<float>(0.f, 1000.f, 1.f, 0.5f), 250.f,
          Attr().withStringFromValueFunction([](float v, int) { return juce::String(juce::roundToInt(v)) + " ms"; })));
    integer(ids::repeats, "Repeats", 0, trails::kMaxRepeats, 4);
    L.add(std::make_unique<Int>(pid(ids::velocity), "Velocity per Repeat", 10, 200, 75,
          juce::AudioParameterIntAttributes().withStringFromValueFunction([](int v, int) { return juce::String(v) + "%"; })));
    choice(ids::curve, "Velocity Curve", { "Even Steps", "Compound" }, 1);
    L.add(std::make_unique<Int>(pid(ids::pitch), "Pitch per Repeat", -12, 12, 0,
          juce::AudioParameterIntAttributes().withStringFromValueFunction(
              [](int v, int) { return (v > 0 ? "+" : "") + juce::String(v) + " st"; })));
    choice(ids::scale, "Scale Lock", scaleNames, 0);
    choice(ids::root, "Scale Root", rootNames, 0);
    choice(ids::lengthMode, "Repeat Length", { "As Played", "Fixed" }, 0);
    percent(ids::gate, "Fixed Length", 0.05f, 0.5f);
    boolean(ids::step(0), "Played Note", true);
    for (int i = 1; i < trails::kSteps; ++i)
        boolean(ids::step(i), "Repeat " + juce::String(i), true);
    boolean(ids::midiOut, "MIDI Out", true);
    integer(ids::outChannel, "Output Channel", 1, 16, 1);
    boolean(ids::synthOn, "Preview Synth", true);
    percent(ids::synthVol, "Synth Volume", 0.f, 0.6f);
    choice(ids::synthWave, "Synth Wave", { "Saw", "Square", "Triangle" }, 0);
    percent(ids::synthTone, "Synth Tone", 0.f, 0.55f);
    percent(ids::synthDecay, "Synth Decay", 0.f, 0.4f);
    return L;
}

TrailsProcessor::TrailsProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "NoteTrails", createLayout()),
      engine(std::make_unique<trails::Engine>()),
      events(std::make_unique<trails::EventList>())
{
    programs.count = [] { return factory::size(); };
    programs.name = [] (int i) { return factory::name(i); };
    programs.load = [this] (int i) { loadPreset(i); };
    programs.currentIndex = [this] { return presetIndex.load(); };
}

void TrailsProcessor::loadPreset(int i) {
    if (i < 0 || i >= factory::size()) return;
    factory::load(apvts, i);
    presetIndex = i;
}

trails::Settings TrailsProcessor::buildSettings() const {
    trails::Settings s;
    auto f = [this](const juce::String& id) { return raw(id)->load(); };
    auto n = [this](const juce::String& id) { return juce::roundToInt(raw(id)->load()); };
    s.repeats = n(ids::repeats);
    s.velocityPercent = n(ids::velocity);
    s.curve = n(ids::curve) == 0 ? trails::Curve::Even : trails::Curve::Compound;
    s.pitch = n(ids::pitch);
    s.scale = n(ids::scale);
    s.root = n(ids::root);
    s.fixedLength = n(ids::lengthMode) == 1;
    s.gate = f(ids::gate);
    for (int i = 0; i < trails::kSteps; ++i) s.play[(size_t) i] = f(ids::step(i)) > 0.5f;
    if (f(ids::echoOn) <= 0.5f) {                // notes go straight through; trails already started ring out
        s.repeats = 0;
        s.play[0] = true;
    }
    return s;
}

double TrailsProcessor::delaySamples(double bpm, double sr) const {
    if (raw(ids::sync)->load() > 0.5f) {
        const int r = juce::jlimit(0, rates::kNum - 1, juce::roundToInt(raw(ids::rate)->load()));
        return rates::beats[r] * 60.0 / bpm * sr;
    }
    return (double) raw(ids::freeMs)->load() * 0.001 * sr;
}

void TrailsProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    engine->reset();
    events->clear();
    sentChannel.fill(0);
    clock = 0;
    chordStart = -100000;
}

bool TrailsProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TrailsProcessor::releaseSent(juce::MidiBuffer& midi, int offset) {
    for (int note = 0; note < 128; ++note)
        if (sentChannel[(size_t) note] != 0) {
            midi.addEvent(juce::MidiMessage::noteOff((int) sentChannel[(size_t) note], note), offset);
            sentChannel[(size_t) note] = 0;
        }
}

void TrailsProcessor::emit(juce::MidiBuffer& midi, juce::AudioBuffer<float>& audio, int numSamples,
                        bool midiOut, int channel, bool synthOn) {
    float* L = audio.getNumChannels() > 0 ? audio.getWritePointer(0) : nullptr;
    float* R = audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr;
    int pos = 0;
    for (int i = 0; i < events->n; ++i) {
        const auto& e = events->e[(size_t) i];
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.offset);
        if (L != nullptr && off > pos) { synth.render(L + pos, R != nullptr ? R + pos : nullptr, off - pos); pos = off; }
        const auto note = (size_t) (e.note & 127);
        if (e.on) {
            if (midiOut) {
                midi.addEvent(juce::MidiMessage::noteOn(channel, e.note, (juce::uint8) e.velocity), off);
                sentChannel[note] = (uint8_t) channel;
            }
            if (synthOn) synth.noteOn(e.note, e.velocity);
        } else {
            if (sentChannel[note] != 0) {
                midi.addEvent(juce::MidiMessage::noteOff((int) sentChannel[note], e.note), off);
                sentChannel[note] = 0;
            }
            synth.noteOff(e.note);
        }
    }
    if (!synthOn) synth.allNotesOff();
    if (L != nullptr && pos < numSamples) synth.render(L + pos, R != nullptr ? R + pos : nullptr, numSamples - pos);
}

void TrailsProcessor::rememberKey(int note, int velocity) {
    uiNote = note;
    uiVelocity = velocity;
    if (clock - chordStart > (int64_t) (0.05 * sampleRate)) {   // a new chord
        chordStart = clock;
        numExportKeys = 0;
    }
    const int n = numExportKeys.load();
    if (n < kMaxExport) {
        exportKeys[(size_t) n] = note | (velocity << 8);
        numExportKeys = n + 1;
    }
}

void TrailsProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = audio.getNumSamples();
    audio.clear();
    if (numSamples <= 0) return;
    keyboard.processNextMidiBuffer(midi, 0, numSamples, true);

    juce::MidiBuffer incoming;
    incoming.swapWith(midi);

    const bool midiOut = raw(ids::midiOut)->load() > 0.5f;
    const bool synthOn = raw(ids::synthOn)->load() > 0.5f;
    const int channel = juce::jlimit(1, 16, juce::roundToInt(raw(ids::outChannel)->load()));

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) if (*b > 1.0) lastBpm = *b;

    synth.setParams(juce::roundToInt(raw(ids::synthWave)->load()), raw(ids::synthTone)->load(),
                    raw(ids::synthDecay)->load(), raw(ids::synthVol)->load());
    events->clear();

    if (wasMidiOut && !midiOut) releaseSent(midi, 0);
    wasMidiOut = midiOut;

    int numIn = 0;
    bool panic = false;
    int panicOffset = 0;
    for (const auto meta : incoming) {
        auto m = meta.getMessage();
        const int off = juce::jlimit(0, numSamples - 1, meta.samplePosition);
        if (m.isNoteOn()) {
            if (numIn < kMaxInput) input[(size_t) numIn++] = { trails::InEvent::NoteOn, off, m.getNoteNumber(), m.getVelocity() };
            rememberKey(m.getNoteNumber(), m.getVelocity());
        } else if (m.isNoteOff()) {
            if (numIn < kMaxInput) input[(size_t) numIn++] = { trails::InEvent::NoteOff, off, m.getNoteNumber(), 0 };
        } else {
            if (m.isAllNotesOff() || m.isAllSoundOff()) { panic = true; panicOffset = off; }
            if (midiOut) {  // pedal, pitch bend, mod wheel, pressure and other controllers go to the instrument
                if (m.getChannel() > 0) m.setChannel(channel);
                midi.addEvent(m, off);
            }
        }
    }

    if (panic) {
        // end every trail, then drop the input that came before the panic message
        int kept = 0;
        for (int i = 0; i < numIn; ++i)
            if (input[(size_t) i].offset > panicOffset) input[(size_t) kept++] = input[(size_t) i];
        numIn = kept;
        engine->releaseAll(panicOffset, *events);
        synth.allNotesOff();
    }

    engine->process(buildSettings(), delaySamples(lastBpm.load(), sampleRate), numSamples, input.data(), numIn, *events);
    for (int i = 0; i < events->n; ++i)
        if (events->e[(size_t) i].on) ++uiFired[(size_t) events->e[(size_t) i].step];
    clock += numSamples;

    emit(midi, audio, numSamples, midiOut, channel, synthOn);
}

void TrailsProcessor::processBlockBypassed(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) {
    // notes pass through untouched; anything we had sounding is ended
    audio.clear();
    engine->reset();
    synth.allNotesOff();
    releaseSent(midi, 0);
}

juce::File TrailsProcessor::createMidiExportFile() const {
    const auto s = buildSettings();
    constexpr int ticks = 960, block = 512;
    const double bpm = lastBpm.load();
    const double delay = delaySamples(bpm, ticks * bpm / 60.0);   // one "sample" is one MIDI tick

    std::vector<trails::InEvent> keys;
    const int nk = numExportKeys.load();
    for (int i = 0; i < nk; ++i) {
        const int v = exportKeys[(size_t) i].load();
        keys.push_back({ trails::InEvent::NoteOn, 0, v & 127, v >> 8 });
    }
    if (keys.empty()) keys.push_back({ trails::InEvent::NoteOn, 0, 60, 100 });
    const int held = juce::jlimit(ticks / 8, ticks, juce::roundToInt(delay * 0.8));   // length of the played note

    auto e = std::make_unique<trails::Engine>();
    auto out = std::make_unique<trails::EventList>();
    juce::MidiMessageSequence seq;
    const int channel = juce::jlimit(1, 16, juce::roundToInt(raw(ids::outChannel)->load()));
    const int total = held + juce::roundToInt(delay * (s.repeats + 1)) + block;
    bool released = false;
    for (int t = 0; t < total || e->pending() > 0; t += block) {
        std::vector<trails::InEvent> in;
        if (t == 0) in = keys;
        if (!released && held < t + block) {
            released = true;
            for (const auto& k : keys) in.push_back({ trails::InEvent::NoteOff, held - t, k.note, 0 });
        }
        out->clear();
        e->process(s, delay, block, in.data(), (int) in.size(), *out);
        for (int i = 0; i < out->n; ++i) {
            const auto& ev = out->e[(size_t) i];
            seq.addEvent(ev.on ? juce::MidiMessage::noteOn(channel, ev.note, (juce::uint8) ev.velocity)
                               : juce::MidiMessage::noteOff(channel, ev.note), t + ev.offset);
        }
    }
    seq.addEvent(juce::MidiMessage::endOfTrack(), seq.getEndTime());

    juce::MidiFile file;
    file.setTicksPerQuarterNote(ticks);
    file.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("NoteTrails");
    dir.createDirectory();
    auto f = dir.getChildFile(juce::File::createLegalFileName("NoteTrails " + factory::name(presetIndex.load()) + ".mid"));
    f.deleteFile();
    juce::FileOutputStream stream(f);
    if (stream.openedOk()) file.writeTo(stream);
    return f;
}

juce::AudioProcessorEditor* TrailsProcessor::createEditor() { return new TrailsEditor(*this); }

void TrailsProcessor::getStateInformation(juce::MemoryBlock& dest) {
    if (auto xml = apvts.copyState().createXml()) {
        xml->setAttribute("preset", presetIndex.load());
        copyXmlToBinary(*xml, dest);
    }
}

void TrailsProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    presetIndex = juce::jlimit(0, factory::size() - 1, xml->getIntAttribute("preset", 0));
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TrailsProcessor(); }
