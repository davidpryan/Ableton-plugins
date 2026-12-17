#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

const juce::StringArray& EchoLabProcessor::noteNames()
{
    static juce::StringArray n = [] { juce::StringArray a; for (auto& d : echo::divisions()) a.add (d.name); return a; }();
    return n;
}

juce::AudioProcessorValueTreeState::ParameterLayout EchoLabProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto msStr = [] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 2) + " s" : juce::String (juce::roundToInt (v)) + " ms"; };
    auto hzStr = [] (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
    auto stStr = [] (float v, int) { return (v > 0.f ? "+" : "") + juce::String (v, 1) + " st"; };
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto fl = [&] (const char* i, const char* n, NR r, float d, std::function<juce::String (float, int)> f = nullptr)
    {
        auto a = juce::AudioParameterFloatAttributes();
        if (f) a = a.withStringFromValueFunction (f);
        l.add (std::make_unique<APF> (id (i), n, r, d, a));
    };

    // Order matters: the first 8 appear first in Live's Configure mode and on Push.
    fl ("mix", "Mix", NR (0.f, 1.f), 0.3f, pct);
    fl ("feedback", "Feedback", NR (0.f, 1.1f), 0.4f, [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; });
    fl ("time", "Time", NR (1.f, 2000.f, 0.1f, 0.4f), 350.f, msStr);
    l.add (std::make_unique<APC> (id ("note"), "Note", noteNames(), 5));
    l.add (std::make_unique<APB> (id ("sync"), "Sync", true));
    fl ("highcut", "High Cut", NR (500.f, 20000.f, 1.f, 0.35f), 9000.f, hzStr);
    fl ("lowcut", "Low Cut", NR (20.f, 2000.f, 1.f, 0.4f), 80.f, hzStr);
    fl ("drive", "Drive", NR (0.f, 1.f), 0.25f, pct);

    l.add (std::make_unique<APC> (id ("style"), "Style", juce::StringArray { "Digital", "Tape", "BBD", "Analog" }, 1));
    l.add (std::make_unique<APC> (id ("mode"), "Mode", juce::StringArray { "Stereo", "Ping-Pong", "Dual", "Rhythm", "Multi-Tap", "Space Echo", "Dub" }, 0));
    {
        juce::StringArray pn; for (auto& r : echo::rhythmPatterns()) pn.add (r.name);
        l.add (std::make_unique<APC> (id ("pattern"), "Rhythm Pattern", pn, 0));
    }
    fl ("ratio", "Right Ratio", NR (0.25f, 4.f, 0.001f, 0.5f), 1.5f, [] (float v, int) { return "x" + juce::String (v, 2); });
    fl ("age", "Age", NR (0.f, 1.f), 0.3f, pct);
    fl ("moddepth", "Mod Depth", NR (0.f, 1.f), 0.2f, pct);
    fl ("modrate", "Mod Rate", NR (0.05f, 8.f, 0.01f, 0.5f), 0.6f, [] (float v, int) { return juce::String (v, 2) + " Hz"; });
    fl ("width", "Width", NR (0.f, 1.5f), 1.f, pct);
    fl ("duck", "Duck", NR (0.f, 1.f), 0.f, pct);
    fl ("duckrel", "Duck Release", NR (20.f, 1500.f, 1.f, 0.5f), 250.f, msStr);
    l.add (std::make_unique<APB> (id ("freeze"), "Freeze", false));
    fl ("pitch", "Pitch", NR (-24.f, 24.f, 0.01f), 0.f, stStr);
    l.add (std::make_unique<APB> (id ("reverse"), "Reverse", false));
    fl ("random", "Random", NR (0.f, 1.f), 0.f, pct);
    fl ("glitch", "Glitch", NR (0.f, 1.f), 0.f, pct);
    l.add (std::make_unique<APB> (id ("gate"), "Gate", false));
    {
        juce::StringArray gd { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
        l.add (std::make_unique<APC> (id ("gatediv"), "Gate Division", gd, 3));
    }
    l.add (std::make_unique<APC> (id ("gatelen"), "Gate Length", juce::StringArray { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16" }, 15));
    fl ("gatedepth", "Gate Depth", NR (0.f, 1.f), 1.f, pct);
    fl ("gateatk", "Gate Attack", NR (0.5f, 50.f, 0.1f, 0.5f), 2.f, msStr);
    fl ("gaterel", "Gate Release", NR (0.5f, 200.f, 0.1f, 0.5f), 15.f, msStr);
    l.add (std::make_unique<APC> (id ("gatetarget"), "Gate Target", juce::StringArray { "Send", "Wet" }, 0));
    for (int i = 1; i <= 16; ++i)
        l.add (std::make_unique<APB> (id (("g" + juce::String (i)).toRawUTF8()), "Gate Step " + juce::String (i), (i - 1) % 4 == 0));
    fl ("output", "Output", NR (-24.f, 12.f, 0.1f), 0.f, [] (float v, int) { return juce::String (v, 1) + " dB"; });

    // ---- wave 2: multi-tap, space echo, frequency-shift echo, dub, vocal throws
    l.add (std::make_unique<APF> (id ("taps"), "Taps", NR (2.f, 8.f, 1.f), 4.f, juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); })));
    fl ("tapspread", "Tap Spread", NR (0.f, 1.f), 0.f, pct);
    fl ("taptilt", "Tap Tilt", NR (-1.f, 1.f), 0.f, [] (float v, int) { return (v > 0.f ? "+" : "") + juce::String (juce::roundToInt (v * 100.f)) + " %"; });
    l.add (std::make_unique<APB> (id ("head1"), "Head 1", true));
    l.add (std::make_unique<APB> (id ("head2"), "Head 2", true));
    l.add (std::make_unique<APB> (id ("head3"), "Head 3", false));
    fl ("spaceverb", "Space Reverb", NR (0.f, 1.f), 0.25f, pct);
    fl ("shift", "Freq Shift", NR (-1000.f, 1000.f, 0.1f, 0.5f, true), 0.f, [] (float v, int) { return (v > 0.f ? "+" : "") + juce::String (juce::roundToInt (v)) + " Hz"; });
    fl ("dubfreq", "Dub Filter", NR (80.f, 8000.f, 1.f, 0.35f), 1200.f, hzStr);
    fl ("dubres", "Dub Resonance", NR (0.f, 1.f), 0.35f, pct);
    l.add (std::make_unique<APB> (id ("throw"), "Throw", false));
    l.add (std::make_unique<APB> (id ("throwonly"), "Throw Only", false));
    fl ("throwlen", "Throw Length", NR (50.f, 4000.f, 1.f, 0.45f), 1000.f, msStr);
    fl ("throwlevel", "Throw Boost", NR (0.f, 12.f, 0.1f), 0.f, [] (float v, int) { return "+" + juce::String (v, 1) + " dB"; });
    fl ("throwfb", "Throw Feedback", NR (0.f, 1.1f), 0.6f, pct);
    return l;
}

EchoLabProcessor::EchoLabProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    // Cache raw parameter pointers once: readParams() runs on the audio thread and must not do
    // string lookups or build juce::Strings (heap allocation) every block.
    for (int i = 0; i < kNumRaw; ++i) { raw[(size_t) i] = apvts.getRawParameterValue (kRawIds[i]); jassert (raw[(size_t) i] != nullptr); }
    for (int i = 0; i < 16; ++i) gateStepParams[(size_t) i] = apvts.getRawParameterValue ("g" + juce::String (i + 1));
}

