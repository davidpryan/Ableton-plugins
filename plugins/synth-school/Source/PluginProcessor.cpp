#include "PluginProcessor.h"
#include "PluginEditor.h"

static juce::String valueText (const ss::ParamSpec& s, float v)
{
    const juce::String id (s.id), unit (s.label);
    if (id == "glide" && v < 0.5f) return "Off";
    if (id == "lfodepth" && v < 0.005f) return "Off";
    if (unit == "Hz") return v >= 1000.f ? juce::String (v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz" : juce::String (v, v < 10.f ? 1 : 0) + " Hz";
    if (unit == "ms") return v >= 1000.f ? juce::String (v / 1000.f, 2) + " s" : juce::String (v, v < 10.f ? 1 : 0) + " ms";
    if (unit == "%") return juce::String (juce::roundToInt (v * 100.f)) + " %";
    if (unit == "dB") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB";
    if (unit == "ct") { const int c = juce::roundToInt (v); return (c > 0 ? "+" : "") + juce::String (c) + " ct"; }
    if (unit == "oct")
    {
        if (id == "envamt") return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " oct";
        const int o = juce::roundToInt (v); return (o > 0 ? "+" : "") + juce::String (o);
    }
    return juce::String (v, 2);
}

juce::AudioProcessorValueTreeState::ParameterLayout SynthSchoolProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& s : ss::paramSpecs())
    {
        const juce::ParameterID pid (s.id, 1);
        switch (s.kind)
        {
            case ss::Kind::Bool:
                l.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def > 0.5f));
                break;
            case ss::Kind::Choice:
                l.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, juce::StringArray::fromTokens (s.choices, "|", ""), (int) s.def));
                break;
            case ss::Kind::Float:
            {
                juce::NormalisableRange<float> r (s.min, s.max, s.step);
                if (s.centre > 0.f) r.setSkewForCentre (s.centre);
                const ss::ParamSpec spec = s;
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

SynthSchoolProcessor::SynthSchoolProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    const auto& s = ss::paramSpecs();
    for (int k = 0; k < ss::NumParams; ++k) ptr[(size_t) k] = apvts.getRawParameterValue (s[(size_t) k].id);
    for (auto& m : lessonMask) m = 0;
    for (auto& b : best) b = 0.f;
}

bool SynthSchoolProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void SynthSchoolProcessor::readValues (float* v) const
{
    for (int k = 0; k < ss::NumParams; ++k) v[k] = ptr[(size_t) k]->load();
}
ss::Params SynthSchoolProcessor::readParams() const
{
    float v[ss::NumParams];
    readValues (v);
    return ss::paramsFromValues (v);
}

void SynthSchoolProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    synth.prepare (rate); targetSynth.prepare (rate);
    synth.setParams (readParams());
    targetLeft = mineLeft = 0;
}

void SynthSchoolProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) synth.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) synth.noteOff (m.getNoteNumber());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) synth.allNotesOff();
    else if (m.isPitchWheel()) synth.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.f);
    else if (m.isController() && m.getControllerNumber() == 1) synth.modWheel ((float) m.getControllerValue() / 127.f);
}

void SynthSchoolProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (n < 1 || nch < 1) { midi.clear(); return; }

    // Challenge auditions: the target patch plays on its own engine; "mine" plays a note on the player's patch.
    if (const int req = auditionReq.exchange (0); req != 0)
    {
        const auto& all = ss::getChallenges();
        const int idx = std::abs (req) - 1;
        if (idx >= 0 && idx < (int) all.size())
        {
            if (req > 0)
            {
                targetSynth.allNotesOff();
                targetSynth.setParams (ss::paramsFromOverrides (all[(size_t) idx].target));
                targetNote = all[(size_t) idx].note;
                targetSynth.noteOn (targetNote, 0.8f);
                targetLeft = (int) (0.6 * sr);
            }
            else
            {
                if (mineLeft > 0) synth.noteOff (mineNote);
                mineNote = all[(size_t) idx].note;
                synth.noteOn (mineNote, 0.8f);
                mineLeft = (int) (0.6 * sr);
            }
        }
    }

    synth.setParams (readParams());
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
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

    if (mineLeft > 0) { mineLeft -= n; if (mineLeft <= 0) synth.noteOff (mineNote); }
    if (targetLeft > 0 || targetSynth.voicesActive.load() > 0)
    {
        float tl[256], tr[256];
        for (int pos = 0; pos < n; pos += 256)
        {
            const int c = juce::jmin (256, n - pos);
            targetSynth.process (tl, tr, c);
            for (int i = 0; i < c; ++i) { l[pos + i] += tl[i]; if (r) r[pos + i] += tr[i]; }
        }
        if (targetLeft > 0) { targetLeft -= n; if (targetLeft <= 0) targetSynth.noteOff (targetNote); }
    }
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
        synth.reset(); targetSynth.reset();
        synth.setParams (readParams());
    }
}

