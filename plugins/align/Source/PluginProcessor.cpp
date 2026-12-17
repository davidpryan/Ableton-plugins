#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

namespace
{
juce::AudioParameterFloatAttributes unit (const char* suffix, int decimals)
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([suffix, decimals] (float v, int) { return (decimals == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals)) + suffix; });
}
}

juce::AudioProcessorValueTreeState::ParameterLayout AlignProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    NR freq (20.f, 5000.f); freq.setSkewForCentre (300.f);
    // Order matters: the first 8 appear first in Live's Configure mode and on Push.
    l.add (std::make_unique<APC> (id ("mode"), "Mode", juce::StringArray { "Phase (multi-mic)", "Timing (doubles)" }, 0));
    l.add (std::make_unique<APF> (id ("shift"), "Shift", NR (-25.f, 25.f), 0.f, unit (" ms", 3)));
    l.add (std::make_unique<APB> (id ("polarity"), "Polarity Invert", false));
    l.add (std::make_unique<APF> (id ("strength"), "Strength", NR (0.f, 100.f, 1.f), 100.f, unit (" %", 0)));
    l.add (std::make_unique<APF> (id ("maxshift"), "Max Shift", NR (10.f, 100.f, 1.f), 50.f, unit (" ms", 0)));
    l.add (std::make_unique<APF> (id ("response"), "Response", NR (5.f, 200.f, 1.f, 0.5f), 30.f, unit (" ms", 0)));
    l.add (std::make_unique<APF> (id ("trim"), "Tail Trim", NR (0.f, 40.f, 0.5f), 0.f, unit (" dB", 1)));
    l.add (std::make_unique<APC> (id ("listen"), "Listen", juce::StringArray { "Aligned", "Sum with Reference", "Reference" }, 0));
    l.add (std::make_unique<APB> (id ("apon"), "Allpass", false));
    l.add (std::make_unique<APF> (id ("apfreq"), "Allpass Freq", freq, 200.f, unit (" Hz", 0)));
    l.add (std::make_unique<APF> (id ("apq"), "Allpass Q", NR (0.3f, 4.f, 0.01f, 0.5f), 0.7f, unit ("", 2)));
    l.add (std::make_unique<APB> (id ("bypass"), "Bypass", false));
    return l;
}

AlignProcessor::AlignProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withInput ("Reference (Sidechain)", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto raw = [this] (const char* i) { return apvts.getRawParameterValue (i); };
    pMode = raw ("mode"); pShift = raw ("shift"); pPolarity = raw ("polarity"); pStrength = raw ("strength");
    pMaxShift = raw ("maxshift"); pResponse = raw ("response"); pTrim = raw ("trim"); pListen = raw ("listen");
    pApOn = raw ("apon"); pApFreq = raw ("apfreq"); pApQ = raw ("apq"); pBypass = raw ("bypass");
    for (int i = 0; i < UiData::kHist; ++i)
    {
        ui.histRaw[(size_t) i] = 0.f; ui.histApplied[(size_t) i] = 0.f;
        ui.histLead[(size_t) i] = -90.f; ui.histIn[(size_t) i] = -90.f; ui.histOut[(size_t) i] = -90.f;
    }
    timing.prepare (sr);
    look = latencyFor (0);
    latencyWanted = look + al::kPad;
    setLatencySamples (look + al::kPad);
    worker.startThread();
}

AlignProcessor::~AlignProcessor()
{
    cancelPendingUpdate();
    worker.stopThread (4000);
}

bool AlignProcessor::isBusesLayoutSupported (const BusesLayout& l) const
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

int AlignProcessor::latencyFor (int mode) const
{
    return mode == 0 ? (int) std::lround (al::kPhaseLookSec * sr) : timing.latency();
}

void AlignProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    const int maxD = (int) (0.5 * sr);
    for (int c = 0; c < 2; ++c) { mainDelay[c].prepare (maxD); refDelay[c].prepare (maxD); allpass[c].reset(); }
    refGateDelay.prepare (maxD);
    timing.prepare (sr);
    capMain.assign ((size_t) (1.5 * sr), 0.f); capRef.assign ((size_t) (1.5 * sr), 0.f);
    if (ui.analyseState.load() != 3) ui.analyseState = 0;
    activeMode = modeIndex();
    look = latencyFor (activeMode);
    latencyWanted = look + al::kPad;
    setLatencySamples (look + al::kPad);
    shiftNow = pShift->load() * sr / 1000.0;
    polNow = pPolarity->load() > 0.5f ? -1.f : 1.f;
    apMix = pApOn->load() > 0.5f ? 1.f : 0.f;
    apF = apQ = -1.f;
    gateEnv = gatePeak = 0.f; gateGain = 1.f;
    sAB = sAA = sBB = sRB = sRR = 0;
    envLead = envIn = envOut = pkLead = pkIn = pkOut = 0;
    histEvery = std::max (1, (int) (0.025 * sr)); histCount = 0;
}

