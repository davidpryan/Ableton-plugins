#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace mist;

// ---------------------------------------------------------------------------------------------
// Background sample decoder. Never runs on the audio thread.
// ---------------------------------------------------------------------------------------------
class GranularMistAudioProcessor::SampleThread : public juce::Thread
{
public:
    explicit SampleThread (GranularMistAudioProcessor& o) : juce::Thread ("GranularMist sample loader"), owner (o)
    {
        formats.registerBasicFormats();
    }
    ~SampleThread() override { stopThread (4000); }

    void submit (const juce::File& f)
    {
        { const juce::ScopedLock sl (lock); file = f; ++serial; }
        owner.sampleError = SampleOk;
        owner.sampleLoading = true;
        notify();
    }

    void run() override
    {
        uint32_t done = 0;
        while (! threadShouldExit())
        {
            juce::File f; uint32_t s;
            { const juce::ScopedLock sl (lock); f = file; s = serial; }
            if (s == done) { wait (-1); continue; }
            auto data = decode (f);
            { const juce::ScopedLock sl (lock); if (serial != s) continue; }   // a newer request arrived: skip this one
            if (data != nullptr && ! threadShouldExit())
            {
                owner.sampleSeconds = data->length() / juce::jmax (1.0, data->sampleRate);
                std::shared_ptr<const SampleData> old;
                {
                    const juce::SpinLock::ScopedLockType sl (owner.sampleLock);
                    old = std::move (owner.pendingSample);
                    owner.pendingSample = std::move (data);
                }
                // `old` is released here, outside the spin lock
            }
            else if (data == nullptr)
                owner.sampleError = f.existsAsFile() ? SampleUnreadable : SampleMissing;
            done = s;
            owner.sampleLoading = false;
        }
    }

private:
    std::shared_ptr<const SampleData> decode (const juce::File& f)
    {
        if (! f.existsAsFile()) return nullptr;
        std::unique_ptr<juce::AudioFormatReader> rd (formats.createReaderFor (f));
        if (rd == nullptr || rd->lengthInSamples <= 0 || rd->sampleRate <= 0.0) return nullptr;
        const int n = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 60.0));
        juce::AudioBuffer<float> b ((int) std::max<unsigned> (2, rd->numChannels), n);
        b.clear();
        if (! rd->read (&b, 0, n, 0, true, true)) return nullptr;
        auto sd = std::make_shared<SampleData>();
        sd->sampleRate = rd->sampleRate;
        sd->L.assign (b.getReadPointer (0), b.getReadPointer (0) + n);
        if (rd->numChannels == 1) sd->R = sd->L;
        else                      sd->R.assign (b.getReadPointer (1), b.getReadPointer (1) + n);
        return sd;
    }

    GranularMistAudioProcessor& owner;
    juce::AudioFormatManager formats;
    juce::CriticalSection lock;
    juce::File file; uint32_t serial = 0;
};

// ---------------------------------------------------------------------------------------------
GranularMistAudioProcessor::GranularMistAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "GranularMist", createParameterLayout()),
      morph (apvts),
      presets (apvts, morph)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { int n = 0; for (const auto& p : presets.getAll()) { if (! p.factory) break; ++n; } return n; };
    programs.name  = [this] (int i) { return presets.getAll()[(size_t) i].name; };
    programs.load  = [this] (int i) { presets.loadIndex (i); };
    programs.currentIndex = [this] { return presets.getCurrentIndex(); };
    const auto& defs = paramDefs();
    raw.resize (defs.size()); prm.resize (defs.size());
    for (size_t k = 0; k < defs.size(); ++k)
    {
        raw[k] = apvts.getRawParameterValue (defs[k].id);
        prm[k] = apvts.getParameter (defs[k].id);
        jassert (raw[k] != nullptr && prm[k] != nullptr);
        effectiveReal[k].store (defs[k].def);
        morphedNorm[k].store (-1.0f);
    }
    sampleThread = std::make_unique<SampleThread> (*this);
    sampleThread->startThread();

    presets.getSamplePath = [this] { return getSamplePath(); };
    presets.onLoadSamplePath = [this] (const juce::String& p) { loadSampleFile (juce::File (p)); };
    presets.setCurrentName ("Init");
    startTimer (250);
}

