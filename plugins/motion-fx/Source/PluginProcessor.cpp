#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

namespace
{
const float kHtSpeeds[] = { 0.5f, 2.f / 3.f, 1.f / 3.f, 0.25f };
const float kHtCycles[] = { 1.f, 2.f, 4.f, 8.f };
const float kGlDivs[] = { 1.f, 0.5f, 1.f / 3.f, 0.25f, 1.f / 6.f, 0.125f };
const float kGlRepeats[] = { 0.5f, 0.25f, 0.125f, 0.0625f, 0.03125f };

juce::String lid (int lane, const char* s) { return "l" + juce::String (lane + 1) + s; }
}

juce::StringArray MotionFxProcessor::divisionNames()
{
    juce::StringArray a;
    for (auto& d : motion::divisions()) a.add (d.name);
    return a;
}
juce::StringArray MotionFxProcessor::targetNames()
{
    return { "Volume", "Low-pass", "High-pass", "Band-pass", "Pan", "Width", "Crush", "Drive", "Wobble" };
}
juce::StringArray MotionFxProcessor::glitchNames()
{
    return { "Off", "Repeat", "Reverse", "Tape Stop", "Slow", "Octave Up", "Crush", "Gate", "Filter" };
}

juce::AudioProcessorValueTreeState::ParameterLayout MotionFxProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto msStr = [] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 2) + " s" : juce::String (v, v < 10.f ? 1 : 0) + " ms"; };
    auto hzStr = [] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
    auto id = [] (const juce::String& s) { return juce::ParameterID (s, 1); };
    auto fl = [&] (const juce::String& i, const juce::String& n, NR r, float d, std::function<juce::String (float, int)> f = nullptr)
    {
        auto a = juce::AudioParameterFloatAttributes();
        if (f) a = a.withStringFromValueFunction (f);
        l.add (std::make_unique<APF> (id (i), n, r, d, a));
    };
    auto ch = [&] (const juce::String& i, const juce::String& n, const juce::StringArray& c, int d) { l.add (std::make_unique<APC> (id (i), n, c, d)); };
    auto bl = [&] (const juce::String& i, const juce::String& n, bool d) { l.add (std::make_unique<APB> (id (i), n, d)); };

    // The first 8 show first in Live's Configure list and on Push.
    fl ("l1depth", "Lane 1 Depth", NR (0.f, 1.f), 1.f, pct);
    fl ("l2depth", "Lane 2 Depth", NR (0.f, 1.f), 1.f, pct);
    bl ("htOn", "Half-Time", false);
    fl ("htMix", "Half-Time Mix", NR (0.f, 1.f), 1.f, pct);
    bl ("tapeStop", "Tape Stop", false);
    bl ("glOn", "Glitch", false);
    fl ("glMix", "Glitch Mix", NR (0.f, 1.f), 1.f, pct);
    fl ("output", "Output", NR (-24.f, 12.f, 0.1f), 0.f, [] (float v, int) { return juce::String (v, 1) + " dB"; });

    // ---- shapers
    bl ("shOn", "Shapers", true);
    fl ("shMix", "Shaper Mix", NR (0.f, 1.f), 1.f, pct);
    fl ("smooth", "Shape Smoothing", NR (0.1f, 50.f, 0.01f, 0.4f), 2.f, msStr);
    fl ("xlo", "Low/Mid Crossover", NR (40.f, 1000.f, 1.f, 0.5f), 200.f, hzStr);
    fl ("xhi", "Mid/High Crossover", NR (1000.f, 12000.f, 1.f, 0.5f), 2500.f, hzStr);
    fl ("trig", "Audio Trigger Threshold", NR (-60.f, 0.f, 0.1f), -30.f, [] (float v, int) { return juce::String (v, 1) + " dB"; });
    for (int k = 0; k < motion::kLanes; ++k)
    {
        const juce::String n = "Lane " + juce::String (k + 1) + " ";
        bl (lid (k, "on"), n + "On", k == 0);
        ch (lid (k, "target"), n + "Target", targetNames(), k == 0 ? motion::Volume : k == 1 ? motion::LowPass : k == 2 ? motion::Pan : motion::Crush);
        ch (lid (k, "band"), n + "Band", { "Full", "Low", "Mid", "High" }, 0);
        ch (lid (k, "trigger"), n + "Trigger", { "Sync", "Free", "Audio", "MIDI" }, 0);
        bl (lid (k, "sync"), n + "Sync", true);
        ch (lid (k, "rate"), n + "Rate", divisionNames(), 8);
        fl (lid (k, "hz"), n + "Rate Hz", NR (0.05f, 20.f, 0.001f, 0.4f), 1.f, [] (float v, int) { return juce::String (v, 2) + " Hz"; });
        if (k >= 2) fl (lid (k, "depth"), n + "Depth", NR (0.f, 1.f), 1.f, pct);
        fl (lid (k, "phase"), n + "Phase", NR (0.f, 1.f), 0.f, [] (float v, int) { return juce::String (juce::roundToInt (v * 360.f)) + " deg"; });
        fl (lid (k, "res"), n + "Resonance", NR (0.f, 1.f), 0.3f, pct);
    }

    // ---- half-time
    ch ("htSpeed", "Half-Time Speed", { "1/2", "2/3", "1/3", "1/4" }, 0);
    ch ("htCycle", "Half-Time Cycle", { "1 beat", "2 beats", "1 bar", "2 bars" }, 2);
    ch ("htMode", "Half-Time Mode", { "Tape", "Keep Pitch" }, 0);
    fl ("htSmooth", "Half-Time Smoothing", NR (1.f, 80.f, 0.1f, 0.5f), 12.f, msStr);
    fl ("htTone", "Half-Time Tone", NR (300.f, 20000.f, 1.f, 0.3f), 20000.f, hzStr);
    fl ("tapeTime", "Tape Stop Time", NR (50.f, 3000.f, 1.f, 0.5f), 600.f, msStr);

    // ---- glitch
    ch ("glDiv", "Glitch Step", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3);
    {
        juce::StringArray lens; for (int i = 1; i <= motion::kSteps; ++i) lens.add (juce::String (i));
        ch ("glLen", "Glitch Length", lens, motion::kSteps - 1);
    }
    ch ("glRepeat", "Glitch Repeat Rate", { "1/8", "1/16", "1/32", "1/64", "1/128" }, 2);
    fl ("glCrush", "Glitch Crush", NR (0.f, 1.f), 0.6f, pct);
    fl ("glRes", "Glitch Filter Resonance", NR (0.f, 1.f), 0.5f, pct);
    fl ("glChance", "Glitch Chance", NR (0.f, 1.f), 1.f, pct);
    fl ("glVar", "Glitch Variation", NR (0.f, 1.f), 0.f, pct);
    for (int i = 0; i < motion::kSteps; ++i)
        ch ("s" + juce::String (i + 1), "Glitch Step " + juce::String (i + 1), glitchNames(), 0);
    return l;
}

