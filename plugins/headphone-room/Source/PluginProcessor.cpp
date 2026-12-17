#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

juce::AudioProcessorValueTreeState::ParameterLayout HeadphoneRoomProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto suffix = [] (const char* unit, int dec) { return juce::AudioParameterFloatAttributes().withStringFromValueFunction ([unit, dec] (float v, int) { return juce::String (v, dec) + unit; }); };
    auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; });
    juce::StringArray phones, roomNames, targets;
    for (auto& p : hr::profiles()) phones.add (p.name);
    for (auto& r : hr::rooms()) roomNames.add (r.name);
    for (int i = 0; i < hr::kNumTargets; ++i) targets.add (hr::targetName (i));

    // Order matters: the first 8 appear first in Live's Configure mode and on Push.
    l.add (std::make_unique<APC> (id ("mode"), "Spatial Mode", juce::StringArray { "Off", "Crossfeed", "Speaker Room" }, 2));
    l.add (std::make_unique<APC> (id ("phone"), "Headphone", phones, 0));
    l.add (std::make_unique<APF> (id ("amount"), "Correction", NR (0.f, 1.f, 0.01f), 1.f, pct));
    l.add (std::make_unique<APF> (id ("xfeed"), "Crossfeed", NR (0.f, 1.f, 0.01f), 0.4f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                                  {
                                      const float g = hr::Crossfeed::feedGain (v);
                                      return g <= 0.f ? juce::String ("Off") : juce::String (20.f * std::log10 (g / (1.f - g)), 1) + " dB";
                                  })));
    l.add (std::make_unique<APC> (id ("room"), "Room", roomNames, 1));
    l.add (std::make_unique<APF> (id ("mix"), "Room Mix", NR (0.f, 1.f, 0.01f), 0.35f, pct));
    l.add (std::make_unique<APF> (id ("angle"), "Speaker Angle", NR (15.f, 45.f, 0.5f), 30.f, suffix (" deg", 1)));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-12.f, 12.f, 0.1f), 0.f, suffix (" dB", 1)));
    l.add (std::make_unique<APF> (id ("distance"), "Speaker Distance", NR (0.6f, 3.f, 0.05f), 1.4f, suffix (" m", 2)));
    l.add (std::make_unique<APF> (id ("xcut"), "Crossfeed Cutoff", NR (300.f, 1200.f, 10.f, 0.6f), 700.f, suffix (" Hz", 0)));
    l.add (std::make_unique<APC> (id ("target"), "Target", targets, 0));
    l.add (std::make_unique<APF> (id ("bass"), "Bass", NR (-6.f, 6.f, 0.1f), 0.f, suffix (" dB", 1)));
    l.add (std::make_unique<APF> (id ("presence"), "Presence", NR (-6.f, 6.f, 0.1f), 0.f, suffix (" dB", 1)));
    l.add (std::make_unique<APF> (id ("air"), "Air", NR (-6.f, 6.f, 0.1f), 0.f, suffix (" dB", 1)));
    l.add (std::make_unique<APB> (id ("headroom"), "Auto Headroom", true));
    l.add (std::make_unique<APB> (id ("mono"), "Mono", false));
    l.add (std::make_unique<APB> (id ("swap"), "Swap L/R", false));
    l.add (std::make_unique<APB> (id ("bypass"), "Bypass", false));
    return l;
}

HeadphoneRoomProcessor::HeadphoneRoomProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto raw = [this] (const char* i) { return apvts.getRawParameterValue (i); };
    pMode = raw ("mode"); pPhone = raw ("phone"); pAmount = raw ("amount"); pTarget = raw ("target");
    pXfeed = raw ("xfeed"); pXcut = raw ("xcut"); pRoom = raw ("room"); pAngle = raw ("angle"); pDist = raw ("distance"); pMix = raw ("mix");
    pBass = raw ("bass"); pPresence = raw ("presence"); pAir = raw ("air"); pHeadroom = raw ("headroom"); pOutput = raw ("output");
    pMono = raw ("mono"); pSwap = raw ("swap"); pBypass = raw ("bypass");
}

bool HeadphoneRoomProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono()) return false;
    return o == l.getMainInputChannelSet();
}

void HeadphoneRoomProcessor::prepareToPlay (double rate, int block)
{
    engine.prepare (rate, block);
    dry.setSize (2, std::max (1, block));
}

hr::Settings HeadphoneRoomProcessor::settings() const
{
    hr::Settings s;
    s.mode = (hr::Mode) juce::jlimit (0, 2, (int) pMode->load());
    s.corr.profile = (int) pPhone->load();
    s.corr.amount = pAmount->load();
    s.corr.target = (int) pTarget->load();
    s.corr.bassDb = pBass->load(); s.corr.presenceDb = pPresence->load(); s.corr.airDb = pAir->load();
    s.xfeedAmount = pXfeed->load(); s.xfeedCutoff = pXcut->load();
    s.room.room = (int) pRoom->load(); s.room.angleDeg = pAngle->load(); s.room.distance = pDist->load(); s.room.mix = pMix->load();
    s.autoHeadroom = pHeadroom->load() > 0.5f;
    s.outputDb = pOutput->load();
    s.mono = pMono->load() > 0.5f; s.swap = pSwap->load() > 0.5f;
    return s;
}

void HeadphoneRoomProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = buf.getNumChannels();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buf.clear (c, 0, n);
    if (ch == 0 || n == 0) return;
    if (pBypass->load() > 0.5f) { ui.peakL = buf.getMagnitude (0, 0, n); ui.peakR = buf.getMagnitude (ch - 1, 0, n); return; }

    float* L = buf.getWritePointer (0);
    if (ch > 1)
    {
        engine.process (L, buf.getWritePointer (1), n, settings());
    }
    else
    {
        // mono track: run the engine in stereo and fold back down
        if (dry.getNumSamples() < n) dry.setSize (2, n, false, false, true);
        dry.copyFrom (0, 0, buf, 0, 0, n); dry.copyFrom (1, 0, buf, 0, 0, n);
        engine.process (dry.getWritePointer (0), dry.getWritePointer (1), n, settings());
        for (int i = 0; i < n; ++i) L[i] = 0.5f * (dry.getSample (0, i) + dry.getSample (1, i));
    }
    ui.peakL = std::max (ui.peakL.load() * 0.9f, buf.getMagnitude (0, 0, n));
    ui.peakR = std::max (ui.peakR.load() * 0.9f, buf.getMagnitude (ch - 1, 0, n));
    ui.headroomDb = engine.headroomDb();
}

void HeadphoneRoomProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void HeadphoneRoomProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* HeadphoneRoomProcessor::createEditor() { return new HeadphoneRoomEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HeadphoneRoomProcessor(); }
