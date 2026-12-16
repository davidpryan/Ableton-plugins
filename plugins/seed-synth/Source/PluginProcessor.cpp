#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace seed;

// ============================================================ MatchWorker

bool MatchWorker::loadTarget(const std::vector<float>& mono, double sampleRate)
{
    if (busy.load()) return false;
    if (!matcher.setTarget(mono.data(), (int) mono.size(), sampleRate, 2.0f)) return false;
    targetAudio = matcher.getTargetAudio();
    targetNote = matcher.getTargetNote();
    targetPitched = matcher.isTargetPitched();
    targetSeconds = matcher.getTargetSeconds();
    return true;
}

void MatchWorker::begin(const Genome& start, std::vector<Genome> extras, const MatchConfig& cfg)
{
    if (busy.load() || targetAudio.empty()) return;
    stopThread(2000);
    startGenome = start;
    extraGenomes = std::move(extras);
    config = cfg;
    progress = 0;
    bestPercent = 0;
    resultReady = false;
    busy = true;
    startThread(juce::Thread::Priority::low);
}

void MatchWorker::run()
{
    matcher.start(startGenome, extraGenomes, config);
    bestPercent = similarityPercent(matcher.bestDistance());
    while (!threadShouldExit() && matcher.step())
    {
        progress = matcher.getProgress();
        bestPercent = similarityPercent(matcher.bestDistance());
    }
    // stopping early still keeps the best patch found so far
    bestGenome = matcher.best();
    results = matcher.topDiverse(Garden::kBranches + 1);
    bestPercent = similarityPercent(matcher.bestDistance());
    progress = 1.0f;
    resultReady = true;
    busy = false;
}

// ============================================================ processor

SeedSynthProcessor::SeedSynthProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "SeedSynth", createLayout())
{
    for (int g = 0; g < NumGenes; ++g)
    {
        const juce::String id = juce::String("g_") + geneInfo(g).id;
        geneParams.push_back(apvts.getParameter(id));
        geneRaw.push_back(apvts.getRawParameterValue(id));
    }
    tonalParam = apvts.getRawParameterValue("tonal");
    volumeParam = apvts.getRawParameterValue("volume");
    velocityParam = apvts.getRawParameterValue("velocity");

    const auto& first = factoryPresets().front();
    garden.setSeed(first.genome);
    applyGenome(first.genome);
    startTimerHz(15);
}

SeedSynthProcessor::~SeedSynthProcessor()
{
    stopTimer();
    worker.cancel();
    worker.stopThread(4000);
}

juce::AudioProcessorValueTreeState::ParameterLayout SeedSynthProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (int g = 0; g < NumGenes; ++g)
    {
        const auto& gi = geneInfo(g);
        const int gene = g;
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { juce::String("g_") + gi.id, 1 }, gi.name, juce::NormalisableRange<float>(0.0f, 1.0f), gi.def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction(
                [gene](float v, int) { return juce::String(geneText(gene, v, true)); })));
    }
    layout.add(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "tonal", 1 }, "Tonal", true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { "volume", 1 }, "Volume",
                                                           juce::NormalisableRange<float>(-36.0f, 6.0f, 0.1f), -3.0f,
                                                           juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.add(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID { "velocity", 1 }, "Velocity",
                                                           juce::NormalisableRange<float>(0.0f, 1.0f), 0.6f));
    return layout;
}

bool SeedSynthProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void SeedSynthProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, juce::jmax(64, samplesPerBlock));
    monoScratch.assign((size_t) juce::jmax(64, samplesPerBlock), 0.0f);
    previewPlaying = -1;
    previewSamplesLeft = 0;
}

Genome SeedSynthProcessor::currentGenome() const
{
    Genome g {};
    for (int i = 0; i < NumGenes; ++i) g[(size_t) i] = geneRaw[(size_t) i]->load();
    return g;
}

void SeedSynthProcessor::setGene(int gene, float value01)
{
    auto* p = geneParams[(size_t) gene];
    p->beginChangeGesture();
    p->setValueNotifyingHost(clamp01(value01));
    p->endChangeGesture();
}