MotionFxProcessor::MotionFxProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    midiTrig.reserve (256);
    cacheParamPointers();
    for (int k = 0; k < motion::kLanes; ++k) setShape (k, motion::parse (motion::shapeLibrary()[0].points), false);
    applyFactory (0);
}

bool MotionFxProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void MotionFxProcessor::prepareToPlay (double rate, int block)
{
    sr = rate;
    engine.prepare (rate, juce::jmax (16, block));
}

void MotionFxProcessor::setShape (int lane, const motion::Shape& s, bool notifyHost)
{
    lane = juce::jlimit (0, motion::kLanes - 1, lane);
    auto c = s;
    motion::sanitize (c);
    shapes[(size_t) lane] = c;
    engine.tables[lane].render (c);
    ++shapeVersion;
    // drawn shapes aren't parameters: tell the host the state changed so Live marks the set as modified
    if (notifyHost) updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void MotionFxProcessor::cacheParamPointers()
{
    auto P = [this] (const juce::String& i) { auto* p = apvts.getRawParameterValue (i); jassert (p != nullptr); return p; };
    pp.shOn = P ("shOn"); pp.shMix = P ("shMix"); pp.smooth = P ("smooth"); pp.xlo = P ("xlo"); pp.xhi = P ("xhi"); pp.trig = P ("trig");
    for (int k = 0; k < motion::kLanes; ++k)
    {
        auto& L = pp.lane[(size_t) k];
        L.on = P (lid (k, "on")); L.target = P (lid (k, "target")); L.band = P (lid (k, "band")); L.trigger = P (lid (k, "trigger"));
        L.sync = P (lid (k, "sync")); L.rate = P (lid (k, "rate")); L.hz = P (lid (k, "hz")); L.depth = P (lid (k, "depth"));
        L.phase = P (lid (k, "phase")); L.res = P (lid (k, "res"));
    }
    pp.htOn = P ("htOn"); pp.htMix = P ("htMix"); pp.tapeStop = P ("tapeStop"); pp.htSpeed = P ("htSpeed"); pp.htCycle = P ("htCycle");
    pp.htMode = P ("htMode"); pp.htSmooth = P ("htSmooth"); pp.htTone = P ("htTone"); pp.tapeTime = P ("tapeTime");
    pp.glOn = P ("glOn"); pp.glMix = P ("glMix"); pp.glDiv = P ("glDiv"); pp.glLen = P ("glLen"); pp.glRepeat = P ("glRepeat");
    pp.glCrush = P ("glCrush"); pp.glRes = P ("glRes"); pp.glChance = P ("glChance"); pp.glVar = P ("glVar");
    for (int i = 0; i < motion::kSteps; ++i) pp.steps[(size_t) i] = P ("s" + juce::String (i + 1));
    pp.output = P ("output");
}

motion::Params MotionFxProcessor::readParams()
{
    // parameter pointers are cached once in the constructor: no String building or lookups per block
    auto v = [] (std::atomic<float>* a) { return a->load (std::memory_order_relaxed); };
    auto b = [&v] (std::atomic<float>* a) { return v (a) > 0.5f; };
    motion::Params p;
    p.shaperOn = b (pp.shOn); p.shaperMix = v (pp.shMix); p.smoothMs = v (pp.smooth);
    p.xoverLo = v (pp.xlo); p.xoverHi = v (pp.xhi); p.trigThreshDb = v (pp.trig);
    const int nd = (int) motion::divisions().size();
    for (int k = 0; k < motion::kLanes; ++k)
    {
        auto& L = p.lane[(size_t) k];
        const auto& q = pp.lane[(size_t) k];
        L.on = b (q.on);
        L.target = juce::jlimit (0, motion::NumTargets - 1, (int) v (q.target));
        L.band = juce::jlimit (0, 3, (int) v (q.band));
        L.trigger = juce::jlimit (0, 3, (int) v (q.trigger));
        L.sync = b (q.sync);
        L.beats = motion::divisions()[(size_t) juce::jlimit (0, nd - 1, (int) v (q.rate))].beats;
        L.hz = v (q.hz);
        L.depth = v (q.depth);
        L.phase = v (q.phase);
        L.res = v (q.res);
    }
    p.htOn = b (pp.htOn); p.htMix = v (pp.htMix); p.tapeStop = b (pp.tapeStop);
    p.htSpeed = kHtSpeeds[juce::jlimit (0, 3, (int) v (pp.htSpeed))];
    p.htCycleBeats = kHtCycles[juce::jlimit (0, 3, (int) v (pp.htCycle))];
    p.htMode = juce::jlimit (0, 1, (int) v (pp.htMode));
    p.htSmoothMs = v (pp.htSmooth); p.htTone = v (pp.htTone); p.tapeStopMs = v (pp.tapeTime);
    p.glOn = b (pp.glOn); p.glMix = v (pp.glMix);
    p.glStepBeats = kGlDivs[juce::jlimit (0, 5, (int) v (pp.glDiv))];
    p.glLength = juce::jlimit (1, motion::kSteps, (int) v (pp.glLen) + 1);
    p.glRepeatBeats = kGlRepeats[juce::jlimit (0, 4, (int) v (pp.glRepeat))];
    p.glCrush = v (pp.glCrush); p.glFilterRes = v (pp.glRes); p.glChance = v (pp.glChance); p.glVariation = v (pp.glVar);
    for (int i = 0; i < motion::kSteps; ++i)
        p.glSteps[(size_t) i] = juce::jlimit (0, motion::NumGlitchFx - 1, (int) v (pp.steps[(size_t) i]));
    p.outDb = v (pp.output);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) p.bpm = *bpm;
            if (auto q = pos->getPpqPosition()) p.ppq = *q;
            p.hostPlaying = pos->getIsPlaying();
        }
    return p;
}

void MotionFxProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels(), getTotalNumInputChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch == 0 || n == 0) { midi.clear(); return; }

    midiTrig.clear();
    for (const auto m : midi)
        if (m.getMessage().isNoteOn() && midiTrig.size() < midiTrig.capacity())
            midiTrig.push_back (m.samplePosition);
    midi.clear();

    const auto p = readParams();
    hostBpm.store (p.bpm);
    engine.process (buf.getWritePointer (0), ch > 1 ? buf.getWritePointer (1) : nullptr, n, p,
                    midiTrig.data(), (int) midiTrig.size());

    float peak = 0.f;
    for (int c = 0; c < ch; ++c) peak = juce::jmax (peak, buf.getMagnitude (c, 0, n));
    if (! std::isfinite (peak) || peak > 64.f)
    {   // safety net: never emit NaN/Inf or a runaway; rebuild DSP state
        buf.clear();
        engine.reset();
        peak = 0.f;
    }
    outLevel.store (peak);
}

// ---- presets & state ----
int MotionFxProcessor::getNumPrograms() { return (int) motionfx::factoryPresets().size(); }
const juce::String MotionFxProcessor::getProgramName (int i) { return motionfx::factoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void MotionFxProcessor::setCurrentProgram (int i) { applyFactory (i); }

void MotionFxProcessor::applyFactory (int i)
{
    auto& all = motionfx::factoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    const auto& pr = all[(size_t) i];
    for (auto& kv : pr.values)
        if (auto* q = apvts.getParameter (kv.first)) q->setValueNotifyingHost (q->convertTo0to1 (kv.second));
    for (int k = 0; k < motion::kLanes; ++k)
        setShape (k, motion::parse (pr.shapes[(size_t) k] ? pr.shapes[(size_t) k] : motion::shapeLibrary()[0].points), false);
    currentPreset = i; currentPresetName = pr.name;
}

void MotionFxProcessor::writeShapesToState (juce::ValueTree& s) const
{
    juce::ValueTree sh ("SHAPES");
    for (int k = 0; k < motion::kLanes; ++k)
        sh.setProperty ("l" + juce::String (k + 1), juce::String (motion::serialize (shapes[(size_t) k])), nullptr);
    auto old = s.getChildWithName ("SHAPES");
    if (old.isValid()) s.removeChild (old, nullptr);
    s.appendChild (sh, nullptr);
}

void MotionFxProcessor::readShapesFromState (const juce::ValueTree& s)
{
    auto sh = s.getChildWithName ("SHAPES");
    for (int k = 0; k < motion::kLanes; ++k)
    {
        const auto txt = sh.isValid() ? sh.getProperty ("l" + juce::String (k + 1)).toString() : juce::String();
        setShape (k, motion::parse (txt.isNotEmpty() ? txt.toStdString() : std::string (motion::shapeLibrary()[0].points)), false);
    }
}

juce::File MotionFxProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Motion FX").getChildFile ("Presets");
    d.createDirectory();
    return d;
}
juce::StringArray MotionFxProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.mfxpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true);
    return a;
}
bool MotionFxProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto s = apvts.copyState();
    writeShapesToState (s);
    if (auto xml = s.createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".mfxpreset")); }
    return false;
}
bool MotionFxProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".mfxpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    auto s = juce::ValueTree::fromXml (*xml);
    readShapesFromState (s);
    apvts.replaceState (s);
    currentPresetName = name;
    return true;
}

void MotionFxProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    writeShapesToState (s);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void MotionFxProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            readShapesFromState (s);
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* MotionFxProcessor::createEditor() { return new MotionFxEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MotionFxProcessor(); }
