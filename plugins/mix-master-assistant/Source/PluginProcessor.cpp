#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace mma;

MmaProcessor::MmaProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "MixMasterState", createLayout())
{
    for (const auto& d : paramDefs())
    {
        params.push_back(apvts.getParameter(d.id));
        rawValues.push_back(apvts.getRawParameterValue(d.id));
        jassert(params.back() != nullptr && rawValues.back() != nullptr);
    }
    scratch.resize(paramDefs().size());
    gatherValues();
    engine.prepare(44100.0, 512);
    setLatencySamples(engine.getLatency());
    startTimerHz(10);
}

MmaProcessor::~MmaProcessor() { stopTimer(); }

juce::AudioProcessorValueTreeState::ParameterLayout MmaProcessor::createLayout()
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

bool MmaProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void MmaProcessor::gatherValues()
{
    for (size_t i = 0; i < rawValues.size(); ++i) scratch[i] = rawValues[i]->load();
    engine.setParams(EngineParams::fromValues(scratch.data()));
}

std::vector<float> MmaProcessor::currentValues() const
{
    std::vector<float> v(rawValues.size());
    for (size_t i = 0; i < rawValues.size(); ++i) v[i] = rawValues[i]->load();
    return v;
}

void MmaProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    lastSampleRate = sampleRate;
    gatherValues();
    engine.prepare(sampleRate, samplesPerBlock);
    setLatencySamples(engine.getLatency());
    inFifo.reset(); outFifo.reset();
}

void MmaProcessor::writeFifo(juce::AbstractFifo& f, std::vector<float>& data, const float* l, const float* r, int n)
{
    int s1, n1, s2, n2;
    f.prepareToWrite(n, s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) data[(size_t) (s1 + i)] = 0.5f * (l[i] + r[i]);
    for (int i = 0; i < n2; ++i) data[(size_t) (s2 + i)] = 0.5f * (l[n1 + i] + r[n1 + i]);
    f.finishedWrite(n1 + n2);
}

int MmaProcessor::readFifo(juce::AbstractFifo& f, std::vector<float>& data, float* dest, int maxSamples)
{
    int s1, n1, s2, n2;
    f.prepareToRead(std::min(maxSamples, f.getNumReady()), s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) dest[i] = data[(size_t) (s1 + i)];
    for (int i = 0; i < n2; ++i) dest[n1 + i] = data[(size_t) (s2 + i)];
    f.finishedRead(n1 + n2);
    return n1 + n2;
}

void MmaProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chans = std::min(getTotalNumInputChannels(), buffer.getNumChannels());
    for (int c = chans; c < buffer.getNumChannels(); ++c) buffer.clear(c, 0, n);
    if (chans == 0 || n == 0) return;
    gatherValues();
    float* l = buffer.getWritePointer(0);
    float* r = chans > 1 ? buffer.getWritePointer(1) : l;
    writeFifo(inFifo, inData, l, r, n);
    engine.process(l, r, n);
    writeFifo(outFifo, outData, l, r, n);
}

// ---------------------------------------------------------------------------------------------
// assistant
void MmaProcessor::startLearning()
{
    engine.startLearning();
    learning = true;
    assistantText = "Listening... play the loudest, fullest part of the song, then press Stop.";
    sendChangeMessage();
}

void MmaProcessor::stopLearning()
{
    engine.stopLearning();
}

void MmaProcessor::timerCallback()
{
    if (!learning) return;
    if (engine.learnState() == MasterEngine::L_Done)
    {
        learned = engine.learnedStats();
        engine.acknowledgeLearned();
        learning = false;
        if (learned.valid)
        {
            juce::String t;
            t << "Learned " << juce::String(learned.seconds, 1) << " s: " << juce::String(learned.lufs, 1) << " LUFS, true peak "
              << juce::String(learned.truePeakDb, 1) << " dBTP, peak-to-loudness " << juce::String(learned.plr, 1) << " dB.\n";
            if ((int) std::lround(value(P_MODE)) == MODE_Mix)
            {
                float conf = 0;
                const int tt = detectTrackType(learned, conf);
                t << "Sounds like: " << trackTypeName(tt) << " (" << juce::String(conf * 100.0f, 0) << " % match).\n";
            }
            t << "\nPress Apply to set every module from what was heard.";
            assistantText = t;
        }
        else assistantText = "Nothing was heard. Start playback, press Learn, and let it listen for at least five seconds.";
        sendChangeMessage();
    }
    else if (engine.learnState() == MasterEngine::L_Idle && learning)
    {
        // stop was pressed before the audio thread started
        learning = false;
        sendChangeMessage();
    }
    else if (engine.learnSeconds() > 120.0)
        stopLearning();
}

