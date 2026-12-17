#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;

static juce::String pctText (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; }
static juce::String dbText (float v, int) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; }

juce::AudioProcessorValueTreeState::ParameterLayout TonewheelProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const juce::String& s) { return juce::ParameterID (s, 1); };
    auto pct = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctText);
    auto db  = juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction (dbText);

    // Order matters: the first parameters appear first in Live's Configure mode / Push.
    const int defaults[tw::NumDrawbars] = { 8, 8, 8, 0, 0, 0, 0, 0, 0 };
    for (int i = 0; i < tw::NumDrawbars; ++i)
        l.add (std::make_unique<juce::AudioParameterInt> (id ("draw" + juce::String (i + 1)), "Drawbar " + juce::String (tw::drawbarName (i)), 0, 8, defaults[i]));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("perc"), "Percussion", juce::StringArray { "Off", "2nd", "3rd" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("percDecay"), "Perc Decay", juce::StringArray { "Fast", "Slow" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("percVol"), "Perc Volume", juce::StringArray { "Normal", "Soft" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("vib"), "Vibrato / Chorus", juce::StringArray { "Off", "V1", "V2", "V3", "C1", "C2", "C3" }, 0));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("rotary"), "Rotary", true));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("speed"), "Rotary Speed", juce::StringArray { "Stop", "Slow", "Fast" }, 1));
    l.add (std::make_unique<APF> (id ("click"), "Key Click", NR (0.f, 1.f), 0.3f, pct));
    l.add (std::make_unique<APF> (id ("drive"), "Drive", NR (0.f, 1.f), 0.15f, pct));
    l.add (std::make_unique<APF> (id ("horn"), "Horn Level", NR (-12.f, 6.f, 0.1f), 0.f, db));
    l.add (std::make_unique<APF> (id ("drum"), "Drum Level", NR (-12.f, 6.f, 0.1f), 0.f, db));
    l.add (std::make_unique<APF> (id ("width"), "Mic Width", NR (0.f, 1.f), 0.7f, pct));
    l.add (std::make_unique<APF> (id ("rotMix"), "Rotary Mix", NR (0.f, 1.f), 1.f, pct));
    l.add (std::make_unique<APF> (id ("output"), "Output", NR (-24.f, 12.f, 0.1f), 0.f, db));
    return l;
}

TonewheelProcessor::TonewheelProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (int i = 0; i < tw::NumDrawbars; ++i) pDraw[i] = apvts.getRawParameterValue ("draw" + juce::String (i + 1));
    pPerc = apvts.getRawParameterValue ("perc"); pPercDecay = apvts.getRawParameterValue ("percDecay");
    pPercVol = apvts.getRawParameterValue ("percVol"); pVib = apvts.getRawParameterValue ("vib");
    pClick = apvts.getRawParameterValue ("click"); pDrive = apvts.getRawParameterValue ("drive");
    pRotary = apvts.getRawParameterValue ("rotary"); pSpeed = apvts.getRawParameterValue ("speed");
    pHorn = apvts.getRawParameterValue ("horn"); pDrum = apvts.getRawParameterValue ("drum");
    pWidth = apvts.getRawParameterValue ("width"); pRotMix = apvts.getRawParameterValue ("rotMix");
    pOut = apvts.getRawParameterValue ("output");
}

bool TonewheelProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

tw::Params TonewheelProcessor::readParams() const
{
    tw::Params p;
    for (int i = 0; i < tw::NumDrawbars; ++i) p.draw[i] = juce::jlimit (0, 8, juce::roundToInt (pDraw[i]->load()));
    p.perc = juce::jlimit (0, 2, juce::roundToInt (pPerc->load()));
    p.percSlow = juce::roundToInt (pPercDecay->load()) == 1;
    p.percSoft = juce::roundToInt (pPercVol->load()) == 1;
    p.vib = juce::jlimit (0, (int) tw::NumVib - 1, juce::roundToInt (pVib->load()));
    p.click = pClick->load(); p.drive = pDrive->load();
    p.rotary = pRotary->load() > 0.5f;
    p.speed = juce::jlimit (0, 2, juce::roundToInt (pSpeed->load()));
    p.hornDb = pHorn->load(); p.drumDb = pDrum->load();
    p.width = pWidth->load(); p.rotMix = pRotMix->load(); p.outDb = pOut->load();
    return p;
}

void TonewheelProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    organ.prepare (rate);
    organ.setParams (readParams());
}

void TonewheelProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) organ.noteOn (m.getNoteNumber());     // organs are not velocity sensitive
    else if (m.isNoteOff()) organ.noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) organ.allNotesOff();
    else if (m.isController() && m.getControllerNumber() == 1) organ.modWheel ((float) m.getControllerValue() / 127.f);
}

void TonewheelProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (n < 1 || nch < 1) { midi.clear(); return; }

    organ.setParams (readParams());
    float* l = buf.getWritePointer (0);
    float* r = nch > 1 ? buf.getWritePointer (1) : nullptr;
    int done = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > done) { organ.process (l + done, r ? r + done : nullptr, at - done); done = at; }
        handleMidi (meta.getMessage());
    }
    if (done < n) organ.process (l + done, r ? r + done : nullptr, n - done);
    midi.clear();
    for (int c = 2; c < nch; ++c) buf.clear (c, 0, n);
}

// ---- presets & state ----
int TonewheelProcessor::getNumPrograms() { return (int) tw::getFactoryPresets().size(); }
const juce::String TonewheelProcessor::getProgramName (int i)
{
    return tw::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name;
}
void TonewheelProcessor::setCurrentProgram (int i) { applyFactory (i); }

void TonewheelProcessor::applyFactory (int i)
{
    auto& all = tw::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const juce::String& id, float v)
    {
        if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v));
    };
    for (int d = 0; d < tw::NumDrawbars; ++d) set ("draw" + juce::String (d + 1), (float) p.draw[d]);
    set ("perc", (float) p.perc); set ("percDecay", p.percSlow ? 1.f : 0.f); set ("percVol", p.percSoft ? 1.f : 0.f);
    set ("vib", (float) p.vib); set ("click", p.click); set ("drive", p.drive);
    set ("rotary", p.rotary ? 1.f : 0.f); set ("speed", (float) p.speed);
    set ("horn", 0.f); set ("drum", 0.f);
    set ("width", p.width); set ("rotMix", p.rotMix); set ("output", p.output);
    currentPreset = i; currentPresetName = p.name;
}

juce::File TonewheelProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tonewheel").getChildFile ("Presets");
    d.createDirectory();
    return d;
}
juce::StringArray TonewheelProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.twpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true);
    return a;
}
bool TonewheelProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml())
    {
        currentPresetName = clean;
        return xml->writeTo (userPresetDir().getChildFile (clean + ".twpreset"));
    }
    return false;
}
bool TonewheelProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".twpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    currentPresetName = name;
    return true;
}

void TonewheelProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void TonewheelProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* TonewheelProcessor::createEditor() { return new TonewheelEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TonewheelProcessor(); }
