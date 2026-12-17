#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

static const float kBarBeats[] = { 1.f, 2.f, 4.f, 8.f, 16.f, 32.f };

juce::AudioProcessorValueTreeState::ParameterLayout RiserImpactProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto pctA = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct);
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto attr = [] (const char* label) { return juce::AudioParameterFloatAttributes().withLabel (label); };
    // The first 8 are the ones Live shows first in Configure mode / Push.
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("mode"), "Mode",
        juce::StringArray { "Riser", "Downlifter", "Impact", "Braam", "Build-up" }, 0));
    l.add (std::make_unique<APF> (id ("length"), "Length", NR (0.1f, 32.f, 0.01f, 0.45f), 4.f, attr ("s")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("sync"), "Tempo Sync", true));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("bars"), "Sync Length",
        juce::StringArray { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars", "8 bars" }, 3));
    l.add (std::make_unique<APF> (id ("tension"), "Tension", NR (0.f, 1.f), 0.5f, pctA));
    l.add (std::make_unique<APF> (id ("curve"), "Curve", NR (1.f, 4.f, 0.01f), 2.f, attr ("")));
    l.add (std::make_unique<APF> (id ("tone"), "Tone", NR (0.f, 1.f), 0.5f, pctA));
    l.add (std::make_unique<APF> (id ("noise"), "Noise", NR (0.f, 1.f), 0.8f, pctA));
    l.add (std::make_unique<APF> (id ("cutlo"), "Filter Low", NR (40.f, 4000.f, 1.f, 0.4f), 200.f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("cuthi"), "Filter High", NR (500.f, 20000.f, 1.f, 0.4f), 12000.f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("reso"), "Resonance", NR (0.f, 1.f), 0.3f, pctA));
    l.add (std::make_unique<APF> (id ("width"), "Width", NR (0.f, 1.f), 0.7f, pctA));
    l.add (std::make_unique<APF> (id ("drive"), "Drive", NR (0.f, 1.f), 0.2f, pctA));
    l.add (std::make_unique<APF> (id ("detune"), "Detune", NR (0.f, 1.f), 0.3f, pctA));
    l.add (std::make_unique<APF> (id ("sub"), "Sub", NR (0.f, 1.f), 0.5f, pctA));
    l.add (std::make_unique<APF> (id ("decay"), "Impact Decay", NR (0.1f, 10.f, 0.01f, 0.5f), 2.5f, attr ("s")));
    l.add (std::make_unique<APF> (id ("input"), "Input Sweep", NR (0.f, 1.f), 1.f, pctA));
    l.add (std::make_unique<APF> (id ("revmix"), "Reverb Mix", NR (0.f, 1.f), 0.15f, pctA));
    l.add (std::make_unique<APF> (id ("revsize"), "Reverb Size", NR (0.f, 1.f), 0.5f, pctA));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, attr ("dB")));
    return l;
}

RiserImpactProcessor::RiserImpactProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto get = [this] (const char* s) { return apvts.getRawParameterValue (s); };
    pMode = get ("mode"); pLen = get ("length"); pSync = get ("sync"); pBars = get ("bars"); pTension = get ("tension");
    pCurve = get ("curve"); pTone = get ("tone"); pNoise = get ("noise"); pCutLo = get ("cutlo"); pCutHi = get ("cuthi");
    pReso = get ("reso"); pWidth = get ("width"); pDrive = get ("drive"); pDetune = get ("detune"); pSub = get ("sub");
    pDecay = get ("decay"); pInput = get ("input"); pRevMix = get ("revmix"); pRevSize = get ("revsize"); pOut = get ("output");
}

bool RiserImpactProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono()) return false;
    auto i = l.getMainInputChannelSet();
    return i.isDisabled() || i == o;
}

ri::Params RiserImpactProcessor::readParams() const
{
    ri::Params p;
    p.mode = juce::jlimit (0, (int) ri::NumModes - 1, juce::roundToInt (pMode->load()));
    float len = pLen->load();
    if (pSync->load() > 0.5f)
    {
        const int b = juce::jlimit (0, 5, juce::roundToInt (pBars->load()));
        len = (float) (kBarBeats[b] * 60.0 / juce::jmax (20.0, bpm));
    }
    p.lengthSec = juce::jlimit (0.1f, 64.f, len);
    p.tension = pTension->load(); p.curve = pCurve->load(); p.tone = pTone->load(); p.noise = pNoise->load();
    p.cutLo = pCutLo->load(); p.cutHi = juce::jmax (p.cutLo + 50.f, pCutHi->load());
    p.reso = pReso->load(); p.width = pWidth->load(); p.drive = pDrive->load(); p.detune = pDetune->load();
    p.sub = pSub->load(); p.decay = pDecay->load(); p.inputAmt = pInput->load();
    return p;
}

void RiserImpactProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    engine.prepare (rate);
    reverb.reset();
    sOut.reset (rate, 0.03);
    sOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    cur = readParams();
}

void RiserImpactProcessor::renderSegment (juce::AudioBuffer<float>& buf, int start, int count, bool hasInput, bool mono)
{
    const int nch = buf.getNumChannels();
    while (count > 0)
    {
        const int c = juce::jmin (count, kChunk);
        float* d0 = buf.getWritePointer (0, start);
        float* d1 = (nch > 1) ? buf.getWritePointer (1, start) : nullptr;
        if (hasInput)
            engine.fx.process (d0, d1, c, engine.getSweep (cur), engine.isActive(), cur.inputAmt, sr);
        if (engine.isActive())
        {
            std::fill (tmpL, tmpL + c, 0.f); std::fill (tmpR, tmpR + c, 0.f);
            engine.process (tmpL, tmpR, c, cur);
            if (mono) for (int i = 0; i < c; ++i) d0[i] += 0.5f * (tmpL[i] + tmpR[i]);
            else for (int i = 0; i < c; ++i) { d0[i] += tmpL[i]; if (d1 != nullptr) d1[i] += tmpR[i]; }
        }
        start += c; count -= c;
    }
}

void RiserImpactProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (n < 1 || nch < 1) { midi.clear(); return; }

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm()) bpm = *b;
    const bool hasInput = getTotalNumInputChannels() > 0;
    if (! hasInput) buf.clear();
    for (int c = 2; c < nch; ++c) buf.clear (c, 0, n);
    const bool mono = nch == 1;
    cur = readParams();

    if (fireRequested.exchange (false)) engine.noteOn (60, 1.f, cur);

    int pos = 0;
    for (const auto meta : midi)
    {
        const int ts = juce::jlimit (pos, n, meta.samplePosition);
        if (ts > pos) { renderSegment (buf, pos, ts - pos, hasInput, mono); pos = ts; }
        const auto m = meta.getMessage();
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), cur);
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    }
    if (pos < n) renderSegment (buf, pos, n - pos, hasInput, mono);
    midi.clear();

    // reverb on the whole bus
    const float rm = pRevMix->load();
    if (rm > 0.001f || engine.isActive())
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.3f + 0.69f * pRevSize->load(); rp.damping = 0.45f; rp.width = 1.f; rp.freezeMode = 0.f;
        rp.wetLevel = rm * 0.7f; rp.dryLevel = 1.f - rm * 0.35f;
        reverb.setParameters (rp);
        if (mono) reverb.processMono (buf.getWritePointer (0), n);
        else reverb.processStereo (buf.getWritePointer (0), buf.getWritePointer (1), n);
    }

    sOut.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    float peak = 0.f, chk = 0.f;
    for (int i = 0; i < n; ++i)
    {
        const float g = sOut.getNextValue();
        for (int c = 0; c < juce::jmin (2, nch); ++c)
        {
            float* d = buf.getWritePointer (c);
            d[i] *= g; peak = juce::jmax (peak, std::abs (d[i])); chk += d[i] * 0.f;
        }
    }
    if (! std::isfinite (chk) || ! std::isfinite (peak))
    {   // safety net: never emit NaN/Inf; rebuild DSP state
        buf.clear();
        engine.prepare (sr);
        reverb.reset();
        peak = 0.f;
    }
    outLevel.store (peak); progress.store (engine.getProgress()); sweepNow.store (engine.getSweep (cur));
}

// ---- presets & state ----
int RiserImpactProcessor::getNumPrograms() { return (int) ri::getFactoryPresets().size(); }
const juce::String RiserImpactProcessor::getProgramName (int i) { return ri::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void RiserImpactProcessor::setCurrentProgram (int i) { applyFactory (i); }

void RiserImpactProcessor::applyFactory (int i)
{
    auto& all = ri::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("mode", (float) p.mode); set ("sync", p.sync ? 1.f : 0.f); set ("bars", (float) p.bars); set ("length", p.length);
    set ("tension", p.tension); set ("curve", p.curve); set ("tone", p.tone); set ("noise", p.noise);
    set ("cutlo", p.cutLo); set ("cuthi", p.cutHi); set ("reso", p.reso); set ("width", p.width); set ("drive", p.drive);
    set ("detune", p.detune); set ("sub", p.sub); set ("decay", p.decay); set ("revmix", p.revMix); set ("revsize", p.revSize);
    set ("input", p.input); set ("output", p.output);
    currentPreset = i; currentPresetName = p.name;
}

juce::File RiserImpactProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Riser and Impact").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray RiserImpactProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.ripreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool RiserImpactProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".ripreset")); }
    return false;
}
bool RiserImpactProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".ripreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void RiserImpactProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void RiserImpactProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* RiserImpactProcessor::createEditor() { return new RiserImpactEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RiserImpactProcessor(); }
