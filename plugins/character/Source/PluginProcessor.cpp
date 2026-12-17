#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace ch;

CharacterProcessor::CharacterProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "CharacterState", createLayout())
{
    const auto& defs = paramDefs();
    for (const auto& d : defs)
    {
        params.push_back(apvts.getParameter(d.id));
        rawValues.push_back(apvts.getRawParameterValue(d.id));
        jassert(params.back() != nullptr && rawValues.back() != nullptr);
    }
    scratch.resize(defs.size());
}

juce::AudioProcessorValueTreeState::ParameterLayout CharacterProcessor::createLayout()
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
            const bool hz = d.unit == "Hz";
            auto toText = [unit, hz](float v, int)
            {
                if (hz) return v >= 1000.0f ? juce::String(v / 1000.0f, 2) + " kHz" : juce::String(v, v < 10 ? 2 : 0) + " Hz";
                return juce::String(v, std::abs(v) < 10 ? 1 : 0) + (unit.isEmpty() ? "" : " " + unit);
            };
            auto fromText = [](const juce::String& t)
            {
                float v = t.getFloatValue();
                if (t.containsIgnoreCase("k")) v *= 1000.0f;
                return v;
            };
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, d.name, r, d.def,
                juce::AudioParameterFloatAttributes().withLabel(d.unit).withStringFromValueFunction(toText).withValueFromStringFunction(fromText)));
        }
    }
    return layout;
}

bool CharacterProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void CharacterProcessor::gatherValues()
{
    for (size_t i = 0; i < rawValues.size(); ++i) scratch[i] = rawValues[i]->load();
    engine.setParams(EngineParams::fromValues(scratch.data()));
}

void CharacterProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    lastSampleRate = sampleRate;
    gatherValues();
    engine.prepare(sampleRate, samplesPerBlock);
    setLatencySamples(engine.getLatency());
    pendingLatency = engine.getLatency();
    fifo.reset();
}

void CharacterProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chans = std::min(getTotalNumInputChannels(), buffer.getNumChannels());
    for (int c = chans; c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);
    if (chans == 0 || n == 0) return;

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
    engine.setTransport(t);

    float* l = buffer.getWritePointer(0);
    float* r = chans > 1 ? buffer.getWritePointer(1) : l;
    engine.process(l, r, n);

    const int lat = engine.getLatency();
    if (lat != pendingLatency.load()) { pendingLatency = lat; triggerAsyncUpdate(); }

    // analyser feed
    int s1, n1, s2, n2;
    fifo.prepareToWrite(n, s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) fifoData[(size_t) (s1 + i)] = 0.5f * (l[i] + r[i]);
    for (int i = 0; i < n2; ++i) fifoData[(size_t) (s2 + i)] = 0.5f * (l[n1 + i] + r[n1 + i]);
    fifo.finishedWrite(n1 + n2);
}

void CharacterProcessor::handleAsyncUpdate() { setLatencySamples(pendingLatency.load()); }

int CharacterProcessor::readAnalyser(float* dest, int maxSamples)
{
    int s1, n1, s2, n2;
    fifo.prepareToRead(std::min(maxSamples, fifo.getNumReady()), s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) dest[i] = fifoData[(size_t) (s1 + i)];
    for (int i = 0; i < n2; ++i) dest[n1 + i] = fifoData[(size_t) (s2 + i)];
    fifo.finishedRead(n1 + n2);
    return n1 + n2;
}

void CharacterProcessor::setValue(int index, float realValue)
{
    if (auto* p = param(index))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(realValue));
        p->endChangeGesture();
    }
}

const juce::String CharacterProcessor::getProgramName(int index)
{
    const auto& p = factoryPresets();
    return index >= 0 && index < (int) p.size() ? juce::String(p[(size_t) index].name) : juce::String();
}

void CharacterProcessor::applyValues(const std::vector<float>& values)
{
    for (size_t i = 0; i < values.size() && i < params.size(); ++i)
        if (auto* p = params[i]) p->setValueNotifyingHost(p->convertTo0to1(values[i]));
}

void CharacterProcessor::applyFactoryPreset(int index)
{
    const auto& p = factoryPresets();
    if (index < 0 || index >= (int) p.size()) return;
    currentFactory = index;
    applyValues(presetValues(p[(size_t) index]));
    presetName = p[(size_t) index].name;
    sendChangeMessage();
}

juce::File CharacterProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("OlAudio").getChildFile("Character").getChildFile("Presets");
}

juce::Array<juce::File> CharacterProcessor::userPresetFiles() const
{
    auto files = userPresetDirectory().findChildFiles(juce::File::findFiles, false, "*.chpreset");
    files.sort();
    return files;
}

bool CharacterProcessor::saveUserPreset(const juce::File& file)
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

bool CharacterProcessor::loadUserPreset(const juce::File& file)
{
    auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return false;
    // apply parameter by parameter so the host sees the changes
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

void CharacterProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("presetName", presetName, nullptr);
    state.setProperty("factoryIndex", currentFactory, nullptr);   // so < / > continue from the loaded preset after reopening the set
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void CharacterProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            presetName = tree.getProperty("presetName", "Init").toString();
            currentFactory = juce::jlimit(0, juce::jmax(0, (int) factoryPresets().size() - 1), (int) tree.getProperty("factoryIndex", 0));
            apvts.replaceState(tree);
            // replaceState skips parameters whose stored value already matches their rounded value
            // (bool/choice parameters holding an in-between normalised value), so push every value.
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

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CharacterProcessor(); }

juce::AudioProcessorEditor* CharacterProcessor::createEditor() { return new CharacterEditor(*this); }
