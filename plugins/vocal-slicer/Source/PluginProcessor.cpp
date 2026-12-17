#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout VocalSlicerProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto secs = [] (float v, int) { return v < 1.f ? juce::String (juce::roundToInt (v * 1000.f)) + " ms" : juce::String (v, 2) + " s"; };
    auto st = [] (const char* unit) { return [unit] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 2) + " " + unit; }; };

    // The first eight appear first in Live's Configure mode and on Push.
    l.add (std::make_unique<APF> (id ("tune"), "Tune", NR (-24.f, 24.f, 0.01f), 0.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (st ("st"))));
    l.add (std::make_unique<APF> (id ("formant"), "Formant", NR (-12.f, 12.f, 0.01f), 0.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (st ("st"))));
    l.add (std::make_unique<APF> (id ("attack"), "Attack", NR (0.0005f, 5.f, 0.0001f, 0.3f), 0.002f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (secs)));
    l.add (std::make_unique<APF> (id ("release"), "Release", NR (0.0005f, 8.f, 0.0001f, 0.3f), 0.05f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (secs)));
    l.add (std::make_unique<APF> (id ("gain"), "Gain", NR (-24.f, 12.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("mode"), "Play Mode", juce::StringArray { "Slice", "Chromatic" }, 0));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("root"), "Root Note", 0, 127, 60, juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return vsNoteName (v); })));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("lock"), "Formant Lock", true));

    l.add (std::make_unique<APF> (id ("fine"), "Fine Tune", NR (-100.f, 100.f, 0.1f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("ct")));
    l.add (std::make_unique<APF> (id ("decay"), "Decay", NR (0.001f, 8.f, 0.0001f, 0.3f), 0.2f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (secs)));
    l.add (std::make_unique<APF> (id ("sustain"), "Sustain", NR (0.f, 1.f), 1.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<APF> (id ("glide"), "Glide", NR (0.f, 2000.f, 1.f, 0.4f), 0.f, juce::AudioParameterFloatAttributes().withLabel ("ms")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("mono"), "Mono", false));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("reverse"), "Reverse", false));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("oneshot"), "One-Shot", true));
    l.add (std::make_unique<APF> (id ("velocity"), "Velocity", NR (0.f, 1.f), 0.7f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));

    l.add (std::make_unique<juce::AudioParameterChoice> (id ("slicemode"), "Slice Mode", juce::StringArray { "Transient", "Beat", "Manual" }, 0));
    l.add (std::make_unique<APF> (id ("sens"), "Sensitivity", NR (0.f, 1.f), 0.5f, juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("div"), "Divisions", juce::StringArray { "2", "4", "8", "16", "32", "64" }, 2));
    return l;
}

VocalSlicerProcessor::VocalSlicerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto g = [this] (const char* i) { return apvts.getRawParameterValue (i); };
    pMode = g ("mode"); pRoot = g ("root"); pTune = g ("tune"); pFine = g ("fine"); pLock = g ("lock"); pFormant = g ("formant");
    pA = g ("attack"); pD = g ("decay"); pS = g ("sustain"); pR = g ("release"); pGlide = g ("glide"); pMono = g ("mono");
    pReverse = g ("reverse"); pOneShot = g ("oneshot"); pVel = g ("velocity"); pGain = g ("gain");
    pSliceMode = g ("slicemode"); pSens = g ("sens"); pDiv = g ("div");
    formats.registerBasicFormats();
    loadDemo();
}

VocalSlicerProcessor::~VocalSlicerProcessor() = default;

bool VocalSlicerProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void VocalSlicerProcessor::prepareToPlay (double rate, int block)
{
    sr = rate;
    for (auto& v : voices) v.prepare (rate);
    heldNotes.clear(); heldNotes.reserve (128); sustainDown = false; bendSemis = 0.f;   // at most 128 distinct notes: no allocation in noteOn
    scratch.setSize (2, std::max (block, 2048), false, true, false);
    gainSmooth.reset (rate, 0.02);
    gainSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((float) *pGain));
}