void MmaProcessor::applyAssistant()
{
    const auto s = suggest(learned, currentValues(), reference.valid ? &reference : nullptr);
    juce::String t = s.headline;
    if (!s.values.empty())
    {
        undoValues.clear();
        for (const auto& kv : s.values) undoValues.push_back({ kv.first, value(kv.first) });
        applyValues(s.values);
        t << "\n";
        for (const auto& n : s.notes) t << "\n- " << juce::String(n);
    }
    assistantText = t;
    sendChangeMessage();
}

void MmaProcessor::undoAssist()
{
    if (undoValues.empty()) return;
    applyValues(undoValues);
    undoValues.clear();
    assistantText = "Assistant changes undone.";
    sendChangeMessage();
}

bool MmaProcessor::loadReference(const juce::File& file, juce::String& error)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader == nullptr) { error = "Could not read " + file.getFileName(); return false; }
    const double fs = reader->sampleRate;
    const auto len = (int) std::min<juce::int64>(reader->lengthInSamples, (juce::int64) (fs * 360.0));
    if (len < (int) (fs * 3.0)) { error = "The reference is shorter than three seconds."; return false; }
    juce::AudioBuffer<float> buf(2, len);
    reader->read(&buf, 0, len, 0, true, true);
    if (reader->numChannels < 2) buf.copyFrom(1, 0, buf, 0, 0, len);
    reference = analyseBuffer(buf.getReadPointer(0), buf.getReadPointer(1), len, fs);
    if (!reference.valid) { error = "The reference seems to be silent."; return false; }
    referenceName = file.getFileNameWithoutExtension();
    setValue(P_GENRE, (float) genreNames().size() - 1);
    assistantText = "Reference loaded: " + referenceName + " (" + juce::String(reference.lufs, 1) + " LUFS). Learn your mix, then Apply to match it.";
    sendChangeMessage();
    return true;
}

void MmaProcessor::clearReference()
{
    reference = LearnStats();
    referenceName.clear();
    sendChangeMessage();
}

juce::String MmaProcessor::statsToString(const LearnStats& s)
{
    if (!s.valid) return {};
    juce::StringArray a;
    a.add(juce::String(s.seconds)); a.add(juce::String(s.lufs)); a.add(juce::String(s.truePeakDb)); a.add(juce::String(s.lra)); a.add(juce::String(s.plr));
    for (float v : s.bandDb) a.add(juce::String(v));
    for (float v : s.width) a.add(juce::String(v));
    for (float v : s.bandRmsDb) a.add(juce::String(v));
    a.add(juce::String(s.centroidHz)); a.add(juce::String(s.onsetsPerSec)); a.add(juce::String(s.peakiness)); a.add(juce::String(s.lowMonoCorrelation));
    return a.joinIntoString(",");
}

LearnStats MmaProcessor::statsFromString(const juce::String& str)
{
    LearnStats s;
    juce::StringArray a;
    a.addTokens(str, ",", "");
    if (a.size() != 5 + kThirdOctBands + 4 + 4 + 4) return s;
    int i = 0;
    s.seconds = a[i++].getDoubleValue(); s.lufs = a[i++].getFloatValue(); s.truePeakDb = a[i++].getFloatValue(); s.lra = a[i++].getFloatValue(); s.plr = a[i++].getFloatValue();
    for (float& v : s.bandDb) v = a[i++].getFloatValue();
    for (float& v : s.width) v = a[i++].getFloatValue();
    for (float& v : s.bandRmsDb) v = a[i++].getFloatValue();
    s.centroidHz = a[i++].getFloatValue(); s.onsetsPerSec = a[i++].getFloatValue(); s.peakiness = a[i++].getFloatValue(); s.lowMonoCorrelation = a[i++].getFloatValue();
    s.valid = true;
    return s;
}