GranularMistAudioProcessor::~GranularMistAudioProcessor()
{
    stopTimer();
    sampleThread.reset();
}

bool GranularMistAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto in = l.getMainInputChannelSet();
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void GranularMistAudioProcessor::prepareToPlay (double sr, int block)
{
    engine.prepare (sr, block);
    for (int c = 0; c < 2; ++c) { scratchIn[c].assign ((size_t) juce::jmax (block, 512) + 16, 0.0f); scratchOut[c].assign ((size_t) juce::jmax (block, 512) + 16, 0.0f); }
    lastLatencyMode = juce::jlimit (0, NumModes - 1, juce::roundToInt (raw[0]->load()));
    setLatencySamples (MistEngine::latencyForMode (lastLatencyMode));
}

double GranularMistAudioProcessor::getTailLengthSeconds() const
{
    return (double) raw[(size_t) defIndex (ids::reverbDecay)]->load() + 4.0;
}

void GranularMistAudioProcessor::timerCallback()
{
    // free retired samples here, on the message thread
    std::shared_ptr<const SampleData> dead;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        dead = std::move (retireSlot);
    }
}

void GranularMistAudioProcessor::loadSampleFile (const juce::File& f)
{
    if (f.getFullPathName().isEmpty()) return;
    // Keep the path even when the file is gone (moved drive, other computer): it stays in the saved set,
    // so the sample comes back once the file is restored, and the UI can say which file is missing.
    { const juce::ScopedLock sl (pathLock); samplePath = f.getFullPathName(); }
    if (! f.existsAsFile()) { sampleError = SampleMissing; return; }
    sampleThread->submit (f);
}

juce::String GranularMistAudioProcessor::getSamplePath() const { const juce::ScopedLock sl (pathLock); return samplePath; }
juce::String GranularMistAudioProcessor::getSampleName() const { return juce::File (getSamplePath()).getFileName(); }

//==============================================================================
void GranularMistAudioProcessor::fillParams (MistParams& p)
{
    const auto& defs = paramDefs();
    static const int idxMorphOn = defIndex (ids::morphOn), idxX = defIndex (ids::macroX), idxY = defIndex (ids::macroY);
    const bool morphOn = raw[(size_t) idxMorphOn]->load() > 0.5f;
    const float mx = juce::jlimit (0.0f, 1.0f, raw[(size_t) idxX]->load());
    const float my = juce::jlimit (0.0f, 1.0f, raw[(size_t) idxY]->load());

    for (size_t k = 0; k < defs.size(); ++k)
    {
        const auto& d = defs[k];
        const float v = raw[k]->load();
        switch (d.kind)
        {
            case Kind::Float:
            {
                float val = v;
                if (morphOn && d.morphable)
                {
                    const float n = morph.blend ((int) k, mx, my);
                    val = prm[k]->convertFrom0to1 (n);
                    morphedNorm[k].store (n, std::memory_order_relaxed);
                }
                else
                    morphedNorm[k].store (-1.0f, std::memory_order_relaxed);
                effectiveReal[k].store (val, std::memory_order_relaxed);
                if (d.f != nullptr) p.*(d.f) = val;
                break;
            }
            case Kind::Choice: case Kind::Int:
                if (d.i != nullptr) p.*(d.i) = juce::roundToInt (v);
                break;
            case Kind::Bool:
                if (d.b != nullptr) p.*(d.b) = v > 0.5f;
                break;
        }
    }
    p.mode = juce::jlimit (0, (int) NumModes - 1, p.mode);
}

void GranularMistAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    auto mainIn = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    if (mainOut.getNumChannels() < 2 || mainIn.getNumChannels() < 1) return;

    MistParams p;
    fillParams (p);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) p.bpm = *b;
            if (auto q = pos->getPpqPosition()) p.ppq = *q;
            p.playing = pos->getIsPlaying();
        }
    if (p.bpm < 20.0 || p.bpm > 400.0) p.bpm = 120.0;

    if (p.mode != lastLatencyMode)
    {
        lastLatencyMode = p.mode;
        setLatencySamples (MistEngine::latencyForMode (p.mode));
    }

    // hand a retired sample over to the message thread (never free it here)
    if (heldRetired == nullptr) heldRetired = engine.takeRetiredSample();
    if (heldRetired != nullptr)
    {
        const juce::SpinLock::ScopedTryLockType tl (sampleLock);
        if (tl.isLocked() && retireSlot == nullptr) retireSlot = std::move (heldRetired);
    }
    // new sample from the loader thread; only taken when the retire path is empty, so the previous
    // sample always has somewhere to go and is never released on the audio thread
    if (heldRetired == nullptr)
    {
        const juce::SpinLock::ScopedTryLockType tl (sampleLock);
        if (tl.isLocked() && pendingSample != nullptr)
        {
            engine.setSample (std::move (pendingSample));
            pendingSample.reset();
            heldRetired = engine.takeRetiredSample();
        }
    }

    // scratch is sized in prepareToPlay; a larger host block is processed in pieces (no allocation here)
    const int cap = (int) scratchIn[0].size();
    if (cap <= 0) { mainOut.clear(); return; }
    const int inCh = mainIn.getNumChannels();
    for (int off = 0; off < n; off += cap)
    {
        const int len = juce::jmin (cap, n - off);
        for (int c = 0; c < 2; ++c)
        {
            const float* src = mainIn.getReadPointer (juce::jmin (c, inCh - 1)) + off;
            std::copy (src, src + len, scratchIn[c].begin());
        }
        engine.process (scratchIn[0].data(), scratchIn[1].data(), scratchOut[0].data(), scratchOut[1].data(), len, p);
        std::copy (scratchOut[0].begin(), scratchOut[0].begin() + len, mainOut.getWritePointer (0) + off);
        std::copy (scratchOut[1].begin(), scratchOut[1].begin() + len, mainOut.getWritePointer (1) + off);
        p.ppq += (double) len * p.bpm / 60.0 / getSampleRate();   // next piece starts later in the song
    }
}

//==============================================================================
juce::ValueTree GranularMistAudioProcessor::getFullState()
{
    juce::ValueTree t ("GranularMistState");
    t.setProperty ("version", 1, nullptr);
    t.setProperty ("samplePath", getSamplePath(), nullptr);
    t.setProperty ("presetName", presets.getCurrentName(), nullptr);
    t.setProperty ("uiWidth", uiWidth, nullptr);
    t.setProperty ("uiHeight", uiHeight, nullptr);
    t.appendChild (apvts.copyState(), nullptr);
    t.appendChild (morph.toValueTree(), nullptr);
    return t;
}

void GranularMistAudioProcessor::setFullState (const juce::ValueTree& vt)
{
    if (! vt.isValid()) return;
    juce::ValueTree paramState;
    if (vt.hasType (apvts.state.getType()))                      // bare APVTS state (older / foreign format)
        paramState = vt;
    else if (vt.hasType ("GranularMistState"))
        paramState = vt.getChildWithName (apvts.state.getType());
    else
        return;

    if (paramState.isValid()) apvts.replaceState (paramState);
    morph.fromValueTree (vt.getChildWithName ("Morph"));        // falls back to the knob values when absent

    if (vt.hasType ("GranularMistState"))
    {
        uiWidth = juce::jlimit (500, 2400, (int) vt.getProperty ("uiWidth", 1000));
        uiHeight = juce::jlimit (320, 1536, (int) vt.getProperty ("uiHeight", 640));
        const juce::String path = vt.getProperty ("samplePath").toString();
        if (path.isNotEmpty() && path != getSamplePath())
            loadSampleFile (juce::File (path));
        presets.setCurrentName (vt.getProperty ("presetName", "Init").toString());
    }
}

void GranularMistAudioProcessor::toggleAB()
{
    auto cur = getFullState();
    auto next = otherSlot.isValid() ? otherSlot : cur.createCopy();
    otherSlot = cur.createCopy();
    setFullState (next);
    slotB = ! slotB;
}

void GranularMistAudioProcessor::copyToOtherSlot() { otherSlot = getFullState().createCopy(); }

void GranularMistAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = getFullState().createXml()) copyXmlToBinary (*xml, dest);
}

void GranularMistAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        setFullState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* GranularMistAudioProcessor::createEditor() { return new GranularMistAudioProcessorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GranularMistAudioProcessor(); }