void AlignProcessor::requestAnalyse() { analyseReq = true; }

void AlignProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    auto mainBuf = getBusBuffer (buf, true, 0);
    const int ch = mainBuf.getNumChannels();
    if (ch == 0 || n == 0) return;

    const int mode = modeIndex();
    if (mode != activeMode)
    {
        activeMode = mode;
        look = latencyFor (mode);
        latencyWanted = look + al::kPad;
        timing.reset();
        triggerAsyncUpdate();   // reports the new latency from the message thread
    }

    const bool scOn = getBusCount (true) > 1 && getBus (true, 1) != nullptr && getBus (true, 1)->isEnabled() && getBus (true, 1)->getNumberOfChannels() > 0;
    ui.sidechainOn = scOn ? 1 : 0;
    const float* rl = nullptr; const float* rr = nullptr;
    if (scOn) { auto sc = getBusBuffer (buf, true, 1); rl = sc.getReadPointer (0); rr = sc.getNumChannels() > 1 ? sc.getReadPointer (1) : rl; }

    if (analyseReq.exchange (false) && ui.analyseState.load() != 3)
    {
        if (! scOn) ui.analyseState = 5;
        else { ui.analyseState = 1; capPos = 0; ui.captureProgress = 0.f; }
    }

    const bool bypassed = pBypass->load() > 0.5f;
    const bool phaseMode = mode == 0;
    const int listen = (int) pListen->load();
    const double shiftTarget = pShift->load() * sr / 1000.0;
    const double shiftK = 1.0 - std::exp (-1.0 / (0.02 * sr));
    const float polTarget = pPolarity->load() > 0.5f ? -1.f : 1.f;
    const float fadeK = 1.f - (float) std::exp (-1.0 / (0.005 * sr));
    const float apTarget = (phaseMode && pApOn->load() > 0.5f) ? 1.f : 0.f;
    if (std::abs (pApFreq->load() - apF) > 1e-4f || std::abs (pApQ->load() - apQ) > 1e-5f)
    {
        apF = pApFreq->load(); apQ = pApQ->load();
        for (auto& a : allpass) a.setAllpass (sr, apF, apQ);
    }
    timing.setParams (pMaxShift->load(), pStrength->load() / 100.f, pResponse->load());
    const float trimGain = std::pow (10.f, -pTrim->load() / 20.f);
    const int pre = (int) (0.005 * sr);
    const float gRel = (float) std::exp (-1.0 / (0.05 * sr)), gPeakDecay = (float) std::exp (-1.0 / (3.0 * sr));
    const float gAtt = 1.f - (float) std::exp (-1.0 / (0.002 * sr)), gRelK = 1.f - (float) std::exp (-1.0 / (0.04 * sr));
    const double corrDecay = std::exp (-1.0 / (0.4 * sr));
    const float envDecay = (float) std::exp (-1.0 / (0.03 * sr));
    const int state = ui.analyseState.load();
    const int capN = (int) capMain.size();
    int newState = state;

    float* L = mainBuf.getWritePointer (0);
    float* R = ch > 1 ? mainBuf.getWritePointer (1) : nullptr;

    for (int i = 0; i < n; ++i)
    {
        const float inL = L[i], inR = R ? R[i] : inL;
        const float refL = rl ? rl[i] : 0.f, refR = rr ? rr[i] : 0.f;
        const float m = R ? 0.5f * (inL + inR) : inL, r = 0.5f * (refL + refR);
        mainDelay[0].push (inL); mainDelay[1].push (inR);
        refDelay[0].push (refL); refDelay[1].push (refR);
        refGateDelay.push (r);

        if (newState == 1 && (std::abs (r) > 0.003f || std::abs (m) > 0.003f)) newState = 2;
        if (newState == 2 && capPos < capN)
        {
            capMain[(size_t) capPos] = m; capRef[(size_t) capPos] = r;
            if (++capPos >= capN) newState = 3;
        }

        // where to read the main
        double d = look;
        if (phaseMode)
        {
            shiftNow += (shiftTarget - shiftNow) * shiftK;
            d = juce::jlimit (0.0, 2.0 * look, look + shiftNow);
        }
        else
        {
            const double t = timing.push (m, r);
            if (! bypassed) d = t;
        }
        if (bypassed) d = look;

        float oL = mainDelay[0].read (d), oR = mainDelay[1].read (d);
        if (! bypassed)
        {
            polNow += (polTarget - polNow) * fadeK;
            apMix += (apTarget - apMix) * fadeK;
            const float p = phaseMode ? polNow : 1.f;
            oL *= p; oR *= p;
            const float aL = allpass[0].process (oL), aR = allpass[1].process (oR);
            oL += (aL - oL) * apMix; oR += (aR - oR) * apMix;

            // Tail Trim (Timing): duck the double where the lead is silent, opened 5 ms early
            const float gs = std::abs (refGateDelay.readInt (juce::jmax (0, look - pre)));
            gateEnv = juce::jmax (gs, gateEnv * gRel);
            gatePeak = juce::jmax (gateEnv, gatePeak * gPeakDecay);
            const bool open = gateEnv > juce::jmax (gatePeak * 0.0316f, 0.001f);
            const float gt = (phaseMode || ! scOn) ? 1.f : (open ? 1.f : trimGain);
            gateGain += (gt - gateGain) * (gt > gateGain ? gAtt : gRelK);
            oL *= gateGain; oR *= gateGain;
        }

        const float qL = refDelay[0].readInt (look), qR = refDelay[1].readInt (look);
        const float inDL = mainDelay[0].readInt (look), inDR = mainDelay[1].readInt (look);
        const float mo = 0.5f * (oL + oR), mq = 0.5f * (qL + qR), mi = 0.5f * (inDL + inDR);
        if (scOn)
        {
            sAB = sAB * corrDecay + mo * mq; sAA = sAA * corrDecay + mo * mo; sBB = sBB * corrDecay + mq * mq;
            sRB = sRB * corrDecay + mi * mq; sRR = sRR * corrDecay + mi * mi;
        }
        pkLead = juce::jmax (pkLead, std::abs (mq)); pkIn = juce::jmax (pkIn, std::abs (mi)); pkOut = juce::jmax (pkOut, std::abs (mo));

        if (! bypassed && listen == 1) { oL += qL; oR += qR; }
        else if (! bypassed && listen == 2) { oL = qL; oR = qR; }
        L[i] = oL;
        if (R) R[i] = oR;

        if (++histCount >= histEvery)
        {
            histCount = 0;
            envLead = juce::jmax (pkLead, envLead * envDecay); envIn = juce::jmax (pkIn, envIn * envDecay); envOut = juce::jmax (pkOut, envOut * envDecay);
            const int w = ui.histWrite.load();
            ui.histRaw[(size_t) w] = phaseMode ? (float) (-shiftNow * 1000.0 / sr) : timing.rawOffsetMs();
            ui.histApplied[(size_t) w] = phaseMode ? (float) (-shiftNow * 1000.0 / sr) : (bypassed ? 0.f : timing.appliedOffsetMs());
            ui.histLead[(size_t) w] = al::toDb (pkLead); ui.histIn[(size_t) w] = al::toDb (pkIn); ui.histOut[(size_t) w] = al::toDb (pkOut);
            ui.histWrite = (w + 1) % UiData::kHist;
            pkLead = pkIn = pkOut = 0;
        }
    }

    // clear any extra output channels (none for the supported layouts, but be safe)
    for (int c = 2; c < ch; ++c) mainBuf.clear (c, 0, n);

    if (newState != state) ui.analyseState = newState;   // the worker polls for state 3
    if (newState == 2) ui.captureProgress = (float) capPos / (float) juce::jmax (1, capN);

    ui.corrLive = sAA > 1e-9 && sBB > 1e-9 ? (float) (sAB / std::sqrt (sAA * sBB)) : 0.f;
    ui.corrRaw = sRR > 1e-9 && sBB > 1e-9 ? (float) (sRB / std::sqrt (sRR * sBB)) : 0.f;
    ui.rawMs = phaseMode ? (float) (-shiftNow * 1000.0 / sr) : timing.rawOffsetMs();
    ui.appliedMs = phaseMode ? (float) (-shiftNow * 1000.0 / sr) : timing.appliedOffsetMs();
    ui.confidence = timing.confidence();
    ui.gateDb = al::toDb (gateGain);
}

