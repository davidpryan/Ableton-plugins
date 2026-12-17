#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include "DSP/Dx7Import.h"

using namespace gk;

juce::AudioProcessorValueTreeState::ParameterLayout GlassKeysProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& s : specs())
    {
        const juce::ParameterID pid { s.id, 1 };
        switch (s.kind)
        {
            case ParamSpec::Float:
            {
                juce::NormalisableRange<float> r (s.lo, s.hi);
                if (s.centre > 0.f) r.setSkewForCentre (s.centre);
                layout.add (std::make_unique<juce::AudioParameterFloat> (pid, s.name, r, s.def,
                    juce::AudioParameterFloatAttributes().withLabel (s.suffix)));
                break;
            }
            case ParamSpec::Choice:
            {
                juce::StringArray names;
                for (auto& c : s.choices) names.add (c);
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, names, (int) s.def));
                break;
            }
            case ParamSpec::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def > 0.5f));
                break;
        }
    }
    return layout;
}

GlassKeysProcessor::GlassKeysProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "GlassKeys", createLayout())
{
    for (int i = 0; i < kNumParams; ++i)
        raw[(size_t) i] = apvts.getRawParameterValue (specs()[(size_t) i].id);
    loadFactoryPreset (0);
}

bool GlassKeysProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void GlassKeysProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    engine.prepare (sr);
    chorus.prepare (sr);
    delay.prepare (sr);
    reverb.setSampleRate (sr);
    reverb.reset();
    const auto n = (size_t) std::max (samplesPerBlock, 512);
    outL.assign (n, 0.f); outR.assign (n, 0.f); wetL.assign (n, 0.f); wetR.assign (n, 0.f);
    masterGain.reset (sr, 0.02);
    revMix.reset (sr, 0.03);
    readPatch();
    revMix.setCurrentAndTargetValue (patch.g (RevMix));
    masterGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (patch.g (Master)));
}

void GlassKeysProcessor::readPatch()
{
    for (int i = 0; i < kNumParams; ++i) patch.v[(size_t) i] = raw[(size_t) i]->load();
}

void GlassKeysProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, total, true);
    readPatch();
    masterGain.setTargetValue (juce::Decibels::decibelsToGain (patch.g (Master)));

    float* const L = buffer.getWritePointer (0);
    // stereo-only layout; for a mono buffer render both channels into L (no allocation here)
    float* const R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : L;

    auto handle = [this] (const juce::MidiMessage& m)
    {
        if (m.isNoteOn()) engine.noteOn (m.getNoteNumber(), m.getFloatVelocity(), patch);
        else if (m.isNoteOff()) engine.noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
        else if (m.isController())
        {
            const int cc = m.getControllerNumber();
            if (cc == 1) engine.modWheel ((float) m.getControllerValue() / 127.f);
            else if (cc == 64) engine.sustain (m.getControllerValue() >= 64);
            else if (cc == 120 || cc == 123) engine.allNotesOff (cc == 120);
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff (m.isAllSoundOff());
    };

    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, total, meta.samplePosition);
        if (at > pos) { engine.render (patch, L + pos, R + pos, at - pos); pos = at; }
        handle (meta.getMessage());
    }
    if (pos < total) engine.render (patch, L + pos, R + pos, total - pos);

    // ---- effects ----
    chorus.process (L, R, total, patch.g (ChorusMix), patch.g (ChorusRate), patch.g (ChorusDepth));
    delay.process (L, R, total, patch.g (DelayMix), patch.g (DelayTime), patch.g (DelayFb));

    const float rmix = patch.g (RevMix);
    {
        juce::Reverb::Parameters rp;
        rp.roomSize = 0.3f + 0.69f * patch.g (RevSize);
        rp.damping = patch.g (RevDamp);
        rp.wetLevel = 0.33f; rp.dryLevel = 0.f; rp.width = 1.f; rp.freezeMode = 0.f;
        reverb.setParameters (rp);
        revMix.setTargetValue (rmix);
        // scratch buffers were sized in prepareToPlay; process in chunks if the host sends a larger block
        const int cap = (int) wetL.size();
        for (int start = 0; start < total; start += cap)
        {
            const int len = std::min (cap, total - start);
            std::copy (L + start, L + start + len, wetL.begin()); std::copy (R + start, R + start + len, wetR.begin());
            reverb.processStereo (wetL.data(), wetR.data(), len);
            for (int i = 0; i < len; ++i)
            {
                const float m = revMix.getNextValue();   // smoothed: no zipper on Reverb Mix automation
                const float dry = 1.f - 0.25f * m, wet = m * 0.9f;
                L[start + i] = L[start + i] * dry + wetL[(size_t) i] * wet;
                R[start + i] = R[start + i] * dry + wetR[(size_t) i] * wet;
            }
        }
    }

    // ---- master with gentle soft clip ----
    float pl = 0.f, pr = 0.f;
    auto soft = [] (float x)
    {
        const float a = std::fabs (x);
        if (a <= 0.8f) return x;
        const float y = 0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f);
        return x < 0.f ? -y : y;
    };
    for (int i = 0; i < total; ++i)
    {
        const float g = masterGain.getNextValue();
        L[i] = soft (L[i] * g); R[i] = soft (R[i] * g);
        pl = std::max (pl, std::fabs (L[i])); pr = std::max (pr, std::fabs (R[i]));
    }
    if (buffer.getNumChannels() > 2) for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, total);
    meterL.store (pl); meterR.store (pr);
    voiceCount.store (engine.activeVoices());
}

