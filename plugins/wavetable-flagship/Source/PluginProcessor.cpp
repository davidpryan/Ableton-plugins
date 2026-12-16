#include "PluginProcessor.h"
#if ! TESSERA_HEADLESS
 #include "PluginEditor.h"
#endif

namespace tessera
{

static const juce::StringArray kDefaultTables { "Analog Saw", "Basic Shapes", "Harmonic Sweep" };

TesseraProcessor::TesseraProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "PARAMS", createParameterLayout()),
      engine (cache, modMatrix, lfoShapes, wavetableSlots, sampleSlots, fxRack),
      presetManager (*this)
{
    cache.attach (apvts);
    for (int i = 0; i < kNumMacros; ++i) macroNames[(size_t) i] = "Macro " + juce::String (i + 1);
    setStateTree (createInitState());
    presetManager.setCurrentNameFromState (createInitState());
    startTimerHz (2);
}

TesseraProcessor::~TesseraProcessor()
{
    stopTimer();
}

bool TesseraProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TesseraProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    const int latency = fxRack.getLatencySamples();
    if (latency != lastLatency) { setLatencySamples (latency); lastLatency = latency; }
}

double TesseraProcessor::getTailLengthSeconds() const
{
    return 20.0 + fxRack.getTailSeconds();   // longest envelope release plus effect tails
}

void TesseraProcessor::updateHostInfo (HostInfo& info)
{
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) info.bpm = juce::jlimit (20.0, 999.0, *bpm);
            info.isPlaying = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) info.ppqPosition = *ppq;
        }
}

void TesseraProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    keyboardState.processNextMidiBuffer (midi, 0, buffer.getNumSamples(), true);
    {
        const auto scope = uiMidiFifo.read (uiMidiFifo.getNumReady());
        auto push = [&] (int start, int size)
        {
            for (int i = start; i < start + size; ++i)
            {
                const auto w = uiMidiData[(size_t) i];
                midi.addEvent (juce::MidiMessage ((int) ((w >> 16) & 0xff), (int) ((w >> 8) & 0xff), (int) (w & 0xff)), 0);
            }
        };
        push (scope.startIndex1, scope.blockSize1);
        push (scope.startIndex2, scope.blockSize2);
    }

    HostInfo info;
    updateHostInfo (info);
    if (! info.isPlaying)
    {
        // keep a free-running musical clock for synced LFOs / arp when the transport is stopped
        info.ppqPosition = lastPpq;
    }
    engine.process (buffer, midi, info);
    lastPpq = info.ppqPosition + buffer.getNumSamples() / getSampleRate() * info.bpm / 60.0;
    midi.clear();
}

void TesseraProcessor::addUiMidiMessage (const juce::MidiMessage& m)
{
    if (m.getRawDataSize() < 2 || m.getRawDataSize() > 3) return;
    const auto* d = m.getRawData();
    const juce::uint32 w = ((juce::uint32) d[0] << 16) | ((juce::uint32) d[1] << 8) | (juce::uint32) (m.getRawDataSize() > 2 ? d[2] : 0);
    const auto scope = uiMidiFifo.write (1);
    if (scope.blockSize1 > 0) uiMidiData[(size_t) scope.startIndex1] = w;
    else if (scope.blockSize2 > 0) uiMidiData[(size_t) scope.startIndex2] = w;
}

juce::AudioProcessorEditor* TesseraProcessor::createEditor()
{
#if TESSERA_HEADLESS
    return nullptr;
#else
    return new TesseraEditor (*this);
#endif
}

//==============================================================================
int TesseraProcessor::getNumPrograms()    { return juce::jmax (1, (int) getFactoryPresets().size()); }
int TesseraProcessor::getCurrentProgram() { return juce::jmax (0, presetManager.getCurrentIndex()); }
void TesseraProcessor::setCurrentProgram (int index)
{
    const auto& list = presetManager.getPresets();
    for (int i = 0; i < (int) list.size(); ++i)
        if (list[(size_t) i].isFactory && list[(size_t) i].factoryIndex == index) { presetManager.loadByIndex (i); return; }
}
const juce::String TesseraProcessor::getProgramName (int index)
{
    const auto& f = getFactoryPresets();
    return index >= 0 && index < (int) f.size() ? juce::String (f[(size_t) index].name) : juce::String ("Init");
}

