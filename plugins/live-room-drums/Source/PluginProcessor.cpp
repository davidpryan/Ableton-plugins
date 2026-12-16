#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace lrd;

juce::AudioProcessor::BusesProperties LiveRoomDrumsProcessor::makeBuses()
{
    auto b = BusesProperties().withOutput("Main", juce::AudioChannelSet::stereo(), true);
    for (const auto& s : stemNames()) b = b.withOutput(juce::String(s), juce::AudioChannelSet::stereo(), false);
    return b;
}

namespace
{

// parameters a kit preset leaves alone: they belong to the performance, not the sound
bool isPerformanceParam(int i)
{
    return i == G_SEP_OUTS || i == G_HAT_CC || i == G_GROOVE || i == G_GROOVE_PLAY || i == G_GROOVE_VEL || i == G_GROOVE_SWING;
}
} // namespace

LiveRoomDrumsProcessor::LiveRoomDrumsProcessor()
    : AudioProcessor(makeBuses()),
      apvts(*this, nullptr, "LiveRoomDrumsState", createLayout())
{
    const auto& defs = paramDefs();
    for (const auto& d : defs)
    {
        params.push_back(apvts.getParameter(d.id));
        rawValues.push_back(apvts.getRawParameterValue(d.id));
        jassert(params.back() != nullptr && rawValues.back() != nullptr);
    }
    scratch.resize(defs.size());
    formats.registerBasicFormats();
    outPtrs.resize(2 + 2 * kNumStems, nullptr);
}

juce::AudioProcessorValueTreeState::ParameterLayout LiveRoomDrumsProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : paramDefs())
    {
        const juce::ParameterID pid { d.id, 1 };
        if (d.kind == ParamKind::Bool)
            layout.add(std::make_unique<juce::AudioParameterBool>(pid, d.name, d.def > 0.5f));
        else if (d.kind == ParamKind::Choice)
        {
            juce::StringArray c;
            for (const auto& s : d.choices) c.add(s);
            layout.add(std::make_unique<juce::AudioParameterChoice>(pid, d.name, c, (int) d.def));
        }
        else
        {
            juce::NormalisableRange<float> r(d.min, d.max);
            if (d.skewCentre > 0) r.setSkewForCentre(d.skewCentre);
            const juce::String unit = d.unit;
            const bool db = d.unit == "dB", pan = d.id.size() > 4 && d.id.compare(d.id.size() - 4, 4, "_pan") == 0;
            const float minV = d.min;
            auto toText = [unit, db, pan, minV](float v, int)
            {
                if (db && v <= minV + 0.05f) return juce::String("-inf dB");
                if (pan)
                {
                    if (std::abs(v) < 0.5f) return juce::String("C");
                    return juce::String((int) std::round(std::abs(v))) + (v < 0 ? "L" : "R");
                }
                return juce::String(v, std::abs(v) < 10 ? 1 : 0) + (unit.isEmpty() ? "" : " " + unit);
            };
            auto fromText = [pan](const juce::String& t)
            {
                if (t.containsIgnoreCase("inf")) return -60.0f;
                float v = t.getFloatValue();
                if (pan && t.trim().endsWithIgnoreCase("L")) v = -std::abs(v);
                return v;
            };
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, d.name, r, d.def,
                juce::AudioParameterFloatAttributes().withLabel(d.unit).withStringFromValueFunction(toText).withValueFromStringFunction(fromText)));
        }
    }
    return layout;
}

bool LiveRoomDrumsProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.inputBuses.size() > 0)
        for (const auto& b : layouts.inputBuses)
            if (!b.isDisabled()) return false;
    if (layouts.outputBuses.isEmpty() || layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (int i = 1; i < layouts.outputBuses.size(); ++i)
    {
        const auto& s = layouts.outputBuses.getReference(i);
        if (!s.isDisabled() && s != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

void LiveRoomDrumsProcessor::gatherValues()
{
    for (size_t i = 0; i < rawValues.size(); ++i) scratch[i] = rawValues[i]->load();
    kit.setParams(scratch.data());
}

void LiveRoomDrumsProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    gatherValues();
    kit.prepare(sampleRate, samplesPerBlock);
}

void LiveRoomDrumsProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);
    blockCounter.fetch_add(1);
    if (n == 0 || buffer.getNumChannels() < 2) return;

    gatherValues();
    Transport t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            t.valid = true;
            t.playing = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) t.ppq = *ppq; else t.valid = false;
        }
    kit.setTransport(t);

    // pad hits from the editor
    {
        int s1, n1, s2, n2;
        padFifo.prepareToRead(padFifo.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) kit.addEvent(0, { KitEvent::NoteOn, padEvents[(size_t) (s1 + i)].first, padEvents[(size_t) (s1 + i)].second });
        for (int i = 0; i < n2; ++i) kit.addEvent(0, { KitEvent::NoteOn, padEvents[(size_t) (s2 + i)].first, padEvents[(size_t) (s2 + i)].second });
        padFifo.finishedRead(n1 + n2);
    }
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int off = juce::jlimit(0, n - 1, meta.samplePosition);
        if (m.isNoteOn()) kit.addEvent(off, { KitEvent::NoteOn, m.getNoteNumber(), m.getFloatVelocity() });
        else if (m.isAftertouch()) kit.addEvent(off, { KitEvent::PolyPressure, m.getNoteNumber(), (float) m.getAfterTouchValue() / 127.0f });
        else if (m.isController()) kit.addEvent(off, { KitEvent::Controller, m.getControllerNumber(), (float) m.getControllerValue() / 127.0f });
        else if (m.isAllNotesOff() || m.isAllSoundOff()) kit.addEvent(off, { KitEvent::AllOff, 0, 0 });
    }

    // main bus, then one stereo pair per enabled stem bus
    std::fill(outPtrs.begin(), outPtrs.end(), nullptr);
    auto mainBus = getBusBuffer(buffer, false, 0);
    outPtrs[0] = mainBus.getWritePointer(0);
    outPtrs[1] = mainBus.getWritePointer(1);
    unsigned mask = 0;
    const bool separate = scratch[G_SEP_OUTS] > 0.5f;
    for (int k = 0; k < kNumStems; ++k)
    {
        if (k + 1 >= getBusCount(false)) break;
        auto* bus = getBus(false, k + 1);
        if (bus == nullptr || !bus->isEnabled() || bus->getNumberOfChannels() < 2) continue;
        auto b = getBusBuffer(buffer, false, k + 1);
        if (b.getNumChannels() < 2) continue;
        outPtrs[(size_t) (2 + 2 * k)] = b.getWritePointer(0);
        outPtrs[(size_t) (3 + 2 * k)] = b.getWritePointer(1);
        if (separate) mask |= 1u << k;
    }
    kit.process(outPtrs.data(), n, mask);
}

void LiveRoomDrumsProcessor::triggerFromUi(int note, float velocity)
{
    int s1, n1, s2, n2;
    padFifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0) padEvents[(size_t) s1] = { note, velocity };
    else if (n2 > 0) padEvents[(size_t) s2] = { note, velocity };
    padFifo.finishedWrite(n1 + n2);
}

void LiveRoomDrumsProcessor::retireSamples()
{
    const auto now = blockCounter.load();
    retired.erase(std::remove_if(retired.begin(), retired.end(), [now](const Retired& r) { return now - r.block >= 3; }), retired.end());
}

