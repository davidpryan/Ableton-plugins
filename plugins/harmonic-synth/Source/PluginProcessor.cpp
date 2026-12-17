#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::String hzText (float v)
{
    return v >= 1000.f ? juce::String (v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz" : juce::String (v, v < 10.f ? 2 : 0) + " Hz";
}
static juce::String msText (float v)
{
    if (v >= 1000.f) return juce::String (v / 1000.f, 2) + " s";
    return juce::String (v, v < 10.f ? 1 : 0) + " ms";
}

static juce::String valueText (const hs::ParamSpec& s, float v)
{
    const juce::String id (s.id), unit (s.label);
    if (id == "glide" && v < 0.5f) return "Off";
    if (unit == "Hz") return hzText (v);
    if (unit == "ms") return msText (v);
    if (unit == "%") return juce::String (juce::roundToInt (v * 100.f)) + " %";
    if (unit == "pm") { const int x = juce::roundToInt (v * 100.f); return (x > 0 ? "+" : "") + juce::String (x) + " %"; }
    if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (unit == "dBo") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB/oct";
    if (unit == "st") { const int st = juce::roundToInt (v); return (st > 0 ? "+" : "") + juce::String (st) + " st"; }
    if (unit == "ct") { const int c = juce::roundToInt (v); return (c > 0 ? "+" : "") + juce::String (c) + " ct"; }
    if (unit == "count") return juce::String (juce::roundToInt (v));
    if (unit == "scan") return v < 0.005f ? juce::String ("Manual") : juce::String (juce::roundToInt (v * 100.f)) + " %";
    if (unit == "oe")
    {
        const int x = juce::roundToInt (std::abs (v) * 100.f);
        if (x == 0) return "Both";
        return v > 0 ? "Even " + juce::String (x) + " %" : "Odd " + juce::String (x) + " %";
    }
    return juce::String (v, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout HarmonicSynthProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& s : hs::paramSpecs())
    {
        const juce::ParameterID pid (s.id, 1);
        switch (s.kind)
        {
            case hs::Kind::Bool:
                l.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def > 0.5f));
                break;
            case hs::Kind::Choice:
                l.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, juce::StringArray::fromTokens (s.choices, "|", ""), (int) s.def));
                break;
            case hs::Kind::Float:
            {
                const juce::String unit (s.label);
                const bool stepped = unit == "st" || unit == "count";
                juce::NormalisableRange<float> r (s.min, s.max, stepped ? 1.f : 0.f);
                if (s.centre > 0.f) r.setSkewForCentre (s.centre);
                const hs::ParamSpec spec = s;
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

HarmonicSynthProcessor::HarmonicSynthProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    const auto& s = hs::paramSpecs();
    for (int k = 0; k < hs::NumParams; ++k) ptr[(size_t) k] = apvts.getRawParameterValue (s[(size_t) k].id);
    apvts.state.setProperty ("specA", juce::String (hs::spectrumToString (synth.getSpectrum (0).data())), nullptr);
    apvts.state.setProperty ("specB", juce::String (hs::spectrumToString (synth.getSpectrum (1).data())), nullptr);
    setTable (hs::makeTable (hs::TbPluck));
    apvts.state.setProperty ("tableName", "Pluck", nullptr);
}

bool HarmonicSynthProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

hs::Params HarmonicSynthProcessor::readParams() const
{
    float v[hs::NumParams];
    for (int k = 0; k < hs::NumParams; ++k) v[k] = ptr[(size_t) k]->load();
    return hs::paramsFromValues (v);
}

void HarmonicSynthProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    synth.prepare (rate);
    synth.setParams (readParams());
}

void HarmonicSynthProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) synth.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) synth.noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.allNotesOff (m.isAllSoundOff());
    else if (m.isPitchWheel()) synth.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
    else if (m.isSustainPedalOn()) synth.sustain (true);
    else if (m.isSustainPedalOff()) synth.sustain (false);
    else if (m.isController() && m.getControllerNumber() == 1) synth.modWheel ((float) m.getControllerValue() / 127.f);
}

void HarmonicSynthProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (n < 1 || nch < 1) { midi.clear(); return; }

    hs::Transport t;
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
    {   // safety net: never emit NaN/Inf; rebuild DSP state (keeps the spectra and the table)
        buf.clear();
        synth.reset();
    }
}

// ---- spectra & table ----
void HarmonicSynthProcessor::setSpectrum (int slot, const hs::Spectrum& a)
{
    synth.setSpectrum (slot, a.data());
    apvts.state.setProperty (slot == 0 ? "specA" : "specB", juce::String (hs::spectrumToString (a.data())), nullptr);
}