//==============================================================================
void TesseraProcessor::setParameterPlain (PID p, float v)
{
    if (auto* param = cache.parameter (p))
        param->setValueNotifyingHost (param->convertTo0to1 (v));
}

void TesseraProcessor::setWavetable (int osc, std::unique_ptr<WavetableData> table)
{
    if (table != nullptr) getWavetableSlot (osc).set (std::move (table));
}

void TesseraProcessor::loadFactoryWavetable (int osc, int factoryIndex)
{
    setWavetable (osc, FactoryTables::create (factoryIndex));
}

void TesseraProcessor::loadFactoryWavetable (int osc, const juce::String& name)
{
    auto t = FactoryTables::createByName (name);
    if (t == nullptr) t = FactoryTables::createByName (kDefaultTables[osc]);
    setWavetable (osc, std::move (t));
}

bool TesseraProcessor::loadWavetableFile (int osc, const juce::File& file, int cycleLength)
{
    auto t = WavetableData::fromAudioFile (file, cycleLength);
    if (t == nullptr) return false;
    setWavetable (osc, std::move (t));
    return true;
}

bool TesseraProcessor::setWavetableFromFormula (int osc, const juce::String& formula, int numFrames, juce::String& error)
{
    auto t = FactoryTables::fromFormula (formula, numFrames, error);
    if (t == nullptr) return false;
    setWavetable (osc, std::move (t));
    return true;
}

bool TesseraProcessor::loadSampleFile (int osc, const juce::File& file)
{
    auto s = SampleData::fromFile (file);
    if (s == nullptr) return false;
    getSampleSlot (osc).set (std::move (s));
    return true;
}

void TesseraProcessor::loadBuiltInSample (int osc)
{
    getSampleSlot (osc).set (SampleData::createBuiltIn());
}

void TesseraProcessor::timerCallback()
{
    for (auto& s : wavetableSlots) s.collectGarbage();
    for (auto& s : sampleSlots) s.collectGarbage();
    const int latency = fxRack.getLatencySamples();
    if (latency != lastLatency && lastLatency >= 0) { setLatencySamples (latency); lastLatency = latency; }
}

//==============================================================================
juce::ValueTree TesseraProcessor::createInitState()
{
    return PresetBuilder().build ("Init", "Init", "Tessera");
}

juce::ValueTree TesseraProcessor::getStateTree() const
{
    juce::ValueTree root ("TesseraState");
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("pluginVersion", JucePlugin_VersionString, nullptr);
    root.setProperty ("presetName", presetManager.getCurrentName(), nullptr);
    root.setProperty ("category", presetManager.getCurrentCategory(), nullptr);
    root.setProperty ("author", presetManager.getCurrentAuthor(), nullptr);
    root.setProperty ("description", presetManager.getCurrentDescription(), nullptr);
    if (editorWidth > 0) { root.setProperty ("editorW", editorWidth, nullptr); root.setProperty ("editorH", editorHeight, nullptr); }

    juce::ValueTree p ("PARAMS");
    for (const auto& s : paramSpecs())
    {
        juce::ValueTree c ("PARAM");
        c.setProperty ("id", s.id, nullptr);
        c.setProperty ("value", cache.get (s.pid), nullptr);
        p.appendChild (c, nullptr);
    }
    root.appendChild (p, nullptr);
    root.appendChild (modMatrix.toValueTree(), nullptr);
    root.appendChild (lfoShapes.toValueTree(), nullptr);
    root.appendChild (fxRack.toValueTree(), nullptr);

    juce::ValueTree tables ("Wavetables");
    for (int o = 0; o < kNumOscs; ++o)
    {
        juce::ValueTree t ("Wavetable");
        t.setProperty ("osc", o, nullptr);
        if (auto* wt = wavetableSlots[(size_t) o].get())
        {
            t.setProperty ("name", wt->getName(), nullptr);
            if (wt->factoryId.isNotEmpty()) t.setProperty ("factory", wt->factoryId, nullptr);
            else t.setProperty ("data", wt->toBase64(), nullptr);
        }
        tables.appendChild (t, nullptr);
    }
    root.appendChild (tables, nullptr);

    juce::ValueTree samples ("Samples");
    for (int o = 0; o < kNumOscs; ++o)
    {
        juce::ValueTree t ("Sample");
        t.setProperty ("osc", o, nullptr);
        if (auto* s = sampleSlots[(size_t) o].get())
        {
            t.setProperty ("name", s->name, nullptr);
            t.setProperty ("path", s->filePath, nullptr);
        }
        samples.appendChild (t, nullptr);
    }
    root.appendChild (samples, nullptr);

    juce::ValueTree macros ("Macros");
    for (int i = 0; i < kNumMacros; ++i) macros.setProperty ("m" + juce::String (i + 1), macroNames[(size_t) i], nullptr);
    root.appendChild (macros, nullptr);
    return root;
}

