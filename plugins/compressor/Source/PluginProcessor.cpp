#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace cmp;

CompressorProcessor::CompressorProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                      .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undoManager, "COMPRESSOR", createParameterLayout()),
      presets (apvts)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { return (int) presets.factory().size(); };
    programs.name  = [this] (int i) { return presets.factory()[(size_t) i].name; };
    programs.load  = [this] (int i) { presets.apply (presets.factory()[(size_t) i]); };
    programs.currentIndex = [this]
    {
        const auto& f = presets.factory();
        for (size_t i = 0; i < f.size(); ++i)
            if (f[i].name == presets.currentName) return (int) i;
        return -1;
    };
    for (int i = 0; i < kNumParams; ++i) raw[(size_t) i] = apvts.getRawParameterValue (kParamDefs[i].id);
    for (auto& a : mInPk) a = 0.f;
    for (auto& a : mOutPk) a = 0.f;
    mGr = mTs = mClip = mSc = 0.f;
    for (auto& a : mBandGr) a = 0.f;
    for (auto& a : mBandLvl) a = -120.f;
    for (auto& a : mOttGr) a = 0.f;
}

bool CompressorProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& out = l.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    if (l.getMainInputChannelSet() != out) return false;
    const auto& sc = l.getChannelSet (true, 1);
    return sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo();
}

void CompressorProcessor::prepareToPlay (double sr, int block)
{
    sampleRateHz = sr;
    engine.prepare (sr);
    monoR.assign ((size_t) std::max (block, 1) + 16, 0.f);
    scR.assign ((size_t) std::max (block, 1) + 16, 0.f);
    for (int i = 0; i < kNumParams; ++i) values[i] = raw[(size_t) i]->load();
    engine.setParams (values);
    wantedLatency = engine.latencySamples();
    setLatencySamples (wantedLatency.load());
}

void CompressorProcessor::maxStore (std::atomic<float>& a, float v) noexcept
{
    float cur = a.load (std::memory_order_relaxed);
    while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
}
void CompressorProcessor::absMaxStore (std::atomic<float>& a, float v) noexcept
{
    float cur = a.load (std::memory_order_relaxed);
    while (std::fabs (v) > std::fabs (cur) && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
}

void CompressorProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    auto main = getBusBuffer (buffer, true, 0);
    const int nCh = main.getNumChannels();
    if (nCh < 1 || n == 0) return;

    for (int i = 0; i < kNumParams; ++i) values[i] = raw[(size_t) i]->load();
    engine.setParams (values);

    if ((int) monoR.size() < n) { monoR.assign ((size_t) n, 0.f); scR.assign ((size_t) n, 0.f); }
    float* l = main.getWritePointer (0);
    float* r = nCh > 1 ? main.getWritePointer (1) : monoR.data();
    if (nCh == 1) std::memcpy (r, l, sizeof (float) * (size_t) n);

    const float* scL = nullptr; const float* scRp = nullptr;
    auto* scBus = getBus (true, 1);
    const bool scOn = scBus != nullptr && scBus->isEnabled() && scBus->getNumberOfChannels() > 0;
    scConnected = scOn;
    if (scOn)
    {
        auto sb = getBusBuffer (buffer, true, 1);
        scL = sb.getReadPointer (0);
        scRp = sb.getNumChannels() > 1 ? sb.getReadPointer (1) : scL;
    }

    engine.process (l, r, n, scL, scRp);
    if (nCh == 1) for (int i = 0; i < n; ++i) l[i] = 0.5f * (l[i] + r[i]);

    const int lat = engine.latencySamples();
    if (lat != wantedLatency.load()) { wantedLatency = lat; triggerAsyncUpdate(); }

    // meters
    const Meters m = engine.takeMeters();
    for (int c = 0; c < 2; ++c) { maxStore (mInPk[c], m.inPk[c]); maxStore (mOutPk[c], m.outPk[c]); }
    maxStore (mGr, m.compGr); absMaxStore (mTs, m.tsGain); maxStore (mClip, m.clipRed); maxStore (mSc, m.scPk);
    for (int b = 0; b < 8; ++b) { absMaxStore (mBandGr[b], m.bandGr[b]); maxStore (mBandLvl[b], m.bandLvl[b]); }
    for (int b = 0; b < 3; ++b) absMaxStore (mOttGr[b], m.ottGr[b]);

    int w = scopeW.load (std::memory_order_relaxed);
    for (int i = 0; i < n; ++i) { scope[(size_t) (w & 8191)] = 0.5f * (l[i] + r[i]); ++w; }
    scopeW.store (w, std::memory_order_release);
}

UiMeters CompressorProcessor::takeMeters()
{
    UiMeters u;
    for (int c = 0; c < 2; ++c) { u.inPk[c] = mInPk[c].exchange (0.f); u.outPk[c] = mOutPk[c].exchange (0.f); }
    u.compGr = mGr.exchange (0.f); u.tsGain = mTs.exchange (0.f); u.clipRed = mClip.exchange (0.f); u.scPk = mSc.exchange (0.f);
    for (int b = 0; b < 8; ++b) { u.bandGr[b] = mBandGr[b].exchange (0.f); u.bandLvl[b] = mBandLvl[b].exchange (-120.f); }
    for (int b = 0; b < 3; ++b) u.ottGr[b] = mOttGr[b].exchange (0.f);
    return u;
}

void CompressorProcessor::copyScope (float* dest, int n) const
{
    const int w = scopeW.load (std::memory_order_acquire);
    for (int i = 0; i < n; ++i) dest[i] = scope[(size_t) ((w - n + i) & 8191)];
}

void CompressorProcessor::handleAsyncUpdate() { setLatencySamples (wantedLatency.load()); }

juce::AudioProcessorEditor* CompressorProcessor::createEditor() { return new CompressorEditor (*this); }

void CompressorProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presets.currentName, nullptr);
    state.setProperty ("presetCategory", presets.currentCategory, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void CompressorProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = juce::ValueTree::fromXml (*xml);
            presets.currentName = vt.getProperty ("presetName", "Init").toString();
            presets.currentCategory = vt.getProperty ("presetCategory", "").toString();
            apvts.replaceState (vt);
        }
}

void CompressorProcessor::toggleAB()
{
    auto live = apvts.copyState();
    if (! otherSlot.isValid()) otherSlot = live.createCopy();
    auto next = otherSlot;
    otherSlot = live;
    apvts.replaceState (next);
    slotB = ! slotB;
}

void CompressorProcessor::copyToOtherSlot() { otherSlot = apvts.copyState(); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CompressorProcessor(); }