// ---- school ----
void SynthSchoolProcessor::updateLessonProgress()
{
    float v[ss::NumParams];
    readValues (v);
    const auto& L = ss::getLessons();
    const int li = juce::jlimit (0, (int) L.size() - 1, lessonSelected.load());
    int mask = lessonMask[(size_t) li].load();
    for (size_t s = 0; s < L[(size_t) li].steps.size(); ++s)
    {
        if (mask & (1 << s)) continue;
        // Steps count in order, so a student cannot skip ahead by accident.
        if (s == 0 || (mask & (1 << (s - 1)))) { if (ss::stepMet (L[(size_t) li].steps[s], v)) mask |= (1 << s); else break; }
        else break;
    }
    lessonMask[(size_t) li] = mask;
}

void SynthSchoolProcessor::resetLesson (int lesson)
{
    const auto& L = ss::getLessons();
    if (lesson < 0 || lesson >= (int) L.size()) return;
    lessonMask[(size_t) lesson] = 0;
    applyOverridesToParams (L[(size_t) lesson].start);
}

ss::MatchResult SynthSchoolProcessor::checkChallenge (int challenge)
{
    const auto& all = ss::getChallenges();
    challenge = juce::jlimit (0, (int) all.size() - 1, challenge);
    const auto res = ss::scoreMatch (readParams(), ss::paramsFromOverrides (all[(size_t) challenge].target), all[(size_t) challenge].note);
    if (res.total > best[(size_t) challenge].load()) best[(size_t) challenge] = res.total;
    return res;
}

// ---- presets & state ----
int SynthSchoolProcessor::getNumPrograms() { return (int) ss::getFactoryPresets().size(); }
const juce::String SynthSchoolProcessor::getProgramName (int i)
{
    return ss::getFactoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name;
}
void SynthSchoolProcessor::setCurrentProgram (int i) { applyFactory (i); }

void SynthSchoolProcessor::applyOverridesToParams (const ss::Overrides& o)
{
    float v[ss::NumParams];
    ss::defaultValues (v);
    ss::applyOverrides (v, o);
    const auto& specs = ss::paramSpecs();
    for (int k = 0; k < ss::NumParams; ++k)
        if (auto* q = apvts.getParameter (specs[(size_t) k].id))
            q->setValueNotifyingHost (q->convertTo0to1 (v[k]));
}

void SynthSchoolProcessor::applyFactory (int i)
{
    auto& all = ss::getFactoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    applyOverridesToParams (all[(size_t) i].values);
    currentPreset = i; currentPresetName = all[(size_t) i].name;
}

juce::File SynthSchoolProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Synth School").getChildFile ("Presets");
    d.createDirectory();
    return d;
}
juce::StringArray SynthSchoolProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.ssspreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true);
    return a;
}
bool SynthSchoolProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    if (auto xml = apvts.copyState().createXml())
    {
        currentPresetName = clean; currentPreset = -1;
        return xml->writeTo (userPresetDir().getChildFile (clean + ".ssspreset"));
    }
    return false;
}
bool SynthSchoolProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".ssspreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    currentPresetName = name; currentPreset = -1;
    return true;
}

void SynthSchoolProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    s.setProperty ("presetIndex", currentPreset, nullptr);
    s.setProperty ("lesson", lessonSelected.load(), nullptr);
    s.setProperty ("tab", tabSelected.load(), nullptr);
    s.setProperty ("challenge", challengeSelected.load(), nullptr);
    for (size_t i = 0; i < lessonMask.size(); ++i) s.setProperty ("lessonDone" + juce::String ((int) i), lessonMask[i].load(), nullptr);
    for (size_t i = 0; i < best.size(); ++i) s.setProperty ("best" + juce::String ((int) i), (double) best[i].load(), nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void SynthSchoolProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();
            currentPreset = (int) s.getProperty ("presetIndex", -1);
            lessonSelected = juce::jlimit (0, (int) ss::getLessons().size() - 1, (int) s.getProperty ("lesson", 0));
            tabSelected = juce::jlimit (0, 2, (int) s.getProperty ("tab", 0));
            challengeSelected = juce::jlimit (0, (int) ss::getChallenges().size() - 1, (int) s.getProperty ("challenge", 0));
            for (size_t i = 0; i < lessonMask.size(); ++i) lessonMask[i] = (int) s.getProperty ("lessonDone" + juce::String ((int) i), 0);
            for (size_t i = 0; i < best.size(); ++i) best[i] = (float) (double) s.getProperty ("best" + juce::String ((int) i), 0.0);
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* SynthSchoolProcessor::createEditor() { return new SynthSchoolEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SynthSchoolProcessor(); }
