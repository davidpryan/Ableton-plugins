#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace bloom;
static_assert (bloom::numModes == (int) bloom::NumModes, "modeNames and the engine Mode enum must match");

struct BloomVerbAudioProcessor::Raw
{
    explicit Raw (juce::AudioProcessorValueTreeState& a)
    {
        auto g = [&] (const char* id) { auto* p = a.getRawParameterValue (id); jassert (p != nullptr); return p; };
        mode = g (ids::mode); mix = g (ids::mix); decay = g (ids::decay); size = g (ids::size); predelay = g (ids::predelay);
        shim1 = g (ids::shim1); bloom = g (ids::bloom); freeze = g (ids::freeze); diffusion = g (ids::diffusion);
        modDepth = g (ids::modDepth); modRate = g (ids::modRate); hiDamp = g (ids::hiDamp); bassMult = g (ids::bassMult);
        lowCut = g (ids::lowCut); highCut = g (ids::highCut); duck = g (ids::duck); width = g (ids::width); output = g (ids::output);
        kill = g (ids::kill); pitch1 = g (ids::pitch1); pitch2 = g (ids::pitch2); shim2 = g (ids::shim2); shimTone = g (ids::shimTone);
        vintType = g (ids::vintType); age = g (ids::age); roomType = g (ids::roomType); erLevel = g (ids::erLevel);
        gravity = g (ids::gravity); irSelect = g (ids::irSelect); irStretch = g (ids::irStretch); irLength = g (ids::irLength);
        swellTime = g (ids::swellTime); swellSync = g (ids::swellSync); swellDiv = g (ids::swellDiv); swellShape = g (ids::swellShape);
        character = g (ids::character); springs = g (ids::springs); springTension = g (ids::springTension); springDrip = g (ids::springDrip);
        gateShape = g (ids::gateShape); gateTime = g (ids::gateTime); gateThresh = g (ids::gateThresh); digiType = g (ids::digiType);
        autoRise = g (ids::autoRise); autoSens = g (ids::autoSens); autoDry = g (ids::autoDry);
    }
    std::atomic<float> *mode, *mix, *decay, *size, *predelay, *shim1, *bloom, *freeze, *diffusion, *modDepth, *modRate, *hiDamp, *bassMult,
        *lowCut, *highCut, *duck, *width, *output, *kill, *pitch1, *pitch2, *shim2, *shimTone, *vintType, *age, *roomType, *erLevel,
        *gravity, *irSelect, *irStretch, *irLength, *swellTime, *swellSync, *swellDiv, *swellShape,
        *character, *springs, *springTension, *springDrip, *gateShape, *gateTime, *gateThresh, *digiType, *autoRise, *autoSens, *autoDry;
};

// ---------------------------------------------------------------------------------------------
// Background impulse-response builder (generated IRs, or a user file). Never runs on the audio thread.
// ---------------------------------------------------------------------------------------------
class BloomVerbAudioProcessor::IRThread : public juce::Thread
{
public:
    explicit IRThread (BloomVerbAudioProcessor& o) : juce::Thread ("BloomVerb IR builder"), owner (o) { formats.registerBasicFormats(); }
    ~IRThread() override { stopThread (4000); }

    struct Request { int type = 0; float stretch = 1, length = 1; double sr = 48000; juce::File file; uint32_t serial = 0; };
    void submit (const Request& r) { { const juce::ScopedLock sl (lock); req = r; req.serial = ++serial; } notify(); }