bool LiveRoomDrumsProcessor::loadSample(int drum, const juce::File& file)
{
    if (drum < 0 || drum >= kNumDrums) return false;
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0) return false;
    const int len = (int) std::min<juce::int64>(reader->lengthInSamples, (juce::int64) (reader->sampleRate * 12.0));
    juce::AudioBuffer<float> tmp((int) juce::jmax(1u, reader->numChannels), len);
    if (!reader->read(&tmp, 0, len, 0, true, true)) return false;
    auto s = std::make_unique<SampleData>();
    s->sampleRate = reader->sampleRate;
    s->name = file.getFileNameWithoutExtension().toStdString();
    s->data.assign((size_t) len + 1, 0.0f);
    const float scale = 1.0f / (float) tmp.getNumChannels();
    for (int c = 0; c < tmp.getNumChannels(); ++c)
    {
        const float* r = tmp.getReadPointer(c);
        for (int i = 0; i < len; ++i) s->data[(size_t) i] += r[i] * scale;
    }
    kit.setSample(drum, s.get());
    retireSamples();
    if (loaded[(size_t) drum]) retired.push_back({ std::move(loaded[(size_t) drum]), blockCounter.load() });
    loaded[(size_t) drum] = std::move(s);
    samplePaths[(size_t) drum] = file.getFullPathName();
    sendChangeMessage();
    return true;
}

void LiveRoomDrumsProcessor::clearSample(int drum)
{
    if (drum < 0 || drum >= kNumDrums) return;
    kit.setSample(drum, nullptr);
    retireSamples();
    if (loaded[(size_t) drum]) retired.push_back({ std::move(loaded[(size_t) drum]), blockCounter.load() });
    samplePaths[(size_t) drum].clear();
    sendChangeMessage();
}

juce::String LiveRoomDrumsProcessor::sampleName(int drum) const
{
    if (drum < 0 || drum >= kNumDrums || !loaded[(size_t) drum]) return {};
    return juce::String(loaded[(size_t) drum]->name);
}

juce::File LiveRoomDrumsProcessor::writeGrooveMidi(int grooveIndex, int bars) const
{
    const auto& list = grooves();
    if (grooveIndex <= 0 || grooveIndex >= (int) list.size()) return {};
    const auto& g = list[(size_t) grooveIndex];
    constexpr int ppq = 960;
    juce::MidiMessageSequence seq;
    const double bpmGuess = 120.0;
    seq.addEvent(juce::MidiMessage::tempoMetaEvent((int) (60000000.0 / bpmGuess)), 0);
    seq.addEvent(juce::MidiMessage::timeSignatureMetaEvent(g.beatsPerBar == 3 && g.stepsPerBeat == 4 && g.name.find("6/8") != std::string::npos ? 6 : g.beatsPerBar,
                                                           g.name.find("6/8") != std::string::npos ? 8 : 4), 0);
    for (const auto& note : grooveNotes(g, bars, value(G_GROOVE_SWING) * 0.01f, value(G_GROOVE_VEL) * 0.01f))
    {
        const double tick = note.beat * ppq;
        const auto vel = (juce::uint8) juce::jlimit(1, 127, (int) std::round(note.velocity * 127.0f));
        seq.addEvent(juce::MidiMessage::noteOn(10, note.note, vel), tick);
        seq.addEvent(juce::MidiMessage::noteOff(10, note.note), tick + ppq / 8.0);
    }
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(ppq);
    mf.addTrack(seq);
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("LiveRoomDrums");
    dir.createDirectory();
    auto name = juce::File::createLegalFileName(juce::String(g.name).replace("/", "-").replace(":", "")) + ".mid";
    auto f = dir.getChildFile(name);
    f.deleteFile();
    juce::FileOutputStream os(f);
    if (!os.openedOk() || !mf.writeTo(os)) return {};
    return f;
}

void LiveRoomDrumsProcessor::setValue(int index, float realValue)
{
    if (auto* p = param(index))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(realValue));
        p->endChangeGesture();
    }
}

const juce::String LiveRoomDrumsProcessor::getProgramName(int index)
{
    const auto& p = factoryPresets();
    return index >= 0 && index < (int) p.size() ? juce::String(p[(size_t) index].name) : juce::String();
}

void LiveRoomDrumsProcessor::applyValues(const std::vector<float>& values, bool keepPerformance)
{
    for (size_t i = 0; i < values.size() && i < params.size(); ++i)
    {
        if (keepPerformance && isPerformanceParam((int) i)) continue;
        if (auto* p = params[i]) p->setValueNotifyingHost(p->convertTo0to1(values[i]));
    }
}

