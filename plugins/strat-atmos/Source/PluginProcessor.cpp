#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace sa;

StratAtmosProcessor::StratAtmosProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "StratAtmosState", createLayout())
{
    const auto& defs = paramDefs();
    for (const auto& d : defs)
    {
        params.push_back(apvts.getParameter(d.id));
        rawValues.push_back(apvts.getRawParameterValue(d.id));
        jassert(params.back() != nullptr && rawValues.back() != nullptr);
    }
    scratch.resize(defs.size());
    gatherValues();
    startTimerHz(30);
}

StratAtmosProcessor::~StratAtmosProcessor()
{
    stopTimer();
    cancelPendingUpdate();
}

juce::AudioProcessorValueTreeState::ParameterLayout StratAtmosProcessor::createLayout()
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
                if (unit == "Hz") return v >= 1000.0f ? juce::String(v / 1000.0f, 1) + " kHz" : juce::String(v, v < 10 ? 2 : 0) + " Hz";
                if (unit == "ms") return v >= 1000.0f ? juce::String(v / 1000.0f, 2) + " s" : juce::String(v, 0) + " ms";
                if (unit == "s") return juce::String(v, v < 10 ? 1 : 0) + " s";
                if (unit.isEmpty()) return juce::String(v, 1);
                return juce::String(v, std::abs(v) < 10 ? 1 : 0) + " " + unit;
            };
            auto fromText = [unit](const juce::String& t)
            {
                float v = t.getFloatValue();
                if (unit == "Hz" && t.containsIgnoreCase("k")) v *= 1000.0f;
                if (unit == "ms" && t.trim().endsWithIgnoreCase(" s")) v *= 1000.0f;
                return v;
            };
            layout.add(std::make_unique<juce::AudioParameterFloat>(pid, d.name, r, d.def,
                juce::AudioParameterFloatAttributes().withLabel(d.unit).withStringFromValueFunction(toText).withValueFromStringFunction(fromText)));
        }
    }
    return layout;
}

bool StratAtmosProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const bool inOk = in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    const bool outOk = out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
    if (!inOk || !outOk) return false;
    return !(in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void StratAtmosProcessor::gatherValues()
{
    for (size_t i = 0; i < rawValues.size(); ++i) scratch[i] = rawValues[i]->load();
    engine.setParams(EngineParams::fromValues(scratch.data()));
}

void StratAtmosProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    prepared = false;
    gatherValues();
    {
        const juce::ScopedLock sl(cabLock);
        engine.prepare(sampleRate, samplesPerBlock);
    }
    setLatencySamples(engine.getLatency());
    pendingLatency = engine.getLatency();
    monoScratch.setSize(1, std::max(1, samplesPerBlock), false, true, true);
    tunerRate = sampleRate * 0.5;
    prepared = true;
}

void StratAtmosProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inChans = std::min(getTotalNumInputChannels(), buffer.getNumChannels());
    const int outChans = std::min(getTotalNumOutputChannels(), buffer.getNumChannels());
    if (n == 0 || outChans == 0) return;
    if (inChans == 0) { buffer.clear(); return; }

    gatherValues();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) engine.setTempo(*bpm);

    // a mono input feeds both sides
    if (inChans == 1 && outChans > 1) buffer.copyFrom(1, 0, buffer, 0, 0, n);
    for (int c = std::max(inChans, 2); c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);

    // tuner feed (input, before the gain stages)
    {
        const float* a = buffer.getReadPointer(0);
        const float* b = buffer.getNumChannels() > 1 && inChans > 1 ? buffer.getReadPointer(1) : a;
        int w = tunerWrite.load(std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            tunerAcc += 0.5f * (a[i] + b[i]);
            if (++tunerPhase == 2)
            {
                tunerRing[(size_t) w] = tunerAcc * 0.5f;
                w = (w + 1) & (kTunerSize - 1);
                tunerAcc = 0;
                tunerPhase = 0;
            }
        }
        tunerWrite.store(w, std::memory_order_release);
    }

    float* l = buffer.getWritePointer(0);
    float* r;
    if (outChans > 1) r = buffer.getWritePointer(1);
    else
    {
        if (monoScratch.getNumSamples() < n) monoScratch.setSize(1, n, false, true, true); // only if the host broke its promise
        monoScratch.copyFrom(0, 0, buffer, 0, 0, n);
        r = monoScratch.getWritePointer(0);
    }
    engine.process(l, r, n);
    if (outChans == 1)
    {
        juce::FloatVectorOperations::add(l, r, n);
        juce::FloatVectorOperations::multiply(l, 0.5f, n);
    }

    const int lat = engine.getLatency();
    if (lat != pendingLatency.load()) { pendingLatency = lat; triggerAsyncUpdate(); }
}

void StratAtmosProcessor::handleAsyncUpdate() { setLatencySamples(pendingLatency.load()); }

void StratAtmosProcessor::timerCallback()
{
    const juce::ScopedTryLock sl(cabLock);
    if (sl.isLocked() && prepared.load()) engine.updateCabinet(false);
}