void HarmonicSynthProcessor::setTable (const hs::Table& t)
{
    synth.setTable (t);
    tableCopy = synth.getTable();
    ++tableVer;
    apvts.state.setProperty ("table", juce::String (hs::tableToString (tableCopy)), nullptr);
}

void HarmonicSynthProcessor::setParam (const char* id, float value)
{
    if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (value));
}

juce::String HarmonicSynthProcessor::importAudio (const juce::File& file)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) return "Could not read " + file.getFileName() + " (use WAV, AIFF, FLAC, Ogg or MP3).";
    if (reader->sampleRate < 8000 || reader->lengthInSamples < 1) return "The file holds no audio.";
    const int len = (int) juce::jmin<juce::int64> (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 30.0));
    const int ch = (int) juce::jlimit (1u, 2u, reader->numChannels);
    juce::AudioBuffer<float> buf (ch, len);
    reader->read (&buf, 0, len, 0, true, ch > 1);
    std::vector<float> mono ((size_t) len);
    for (int i = 0; i < len; ++i)
    {
        float v = 0;
        for (int c = 0; c < ch; ++c) v += buf.getSample (c, i);
        mono[(size_t) i] = v / (float) ch;
    }
    const auto res = hs::analyse (mono.data(), len, reader->sampleRate);
    if (! res.ok) return juce::String (res.error);
    setTable (res.table);
    setParam ("source", 1);
    setParam ("morph", 0);
    apvts.state.setProperty ("tableName", file.getFileNameWithoutExtension(), nullptr);
    return {};
}

juce::String HarmonicSynthProcessor::importInfo() const
{
    const auto& t = tableCopy;
    if (t.frames <= 0) return "No table";
    const auto name = apvts.state.getProperty ("tableName", "").toString();
    juce::String s = name.isNotEmpty() ? name : juce::String ("Table");
    s << ": " << t.frames << " frames, " << juce::roundToInt (t.frames * t.frameSec * 1000.f) << " ms";
    if (t.f0 > 0) s << ", analysed at " << juce::String (t.f0, 1) << " Hz";
    return s;
}

void HarmonicSynthProcessor::applySpectraFromState()
{
    hs::Spectrum a {};
    for (int slot = 0; slot < 2; ++slot)
    {
        const auto text = apvts.state.getProperty (slot == 0 ? "specA" : "specB", "").toString();
        if (hs::parseSpectrum (text.toRawUTF8(), a.data())) synth.setSpectrum (slot, a.data());
    }
    const auto tt = apvts.state.getProperty ("table", "").toString();
    synth.setTable (hs::parseTable (tt.toRawUTF8()));
    tableCopy = synth.getTable();
    ++tableVer;
}

// ---- presets & state ----
int HarmonicSynthProcessor::getNumPrograms() { return (int) hs::getFactoryPresets().size(); }
const juce::String HarmonicSynthProcessor::getProgramName (int i)
{
    return hs::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name;
}
void HarmonicSynthProcessor::setCurrentProgram (int i) { applyFactory (i); }

void HarmonicSynthProcessor::applyFactory (int i)
{
    auto& all = hs::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& pr = all[(size_t) i];
    float v[hs::NumParams];
    hs::defaultValues (v);
    for (auto& kv : pr.values)
        if (const int k = hs::findParam (kv.first); k >= 0) v[k] = kv.second;
    const auto& specs = hs::paramSpecs();
    for (int k = 0; k < hs::NumParams; ++k) setParam (specs[(size_t) k].id, v[k]);
    hs::Spectrum a {};
    if (hs::parseSpectrum (pr.specA, a.data())) setSpectrum (0, a);
    if (hs::parseSpectrum (pr.specB, a.data())) setSpectrum (1, a);
    if (pr.table != nullptr)
    {
        setTable (hs::parseTable (pr.table));
        apvts.state.setProperty ("tableName", juce::String (pr.table).fromFirstOccurrenceOf ("table:", false, false), nullptr);
    }
    currentPreset = i; currentPresetName = pr.name;
}

juce::File HarmonicSynthProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Harmonic Synth").getChildFile ("Presets");
    d.createDirectory();
    return d;
}
juce::StringArray HarmonicSynthProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.hspreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true);
    return a;
}
bool HarmonicSynthProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml())
    {
        currentPresetName = clean;
        return xml->writeTo (userPresetDir().getChildFile (clean + ".hspreset"));
    }
    return false;
}
bool HarmonicSynthProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".hspreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    applySpectraFromState();
    currentPresetName = name;
    return true;
}

void HarmonicSynthProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void HarmonicSynthProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            apvts.replaceState (s);
            applySpectraFromState();
        }
}

juce::AudioProcessorEditor* HarmonicSynthProcessor::createEditor() { return new HarmonicSynthEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HarmonicSynthProcessor(); }
