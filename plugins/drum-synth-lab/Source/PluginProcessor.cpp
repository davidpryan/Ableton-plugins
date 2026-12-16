#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace dsl;

namespace
{
juce::String noteName(int n)
{
    // Live names middle C (60) "C3"
    return juce::MidiMessage::getMidiNoteName(juce::jlimit(0, 127, n), true, true, 3);
}

int noteFromText(const juce::String& t)
{
    const auto s = t.trim().toUpperCase();
    if (s.isEmpty()) return 36;
    if (s.containsOnly("0123456789")) return juce::jlimit(0, 127, s.getIntValue());
    static const int pcs[7] = { 9, 11, 0, 2, 4, 5, 7 }; // A B C D E F G
    const juce::juce_wchar letter = s[0];
    if (letter < 'A' || letter > 'G') return juce::jlimit(0, 127, s.getIntValue());
    int pc = pcs[letter - 'A'];
    int i = 1;
    if (s[i] == '#') { ++pc; ++i; }
    else if (s[i] == 'B' && s.length() > 2) { --pc; ++i; }
    const int oct = s.substring(i).getIntValue();
    return juce::jlimit(0, 127, (oct + 2) * 12 + pc);
}
} // namespace

DrumSynthLabProcessor::DrumSynthLabProcessor()
    : AudioProcessor(BusesProperties().withOutput("Main", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "DrumSynthLabState", createLayout())
{
    for (const auto& d : paramDefs())
    {
        params.push_back(apvts.getParameter(d.id));
        rawValues.push_back(apvts.getRawParameterValue(d.id));
        jassert(params.back() != nullptr && rawValues.back() != nullptr);
    }
    scratch.resize(paramDefs().size());
    applyValues(presetValues(factoryPresets()[0]));
}

juce::AudioProcessorValueTreeState::ParameterLayout DrumSynthLabProcessor::createLayout()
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
        else if (d.kind == ParamKind::Int)
        {
            layout.add(std::make_unique<juce::AudioParameterInt>(pid, d.name, (int) d.min, (int) d.max, (int) d.def,
                juce::AudioParameterIntAttributes()
                    .withStringFromValueFunction([](int v, int) { return noteName(v); })
                    .withValueFromStringFunction([](const juce::String& t) { return noteFromText(t); })));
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
                if (unit == "ms" && v >= 1000.0f) return juce::String(v / 1000.0f, 2) + " s";
                if (unit == "st") return (v > 0.05f ? "+" : "") + juce::String(v, 1) + " st";
                return juce::String(v, std::abs(v) < 10 ? 1 : 0) + (unit.isEmpty() ? "" : " " + unit);
            };
            auto fromText = [pan, unit](const juce::String& t)
            {
                if (t.containsIgnoreCase("inf")) return -60.0f;
                float v = t.getFloatValue();
                if (pan && t.trim().endsWithIgnoreCase("L")) v = -std::abs(v);
                if (unit == "ms" && t.trim().endsWithIgnoreCase(" s")) v *= 1000.0f;
                return v;
            };
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, d.name, r, d.def,
                juce::AudioParameterFloatAttributes().withLabel(d.unit).withStringFromValueFunction(toText).withValueFromStringFunction(fromText)));
        }
    }
    return layout;
}

bool DrumSynthLabProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    for (const auto& b : layouts.inputBuses)
        if (!b.isDisabled()) return false;
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void DrumSynthLabProcessor::gatherValues()
{
    for (size_t i = 0; i < rawValues.size(); ++i) scratch[i] = rawValues[i]->load();
    synth.setParams(scratch.data());
}

std::vector<float> DrumSynthLabProcessor::currentValues() const
{
    std::vector<float> v(rawValues.size());
    for (size_t i = 0; i < rawValues.size(); ++i) v[i] = rawValues[i]->load();
    return v;
}

void DrumSynthLabProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    gatherValues();
    synth.prepare(sampleRate, samplesPerBlock);
}

void DrumSynthLabProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chans = buffer.getNumChannels();
    for (int c = 0; c < chans; ++c) buffer.clear(c, 0, n);
    if (n == 0 || chans < 2) return;

    gatherValues();

    {
        int s1, n1, s2, n2;
        padFifo.prepareToRead(padFifo.getNumReady(), s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) synth.addEvent(0, { SynthEvent::SlotHit, padEvents[(size_t) (s1 + i)].first, padEvents[(size_t) (s1 + i)].second });
        for (int i = 0; i < n2; ++i) synth.addEvent(0, { SynthEvent::SlotHit, padEvents[(size_t) (s2 + i)].first, padEvents[(size_t) (s2 + i)].second });
        padFifo.finishedRead(n1 + n2);
    }
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int off = juce::jlimit(0, n - 1, meta.samplePosition);
        if (m.isNoteOn()) synth.addEvent(off, { SynthEvent::NoteOn, m.getNoteNumber(), m.getFloatVelocity() });
        else if (m.isNoteOff()) synth.addEvent(off, { SynthEvent::NoteOff, m.getNoteNumber(), 0.0f });
        else if (m.isPitchWheel()) synth.addEvent(off, { SynthEvent::PitchBend, 0, (float) (m.getPitchWheelValue() - 8192) / 8192.0f });
        else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.addEvent(off, { SynthEvent::AllOff, 0, 0 });
    }

    synth.process(buffer.getWritePointer(0), buffer.getWritePointer(1), n);
}

void DrumSynthLabProcessor::triggerFromUi(int slot, float velocity)
{
    int s1, n1, s2, n2;
    padFifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0) padEvents[(size_t) s1] = { slot, velocity };
    else if (n2 > 0) padEvents[(size_t) s2] = { slot, velocity };
    padFifo.finishedWrite(n1 + n2);
}

void DrumSynthLabProcessor::setValue(int index, float realValue)
{
    if (auto* p = param(index))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(realValue));
        p->endChangeGesture();
    }
}

void DrumSynthLabProcessor::randomizeSlot(int slot)
{
    if (slot < 0 || slot >= kNumSlots) return;
    // Keep the model, note, level, pan and choke; roll the sound-shaping controls within musical ranges.
    auto roll = [this](float lo, float hi) { return lo + random.nextFloat() * (hi - lo); };
    const int model = (int) value(slotParam(slot, S_MODEL));
    const bool bassy = model == M_KICK || model == M_KICK808 || model == M_KICK909 || model == M_TOM || model == M_LOGDRUM;
    setValue(slotParam(slot, S_TUNE), std::round(roll(-7, 7)));
    setValue(slotParam(slot, S_DECAY), bassy ? roll(180, 1400) : (model == M_HAT ? roll(30, 600) : roll(60, 450)));
    setValue(slotParam(slot, S_PUNCH), roll(10, 95));
    setValue(slotParam(slot, S_SWEEP), roll(8, 120));
    setValue(slotParam(slot, S_TONE), roll(-70, 70));
    setValue(slotParam(slot, S_CLICK), roll(0, 80));
    setValue(slotParam(slot, S_NOISE), roll(0, 70));
    setValue(slotParam(slot, S_DRIVE), random.nextFloat() < 0.5f ? 0.0f : roll(0, 70));
}

void DrumSynthLabProcessor::copySlot(int from, int to)
{
    if (from < 0 || to < 0 || from >= kNumSlots || to >= kNumSlots || from == to) return;
    for (int k = 0; k < kNumSlotParams; ++k)
        if (k != S_NOTE && k != S_CHOKE) setValue(slotParam(to, k), value(slotParam(from, k)));
}