void SeedSynthProcessor::applyGenome(const Genome& g)
{
    for (int i = 0; i < NumGenes; ++i)
        if (std::fabs(geneRaw[(size_t) i]->load() - g[(size_t) i]) > 1.0e-6f) setGene(i, g[(size_t) i]);
}

void SeedSynthProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();
    keyboardState.processNextMidiBuffer(midi, 0, n, true);

    engine.setPatch(currentGenome(), isTonal());
    engine.setVolumeDb(volumeParam->load());
    engine.setVelocitySensitivity(velocityParam->load());

    // audition note requested by the UI
    const int req = previewRequest.exchange(-1);
    if (req >= 0)
    {
        if (previewPlaying >= 0) engine.noteOff(previewPlaying);
        engine.noteOn(req, 0.8f);
        previewPlaying = req;
        previewSamplesLeft = (int) (engine.getSampleRate() * 0.7);
    }

    float* L = buffer.getWritePointer(0);
    float* R = numCh > 1 ? buffer.getWritePointer(1) : nullptr;
    if (R == nullptr)
    {
        if ((int) monoScratch.size() < n) monoScratch.resize((size_t) n); // only if the host breaks its block size promise
        R = monoScratch.data();
    }

    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit(0, n, meta.samplePosition);
        if (t > pos) { engine.render(L + pos, R + pos, t - pos); pos = t; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) engine.noteOff(m.getNoteNumber());
        else if (m.isSustainPedalOn()) engine.setSustain(true);
        else if (m.isSustainPedalOff()) engine.setSustain(false);
        else if (m.isPitchWheel()) engine.setPitchBend((float) (m.getPitchWheelValue() - 8192) / 8192.0f * 2.0f);
        else if (m.isControllerOfType(1)) engine.setModWheel((float) m.getControllerValue() / 127.0f);
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff(m.isAllSoundOff());
    }
    if (pos < n) engine.render(L + pos, R + pos, n - pos);

    if (previewPlaying >= 0)
    {
        previewSamplesLeft -= n;
        if (previewSamplesLeft <= 0) { engine.noteOff(previewPlaying); previewPlaying = -1; }
    }

    if (numCh == 1)
        for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i]);
    for (int c = 2; c < numCh; ++c) buffer.clear(c, 0, n);

    float peak = 0;
    for (int i = 0; i < n; ++i) peak = juce::jmax(peak, std::fabs(L[i]));
    outputLevel.store(juce::jmax(peak, outputLevel.load() * 0.9f));
    activeVoices.store(engine.activeVoices());
    midi.clear();
}

// ---------------------------------------------------------------- garden actions

int SeedSynthProcessor::previewNote() const
{
    if (hasMatchTarget() && worker.targetPitched) return juce::jlimit(24, 96, (int) std::lround(worker.targetNote));
    return 60;
}

void SeedSynthProcessor::applySeedAndNotify()
{
    selected = -1;
    applyGenome(garden.getSeed());
    sendChangeMessage();
}

void SeedSynthProcessor::selectNode(int node, bool audition)
{
    selected = juce::jlimit(-1, Garden::kBranches - 1, node);
    applyGenome(genomeOf(selected));
    if (audition) previewNode();
    sendChangeMessage();
}

void SeedSynthProcessor::setBranchLength(int branch, float length)
{
    garden.setLength(branch, length);
    if (selected == branch) applyGenome(garden.child(branch));
    sendChangeMessage();
}

void SeedSynthProcessor::plantCurrent()
{
    garden.plant(currentGenome());
    applySeedAndNotify();
}

void SeedSynthProcessor::plantNode(int node)
{
    garden.plant(genomeOf(node));
    applySeedAndNotify();
}

void SeedSynthProcessor::crossbreed(int a, int b)
{
    garden.crossbreed(genomeOf(a), genomeOf(b));
    applySeedAndNotify();
}

void SeedSynthProcessor::newBranches()
{
    garden.regrow();
    if (selected >= 0) applyGenome(garden.child(selected));
    sendChangeMessage();
}

