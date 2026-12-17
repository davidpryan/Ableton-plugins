#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout XRayProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    // Order matters: the first 8 appear first in Live's Configure mode and on Push.
    l.add (std::make_unique<APC> (id ("source"), "Before Source", juce::StringArray { "Sidechain", "Snapshot" }, 0));
    l.add (std::make_unique<APC> (id ("monitor"), "Monitor", juce::StringArray { "After", "Before" }, 0));
    l.add (std::make_unique<APB> (id ("match"), "Level Match", false));
    l.add (std::make_unique<APF> (id ("trim"), "Trim", NR (-12.f, 12.f, 0.1f), 0.f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
    l.add (std::make_unique<APB> (id ("freeze"), "Freeze", false));
    l.add (std::make_unique<APB> (id ("hostsync"), "Host Tempo", true));
    l.add (std::make_unique<APF> (id ("bpm"), "Tempo", NR (40.f, 300.f, 0.1f), 120.f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " BPM"; })));
    l.add (std::make_unique<APB> (id ("bypass"), "Bypass", false));
    return l;
}

XRayProcessor::XRayProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withInput ("Before (Sidechain)", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto& s : ui.side)
    {
        for (auto& v : s.band) v = xr::kFloor;
        for (auto& v : s.gonio) v = 0.f;
    }
    auto raw = [this] (const char* i) { return apvts.getRawParameterValue (i); };
    pBypass = raw ("bypass"); pSource = raw ("source"); pMonitor = raw ("monitor"); pMatch = raw ("match");
    pTrim = raw ("trim"); pFreeze = raw ("freeze"); pHostSync = raw ("hostsync"); pBpm = raw ("bpm");
}

bool XRayProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono()) return false;
    if (o != l.getMainInputChannelSet()) return false;
    if (l.inputBuses.size() > 1)
    {
        auto sc = l.getChannelSet (true, 1);
        if (! (sc.isDisabled() || sc == juce::AudioChannelSet::stereo() || sc == juce::AudioChannelSet::mono())) return false;
    }
    return true;
}

void XRayProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    before.prepare (rate); after.prepare (rate);
    frozen = xr::Stats();
    ui.captured = 0; gainNow = 1.f;
}

double XRayProcessor::currentBpm() const
{
    const float host = ui.hostBpm.load();
    if (pHostSync->load() > 0.5f && host > 1.f) return host;
    return pBpm->load();
}

void XRayProcessor::publish (const xr::Stats& s, UiData::SideUi& u) const
{
    for (int i = 0; i < xr::kBands; ++i) u.band[(size_t) i] = s.band[i];
    for (int i = 0; i < xr::kGonio * 2; ++i) u.gonio[(size_t) i] = s.gonio[i];
    u.corr = s.corr; u.width = s.width; u.balance = s.balance; u.punch = s.punch; u.crest = s.crest; u.peak = s.peak; u.rms = s.rms;
    u.valid = s.valid ? 1 : 0;
}

void XRayProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    auto mainBuf = getBusBuffer (buf, true, 0);
    const int ch = mainBuf.getNumChannels();
    if (ch == 0 || n == 0) return;

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) ui.hostBpm = (float) *bpm;

    const bool bypassed = pBypass->load() > 0.5f;
    const bool snapshotMode = (int) pSource->load() == 1;
    const bool monitorBefore = (int) pMonitor->load() == 1;
    const bool match = pMatch->load() > 0.5f;

    const bool scOn = getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled() && getBus (true, 1)->getNumberOfChannels() > 0;
    const float* bl = nullptr; const float* br = nullptr;
    if (scOn) { auto sc = getBusBuffer (buf, true, 1); bl = sc.getReadPointer (0); br = sc.getNumChannels() > 1 ? sc.getReadPointer (1) : bl; }
    ui.sidechainOn = scOn ? 1 : 0;
    const bool liveBefore = scOn && ! snapshotMode;

    float* L = mainBuf.getWritePointer (0);
    float* R = ch > 1 ? mainBuf.getWritePointer (1) : L;
    const float* outBefore = (liveBefore && monitorBefore) ? bl : nullptr;
    const float* outBeforeR = outBefore ? br : nullptr;

    const float trim = std::pow (10.f, pTrim->load() / 20.f);
    const float smoothK = 1.f - (float) std::exp (-1.0 / (0.8 * sr));
    const float target = std::pow (10.f, matchTargetDb / 20.f);

    for (int i = 0; i < n; ++i)
    {
        const float l = L[i], r = R[i];
        after.push (l, r);
        if (liveBefore) before.push (bl[i], br[i]);
        gainNow += (target - gainNow) * smoothK;
        if (! bypassed)
        {
            const float ol = outBefore ? outBefore[i] : l, orr = outBeforeR ? outBeforeR[i] : r;
            const float g = trim * (match ? gainNow : 1.f);
            L[i] = ol * g; R[i] = orr * g;
        }
    }

    const xr::Stats afterStats = after.stats();
    if (captureReq.exchange (false)) { frozen = afterStats; ui.captured = 1; }
    const xr::Stats beforeStats = liveBefore ? before.stats() : frozen;

    // Level Match: bring whichever side is being monitored up or down to the other side's loudness.
    if (match && afterStats.valid && beforeStats.valid)
        matchTargetDb = juce::jlimit (-12.f, 12.f, monitorBefore && liveBefore ? afterStats.rms - beforeStats.rms : beforeStats.rms - afterStats.rms);
    else if (! match) matchTargetDb = 0.f;
    ui.matchDb = match ? 20.f * std::log10 (std::max (gainNow, 1e-4f)) : 0.f;

    if (pFreeze->load() < 0.5f)
    {
        publish (afterStats, ui.side[1]);
        publish (beforeStats, ui.side[0]);
    }
}

void XRayProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void XRayProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* XRayProcessor::createEditor() { return new XRayEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new XRayProcessor(); }