    void run() override
    {
        uint32_t built = 0;
        while (! threadShouldExit())
        {
            Request r; { const juce::ScopedLock sl (lock); r = req; }
            if (r.serial == built || r.serial == 0) { wait (-1); continue; }
            wait (120);                                           // debounce rapid parameter drags
            { const juce::ScopedLock sl (lock); if (req.serial != r.serial) continue; }
            owner.irBuilding = true;
            std::vector<float> L, R;
            bool ok = true;
            if (r.type >= 7) ok = loadFile (r, L, R); else generateIR (r.type, r.sr, r.stretch, r.length, L, R);
            if (ok && ! threadShouldExit() && ! L.empty())
            {
                auto pack = ConvPack::build (L, R);
                const juce::SpinLock::ScopedLockType sl (owner.irLock);
                if (owner.readyIR) owner.graveyard.push_back (std::move (owner.readyIR));
                owner.readyIR = std::move (pack);
            }
            built = r.serial;
            owner.irBuilding = false;
        }
    }

private:
    bool loadFile (const Request& r, std::vector<float>& L, std::vector<float>& R)
    {
        if (! r.file.existsAsFile()) return false;
        std::unique_ptr<juce::AudioFormatReader> rd (formats.createReaderFor (r.file));
        if (rd == nullptr || rd->lengthInSamples <= 0) return false;
        const int maxIn = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (rd->sampleRate * 10.0));
        juce::AudioBuffer<float> b ((int) std::max<unsigned> (2, rd->numChannels), maxIn);
        b.clear();
        rd->read (&b, 0, maxIn, 0, true, true);
        if (rd->numChannels == 1) b.copyFrom (1, 0, b, 0, 0, maxIn);
        const double ratio = rd->sampleRate / r.sr;
        const int outLen = std::min ((int) (maxIn / ratio), (int) (r.sr * 10.0));
        L.assign ((size_t) outLen, 0.f); R.assign ((size_t) outLen, 0.f);
        for (int c = 0; c < 2; ++c)
        {
            juce::LagrangeInterpolator li;
            li.process (ratio, b.getReadPointer (c), c == 0 ? L.data() : R.data(), outLen);
        }
        const int keep = std::max (ConvIR::B * 2, (int) ((float) outLen * clampf (r.length, 0.05f, 1.0f)));
        if (keep < outLen)
        {
            L.resize ((size_t) keep); R.resize ((size_t) keep);
            const int fade = std::min (keep / 2, (int) (0.05 * r.sr));
            for (int i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[(size_t) (keep - 1 - i)] *= g; R[(size_t) (keep - 1 - i)] *= g; }
        }
        normaliseIR (L, R);
        return true;
    }

    BloomVerbAudioProcessor& owner;
    juce::AudioFormatManager formats;
    juce::CriticalSection lock;
    Request req; uint32_t serial = 0;
};

// ---------------------------------------------------------------------------------------------
BloomVerbAudioProcessor::BloomVerbAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undoManager, "BloomVerb", createParameterLayout()),
      presets (apvts)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { int n = 0; for (const auto& p : presets.getAll()) { if (! p.factory) break; ++n; } return n; };
    programs.name  = [this] (int i) { return presets.getAll()[(size_t) i].name; };
    programs.load  = [this] (int i) { presets.loadIndex (i); };
    programs.currentIndex = [this] { return presets.getCurrentIndex(); };
    raw = std::make_unique<Raw> (apvts);
    irThread = std::make_unique<IRThread> (*this);
    irThread->startThread();
    graveyard.reserve (16);
    presets.setCurrentName ("Init");
}

BloomVerbAudioProcessor::~BloomVerbAudioProcessor()
{
    cancelPendingUpdate();
    irThread.reset();
}

bool BloomVerbAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto in = l.getMainInputChannelSet();
    if (in != juce::AudioChannelSet::stereo() && in != juce::AudioChannelSet::mono()) return false;
    if (l.inputBuses.size() > 1)
    {
        const auto sc = l.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::stereo() && sc != juce::AudioChannelSet::mono()) return false;
    }
    return true;
}

void BloomVerbAudioProcessor::prepareToPlay (double sr, int block)
{
    currentSampleRate = sr;
    engine.prepare (sr, block);
    for (int c = 0; c < 2; ++c) { scratchIn[c].assign ((size_t) block + 16, 0.f); scratchOut[c].assign ((size_t) block + 16, 0.f); }
    lastIRKey = -1;       // force an IR (re)build at the new sample rate
    triggerAsyncUpdate();
    setLatencySamples (0);
}