void LiveRoomDrumsProcessor::applyFactoryPreset(int index)
{
    const auto& p = factoryPresets();
    if (index < 0 || index >= (int) p.size()) return;
    currentFactory = index;
    applyValues(presetValues(p[(size_t) index]), true);
    presetName = p[(size_t) index].name;
    sendChangeMessage();
}

juce::File LiveRoomDrumsProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("OlAudio").getChildFile("Live Room Drums").getChildFile("Kits");
}

juce::Array<juce::File> LiveRoomDrumsProcessor::userPresetFiles() const
{
    auto files = userPresetDirectory().findChildFiles(juce::File::findFiles, false, "*.lrdkit");
    files.sort();
    return files;
}

bool LiveRoomDrumsProcessor::saveUserPreset(const juce::File& file)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml == nullptr) return false;
    xml->setAttribute("presetName", file.getFileNameWithoutExtension());
    for (int d = 0; d < kNumDrums; ++d)
        if (samplePaths[(size_t) d].isNotEmpty()) xml->setAttribute("sample_" + juce::String(drumIds()[(size_t) d]), samplePaths[(size_t) d]);
    file.getParentDirectory().createDirectory();
    if (!xml->writeTo(file)) return false;
    presetName = file.getFileNameWithoutExtension();
    sendChangeMessage();
    return true;
}

bool LiveRoomDrumsProcessor::loadUserPreset(const juce::File& file)
{
    auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return false;
    auto tree = juce::ValueTree::fromXml(*xml);
    std::vector<float> values = defaultValues();
    const auto& defs = paramDefs();
    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        auto c = tree.getChild(i);
        const int idx = paramIndex(c.getProperty("id").toString().toStdString());
        if (idx >= 0 && c.hasProperty("value"))
            values[(size_t) idx] = juce::jlimit(defs[(size_t) idx].min, defs[(size_t) idx].max, (float) c.getProperty("value"));
    }
    applyValues(values, true);
    for (int d = 0; d < kNumDrums; ++d)
    {
        const auto path = xml->getStringAttribute("sample_" + juce::String(drumIds()[(size_t) d]));
        if (path.isNotEmpty() && juce::File(path).existsAsFile()) loadSample(d, juce::File(path));
        else clearSample(d);
    }
    presetName = file.getFileNameWithoutExtension();
    sendChangeMessage();
    return true;
}

void LiveRoomDrumsProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("presetName", presetName, nullptr);
    for (int d = 0; d < kNumDrums; ++d)
        state.setProperty("sample_" + juce::String(drumIds()[(size_t) d]), samplePaths[(size_t) d], nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void LiveRoomDrumsProcessor::setStateInformation(const void* data, int size)
{
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml(*xml);
    presetName = tree.getProperty("presetName", "Studio Live Room").toString();
    apvts.replaceState(tree);
    // replaceState skips parameters whose stored value already matches their rounded value,
    // so push every value explicitly
    const auto& defs = paramDefs();
    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        auto c = tree.getChild(i);
        const int idx = paramIndex(c.getProperty("id").toString().toStdString());
        if (idx < 0 || !c.hasProperty("value")) continue;
        const float v = juce::jlimit(defs[(size_t) idx].min, defs[(size_t) idx].max, (float) c.getProperty("value"));
        if (auto* prm = params[(size_t) idx]) prm->setValueNotifyingHost(prm->convertTo0to1(v));
    }
    for (int d = 0; d < kNumDrums; ++d)
    {
        const auto path = tree.getProperty("sample_" + juce::String(drumIds()[(size_t) d])).toString();
        if (path.isNotEmpty() && juce::File(path).existsAsFile())
        {
            if (path != samplePaths[(size_t) d]) loadSample(d, juce::File(path));
        }
        else if (samplePaths[(size_t) d].isNotEmpty()) clearSample(d);
    }
    sendChangeMessage();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LiveRoomDrumsProcessor(); }

juce::AudioProcessorEditor* LiveRoomDrumsProcessor::createEditor() { return new LiveRoomDrumsEditor(*this); }