sa::TunerReading StratAtmosProcessor::readTuner()
{
    constexpr int len = 3072;
    std::vector<float> x((size_t) len);
    const int w = tunerWrite.load(std::memory_order_acquire);
    for (int i = 0; i < len; ++i) x[(size_t) i] = tunerRing[(size_t) ((w - len + i) & (kTunerSize - 1))];
    return detectPitch(x.data(), len, tunerRate.load());
}

void StratAtmosProcessor::setValue(int index, float realValue)
{
    if (auto* p = param(index))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(realValue));
        p->endChangeGesture();
    }
}

const juce::String StratAtmosProcessor::getProgramName(int index)
{
    const auto& p = factoryPresets();
    return index >= 0 && index < (int) p.size() ? juce::String(p[(size_t) index].name) : juce::String();
}

void StratAtmosProcessor::applyValues(const std::vector<float>& values)
{
    for (size_t i = 0; i < values.size() && i < params.size(); ++i)
        if (auto* p = params[i]) p->setValueNotifyingHost(p->convertTo0to1(values[i]));
}

void StratAtmosProcessor::applyFactoryPreset(int index)
{
    const auto& p = factoryPresets();
    if (index < 0 || index >= (int) p.size()) return;
    currentFactory = index;
    applyValues(presetValues(p[(size_t) index]));
    presetName = p[(size_t) index].name;
    sendChangeMessage();
}

juce::File StratAtmosProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("OlAudio").getChildFile("Strat Atmos").getChildFile("Presets");
}

juce::Array<juce::File> StratAtmosProcessor::userPresetFiles() const
{
    auto files = userPresetDirectory().findChildFiles(juce::File::findFiles, false, "*.sapreset");
    files.sort();
    return files;
}

bool StratAtmosProcessor::saveUserPreset(const juce::File& file)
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

bool StratAtmosProcessor::loadUserPreset(const juce::File& file)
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

void StratAtmosProcessor::setUserIRData(const std::vector<float>& data, double rate, const juce::String& name)
{
    userIR = data;
    userIRRate = rate;
    userIRName = name;
    {
        const juce::ScopedLock sl(cabLock);
        engine.setUserIR(data, rate, name.toStdString());
        if (!prepared.load()) engine.updateCabinet(true);
    }
    sendChangeMessage();
}

bool StratAtmosProcessor::loadImpulseResponse(const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader == nullptr) { error = "Couldn't read " + file.getFileName() + " (use WAV or AIFF)."; return false; }
    if (reader->sampleRate <= 0 || reader->lengthInSamples <= 0) { error = file.getFileName() + " is empty."; return false; }
    const int maxLen = (int) std::min<juce::int64>(reader->lengthInSamples, (juce::int64) (reader->sampleRate * 1.0));
    juce::AudioBuffer<float> buf((int) reader->numChannels, maxLen);
    reader->read(&buf, 0, maxLen, 0, true, true);
    std::vector<float> mono((size_t) maxLen, 0.0f);
    for (int c = 0; c < buf.getNumChannels(); ++c)
        for (int i = 0; i < maxLen; ++i) mono[(size_t) i] += buf.getSample(c, i) / (float) buf.getNumChannels();
    setUserIRData(mono, reader->sampleRate, file.getFileNameWithoutExtension());
    // switch to the user IR so the result is heard right away
    setValue(P_CAB_TYPE, (float) C_User);
    return true;
}

void StratAtmosProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("presetName", presetName, nullptr);
    if (!userIR.empty())
    {
        juce::MemoryBlock mb(userIR.data(), userIR.size() * sizeof(float));
        state.setProperty("userIR", mb.toBase64Encoding(), nullptr);
        state.setProperty("userIRRate", userIRRate, nullptr);
        state.setProperty("userIRName", userIRName, nullptr);
    }
    else
    {
        state.removeProperty("userIR", nullptr);
        state.removeProperty("userIRRate", nullptr);
        state.removeProperty("userIRName", nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void StratAtmosProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            presetName = tree.getProperty("presetName", "Init").toString();
            if (tree.hasProperty("userIR"))
            {
                juce::MemoryBlock mb;
                if (mb.fromBase64Encoding(tree.getProperty("userIR").toString()) && mb.getSize() >= sizeof(float))
                {
                    std::vector<float> ir(mb.getSize() / sizeof(float));
                    std::memcpy(ir.data(), mb.getData(), ir.size() * sizeof(float));
                    bool ok = true;
                    for (float v : ir) if (!std::isfinite(v)) { ok = false; break; }
                    if (ok) setUserIRData(ir, (double) tree.getProperty("userIRRate", 48000.0), tree.getProperty("userIRName", "User IR").toString());
                }
                tree.removeProperty("userIR", nullptr);
            }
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
            gatherValues();
            sendChangeMessage();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StratAtmosProcessor(); }

juce::AudioProcessorEditor* StratAtmosProcessor::createEditor() { return new StratAtmosEditor(*this); }
