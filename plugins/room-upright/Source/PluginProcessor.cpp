#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace ru;

RoomUprightProcessor::RoomUprightProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "RoomUprightState", createLayout())
{
    for (const auto& d : paramDefs())
    {
        params.push_back(apvts.getParameter(d.id));
        rawValues.push_back(apvts.getRawParameterValue(d.id));
        jassert(params.back() != nullptr && rawValues.back() != nullptr);
    }
    scratch.resize(paramDefs().size());
    gatherValues();
    startTimerHz(4);
}

RoomUprightProcessor::~RoomUprightProcessor() { stopTimer(); }

juce::AudioProcessorValueTreeState::ParameterLayout RoomUprightProcessor::createLayout()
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
                if (unit == "ms") return v >= 1000.0f ? juce::String(v / 1000.0f, 2) + " s" : juce::String(v, 0) + " ms";
                return juce::String(v, std::abs(v) < 10 && unit != "%" ? 1 : 0) + (unit.isEmpty() ? "" : " " + unit);
            };
            auto fromText = [unit](const juce::String& t)
            {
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

bool RoomUprightProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void RoomUprightProcessor::gatherValues()
{
    for (size_t i = 0; i < rawValues.size(); ++i) scratch[i] = rawValues[i]->load();
    engine.setParams(EngineParams::fromValues(scratch.data()));
}

void RoomUprightProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    gatherValues();
    engine.prepare(sampleRate, samplesPerBlock);
    keyboardState.reset();
}

void RoomUprightProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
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
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    renderTo(n);
    for (int c = 2; c < chans; ++c) buffer.clear(c, 0, n);

    activeVoices = engine.activeVoices();
    sustainDown = engine.sustainDown();
    float pk = 0;
    for (int c = 0; c < std::min(2, chans); ++c) pk = std::max(pk, buffer.getMagnitude(c, 0, n));
    outputLevel = std::max(pk, outputLevel.load() * 0.9f);
}

void RoomUprightProcessor::loadSampleFolder(const juce::File& folder)
{
    loader.load(folder);
    sendChangeMessage();
}

void RoomUprightProcessor::clearSamples()
{
    loader.clear();
    sendChangeMessage();
}

const juce::String RoomUprightProcessor::getProgramName(int index)
{
    const auto& p = factoryPresets();
    return index >= 0 && index < (int) p.size() ? juce::String(p[(size_t) index].name) : juce::String();
}

void RoomUprightProcessor::applyValues(const std::vector<float>& values)
{
    for (size_t i = 0; i < values.size() && i < params.size(); ++i)
        if (auto* p = params[i]) p->setValueNotifyingHost(p->convertTo0to1(values[i]));
}

void RoomUprightProcessor::applyFactoryPreset(int index)
{
    const auto& p = factoryPresets();
    if (index < 0 || index >= (int) p.size()) return;
    currentFactory = index;
    applyValues(presetValues(p[(size_t) index]));
    presetName = p[(size_t) index].name;
    sendChangeMessage();
}

juce::File RoomUprightProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("OlAudio").getChildFile("Room Upright").getChildFile("Presets");
}

juce::Array<juce::File> RoomUprightProcessor::userPresetFiles() const
{
    auto files = userPresetDirectory().findChildFiles(juce::File::findFiles, false, "*.rupreset");
    files.sort();
    return files;
}

bool RoomUprightProcessor::saveUserPreset(const juce::File& file)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml == nullptr) return false;
    xml->setAttribute("presetName", file.getFileNameWithoutExtension());
    const auto folder = loader.getFolderToSave();
    if (folder != juce::File()) xml->setAttribute("sampleFolder", folder.getFullPathName());
    file.getParentDirectory().createDirectory();
    if (!xml->writeTo(file)) return false;
    presetName = file.getFileNameWithoutExtension();
    sendChangeMessage();
    return true;
}

bool RoomUprightProcessor::loadUserPreset(const juce::File& file)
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
    const juce::String folder = xml->getStringAttribute("sampleFolder");
    if (folder.isNotEmpty() && juce::File(folder) != loader.getFolder()) loader.load(juce::File(folder));
    presetName = file.getFileNameWithoutExtension();
    sendChangeMessage();
    return true;
}

void RoomUprightProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("presetName", presetName, nullptr);
    const auto folder = loader.getFolderToSave();
    state.setProperty("sampleFolder", folder == juce::File() ? juce::String() : folder.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void RoomUprightProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            presetName = tree.getProperty("presetName", "Room Upright").toString();
            const juce::String folder = tree.getProperty("sampleFolder", "").toString();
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
            if (folder.isNotEmpty() && juce::File(folder) != loader.getFolder()) loader.load(juce::File(folder));
            sendChangeMessage();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RoomUprightProcessor(); }

juce::AudioProcessorEditor* RoomUprightProcessor::createEditor() { return new RoomUprightEditor(*this); }