bool EchoLabProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void EchoLabProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    engine.prepare (rate);
}

double EchoLabProcessor::getTailLengthSeconds() const
{
    const double fb = (double) *apvts.getRawParameterValue ("feedback");
    const bool sync = *apvts.getRawParameterValue ("sync") > 0.5f;
    const double t = sync ? (double) echo::divisions()[(size_t) juce::jlimit (0, 13, (int) *apvts.getRawParameterValue ("note"))].beats * 60.0 / juce::jmax (30.0, hostBpm.load())
                          : (double) *apvts.getRawParameterValue ("time") * 0.001;
    if (fb >= 0.98 || *apvts.getRawParameterValue ("freeze") > 0.5f) return 30.0;
    return juce::jlimit (0.5, 30.0, juce::jmin (4.0, t * 3.0) * std::ceil (std::log (0.001) / std::log (juce::jmax (0.05, fb))));
}

echo::Params EchoLabProcessor::readParams()
{
   #define v(id) raw[checkedIndex<rawIndex (id)>()]->load()
    echo::Params p;
    p.timeMs = v ("time"); p.sync = v ("sync") > 0.5f;
    p.beats = echo::divisions()[(size_t) juce::jlimit (0, 13, (int) v ("note"))].beats;
    p.feedback = v ("feedback"); p.mix = v ("mix"); p.outDb = v ("output");
    p.style = juce::jlimit (0, 3, (int) v ("style")); p.mode = juce::jlimit (0, 6, (int) v ("mode"));
    p.pattern = juce::jlimit (0, 7, (int) v ("pattern")); p.ratio = v ("ratio");
    p.lowcut = v ("lowcut"); p.highcut = v ("highcut"); p.drive = v ("drive"); p.age = v ("age");
    p.modRate = v ("modrate"); p.modDepth = v ("moddepth"); p.width = v ("width");
    p.duck = v ("duck"); p.duckRelMs = v ("duckrel"); p.freeze = v ("freeze") > 0.5f;
    p.pitch = v ("pitch"); p.reverse = v ("reverse") > 0.5f; p.random = v ("random"); p.glitch = v ("glitch");
    p.taps = juce::jlimit (2, 8, juce::roundToInt (v ("taps"))); p.tapSpread = v ("tapspread"); p.tapTilt = v ("taptilt");
    p.heads = (v ("head1") > 0.5f ? 1 : 0) | (v ("head2") > 0.5f ? 2 : 0) | (v ("head3") > 0.5f ? 4 : 0);
    p.spaceVerb = v ("spaceverb"); p.shiftHz = v ("shift"); p.dubFreq = v ("dubfreq"); p.dubRes = v ("dubres");
    p.throwHeld = v ("throw") > 0.5f; p.throwOnly = v ("throwonly") > 0.5f; p.throwMs = v ("throwlen");
    p.throwDb = v ("throwlevel"); p.throwFb = v ("throwfb");
    p.gateOn = v ("gate") > 0.5f;
    static const float gateBeats[] = { 1.f, 0.5f, 1.f / 3.f, 0.25f, 1.f / 6.f, 0.125f };
    p.gateBeats = gateBeats[juce::jlimit (0, 5, (int) v ("gatediv"))];
    p.gateLen = juce::jlimit (1, 16, (int) v ("gatelen") + 1);
    p.gateDepth = v ("gatedepth"); p.gateAtkMs = v ("gateatk"); p.gateRelMs = v ("gaterel");
    p.gateTarget = (int) v ("gatetarget");
    uint32_t bits = 0;
    for (int i = 0; i < 16; ++i)
        if (gateStepParams[(size_t) i]->load() > 0.5f) bits |= (1u << i);
    p.gateBits = bits;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) p.bpm = *b;
            if (auto q = pos->getPpqPosition()) p.ppq = *q;
            p.hostPlaying = pos->getIsPlaying();
        }
   #undef v
    return p;
}

void EchoLabProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch == 0 || n == 0) return;

    if (resetRequested.exchange (false)) engine.reset();   // requested by a preset load on the message thread
    const auto p = readParams();
    hostBpm.store (p.bpm);
    const float inPeak = buf.getMagnitude (0, 0, n);

    auto* l = buf.getWritePointer (0);
    auto* r = ch > 1 ? buf.getWritePointer (1) : nullptr;
    engine.process (l, r, n, p);
    gateStep.store (engine.currentGateStep());

    float peak = 0.f, chk = 0.f;
    for (int c = 0; c < ch; ++c)
    {
        auto* d = buf.getReadPointer (c);
        for (int i = 0; i < n; ++i) { peak = juce::jmax (peak, std::abs (d[i])); chk += d[i] * 0.f; }
    }
    if (! std::isfinite (peak) || ! std::isfinite (chk) || peak > 64.f)
    {   // safety net: never emit NaN/Inf or a runaway; rebuild DSP state
        buf.clear();
        engine.reset();
        peak = 0.f;
    }
    inLevel.store (inPeak); outLevel.store (peak);
}

// ---- presets & state ----
int EchoLabProcessor::getNumPrograms() { return (int) echolab::factoryPresets().size(); }
const juce::String EchoLabProcessor::getProgramName (int i) { return echolab::factoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void EchoLabProcessor::setCurrentProgram (int i) { applyFactory (i); }

void EchoLabProcessor::applyFactory (int i)
{
    auto& all = echolab::factoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    // reset everything to defaults first so a preset only has to list what it changes
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& kv : all[(size_t) i].values)
        if (auto* q = apvts.getParameter (kv.first)) q->setValueNotifyingHost (q->convertTo0to1 (kv.second));
    currentPreset = i; currentPresetName = all[(size_t) i].name;
    resetRequested = true;   // the engine is reset on the audio thread (not here: that raced processBlock)
}

juce::File EchoLabProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Echo Lab").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray EchoLabProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.elpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool EchoLabProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".elpreset")); }
    return false;
}
bool EchoLabProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".elpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml)); currentPresetName = name; return true;
}

void EchoLabProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    s.setProperty ("presetIndex", currentPreset, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void EchoLabProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) s.getProperty ("presetIndex", 0));
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* EchoLabProcessor::createEditor() { return new EchoLabEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EchoLabProcessor(); }
