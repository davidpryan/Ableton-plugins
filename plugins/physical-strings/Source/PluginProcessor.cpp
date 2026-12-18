#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace ps;

PhysicalStringsProcessor::PhysicalStringsProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PhysicalStringsState", createLayout())
{
    for (const auto& d : paramDefs())
    {
        params.push_back(apvts.getParameter(d.id));
        rawValues.push_back(apvts.getRawParameterValue(d.id));
        jassert(params.back() != nullptr && rawValues.back() != nullptr);
    }
    scratch.resize(paramDefs().size());
    gatherValues();
}

juce::AudioProcessorValueTreeState::ParameterLayout PhysicalStringsProcessor::createLayout()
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
            auto toText = [unit](float v, int)
            {
                if (unit == "Hz") return juce::String(v, 2) + " Hz";
                if (unit == "ms" && v >= kReleaseRingMs - 1.0f) return juce::String("Ring");
                if (unit == "s") return juce::String(v, 1) + " s";
                if (unit == "ms") return v >= 1000.0f ? juce::String(v / 1000.0f, 2) + " s" : juce::String(v, 0) + " ms";
                return juce::String(v, std::abs(v) < 10 && unit != "%" ? 1 : 0) + (unit.isEmpty() ? "" : " " + unit);
            };
            auto fromText = [unit](const juce::String& t)
            {
                if (unit == "ms" && t.trim().equalsIgnoreCase("ring")) return kReleaseRingMs;
                float v = t.getFloatValue();
                if (unit == "ms" && t.trim().endsWithIgnoreCase("s") && !t.containsIgnoreCase("ms")) v *= 1000.0f;
                return v;
            };
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, d.name, r, d.def,
                juce::AudioParameterFloatAttributes().withLabel(d.unit).withStringFromValueFunction(toText).withValueFromStringFunction(fromText)));
        }
    }
    return layout;
}

bool PhysicalStringsProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void PhysicalStringsProcessor::gatherValues()
{
    for (size_t i = 0; i < rawValues.size(); ++i) scratch[i] = rawValues[i]->load();
    engine.setParams(EngineParams::fromValues(scratch.data()));
}

void PhysicalStringsProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    gatherValues();
    engine.prepare(sampleRate, samplesPerBlock);
    keyboardState.reset();
}

void PhysicalStringsProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chans = buffer.getNumChannels();
    if (chans == 0 || n == 0) return;

    keyboardState.processNextMidiBuffer(midi, 0, n, true);
    gatherValues();

    float* l = buffer.getWritePointer(0);
    float* r = chans > 1 ? buffer.getWritePointer(1) : nullptr;
    // mono output: render stereo into the buffer's first channel and a scratch-free sum
    std::array<float, 256> monoR {};

    int pos = 0;
    auto renderTo = [&](int end)
    {
        while (pos < end)
        {
            const int len = std::min(end - pos, 256);
            if (r != nullptr) engine.process(l + pos, r + pos, len);
            else
            {
                engine.process(l + pos, monoR.data(), len);
                for (int i = 0; i < len; ++i) l[pos + i] = 0.5f * (l[pos + i] + monoR[(size_t) i]);
            }
            pos += len;
        }
    };

    for (const auto meta : midi)
    {
        const int at = juce::jlimit(0, n, meta.samplePosition);
        renderTo(at);
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber());
        else if (m.isController()) engine.controller(m.getControllerNumber(), m.getControllerValue());
        else if (m.isPitchWheel()) engine.pitchBend(m.getPitchWheelValue());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    renderTo(n);
    for (int c = 2; c < chans; ++c) buffer.clear(c, 0, n);

    activeVoices = engine.activeVoices();
    sustainDown = engine.sustainDown();
    droneRunning = engine.droneRunning();
    droneRoot = engine.droneRoot();
    engine.noteLevels(levelScratch.data());
    for (size_t i = 0; i < 128; ++i) noteLevel[i].store(levelScratch[i], std::memory_order_relaxed);
    float pk = 0;
    for (int c = 0; c < std::min(2, chans); ++c) pk = std::max(pk, buffer.getMagnitude(c, 0, n));
    outputLevel = std::max(pk, outputLevel.load() * 0.9f);
}

void PhysicalStringsProcessor::setParam(int index, float plainValue)
{
    if (auto* prm = param(index))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost(prm->convertTo0to1(plainValue));
        prm->endChangeGesture();
    }
}

const juce::String PhysicalStringsProcessor::getProgramName(int index)
{
    const auto& p = factoryPresets();
    return index >= 0 && index < (int) p.size() ? juce::String(p[(size_t) index].name) : juce::String();
}

void PhysicalStringsProcessor::applyValues(const std::vector<float>& values)
{
    for (size_t i = 0; i < values.size() && i < params.size(); ++i)
        if (auto* p = params[i]) p->setValueNotifyingHost(p->convertTo0to1(values[i]));
}

void PhysicalStringsProcessor::applyFactoryPreset(int index)
{
    const auto& p = factoryPresets();
    if (index < 0 || index >= (int) p.size()) return;
    currentFactory = index;
    applyValues(presetValues(p[(size_t) index]));
    presetName = p[(size_t) index].name;
    sendChangeMessage();
}

juce::File PhysicalStringsProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("OlAudio").getChildFile("Physical Strings").getChildFile("Presets");
}

juce::Array<juce::File> PhysicalStringsProcessor::userPresetFiles() const
{
    auto files = userPresetDirectory().findChildFiles(juce::File::findFiles, false, "*.pspreset");
    files.sort();
    return files;
}

bool PhysicalStringsProcessor::saveUserPreset(const juce::File& file)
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

bool PhysicalStringsProcessor::loadUserPreset(const juce::File& file)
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

void PhysicalStringsProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("presetName", presetName, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void PhysicalStringsProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            presetName = tree.getProperty("presetName", "Music Box").toString();
            apvts.replaceState(tree);
            // replaceState skips parameters whose stored value already matches their rounded value
            // (choice parameters holding an in-between normalised value), so push every value.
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
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PhysicalStringsProcessor(); }

juce::AudioProcessorEditor* PhysicalStringsProcessor::createEditor() { return new PhysicalStringsEditor(*this); }
