#include "PluginProcessor.h"
#include "PluginEditor.h"

RetroBoxAudioProcessor::RetroBoxAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, &undo, "RetroBox", rb::createLayout()),
      presets(apvts)
{
    // Bind every engine field to its parameter by id (ids == field names, enforced here).
#define X(n) { auto* a = apvts.getRawParameterValue(#n); jassert(a != nullptr); if (a != nullptr) paramMap.push_back({ a, &ep.n }); }
    RB_PARAM_LIST(X)
#undef X
    jassert(paramMap.size() == rb::paramDefs().size());
    presets.initialise();
}

bool RetroBoxAudioProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    if (l.getMainInputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto sc = l.getChannelSet(true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::stereo() || sc == juce::AudioChannelSet::mono();
}

void RetroBoxAudioProcessor::prepareToPlay(double sr, int maxBlock)
{
    engine[0].prepare(sr);
    setLatencySamples(engine[0].getLatency());
    scL.assign((size_t) maxBlock, 0.f); scR.assign((size_t) maxBlock, 0.f);
}

void RetroBoxAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    for (auto& m : paramMap) *m.second = m.first->load();

    auto main = getBusBuffer(buffer, true, 0);
    const int n = main.getNumSamples();
    if (main.getNumChannels() < 2) return;

    const float* kL = nullptr; const float* kR = nullptr;
    if (getBusCount(true) > 1 && getBus(true, 1)->isEnabled())
    {
        auto sc = getBusBuffer(buffer, true, 1);
        if (sc.getNumChannels() > 0 && (int) scL.size() >= n)
        {
            std::copy(sc.getReadPointer(0), sc.getReadPointer(0) + n, scL.begin());
            std::copy(sc.getReadPointer(sc.getNumChannels() > 1 ? 1 : 0), sc.getReadPointer(sc.getNumChannels() > 1 ? 1 : 0) + n, scR.begin());
            kL = scL.data(); kR = scR.data();
        }
    }
    engine[0].clearPeaks();
    engine[0].process(main.getWritePointer(0), main.getWritePointer(1), kL, kR, n, ep);

    auto decay = [n](std::atomic<float>& a, float v, double sr) { const float d = std::pow(0.1f, (float) n / (float) (0.6 * sr)); a.store(std::max(v, a.load() * d)); };
    const double sr = getSampleRate() > 0 ? getSampleRate() : 48000.0;
    decay(meterIn, engine[0].getPeakIn(), sr); decay(meterOut, engine[0].getPeakOut(), sr);
    noiseActivity.store(engine[0].getNoiseActivity()); wobblePhase.store(engine[0].getWobbleValue());
}

juce::AudioProcessorEditor* RetroBoxAudioProcessor::createEditor() { return new RetroBoxEditor(*this); }

void RetroBoxAudioProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty("rbPreset", presets.getCurrentName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, dest);
}

void RetroBoxAudioProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType())) apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RetroBoxAudioProcessor(); }