void AlignProcessor::Worker::run()
{
    while (! threadShouldExit())
    {
        if (owner.ui.analyseState.load() == 3 && ! owner.resultReady.load()) owner.runAnalysis();
        wait (50);
    }
}

void AlignProcessor::runAnalysis()
{
    pending = al::analysePhase (capMain.data(), capRef.data(), (int) capMain.size(), sr, al::kPhaseLookSec);
    resultReady = true;
    triggerAsyncUpdate();
}

void AlignProcessor::handleAsyncUpdate()
{
    if (getLatencySamples() != latencyWanted.load()) setLatencySamples (latencyWanted.load());
    if (! resultReady.load()) return;
    shown = pending;
    resultReady = false;
    auto set = [this] (const char* id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
    if (shown.valid)
    {
        set ("shift", (float) juce::jlimit (-25.0, 25.0, -shown.lag * 1000.0 / sr));
        set ("polarity", shown.flip ? 1.f : 0.f);
        set ("apon", shown.apUse ? 1.f : 0.f);
        if (shown.apUse) { set ("apfreq", shown.apFreq); set ("apq", shown.apQ); }
        ui.analyseState = 4;
    }
    else ui.analyseState = 5;
}

void AlignProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void AlignProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* AlignProcessor::createEditor() { return new AlignEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AlignProcessor(); }