// ---------------------------------------------------------------------------------------------
// presets and state
void MmaProcessor::setValue(int index, float realValue)
{
    if (auto* p = param(index))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(realValue));
        p->endChangeGesture();
    }
}

const juce::String MmaProcessor::getProgramName(int index)
{
    const auto& p = factoryPresets();
    return index >= 0 && index < (int) p.size() ? juce::String(p[(size_t) index].name) : juce::String();
}

void MmaProcessor::applyValues(const std::vector<std::pair<int, float>>& values)
{
    const auto& defs = paramDefs();
    for (const auto& kv : values)
        if (kv.first >= 0 && kv.first < (int) params.size())
            if (auto* p = params[(size_t) kv.first])
            {
                const float v = juce::jlimit(defs[(size_t) kv.first].min, defs[(size_t) kv.first].max, kv.second);
                p->beginChangeGesture();
                p->setValueNotifyingHost(p->convertTo0to1(v));
                p->endChangeGesture();
            }
}

void MmaProcessor::applyFactoryPreset(int index)
{
    const auto& p = factoryPresets();
    if (index < 0 || index >= (int) p.size()) return;
    currentFactory = index;
    const auto v = presetValues(p[(size_t) index]);
    std::vector<std::pair<int, float>> kv;
    for (size_t i = 0; i < v.size(); ++i) kv.push_back({ (int) i, v[i] });
    applyValues(kv);
    presetName = p[(size_t) index].name;
    sendChangeMessage();
}

juce::File MmaProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("OlAudio").getChildFile("Mix and Master Assistant").getChildFile("Presets");
}

juce::Array<juce::File> MmaProcessor::userPresetFiles() const
{
    auto files = userPresetDirectory().findChildFiles(juce::File::findFiles, false, "*.mmapreset");
    files.sort();
    return files;
}

bool MmaProcessor::saveUserPreset(const juce::File& file)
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

bool MmaProcessor::loadUserPreset(const juce::File& file)
{
    auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return false;
    auto tree = juce::ValueTree::fromXml(*xml);
    std::vector<std::pair<int, float>> kv;
    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        auto c = tree.getChild(i);
        const int idx = paramIndex(c.getProperty("id").toString().toStdString());
        if (idx >= 0 && c.hasProperty("value")) kv.push_back({ idx, (float) c.getProperty("value") });
    }
    applyValues(kv);
    presetName = file.getFileNameWithoutExtension();
    sendChangeMessage();
    return true;
}

void MmaProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("presetName", presetName, nullptr);
    state.setProperty("factoryIndex", currentFactory, nullptr);   // so < / > continue from the loaded preset after reopening the set
    state.setProperty("assistantText", assistantText, nullptr);
    state.setProperty("referenceName", referenceName, nullptr);
    state.setProperty("reference", statsToString(reference), nullptr);
    state.setProperty("learned", statsToString(learned), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void MmaProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml(*xml);
            presetName = tree.getProperty("presetName", "Init").toString();
            currentFactory = juce::jlimit(0, juce::jmax(0, (int) factoryPresets().size() - 1), (int) tree.getProperty("factoryIndex", 0));
            assistantText = tree.getProperty("assistantText", "").toString();
            referenceName = tree.getProperty("referenceName", "").toString();
            reference = statsFromString(tree.getProperty("reference", "").toString());
            learned = statsFromString(tree.getProperty("learned", "").toString());
            apvts.replaceState(tree);
            // replaceState skips parameters whose stored value already matches their rounded value, so push every value
            std::vector<std::pair<int, float>> kv;
            for (int i = 0; i < tree.getNumChildren(); ++i)
            {
                auto c = tree.getChild(i);
                const int idx = paramIndex(c.getProperty("id").toString().toStdString());
                if (idx >= 0 && c.hasProperty("value")) kv.push_back({ idx, (float) c.getProperty("value") });
            }
            const auto& defs = paramDefs();
            for (const auto& p : kv)
                if (auto* prm = params[(size_t) p.first])
                    prm->setValueNotifyingHost(prm->convertTo0to1(juce::jlimit(defs[(size_t) p.first].min, defs[(size_t) p.first].max, p.second)));
            sendChangeMessage();
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MmaProcessor(); }

juce::AudioProcessorEditor* MmaProcessor::createEditor() { return new MmaEditor(*this); }