const juce::String GlassKeysProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void GlassKeysProcessor::setPatchValues (const Patch& p)
{
    for (int i = 0; i < kNumParams; ++i)
        if (auto* par = apvts.getParameter (specs()[(size_t) i].id))
            par->setValueNotifyingHost (par->convertTo0to1 (p.v[(size_t) i]));
}

void GlassKeysProcessor::loadFactoryPreset (int index)
{
    const auto& p = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) p.size())) return;
    setPatchValues (p[(size_t) index].patch);
    currentPreset = index;
    setPresetName (p[(size_t) index].name);
}

juce::File GlassKeysProcessor::userPresetDir()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Glass Keys").getChildFile ("Presets");
}

bool GlassKeysProcessor::importDxFile (const juce::File& file, juce::String& message)
{
    if (file.getSize() > 4 * 1024 * 1024) { message = "That file is too large to be a DX7 dump."; return false; }
    juce::MemoryBlock mb;
    if (! file.loadFileAsData (mb)) { message = "Could not read " + file.getFileName() + "."; return false; }
    const auto res = importDx7 (static_cast<const uint8_t*> (mb.getData()), mb.getSize());
    if (res.voices.empty()) { message = juce::String (res.error); return false; }
    imported.clear();
    for (const auto& v : res.voices) imported.push_back ({ v.name, "Imported DX7", dxToPatch (v) });
    loadImportedVoice (0);
    message = juce::String ((int) imported.size()) + (imported.size() == 1 ? " voice" : " voices") + " imported" + (res.checksumOk ? "" : " (the checksum did not match, the file may be damaged)");
    return true;
}

void GlassKeysProcessor::loadImportedVoice (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) imported.size())) return;
    setPatchValues (imported[(size_t) index].patch);
    currentPreset = -1;
    setPresetName (imported[(size_t) index].name);
}

bool GlassKeysProcessor::saveUserPreset (const juce::File& file)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", file.getFileNameWithoutExtension(), nullptr);
    if (auto xml = state.createXml())
    {
        file.getParentDirectory().createDirectory();
        if (xml->writeTo (file)) { currentPreset = -1; setPresetName (file.getFileNameWithoutExtension()); return true; }
    }
    return false;
}

bool GlassKeysProcessor::loadUserPreset (const juce::File& file)
{
    if (auto xml = juce::parseXML (file))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            currentPreset = -1;
            setPresetName (file.getFileNameWithoutExtension());
            return true;
        }
    return false;
}

void GlassKeysProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", getPresetName(), nullptr);
    state.setProperty ("presetIndex", currentPreset.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void GlassKeysProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (tree);
            setPresetName (tree.getProperty ("preset", "Init").toString());
            currentPreset = (int) tree.getProperty ("presetIndex", -1);
        }
}

juce::AudioProcessorEditor* GlassKeysProcessor::createEditor() { return new GlassKeysEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GlassKeysProcessor(); }