void SeedSynthProcessor::randomSeed()
{
    garden.randomSeed();
    presetName = "Wild Seed";
    applySeedAndNotify();
}

void SeedSynthProcessor::undo()
{
    garden.undo();
    applySeedAndNotify();
}

void SeedSynthProcessor::redo()
{
    garden.redo();
    applySeedAndNotify();
}

void SeedSynthProcessor::setLocked(Group g, bool locked)
{
    garden.setLocked(g, locked);
    if (selected >= 0) applyGenome(garden.child(selected));
    sendChangeMessage();
}

void SeedSynthProcessor::setMutation(float m)
{
    garden.setMutation(m);
    sendChangeMessage();
}

// ---------------------------------------------------------------- presets

const juce::String SeedSynthProcessor::getProgramName(int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow(index, (int) p.size()) ? juce::String(p[(size_t) index].name) : juce::String();
}

void SeedSynthProcessor::applyFactoryPreset(int index)
{
    const auto& p = factoryPresets();
    if (!juce::isPositiveAndBelow(index, (int) p.size())) return;
    currentFactory = index;
    presetName = p[(size_t) index].name;
    if (auto* t = apvts.getParameter("tonal")) t->setValueNotifyingHost(p[(size_t) index].tonal ? 1.0f : 0.0f);
    garden.plant(p[(size_t) index].genome);
    applySeedAndNotify();
}

juce::File SeedSynthProcessor::userPresetDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("OlAudio").getChildFile("Seed Synth").getChildFile("Presets");
}

juce::Array<juce::File> SeedSynthProcessor::userPresetFiles() const
{
    auto files = userPresetDirectory().findChildFiles(juce::File::findFiles, false, "*.seedpreset");
    files.sort();
    return files;
}

bool SeedSynthProcessor::saveUserPreset(const juce::File& file)
{
    juce::XmlElement xml("SeedSynthPreset");
    xml.setAttribute("name", file.getFileNameWithoutExtension());
    xml.setAttribute("tonal", isTonal() ? 1 : 0);
    const auto g = currentGenome();
    for (int i = 0; i < NumGenes; ++i) xml.setAttribute(geneInfo(i).id, (double) g[(size_t) i]);
    file.getParentDirectory().createDirectory();
    if (!xml.writeTo(file)) return false;
    presetName = file.getFileNameWithoutExtension();
    sendChangeMessage();
    return true;
}

bool SeedSynthProcessor::loadUserPreset(const juce::File& file)
{
    auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName("SeedSynthPreset")) return false;
    Genome g = defaultGenome();
    for (int i = 0; i < NumGenes; ++i)
        g[(size_t) i] = clamp01((float) xml->getDoubleAttribute(geneInfo(i).id, geneInfo(i).def));
    if (auto* t = apvts.getParameter("tonal")) t->setValueNotifyingHost(xml->getIntAttribute("tonal", 1) ? 1.0f : 0.0f);
    presetName = xml->getStringAttribute("name", file.getFileNameWithoutExtension());
    garden.plant(g);
    applySeedAndNotify();
    return true;
}

// ---------------------------------------------------------------- sound matching

bool SeedSynthProcessor::loadMatchTarget(const juce::File& file, juce::String& error)
{
    if (isMatching()) { error = "Wait for the current match to finish."; return false; }
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
    if (reader == nullptr) { error = "Can't read that file. Use WAV, AIFF, FLAC or OGG."; return false; }
    const int len = (int) juce::jmin<juce::int64>(reader->lengthInSamples, (juce::int64) (reader->sampleRate * 10.0));
    if (len < 256) { error = "That sound is too short."; return false; }
    juce::AudioBuffer<float> buf((int) juce::jmax(1u, reader->numChannels), len);
    reader->read(&buf, 0, len, 0, true, true);
    std::vector<float> mono((size_t) len, 0.0f);
    for (int c = 0; c < buf.getNumChannels(); ++c)
    {
        const float* d = buf.getReadPointer(c);
        for (int i = 0; i < len; ++i) mono[(size_t) i] += d[i] / (float) buf.getNumChannels();
    }
    if (!worker.loadTarget(mono, reader->sampleRate)) { error = "That sound is silent or too short."; return false; }
    matchFile = file;
    matchFileName = file.getFileNameWithoutExtension();
    lastMatchPercent = -1;
    sendChangeMessage();
    return true;
}