// ------------------------------------------------------------------------------------------------
// audio thread
vs::VoiceParams VocalSlicerProcessor::gatherParams() const
{
    vs::VoiceParams p;
    p.formantLock = *pLock > 0.5f;
    p.formantRatio = std::pow (2.f, (float) *pFormant / 12.f);
    p.reverse = *pReverse > 0.5f; p.oneShot = *pOneShot > 0.5f; p.mono = *pMono > 0.5f;
    p.attack = *pA; p.decay = *pD; p.sustain = *pS; p.release = *pR;
    p.velAmount = *pVel; p.glideMs = *pGlide;
    return p;
}

float VocalSlicerProcessor::ratioFor (int note) const
{
    const bool chromatic = *pMode > 0.5f;
    const float semis = (chromatic ? (float) (note - juce::roundToInt (pRoot->load())) : 0.f) + *pTune + *pFine * 0.01f + bendSemis;
    return std::pow (2.f, semis / 12.f);
}

void VocalSlicerProcessor::syncModel()
{
    const int v = modelVersion.load();
    if (v == liveVersion) return;
    juce::SpinLock::ScopedTryLockType l (modelLock);
    if (l.isLocked()) { live = pending; liveVersion = modelVersion.load(); }
}

void VocalSlicerProcessor::noteOn (int note, float vel)
{
    if (! live || live->slices.empty()) return;
    const bool chromatic = *pMode > 0.5f, mono = *pMono > 0.5f;
    int slice;
    if (chromatic) slice = juce::jlimit (0, (int) live->slices.size() - 1, selectedSlice.load());
    else { slice = note - vs::kSliceBaseNote; if (slice < 0 || slice >= (int) live->slices.size()) return; }
    const auto vp = gatherParams();
    const float ratio = ratioFor (note);

    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
    heldNotes.push_back (note);

    if (mono)
    {
        for (auto& v : voices)
            if (v.isActive() && ! v.isReleasing() && chromatic && v.sliceIndex() == slice) { v.retarget (note, ratio); return; }   // legato glide
        for (auto& v : voices) if (v.isActive()) v.fastRelease();
    }
    else
    {
        if (! chromatic)   // choke: retriggering a slice cuts its previous playback
            for (auto& v : voices) if (v.isActive() && v.sliceIndex() == slice && ! v.isReleasing()) v.fastRelease();
        int count = 0; vs::SliceVoice* oldest = nullptr;
        for (auto& v : voices) if (v.isActive() && ! v.isReleasing()) { ++count; if (! oldest || v.age() < oldest->age()) oldest = &v; }
        if (count >= kPoly && oldest) oldest->fastRelease();
    }
    vs::SliceVoice* pick = nullptr;
    for (auto& v : voices) if (! v.isActive()) { pick = &v; break; }
    if (! pick) for (auto& v : voices) if (! pick || v.age() < pick->age()) pick = &v;
    pick->start (live, slice, note, vel, ratio, vp, ++stamp);
}

void VocalSlicerProcessor::noteOff (int note)
{
    const bool mono = *pMono > 0.5f, chromatic = *pMode > 0.5f;
    const bool wasTop = ! heldNotes.empty() && heldNotes.back() == note;
    heldNotes.erase (std::remove (heldNotes.begin(), heldNotes.end(), note), heldNotes.end());
    if (mono && chromatic && wasTop && ! heldNotes.empty())
    {   // fall back to the previously held key, gliding
        for (auto& v : voices) if (v.isActive() && ! v.isReleasing()) { v.retarget (heldNotes.back(), ratioFor (heldNotes.back())); return; }
    }
    for (auto& v : voices)
        if (v.isActive() && v.note() == note && ! v.isReleasing())
        {
            if (sustainDown) v.isSustainHeld = true; else v.noteOff();
        }
}

void VocalSlicerProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) noteOff (m.getNoteNumber());
    else if (m.isPitchWheel()) bendSemis = 2.f * (float) (m.getPitchWheelValue() - 8192) / 8192.f;
    else if (m.isController() && m.getControllerNumber() == 64)
    {
        const bool down = m.getControllerValue() >= 64;
        if (sustainDown && ! down) for (auto& v : voices) if (v.isActive() && v.isSustainHeld) { v.isSustainHeld = false; v.noteOff(); }
        sustainDown = down;
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        heldNotes.clear(); sustainDown = false;
        for (auto& v : voices) if (v.isActive()) { if (m.isAllSoundOff()) v.kill(); else { v.isSustainHeld = false; v.fastRelease(); } }
    }
}

void VocalSlicerProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    buf.clear();
    syncModel();
    keyState.processNextMidiBuffer (midi, 0, n, true);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) hostBpm.store (*bpm);

    // scratch is sized in prepareToPlay; a block larger than announced is rendered in scratch-sized pieces
    // instead of reallocating on the audio thread.
    const int cap = scratch.getNumSamples();
    if (cap <= 0) return;   // not prepared yet
    float* L = scratch.getWritePointer (0);
    float* R = scratch.getWritePointer (1);

    // per-block live parameters for sounding voices
    {
        const auto vp = gatherParams();
        for (auto& v : voices) if (v.isActive()) { v.setParams (vp); v.setTargetRatio (ratioFor (v.note())); }
    }

    gainSmooth.setTargetValue (juce::Decibels::decibelsToGain ((float) *pGain));
    float peak = 0.f, chk = 0.f;
    const int chs = buf.getNumChannels();
    int cur = 0;
    auto renderTo = [&] (int end)
    {
        while (cur < end)
        {
            const int len = std::min (end - cur, cap);
            juce::FloatVectorOperations::clear (L, len);
            juce::FloatVectorOperations::clear (R, len);
            for (auto& v : voices) if (v.isActive()) v.render (L, R, len);
            for (int i = 0; i < len; ++i)
            {
                const float g = gainSmooth.getNextValue();
                float l = L[i] * g, r = R[i] * g;
                l = juce::jlimit (-4.f, 4.f, l); r = juce::jlimit (-4.f, 4.f, r);
                chk += l + r; peak = std::max (peak, std::max (std::abs (l), std::abs (r)));
                if (chs > 1) { buf.getWritePointer (0)[cur + i] = l; buf.getWritePointer (1)[cur + i] = r; }
                else if (chs == 1) buf.getWritePointer (0)[cur + i] = 0.5f * (l + r);
            }
            cur += len;
        }
    };
    for (const auto meta : midi)
    {
        renderTo (juce::jlimit (cur, n, meta.samplePosition));
        handleMidi (meta.getMessage());
    }
    renderTo (n);

    if (! std::isfinite (chk))
    {   // safety net: never emit NaN/Inf
        buf.clear(); for (auto& v : voices) v.kill(); peak = 0.f;
    }
    outLevel.store (peak);

    const vs::SliceVoice* last = nullptr;
    for (auto& v : voices) if (v.isActive() && (! last || v.age() > last->age())) last = &v;
    playSlice.store (last ? last->sliceIndex() : -1);
    playPos.store (last ? last->position() : -1.0);
}

// ------------------------------------------------------------------------------------------------
// model (message thread)
std::shared_ptr<const vs::Model> VocalSlicerProcessor::getModel() const
{
    juce::SpinLock::ScopedLockType l (modelLock);
    return pending;
}

void VocalSlicerProcessor::setModel (std::shared_ptr<const vs::Model> m)
{
    {
        juce::SpinLock::ScopedLockType l (modelLock);
        if (pending) retired.push_back (std::move (pending));
        pending = std::move (m);
        modelVersion.fetch_add (1);
    }
    // Drop retired models only once the audio thread (live pointer, voices) no longer holds them, so the last
    // reference is never released (and the sample freed) on the audio thread.
    retired.erase (std::remove_if (retired.begin(), retired.end(), [] (const auto& r) { return r.use_count() == 1; }), retired.end());
    sendChangeMessage();
}

