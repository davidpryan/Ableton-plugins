#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using NR = juce::NormalisableRange<float>;
using namespace tuninglab;

static const int kBendRanges[] = { 2, 12, 24, 48, 96 };

juce::AudioProcessorValueTreeState::ParameterLayout TuningLabProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    auto attr = [] (const char* label) { return juce::AudioParameterFloatAttributes().withLabel (label); };
    // Order matters: the first 8 appear first in Live's Configure mode / Push.
    juce::StringArray scales; for (auto& s : getScalePresets()) scales.add (s.name); scales.add ("Custom (.scl)");
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("scale"), "Scale", scales, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("tonic"), "Tonic", juce::StringArray { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("mapping"), "Key Mapping", juce::StringArray { "Auto", "Snap to nearest", "Linear (key = degree)" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("bend"), "MPE Bend Range", juce::StringArray { "2 st", "12 st", "24 st", "48 st", "96 st" }, 3));
    l.add (std::make_unique<APF> (id ("ref"), "A4 Reference", NR (415.f, 466.f, 0.01f), 440.f, attr ("Hz")));
    l.add (std::make_unique<APF> (id ("fine"), "Fine Tune", NR (-100.f, 100.f, 0.1f), 0.f, attr ("cents")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("preview"), "Preview Synth", true));
    l.add (std::make_unique<APF> (id ("level"), "Preview Level", NR (-36.f, 6.f, 0.1f), -12.f, attr ("dB")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("mpe"), "MPE Output", true));
    return l;
}

TuningLabProcessor::TuningLabProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pScale = apvts.getRawParameterValue ("scale"); pTonic = apvts.getRawParameterValue ("tonic");
    pMapping = apvts.getRawParameterValue ("mapping"); pBend = apvts.getRawParameterValue ("bend");
    pRef = apvts.getRawParameterValue ("ref"); pFine = apvts.getRawParameterValue ("fine");
    pPreview = apvts.getRawParameterValue ("preview"); pLevel = apvts.getRawParameterValue ("level");
    pMpe = apvts.getRawParameterValue ("mpe");
}

bool TuningLabProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainInputChannelSet().isDisabled();
}

void TuningLabProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    preview.prepare (rate);
    retuner.reset();
    sLevel.reset (rate, 0.03);
    sLevel.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pLevel->load()));
    needConfig = true; lastBend = -1; held = 0; heldCount.store (0);
    outMidi.ensureSize (8192);
}

std::shared_ptr<const Scale> TuningLabProcessor::getActiveScale() const
{
    const int i = juce::roundToInt (pScale->load());
    auto& all = getScalePresets();
    if (i >= 0 && i < (int) all.size()) return std::shared_ptr<const Scale> (std::shared_ptr<const Scale>(), &all[(size_t) i]);
    if (auto c = std::atomic_load (&customScale)) return c;
    return std::shared_ptr<const Scale> (std::shared_ptr<const Scale>(), &all[0]);
}

void TuningLabProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    buf.clear();

    // ---- scale and mapping for this block ----
    const Scale* scale = nullptr;
    {
        const int i = juce::roundToInt (pScale->load());
        auto& all = getScalePresets();
        if (i >= 0 && i < (int) all.size()) scale = &all[(size_t) i];
        else if (auto* c = std::atomic_load (&customScale).get()) scale = c;   // kept alive by 'retired'
        else scale = &all[0];
    }
    MapParams mp;
    mp.tonic = juce::jlimit (0, 11, juce::roundToInt (pTonic->load()));
    mp.mapping = juce::jlimit (0, 2, juce::roundToInt (pMapping->load()));
    mp.refCents = 1200.0 * std::log2 ((double) pRef->load() / 440.0);
    mp.fineCents = pFine->load();
    const bool mpeOut = pMpe->load() > 0.5f, previewOn = pPreview->load() > 0.5f;
    const int bendIdx = juce::jlimit (0, 4, juce::roundToInt (pBend->load()));
    if (bendIdx != lastBend)
    {
        retuner.allNotesOff (0, [] (int, Ev, int, int, int) {});
        retuner.setBendRange (kBendRanges[bendIdx]); lastBend = bendIdx; needConfig = true;
    }

    outMidi.clear();
    auto emit = [this] (int s, Ev e, int ch, int d1, int d2)
    {
        ch = juce::jlimit (1, 16, ch);
        switch (e)
        {
            case Ev::NoteOn:       outMidi.addEvent (juce::MidiMessage::noteOn (ch, d1, (juce::uint8) juce::jlimit (1, 127, d2)), s); break;
            case Ev::NoteOff:      outMidi.addEvent (juce::MidiMessage::noteOff (ch, d1, (juce::uint8) d2), s); break;
            case Ev::Bend:         outMidi.addEvent (juce::MidiMessage::pitchWheel (ch, d1), s); break;
            case Ev::ChanPressure: outMidi.addEvent (juce::MidiMessage::channelPressureChange (ch, d1), s); break;
            case Ev::PolyPressure: break;
            case Ev::CC:           outMidi.addEvent (juce::MidiMessage::controllerEvent (ch, d1, d2), s); break;
        }
    };
    auto noEmit = [] (int, Ev, int, int, int) {};

    if (! mpeOut && wasMpe) { retuner.allNotesOff (0, emit); needConfig = true; }
    wasMpe = mpeOut;
    if (mpeOut && needConfig) { retuner.sendConfig (0, emit); needConfig = false; }

    float* l = buf.getWritePointer (0);
    float* r = buf.getNumChannels() > 1 ? buf.getWritePointer (1) : l;
    sLevel.setTargetValue (juce::Decibels::decibelsToGain (pLevel->load()));
    const float gain = sLevel.getNextValue(); if (n > 1) sLevel.skip (n - 1);
    int pos = 0;
    auto renderTo = [&] (int end)
    {
        end = juce::jlimit (pos, n, end);
        if (end > pos) preview.render (l + pos, r + pos, end - pos, gain);
        pos = end;
    };

    if (! previewOn) preview.allOff();

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int t = juce::jlimit (0, juce::jmax (0, n - 1), meta.samplePosition);
        renderTo (t);
        if (m.isNoteOn())
        {
            double target = 60; int degree = 0;
            const int vel = m.getVelocity();
            if (mpeOut) retuner.noteOn (t, m.getChannel(), m.getNoteNumber(), vel, *scale, mp, emit, &target, &degree);
            else target = mapNote (*scale, m.getNoteNumber(), mp, &degree);
            if (previewOn) preview.noteOn (m.getNoteNumber(), target, vel / 127.f);
            lastTarget.store ((float) target); lastDegree.store (degree); lastKey.store (m.getNoteNumber());
            ++held;
        }
        else if (m.isNoteOff())
        {
            if (mpeOut) retuner.noteOff (t, m.getChannel(), m.getNoteNumber(), m.getVelocity(), emit);
            preview.noteOff (m.getNoteNumber());
            held = juce::jmax (0, held - 1);
        }
        else if (m.isPitchWheel())
        {
            const double semis = (m.getPitchWheelValue() - 8192) / 8192.0 * 2.0;   // controller wheel is +/- 2 semitones
            if (mpeOut) retuner.setWheel (t, semis, emit); else retuner.setWheel (t, semis, noEmit);
            preview.setWheel (semis);
        }
        else if (m.isChannelPressure() && mpeOut) emit (t, Ev::ChanPressure, 1, m.getChannelPressureValue(), 0);
        else if (m.isAftertouch() && mpeOut) retuner.polyPressure (t, m.getChannel(), m.getNoteNumber(), m.getAfterTouchValue(), emit);
        else if (m.isController())
        {
            if (m.isAllNotesOff() || m.isAllSoundOff()) { retuner.allNotesOff (t, emit); preview.allOff(); held = 0; }
            if (mpeOut) emit (t, Ev::CC, 1, m.getControllerNumber(), m.getControllerValue());   // sustain, mod wheel etc. act on the MPE master channel
        }
    }
    renderTo (n);
    heldCount.store (held);

    // safety net: never emit NaN/Inf
    bool ok = true;
    for (int i = 0; i < n; ++i) ok = ok && std::isfinite (l[i]) && std::isfinite (r[i]);
    if (! ok) { buf.clear(); preview.prepare (sr); }

    midi.swapWith (outMidi);
    if (! mpeOut) midi.clear();
}

// ---- Scala import ----
juce::String TuningLabProcessor::loadScalaText (const juce::String& text, bool selectIt)
{
    Scale s;
    if (! parseScala (text.toStdString(), s)) return "That doesn't look like a valid Scala (.scl) file.";
    auto sp = std::make_shared<const Scale> (s);
    retired.push_back (sp);
    if (retired.size() > 64) retired.erase (retired.begin());   // each retired scale was replaced long ago
    std::atomic_store (&customScale, sp);
    customText = text;
    if (selectIt)
        if (auto* q = apvts.getParameter ("scale")) q->setValueNotifyingHost (q->convertTo0to1 ((float) customScaleIndex()));
    return {};
}

// ---- presets & state ----
int TuningLabProcessor::getNumPrograms() { return (int) getScalePresets().size(); }
const juce::String TuningLabProcessor::getProgramName (int i) { return getScalePresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void TuningLabProcessor::setCurrentProgram (int i) { applyFactory (i); }

void TuningLabProcessor::applyFactory (int i)
{
    auto& all = getScalePresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("scale", (float) i); set ("tonic", (float) all[(size_t) i].tonic); set ("mapping", 0.f);
    currentPreset = i; currentPresetName = all[(size_t) i].name;
}

juce::File TuningLabProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tuning Lab").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray TuningLabProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.tlpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool TuningLabProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto s = apvts.copyState();
    s.setProperty ("customScl", customText, nullptr);
    if (auto xml = s.createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".tlpreset")); }
    return false;
}
bool TuningLabProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".tlpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    auto s = juce::ValueTree::fromXml (*xml);
    const auto scl = s.getProperty ("customScl").toString();
    if (scl.isNotEmpty()) loadScalaText (scl, false);
    apvts.replaceState (s); currentPresetName = name; return true;
}

void TuningLabProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    s.setProperty ("customScl", customText, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void TuningLabProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "12-TET (standard)").toString();
            const auto scl = s.getProperty ("customScl").toString();
            if (scl.isNotEmpty()) loadScalaText (scl, false);
            apvts.replaceState (s);
        }
}

juce::AudioProcessorEditor* TuningLabProcessor::createEditor() { return new TuningLabEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TuningLabProcessor(); }
