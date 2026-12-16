#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using namespace stackroll;

juce::AudioProcessorValueTreeState::ParameterLayout StackRollProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "bars", 1 }, "Bars", StringArray { "1", "2", "4", "8" }, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "grid", 1 }, "Grid", StringArray { "1/4", "1/8", "1/16", "1/32" }, 2));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "tracks", 1 }, "Tracks", StringArray { "3", "4" }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "preview", 1 }, "Preview Sound", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bpm", 1 }, "Standalone BPM", NormalisableRange<float> (40.f, 240.f, 0.1f), 120.f));
    for (int t = 0; t < kMaxTracks; ++t)
    {
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "mute" + String (t + 1), 1 }, "Mute " + String (t + 1), false));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { "solo" + String (t + 1), 1 }, "Solo " + String (t + 1), false));
    }
    return l;
}

StackRollProcessor::StackRollProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STACKROLL", createLayout())
{
    static const int defaultBase[] = { 60, 48, 36, 36 };   // lead, chords, bass, drums
    for (int t = 0; t < kMaxTracks; ++t) laneBase[(size_t) t].store (defaultBase[t]);
    events.reserve (1024);
    pTracks = apvts.getRawParameterValue ("tracks"); pPreview = apvts.getRawParameterValue ("preview"); pBpm = apvts.getRawParameterValue ("bpm");
    for (int t = 0; t < kMaxTracks; ++t)
    {
        pSolo[(size_t) t] = apvts.getRawParameterValue ("solo" + juce::String (t + 1));
        pMute[(size_t) t] = apvts.getRawParameterValue ("mute" + juce::String (t + 1));
    }
    pattern.bars = barsFromChoice (1);
    apvts.addParameterListener ("bars", this);
}

void StackRollProcessor::parameterChanged (const juce::String&, float v)
{
    editPattern ([&] (Pattern& p) { p.setBars (barsFromChoice ((int) v)); });
}

void StackRollProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    engine.reset();
    for (auto& v : voices) v = {};
    internalPpq = 0.0;
}

void StackRollProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();   // this plug-in generates its own notes
    const int n = buffer.getNumSamples();
    buffer.clear();

    // ---- transport: host when it is playing, otherwise the standalone clock ----
    bool playing = false; double ppq = 0.0, bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying() && pos->getPpqPosition().hasValue()) { playing = true; ppq = *pos->getPpqPosition(); }
        }
    if (! playing && wrapperType == wrapperType_Standalone && internalPlay.load())
    {
        bpm = pBpm->load();
        playing = true; ppq = internalPpq;
        internalPpq += n * bpm / 60.0 / sr;
    }
    else if (! internalPlay.load()) internalPpq = 0.0;

    // ---- which tracks sound ----
    const int visible = pTracks->load() > 0.5f ? 4 : 3;
    bool anySolo = false;
    for (int t = 0; t < visible; ++t) anySolo |= pSolo[(size_t) t]->load() > 0.5f;
    unsigned mask = 0;
    for (int t = 0; t < visible; ++t)
    {
        const bool solo = pSolo[(size_t) t]->load() > 0.5f, mute = pMute[(size_t) t]->load() > 0.5f;
        if (anySolo ? solo : ! mute) mask |= 1u << t;
    }

    events.clear();
    {
        const juce::SpinLock::ScopedTryLockType sl (patternLock);
        if (sl.isLocked())
            engine.process (pattern, ppq, n, sr * 60.0 / juce::jmax (1.0, bpm), playing, mask, events);
        else if (! playing) engine.flushAll (events);
    }
    playheadPpq.store (playing ? ppq : -1.0);

    for (const auto& e : events)
        midi.addEvent (e.on ? juce::MidiMessage::noteOn (e.channel, e.note, (juce::uint8) e.velocity)
                            : juce::MidiMessage::noteOff (e.channel, e.note), e.sampleOffset);

    // ---- click-to-hear audition from the editor ----
    const int req = pendingAudition.exchange (-1);
    if (req >= 0)
    {
        if (auditionOffCountdown >= 0) midi.addEvent (juce::MidiMessage::noteOff (auditionChannel, auditionNote_), 0);
        auditionChannel = req / 128 + 1; auditionNote_ = req % 128;
        midi.addEvent (juce::MidiMessage::noteOn (auditionChannel, auditionNote_, (juce::uint8) 100), 0);
        auditionOffCountdown = (int) (0.2 * sr);
    }
    else if (auditionOffCountdown >= 0)
    {
        auditionOffCountdown -= n;
        if (auditionOffCountdown < 0) midi.addEvent (juce::MidiMessage::noteOff (auditionChannel, auditionNote_), n - 1);
    }

    if (pPreview->load() > 0.5f) renderPreview (buffer, midi);
}

void StackRollProcessor::renderPreview (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi)
{
    const int n = buffer.getNumSamples();
    auto* L = buffer.getWritePointer (0); auto* R = buffer.getWritePointer (1);
    auto it = midi.begin();
    for (int i = 0; i < n; ++i)
    {
        while (it != midi.end() && (*it).samplePosition <= i)
        {
            const auto m = (*it).getMessage(); ++it;
            if (m.isNoteOn())
            {
                Voice* v = nullptr;
                for (auto& x : voices) if (! x.active) { v = &x; break; }
                if (v == nullptr) v = &voices[0];
                *v = {}; v->active = true; v->ch = m.getChannel(); v->note = m.getNoteNumber();
                v->freq = (float) juce::MidiMessage::getMidiNoteInHertz (v->note); v->env = 1.0f;
            }
            else if (m.isNoteOff())
                for (auto& x : voices) if (x.active && ! x.released && x.ch == m.getChannel() && x.note == m.getNoteNumber()) { x.released = true; break; }
        }
        float s = 0.f;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            float o;
            if (v.ch == 4)   // drum lane: kick below 38, otherwise noise tick
            {
                if (v.note < 38) { v.freq = juce::jmax (45.f, v.freq * 0.9995f); o = std::sin (v.phase * juce::MathConstants<float>::twoPi) * v.env; v.env *= 0.9997f; }
                else { o = (rng.nextFloat() * 2.f - 1.f) * v.env * 0.6f; v.env *= (v.note < 40 ? 0.9992f : 0.998f); }
                v.released = false;
            }
            else
            {
                if (v.ch == 3) o = std::sin (v.phase * juce::MathConstants<float>::twoPi);            // bass: sine
                else if (v.ch == 2) o = (v.phase < 0.5f ? 1.f : -1.f) * 0.5f;                         // chords: square
                else o = (2.f * v.phase - 1.f) * 0.6f;                                                  // lead: saw
                o *= v.env;
                v.env *= v.released ? 0.998f : 0.99997f;
            }
            v.phase += v.freq / (float) sr; if (v.phase >= 1.f) v.phase -= 1.f;
            if (v.env < 0.0005f) v.active = false;
            s += o * 0.18f;
        }
        s = std::tanh (s);
        L[i] += s; R[i] += s;
    }
}

juce::AudioProcessorEditor* StackRollProcessor::createEditor() { return new StackRollEditor (*this); }

void StackRollProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    const auto p = getPatternCopy();
    state.setProperty ("notes", juce::String (p.serialise()), nullptr);
    for (int t = 0; t < kMaxTracks; ++t) state.setProperty ("laneBase" + juce::String (t), getLaneBase (t), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void StackRollProcessor::setStateInformation (const void* data, int size)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, size));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    const auto state = juce::ValueTree::fromXml (*xml);
    apvts.replaceState (state);
    editPattern ([&] (Pattern& p)
    {
        p.notes.clear();
        p.bars = barsFromChoice ((int) *apvts.getRawParameterValue ("bars"));
        p.parse (state.getProperty ("notes", "").toString().toStdString());
    });
    for (int t = 0; t < kMaxTracks; ++t)
        setLaneBase (t, state.getProperty ("laneBase" + juce::String (t), getLaneBase (t)));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new StackRollProcessor(); }