juce::File DrumSynthLabProcessor::writeSlotWav(int slot) const
{
    if (slot < 0 || slot >= kNumSlots) return {};
    const auto v = currentValues();
    const double sr = 48000.0;
    const int len = (int) (sr * juce::jlimit(0.3, 6.0, (double) v[(size_t) slotParam(slot, S_DECAY)] * 0.0012 + 0.15));
    juce::AudioBuffer<float> buf(1, len);
    DrumSynth::renderPreview(v.data(), slot, (float) sr, buf.getWritePointer(0), len, 1.0f);
    // normalise to -1 dBFS and trim the silent tail
    const float peak = buf.getMagnitude(0, 0, len);
    if (peak > 1.0e-6f) buf.applyGain(0.891f / peak);
    int end = len;
    while (end > 1 && std::abs(buf.getSample(0, end - 1)) < 1.0e-4f) --end;
    const int fadeLen = juce::jmin(end, (int) (0.003 * sr));
    buf.applyGainRamp(0, end - fadeLen, fadeLen, 1.0f, 0.0f);

    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("DrumSynthLab");
    dir.createDirectory();
    const juce::String name = juce::File::createLegalFileName(presetName + " " + juce::String(modelNames()[(size_t) juce::jlimit(0, kNumModels - 1, (int) v[(size_t) slotParam(slot, S_MODEL)])])
                                                              .replace("/", "-")) + ".wav";
    auto f = dir.getChildFile(name);
    f.deleteFile();
    std::unique_ptr<juce::OutputStream> os(f.createOutputStream().release());
    if (os == nullptr) return {};
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w(wav.createWriterFor(os.get(), sr, 1, 24, {}, 0));
    if (w == nullptr) return {};
    os.release(); // the writer owns the stream now
    w->writeFromAudioSampleBuffer(buf, 0, end);
    return f;
}

const juce::String DrumSynthLabProcessor::getProgramName(int index)
{
    const auto& p = factoryPresets();
    return index >= 0 && index < (int) p.size() ? juce::String(p[(size_t) index].name) : juce::String();
}

void DrumSynthLabProcessor::applyValues(const std::vector<float>& values)
{
    for (size_t i = 0; i < values.size() && i < params.size(); ++i)
        if (auto* p = params[i]) p->setValueNotifyingHost(p->convertTo0to1(values[i]));
}

void DrumSynthLabProcessor::applyFactoryPreset(int index)
{
    const auto& p = factoryPresets();
    if (index < 0 || index >= (int) p.size()) return;
    currentFactory = index;
    applyValues(presetValues(p[(size_t) index]));
    presetName = p[(size_t) index].name;
    sendChangeMessage();
}

juce::File DrumSynthLabProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("OlAudio").getChildFile("Drum Synth Lab").getChildFile("Kits");
}

juce::Array<juce::File> DrumSynthLabProcessor::userPresetFiles() const
{
    auto files = userPresetDirectory().findChildFiles(juce::File::findFiles, false, "*.dslkit");
    files.sort();
    return files;
}

bool DrumSynthLabProcessor::saveUserPreset(const juce::File& file)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml == nullptr) return false;
    xml->setAttribute("presetName", file.getFileNameWithoutExtension());
    file.getParentDirectory().createDirectory();
    if (!xml->writeTo(file)) return false;
    presetName = file.getFileNameWithoutExtension();
    sendChangeMessage();
    return true;
}

bool DrumSynthLabProcessor::loadUserPreset(const juce::File& file)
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
    applyValues(values);
    presetName = file.getFileNameWithoutExtension();
    sendChangeMessage();
    return true;
}

void DrumSynthLabProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("presetName", presetName, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void DrumSynthLabProcessor::setStateInformation(const void* data, int size)
{
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml(*xml);
    presetName = tree.getProperty("presetName", "Init Lab").toString();
    apvts.replaceState(tree);
    // replaceState skips parameters whose stored value already matches, so push every value explicitly
    const auto& defs = paramDefs();
    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        auto c = tree.getChild(i);
        const int idx = paramIndex(c.getProperty("id").toString().toStdString());
        if (idx < 0 || !c.hasProperty("value")) continue;
        const float v = juce::jlimit(defs[(size_t) idx].min, defs[(size_t) idx].max, (float) c.getProperty("value"));
        if (auto* prm = params[(size_t) idx]) prm->setValueNotifyingHost(prm->convertTo0to1(v));
    }
    sendChangeMessage();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DrumSynthLabProcessor(); }

juce::AudioProcessorEditor* DrumSynthLabProcessor::createEditor() { return new DrumSynthLabEditor(*this); }
