#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::String hzText (float v)
{
    return v >= 1000.f ? juce::String (v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz" : juce::String (v, v < 10.f ? 1 : 0) + " Hz";
}
static juce::String msText (float v)
{
    if (v >= 1000.f) return juce::String (v / 1000.f, 2) + " s";
    return juce::String (v, v < 10.f ? 1 : 0) + " ms";
}

static juce::String valueText (const cs::ParamSpec& s, float v)
{
    const juce::String id (s.id), unit (s.label);
    if (id == "glide" && v < 0.5f) return "Off";
    if (id == "pwmdepth" && v < 0.005f) return "Off";
    if (unit == "Hz") return hzText (v);
    if (unit == "ms") return msText (v);
    if (unit == "%") return juce::String (juce::roundToInt (v * 100.f)) + " %";
    if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (unit == "st") { const int st = juce::roundToInt (v); return (st > 0 ? "+" : "") + juce::String (st) + " st"; }
    if (unit == "ct") { const int c = juce::roundToInt (v); return (c > 0 ? "+" : "") + juce::String (c) + " ct"; }
    if (unit == "bits") return juce::String (juce::roundToInt (v)) + " bit";
    if (unit == "oct") return juce::String (juce::roundToInt (v)) + (juce::roundToInt (v) == 1 ? " oct" : " oct");
    if (unit == "duty")
    {
        const float d = v * 100.f;
        return juce::String (d, std::abs (d - std::round (d)) < 0.05f ? 0 : 1) + " %";
    }
    return juce::String (v, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout ChipSynthProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& s : cs::paramSpecs())
    {
        const juce::ParameterID pid (s.id, 1);
        switch (s.kind)
        {
            case cs::Kind::Bool:
                l.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def > 0.5f));
                break;
            case cs::Kind::Choice:
                l.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, juce::StringArray::fromTokens (s.choices, "|", ""), (int) s.def));
                break;
            case cs::Kind::Float:
            {
                const juce::String unit (s.label);
                const bool stepped = unit == "st" || unit == "bits" || unit == "oct";
                juce::NormalisableRange<float> r (s.min, s.max, stepped ? 1.f : 0.f);
                if (s.centre > 0.f) r.setSkewForCentre (s.centre);
                const cs::ParamSpec spec = s;
                auto attr = juce::AudioParameterFloatAttributes()
                                .withLabel (s.label)
                                .withStringFromValueFunction ([spec] (float v, int) { return valueText (spec, v); });
                l.add (std::make_unique<juce::AudioParameterFloat> (pid, s.name, r, s.def, attr));
                break;
            }
        }
    }
    return l;
}

ChipSynthProcessor::ChipSynthProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    const auto& s = cs::paramSpecs();
    for (int k = 0; k < cs::NumParams; ++k) ptr[(size_t) k] = apvts.getRawParameterValue (s[(size_t) k].id);
}

bool ChipSynthProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

cs::Params ChipSynthProcessor::readParams() const
{
    float v[cs::NumParams];
    for (int k = 0; k < cs::NumParams; ++k) v[k] = ptr[(size_t) k]->load();
    return cs::paramsFromValues (v);
}

void ChipSynthProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    synth.prepare (rate);
    synth.setParams (readParams());
}

void ChipSynthProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) synth.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) synth.noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.allNotesOff();
    else if (m.isPitchWheel()) synth.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
    else if (m.isController() && m.getControllerNumber() == 1) synth.modWheel ((float) m.getControllerValue() / 127.f);
}

void ChipSynthProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (n < 1 || nch < 1) { midi.clear(); return; }

    cs::Transport t;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            t.playing = pos->getIsPlaying();
            if (auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) t.ppq = *ppq;
        }
    synth.setParams (readParams());
    synth.beginBlock (t);

    float* l = buf.getWritePointer (0);
    float* r = nch > 1 ? buf.getWritePointer (1) : nullptr;
    int done = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > done) { synth.process (l + done, r ? r + done : nullptr, at - done); done = at; }
        handleMidi (meta.getMessage());
    }
    if (done < n) synth.process (l + done, r ? r + done : nullptr, n - done);
    midi.clear();
    for (int c = 2; c < nch; ++c) buf.clear (c, 0, n);

    bool ok = true;
    for (int c = 0; c < juce::jmin (2, nch) && ok; ++c)
    {
        const float* d = buf.getReadPointer (c);
        for (int i = 0; i < n; ++i) if (! std::isfinite (d[i])) { ok = false; break; }
    }
    if (! ok)
    {   // safety net: never emit NaN/Inf; rebuild DSP state
        buf.clear();
        synth.reset();
    }
}

// ---- presets & state ----
int ChipSynthProcessor::getNumPrograms() { return (int) cs::getFactoryPresets().size(); }
const juce::String ChipSynthProcessor::getProgramName (int i)
{
    return cs::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name;
}
void ChipSynthProcessor::setCurrentProgram (int i) { applyFactory (i); }

void ChipSynthProcessor::applyFactory (int i)
{
    auto& all = cs::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& pr = all[(size_t) i];
    float v[cs::NumParams];
    cs::defaultValues (v);
    for (auto& kv : pr.values)
        if (const int k = cs::findParam (kv.first); k >= 0) v[k] = kv.second;
    const auto& specs = cs::paramSpecs();
    for (int k = 0; k < cs::NumParams; ++k)
        if (auto* q = apvts.getParameter (specs[(size_t) k].id))
            q->setValueNotifyingHost (q->convertTo0to1 (v[k]));
    currentPreset = i; currentPresetName = pr.name;
}

juce::File ChipSynthProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Chip Synth").getChildFile ("Presets");
    d.createDirectory();
    return d;
}
juce::StringArray ChipSynthProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.cspreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true);
    return a;
}
bool ChipSynthProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml())
    {
        currentPresetName = clean;
        return xml->writeTo (userPresetDir().getChildFile (clean + ".cspreset"));
    }
    return false;
}
bool ChipSynthProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".cspreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    currentPresetName = name;
    return true;
}

void ChipSynthProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void ChipSynthProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* ChipSynthProcessor::createEditor() { return new ChipSynthEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChipSynthProcessor(); }