juce::String VocalSlicerProcessor::getSampleName() const
{
    auto m = getModel(); return (m && m->audio) ? juce::String (m->audio->name) : juce::String();
}

std::shared_ptr<vs::SampleData> VocalSlicerProcessor::makeSampleData (const juce::AudioBuffer<float>& b, double rate, const juce::String& name) const
{
    auto d = std::make_shared<vs::SampleData>();
    const int n = std::min (b.getNumSamples(), (int) (rate * vs::kMaxSampleSeconds));
    d->sr = rate > 1000.0 ? rate : 44100.0; d->name = name.toStdString();
    d->numCh = std::min (2, b.getNumChannels());
    float peak = 0.f;
    for (int c = 0; c < d->numCh; ++c)
    {
        d->ch[c].assign (b.getReadPointer (c), b.getReadPointer (c) + n);
        for (float x : d->ch[c]) peak = std::max (peak, std::abs (x));
    }
    if (peak > 1e-4f) { const float g = 0.89f / peak; for (int c = 0; c < d->numCh; ++c) for (auto& x : d->ch[c]) x *= g; }
    vs::buildMono (*d);
    vs::trackPitch (*d);
    return d;
}

void VocalSlicerProcessor::installData (std::shared_ptr<vs::SampleData> d, const std::vector<vs::Slice>* slices)
{
    auto m = std::make_shared<vs::Model>();
    m->audio = d;
    if (slices) m->slices = *slices;
    else
    {
        std::vector<int> mk = *pSliceMode > 1.5f || *pSliceMode < 0.5f ? vs::detectOnsets (d->mono, d->sr, *pSens)
                              : vs::beatMarkers (d->mono, d->sr, 1 << (juce::roundToInt (pDiv->load()) + 1));
        m->slices = vs::slicesFromMarkers (mk, d->size());
    }
    if (m->slices.empty()) { vs::Slice s; s.start = 0; s.end = d->size(); m->slices.push_back (s); }
    cachedAudioValid = false;
    selectedSlice.store (0);
    setModel (m);
}

void VocalSlicerProcessor::loadDemo()
{
    installData (vs::makeDemoVocal (44100.0), nullptr);
}

bool VocalSlicerProcessor::loadAudioFile (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> r (formats.createReaderFor (f));
    if (r == nullptr || r->lengthInSamples < 256) return false;
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * vs::kMaxSampleSeconds));
    juce::AudioBuffer<float> b (std::min (2, (int) r->numChannels), n);
    if (! r->read (&b, 0, n, 0, true, true)) return false;
    installData (makeSampleData (b, r->sampleRate, f.getFileNameWithoutExtension()), nullptr);
    return true;
}

void VocalSlicerProcessor::setSlices (std::vector<vs::Slice> s)
{
    auto m = getModel();
    if (! m || ! m->audio) return;
    auto nm = std::make_shared<vs::Model>();
    nm->audio = m->audio;
    for (auto& x : s) nm->slices.push_back (vs::sanitise (x, m->audio->size()));
    if ((int) nm->slices.size() > vs::kMaxSlices) nm->slices.resize (vs::kMaxSlices);
    if (nm->slices.empty()) { vs::Slice w; w.start = 0; w.end = m->audio->size(); nm->slices.push_back (w); }
    selectedSlice.store (juce::jlimit (0, (int) nm->slices.size() - 1, selectedSlice.load()));
    setModel (nm);
}

void VocalSlicerProcessor::autoSlice()
{
    auto m = getModel();
    if (! m || ! m->audio || *pSliceMode > 1.5f) return;
    auto& d = *m->audio;
    std::vector<int> mk = *pSliceMode < 0.5f ? vs::detectOnsets (d.mono, d.sr, *pSens) : vs::beatMarkers (d.mono, d.sr, 1 << (juce::roundToInt (pDiv->load()) + 1));
    setSlices (vs::slicesFromMarkers (mk, d.size()));
}