double BloomVerbAudioProcessor::getTailLengthSeconds() const
{
    if ((int) raw->mode->load() == Convolution) return 10.0;
    return (double) raw->decay->load() * 1.1 + (double) raw->predelay->load() * 0.001 + 1.0;
}

void BloomVerbAudioProcessor::handleAsyncUpdate()
{
    IRThread::Request r;
    r.type = juce::roundToInt (raw->irSelect->load()); r.stretch = raw->irStretch->load(); r.length = raw->irLength->load();
    r.sr = currentSampleRate;
    { const juce::ScopedLock sl (userIRLock); r.file = userIRFile; }
    if (r.type >= 7 && ! r.file.existsAsFile()) { return; }
    irThread->submit (r);
    // free retired impulse responses here, on the message thread
    const juce::SpinLock::ScopedLockType sl (irLock);
    graveyard.clear();
}

void BloomVerbAudioProcessor::loadUserIR (const juce::File& f)
{
    if (! f.existsAsFile()) return;
    { const juce::ScopedLock sl (userIRLock); userIRFile = f; userIRName = f.getFileNameWithoutExtension(); }
    if (auto* p = apvts.getParameter (ids::irSelect)) p->setValueNotifyingHost (p->convertTo0to1 (7.0f));
    lastIRKey = -1;
    triggerAsyncUpdate();
}

void BloomVerbAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    auto mainIn = getBusBuffer (buffer, true, 0);
    auto mainOut = getBusBuffer (buffer, false, 0);
    if (mainOut.getNumChannels() < 2) return;

    // Build the engine parameter block
    EngineParams p;
    const auto& r = *raw;
    p.mode = std::max (0, std::min ((int) NumModes - 1, juce::roundToInt (r.mode->load())));
    p.mix = r.mix->load(); p.decay = r.decay->load(); p.size = r.size->load(); p.predelayMs = r.predelay->load();
    p.shim1 = r.shim1->load(); p.bloom = r.bloom->load(); p.freeze = r.freeze->load() > 0.5f; p.kill = r.kill->load() > 0.5f;
    p.diffusion = r.diffusion->load(); p.modDepth = r.modDepth->load(); p.modRate = r.modRate->load();
    p.hiDampHz = r.hiDamp->load(); p.bassMult = r.bassMult->load(); p.lowCutHz = r.lowCut->load(); p.highCutHz = r.highCut->load();
    p.duck = r.duck->load(); p.width = r.width->load(); p.outputDb = r.output->load();
    p.pitch1 = r.pitch1->load(); p.pitch2 = r.pitch2->load(); p.shim2 = r.shim2->load(); p.shimToneHz = r.shimTone->load();
    p.vintType = juce::roundToInt (r.vintType->load()); p.age = r.age->load();
    p.roomType = juce::roundToInt (r.roomType->load()); p.erLevel = r.erLevel->load(); p.gravity = r.gravity->load();
    p.swellMs = r.swellTime->load(); p.swellShape = r.swellShape->load(); p.swellSync = r.swellSync->load() > 0.5f;
    p.swellQuarters = swellDivQuarters[std::max (0, std::min (4, juce::roundToInt (r.swellDiv->load())))];
    p.character = r.character->load(); p.springs = 1 + juce::roundToInt (r.springs->load());
    p.springTension = r.springTension->load(); p.springDrip = r.springDrip->load();
    p.gateShape = juce::roundToInt (r.gateShape->load()); p.gateTimeMs = r.gateTime->load(); p.gateThreshDb = r.gateThresh->load();
    p.digiType = juce::roundToInt (r.digiType->load());
    p.autoRiseMs = r.autoRise->load(); p.autoSensDb = r.autoSens->load(); p.autoDry = r.autoDry->load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) p.bpm = *b;
            if (auto q = pos->getPpqPosition()) p.ppq = *q;
            p.playing = pos->getIsPlaying();
        }

    // Impulse response management (message-thread build, lock-free-ish hand-over)
    if (p.mode == Convolution)
    {
        const int key = juce::roundToInt (r.irSelect->load());
        const float st = r.irStretch->load(), ln = r.irLength->load();
        if (key != lastIRKey || st != lastStretch || ln != lastLength)
        { lastIRKey = key; lastStretch = st; lastLength = ln; triggerAsyncUpdate(); }
    }
    {
        const juce::SpinLock::ScopedTryLockType tl (irLock);
        if (tl.isLocked() && readyIR)
        {
            engine.setConvolution (readyIR);
            readyIR.reset();   // engine now co-owns it via shared_ptr copy semantics (moved below)
        }
    }

    // Gather input (mono is duplicated), sidechain optional
    const int inCh = mainIn.getNumChannels();
    if (inCh == 0) { mainOut.clear(); return; }
    const float *scL = nullptr, *scR = nullptr;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0) { scL = sc.getReadPointer (0); scR = sc.getReadPointer (juce::jmin (1, sc.getNumChannels() - 1)); }
    }
    // Process in chunks of the prepared size: a host block larger than announced must not
    // resize the scratch buffers (heap allocation) on the audio thread.
    const int chunk = (int) scratchIn[0].size();
    if (chunk == 0) { mainOut.clear(); return; }   // not prepared yet
    for (int off = 0; off < n; off += chunk)
    {
        const int m = juce::jmin (chunk, n - off);
        for (int c = 0; c < 2; ++c)
        {
            const float* src = mainIn.getReadPointer (juce::jmin (c, inCh - 1)) + off;
            std::copy (src, src + m, scratchIn[c].begin());
        }
        engine.process (scratchIn[0].data(), scratchIn[1].data(), scL ? scL + off : nullptr, scR ? scR + off : nullptr,
                        scratchOut[0].data(), scratchOut[1].data(), m, p);
        std::copy (scratchOut[0].begin(), scratchOut[0].begin() + m, mainOut.getWritePointer (0) + off);
        std::copy (scratchOut[1].begin(), scratchOut[1].begin() + m, mainOut.getWritePointer (1) + off);
    }

    if (auto retired = engine.takeRetired())
    {
        const juce::SpinLock::ScopedTryLockType tl (irLock);
        if (tl.isLocked() && graveyard.size() < graveyard.capacity()) graveyard.push_back (std::move (retired));
        // otherwise the pack is released here; rare, and only when the message thread is busy
    }
    outLevel.store (engine.getOutPeak()); inLevel.store (engine.getInPeak());
}