void TesseraProcessor::setStateTree (const juce::ValueTree& state)
{
    if (! state.hasType ("TesseraState")) return;

    const auto p = state.getChildWithName ("PARAMS");
    for (const auto& s : paramSpecs())
    {
        float v = s.defaultValue;
        const auto c = p.getChildWithProperty ("id", juce::String (s.id));
        if (c.isValid()) v = (float) c.getProperty ("value", s.defaultValue);
        setParameterPlain (s.pid, v);
    }

    modMatrix.fromValueTree (state.getChildWithName ("ModMatrix"));
    lfoShapes.fromValueTree (state.getChildWithName ("LfoShapes"));
    const auto fx = state.getChildWithName ("FxRack");
    if (fx.isValid()) fxRack.fromValueTree (fx); else fxRack.setOrder (FxRack::defaultOrder());

    const auto tables = state.getChildWithName ("Wavetables");
    for (int o = 0; o < kNumOscs; ++o)
    {
        const auto t = tables.getChildWithProperty ("osc", o);
        std::unique_ptr<WavetableData> wt;
        if (t.isValid())
        {
            if (t.hasProperty ("factory")) wt = FactoryTables::createByName (t["factory"].toString());
            else if (t.hasProperty ("data")) wt = WavetableData::fromBase64 (t["name"].toString(), t["data"].toString());
        }
        if (wt == nullptr) wt = FactoryTables::createByName (kDefaultTables[o]);
        // avoid rebuilding an identical factory table
        auto* current = wavetableSlots[(size_t) o].get();
        if (current != nullptr && wt != nullptr && wt->factoryId.isNotEmpty() && current->factoryId == wt->factoryId) continue;
        setWavetable (o, std::move (wt));
    }

    const auto samples = state.getChildWithName ("Samples");
    for (int o = 0; o < kNumOscs; ++o)
    {
        const auto t = samples.getChildWithProperty ("osc", o);
        const juce::String path = t.isValid() ? t["path"].toString() : juce::String();
        auto* current = sampleSlots[(size_t) o].get();
        if (path.isNotEmpty() && juce::File (path).existsAsFile())
        {
            if (current == nullptr || current->filePath != path) loadSampleFile (o, juce::File (path));
        }
        else if (current == nullptr || current->filePath.isNotEmpty())
            loadBuiltInSample (o);
    }

    const auto macros = state.getChildWithName ("Macros");
    for (int i = 0; i < kNumMacros; ++i)
        macroNames[(size_t) i] = macros.getProperty ("m" + juce::String (i + 1), "Macro " + juce::String (i + 1)).toString();
    ++macroNamesVersion;

    if (state.hasProperty ("editorW")) { editorWidth = state["editorW"]; editorHeight = state["editorH"]; }
    presetManager.setCurrentNameFromState (state);
}

void TesseraProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = getStateTree().createXml())
        copyXmlToBinary (*xml, destData);
}

void TesseraProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        setStateTree (juce::ValueTree::fromXml (*xml));
}

} // namespace tessera

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new tessera::TesseraProcessor();
}