void VocalSlicerProcessor::markManual()
{
    if (auto* p = apvts.getParameter ("slicemode")) p->setValueNotifyingHost (p->convertTo0to1 (2.f));
}

void VocalSlicerProcessor::editSlice (int i, vs::Slice s)
{
    auto m = getModel(); if (! m || i < 0 || i >= (int) m->slices.size()) return;
    auto v = m->slices; v[(size_t) i] = s; setSlices (v); markManual();
}

void VocalSlicerProcessor::addMarker (int pos)
{
    auto m = getModel(); if (! m || (int) m->slices.size() >= vs::kMaxSlices) return;
    pos = vs::snapToZeroCrossing (m->audio->mono, pos, (int) (m->audio->sr * 0.002));
    auto v = m->slices;
    for (size_t i = 0; i < v.size(); ++i)
        if (pos - v[i].start >= 64 && v[i].end - pos >= 64)
        {
            vs::Slice s = v[i]; s.start = pos; v[i].end = pos;
            v.insert (v.begin() + (long) i + 1, s);
            setSlices (v); markManual(); return;
        }
}

void VocalSlicerProcessor::removeMarker (int i)
{
    auto m = getModel(); if (! m || i < 0 || i >= (int) m->slices.size() || m->slices.size() < 2) return;
    auto v = m->slices;
    if (i > 0) v[(size_t) i - 1].end = v[(size_t) i].end;
    v.erase (v.begin() + i);
    setSlices (v); markManual();
}

void VocalSlicerProcessor::moveMarker (int i, int newStart)
{
    auto m = getModel(); if (! m || i < 0 || i >= (int) m->slices.size()) return;
    auto v = m->slices;
    const int lo = i > 0 ? v[(size_t) i - 1].start + 64 : 0, hi = v[(size_t) i].end - 64;
    newStart = juce::jlimit (lo, std::max (lo, hi), vs::snapToZeroCrossing (m->audio->mono, newStart, (int) (m->audio->sr * 0.001)));
    if (i > 0 && v[(size_t) i - 1].end == v[(size_t) i].start) v[(size_t) i - 1].end = newStart;
    v[(size_t) i].start = newStart;
    setSlices (v); markManual();
}

void VocalSlicerProcessor::setSelectedSlice (int i)
{
    auto m = getModel(); if (! m) return;
    selectedSlice.store (juce::jlimit (0, std::max (0, (int) m->slices.size() - 1), i));
    sendChangeMessage();
}

float VocalSlicerProcessor::getSlicePitchHz (int i) const
{
    auto m = getModel(); if (! m || i < 0 || i >= (int) m->slices.size()) return 0.f;
    return vs::slicePitchHz (*m->audio, m->slices[(size_t) i]);
}

void VocalSlicerProcessor::setRootFromSlice (int i)
{
    const float hz = getSlicePitchHz (i);
    if (hz <= 0.f) return;
    const float midi = 69.f + 12.f * std::log2 (hz / 440.f);
    const int root = juce::jlimit (0, 127, juce::roundToInt (midi));
    if (auto* p = apvts.getParameter ("root")) p->setValueNotifyingHost (p->convertTo0to1 ((float) root));
    if (auto* p = apvts.getParameter ("fine")) p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (-100.f, 100.f, -(midi - (float) root) * 100.f)));
}

bool VocalSlicerProcessor::writeSliceMidiFile (const juce::File& f) const
{
    auto m = getModel(); if (! m || m->slices.empty()) return false;
    const double bpm = std::max (20.0, hostBpm.load());
    const int tpq = 960;
    const double sr0 = m->audio->sr;
    auto ticks = [&] (double samples) { return samples / sr0 * bpm / 60.0 * tpq; };
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / bpm)));
    const bool chromatic = *pMode > 0.5f;
    const int t0 = m->slices.front().start;
    if (chromatic)
    {
        const auto& s = m->slices[(size_t) juce::jlimit (0, (int) m->slices.size() - 1, selectedSlice.load())];
        seq.addEvent (juce::MidiMessage::noteOn (1, juce::roundToInt (pRoot->load()), 0.8f), 0);
        seq.addEvent (juce::MidiMessage::noteOff (1, juce::roundToInt (pRoot->load())), ticks (s.end - s.start));
    }
    else
        for (size_t i = 0; i < m->slices.size(); ++i)
        {
            const auto& s = m->slices[i];
            const int note = vs::kSliceBaseNote + (int) i;
            seq.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), ticks (s.start - t0));
            seq.addEvent (juce::MidiMessage::noteOff (1, note), ticks (s.end - t0) - 1.0);
        }
    seq.updateMatchedPairs();
    juce::MidiFile mf; mf.setTicksPerQuarterNote (tpq); mf.addTrack (seq);
    f.deleteFile();
    juce::FileOutputStream out (f);
    return out.openedOk() && mf.writeTo (out);
}

// ------------------------------------------------------------------------------------------------
// presets
int VocalSlicerProcessor::getNumPrograms() { return (int) vsl::getFactoryPresets().size(); }
const juce::String VocalSlicerProcessor::getProgramName (int i) { return vsl::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void VocalSlicerProcessor::setCurrentProgram (int i) { applyFactory (i); }

void VocalSlicerProcessor::applyFactory (int i)
{
    auto& all = vsl::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("mode", (float) p.mode); set ("root", (float) p.root); set ("tune", p.tune); set ("fine", p.fine);
    set ("lock", p.lock ? 1.f : 0.f); set ("formant", p.formant);
    set ("attack", p.attack); set ("decay", p.decay); set ("sustain", p.sustain); set ("release", p.release);
    set ("glide", p.glide); set ("mono", p.mono ? 1.f : 0.f); set ("reverse", p.reverse ? 1.f : 0.f); set ("oneshot", p.oneShot ? 1.f : 0.f);
    set ("velocity", p.velocity); set ("gain", p.gain);
    currentPreset = i; currentPresetName = p.name;
    sendChangeMessage();
}

juce::File VocalSlicerProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Vocal Slicer").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray VocalSlicerProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.vspreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool VocalSlicerProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml())
    {
        // presets hold the sound settings only; slicing parameters belong to the loaded sample
        currentPresetName = clean;
        return xml->writeTo (userPresetDir().getChildFile (clean + ".vspreset"));
    }
    return false;
}
bool VocalSlicerProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".vspreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    // Presets hold the sound settings only: keep the current slicing parameters by writing them into the
    // incoming tree before it is applied, so a preset never triggers a re-slice that would wipe manual markers.
    auto tree = juce::ValueTree::fromXml (*xml);
    for (auto* id : { "slicemode", "sens", "div" })
    {
        auto child = tree.getChildWithProperty ("id", juce::String (id));
        if (! child.isValid()) { child = juce::ValueTree ("PARAM"); child.setProperty ("id", juce::String (id), nullptr); tree.appendChild (child, nullptr); }
        child.setProperty ("value", apvts.getRawParameterValue (id)->load(), nullptr);
    }
    apvts.replaceState (tree);
    currentPresetName = name; return true;
}

// ------------------------------------------------------------------------------------------------
// state: parameters + the sample (embedded as FLAC) + slice list
juce::MemoryBlock VocalSlicerProcessor::encodeAudio (const vs::SampleData& d) const
{
    juce::MemoryBlock block;
    juce::FlacAudioFormat flac;
    auto* mos = new juce::MemoryOutputStream (block, false);
    std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (mos, d.sr, (unsigned) d.numCh, 24, {}, 5));
    if (w == nullptr) { delete mos; return {}; }
    const float* ptrs[2] = { d.ch[0].data(), d.ch[d.numCh > 1 ? 1 : 0].data() };
    w->writeFromFloatArrays (ptrs, d.numCh, d.size());
    w.reset();
    return block;
}