juce::String SeedSynthProcessor::getMatchTargetInfo() const
{
    if (!hasMatchTarget()) return {};
    juce::String s = matchFileName + juce::String(juce::CharPointer_UTF8("  \xc2\xb7  ")) + juce::String(worker.targetSeconds, 1) + " s" + juce::String(juce::CharPointer_UTF8("  \xc2\xb7  "));
    if (worker.targetPitched)
        s += juce::MidiMessage::getMidiNoteName((int) std::lround(worker.targetNote), true, true, 3);
    else
        s += "no clear pitch";
    return s;
}

void SeedSynthProcessor::startMatch()
{
    if (isMatching() || !hasMatchTarget()) return;
    std::vector<Genome> extras;
    for (const auto& p : factoryPresets())
        if (p.tonal == isTonal()) extras.push_back(p.genome);
    MatchConfig cfg;
    cfg.population = 32;
    cfg.generations = 40;
    cfg.tonal = isTonal();
    cfg.lockMask = garden.getLockMask();
    cfg.randomSeed = (uint64_t) juce::Random::getSystemRandom().nextInt64() | 1u;
    worker.begin(currentGenome(), std::move(extras), cfg);
    sendChangeMessage();
}

void SeedSynthProcessor::timerCallback()
{
    if (worker.resultReady.exchange(false))
    {
        // the best match becomes the new seed; the runners-up become its branches
        garden.plant(worker.bestGenome);
        const auto& r = worker.results;
        for (int i = 0; i < Garden::kBranches; ++i)
            if ((size_t) i + 1 < r.size()) garden.setBranchTarget(i, r[(size_t) i + 1], 0.8f);
        lastMatchPercent = worker.bestPercent.load();
        presetName = "Matched: " + matchFileName;
        applySeedAndNotify();
    }
}

// ---------------------------------------------------------------- state

void SeedSynthProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    juce::ValueTree extra("SeedSynthExtra");
    extra.setProperty("garden", juce::String(garden.serialize()), nullptr);
    extra.setProperty("selected", selected, nullptr);
    extra.setProperty("preset", presetName, nullptr);
    extra.setProperty("audition", auditionOnClick, nullptr);
    extra.setProperty("matchFile", matchFile.getFullPathName(), nullptr);
    state.removeChild(state.getChildWithName("SeedSynthExtra"), nullptr);
    state.appendChild(extra, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void SeedSynthProcessor::setStateInformation(const void* data, int size)
{
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName(apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml(*xml);
    auto extra = state.getChildWithName("SeedSynthExtra");
    state.removeChild(extra, nullptr);
    apvts.replaceState(state);
    // A bool parameter keeps whatever raw value the host last set (e.g. 0.7). If the saved
    // state snaps to the same on/off value, replaceState skips it, so set it explicitly.
    if (auto* t = apvts.getParameter("tonal"))
        t->setValueNotifyingHost(t->convertTo0to1((float) *apvts.getRawParameterValue("tonal")) > 0.5f ? 1.0f : 0.0f);
    if (extra.isValid())
    {
        garden.deserialize(extra.getProperty("garden").toString().toStdString());
        selected = juce::jlimit(-1, Garden::kBranches - 1, (int) extra.getProperty("selected", -1));
        presetName = extra.getProperty("preset", presetName).toString();
        auditionOnClick = (bool) extra.getProperty("audition", true);
        const juce::File f(extra.getProperty("matchFile").toString());
        if (f.getFullPathName().isNotEmpty() && f.existsAsFile())
        {
            juce::String err;
            loadMatchTarget(f, err);
        }
    }
    sendChangeMessage();
}

juce::AudioProcessorEditor* SeedSynthProcessor::createEditor() { return new SeedSynthEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SeedSynthProcessor(); }