// ---------------------------------------------------------------------------------------------
void BloomVerbAudioProcessor::toggleAB()
{
    auto cur = apvts.copyState();
    if (! otherSlot.isValid()) otherSlot = cur.createCopy();
    auto next = otherSlot;
    otherSlot = cur;
    apvts.replaceState (next);
    slotB = ! slotB;
}

void BloomVerbAudioProcessor::copyToOtherSlot() { otherSlot = apvts.copyState(); }

void BloomVerbAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    { const juce::ScopedLock sl (userIRLock); state.setProperty ("userIRPath", userIRFile.getFullPathName(), nullptr); }
    state.setProperty ("presetName", presets.getCurrentName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void BloomVerbAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        auto vt = juce::ValueTree::fromXml (*xml);
        if (! vt.isValid() || ! vt.hasType (apvts.state.getType())) return;
        apvts.replaceState (vt);
        const juce::String path = vt.getProperty ("userIRPath").toString();
        if (path.isNotEmpty())
        {
            const juce::File f (path);
            const juce::ScopedLock sl (userIRLock);
            userIRFile = f; userIRName = f.getFileNameWithoutExtension();
        }
        presets.setCurrentName (vt.getProperty ("presetName", "Init").toString());
        lastIRKey = -1;
        triggerAsyncUpdate();
    }
}

juce::AudioProcessorEditor* BloomVerbAudioProcessor::createEditor() { return new BloomVerbAudioProcessorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BloomVerbAudioProcessor(); }