std::shared_ptr<vs::SampleData> VocalSlicerProcessor::decodeAudio (const void* data, size_t size, const juce::String& name) const
{
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (new juce::MemoryInputStream (data, size, false), true));
    if (r == nullptr || r->lengthInSamples < 16) return nullptr;
    const int n = (int) std::min<juce::int64> (r->lengthInSamples, (juce::int64) (r->sampleRate * vs::kMaxSampleSeconds));
    juce::AudioBuffer<float> b (std::min (2, (int) r->numChannels), n);
    if (! r->read (&b, 0, n, 0, true, true)) return nullptr;
    return makeSampleData (b, r->sampleRate, name);
}

void VocalSlicerProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root ("VocalSlicer");
    root.setProperty ("version", 1, nullptr);
    root.setProperty ("presetName", currentPresetName, nullptr);
    root.setProperty ("selected", selectedSlice.load(), nullptr);
    root.addChild (apvts.copyState(), -1, nullptr);
    if (auto m = getModel(); m && m->audio)
    {
        juce::String s;
        for (auto& x : m->slices) s << x.start << "," << x.end << "," << x.fadeInMs << "," << x.fadeOutMs << ";";
        root.setProperty ("slices", s, nullptr);
        root.setProperty ("sampleName", juce::String (m->audio->name), nullptr);
        if (m->audio->isDemo) root.setProperty ("demo", true, nullptr);
        else
        {
            if (! cachedAudioValid) { cachedAudio = encodeAudio (*m->audio); cachedAudioValid = true; }
            if (cachedAudio.getSize() > 0) root.setProperty ("audio", cachedAudio, nullptr);
        }
    }
    juce::MemoryOutputStream out (dest, false);
    root.writeToStream (out);
}

void VocalSlicerProcessor::setStateInformation (const void* data, int size)
{
    auto root = juce::ValueTree::readFromData (data, (size_t) size);
    if (! root.isValid() || ! root.hasType ("VocalSlicer")) return;
    currentPresetName = root.getProperty ("presetName", "Init").toString();
    if (auto st = root.getChildWithName (apvts.state.getType()); st.isValid()) apvts.replaceState (st);

    std::vector<vs::Slice> slices;
    {
        juce::StringArray recs; recs.addTokens (root.getProperty ("slices").toString(), ";", "");
        for (auto& r : recs)
        {
            juce::StringArray f; f.addTokens (r, ",", "");
            if (f.size() < 4) continue;
            vs::Slice s; s.start = f[0].getIntValue(); s.end = f[1].getIntValue(); s.fadeInMs = f[2].getFloatValue(); s.fadeOutMs = f[3].getFloatValue();
            slices.push_back (s);
        }
    }
    std::shared_ptr<vs::SampleData> d;
    if ((bool) root.getProperty ("demo", false)) d = vs::makeDemoVocal (44100.0);
    else if (auto* mb = root["audio"].getBinaryData(); mb != nullptr && mb->getSize() > 0)
    {
        d = decodeAudio (mb->getData(), mb->getSize(), root.getProperty ("sampleName").toString());
        if (d) { cachedAudio = *mb; }
    }
    if (d)
    {
        for (auto& s : slices) s = vs::sanitise (s, d->size());
        if (slices.size() > (size_t) vs::kMaxSlices) slices.resize ((size_t) vs::kMaxSlices);
        installData (d, slices.empty() ? nullptr : &slices);
        cachedAudioValid = ! d->isDemo && cachedAudio.getSize() > 0;
        selectedSlice.store (juce::jlimit (0, std::max (0, (int) getModel()->slices.size() - 1), (int) root.getProperty ("selected", 0)));
    }
}

juce::AudioProcessorEditor* VocalSlicerProcessor::createEditor() { return new VocalSlicerEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalSlicerProcessor(); }
