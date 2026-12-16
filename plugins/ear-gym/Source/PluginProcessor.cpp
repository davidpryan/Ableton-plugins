#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;

juce::AudioProcessorValueTreeState::ParameterLayout EarGymProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    // Order matters: the first parameters appear first in Live's Configure mode / Push.
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("exercise"), "Exercise",
        juce::StringArray { "Intervals", "Chords", "EQ Frequency", "Compression", "Timing" }, 0));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("level"), "Level", 1, eargym::MaxLevel, 1));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("auto"), "Auto Level", true));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("source"), "Source",
        juce::StringArray { "Built-in", "Input Audio" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("direction"), "Direction",
        juce::StringArray { "Ascending", "Descending", "Harmonic", "Random" }, 3));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("autoplay"), "Autoplay", true));
    l.add (std::make_unique<APF> (id ("volume"), "Volume", juce::NormalisableRange<float> (-36.f, 6.f, 0.1f), -6.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

EarGymProcessor::EarGymProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      trainer ((uint32_t) juce::Time::currentTimeMillis()),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pEx = apvts.getRawParameterValue ("exercise"); pLevel = apvts.getRawParameterValue ("level");
    pAuto = apvts.getRawParameterValue ("auto"); pSource = apvts.getRawParameterValue ("source");
    pDir = apvts.getRawParameterValue ("direction"); pVol = apvts.getRawParameterValue ("volume");
    pAutoplay = apvts.getRawParameterValue ("autoplay");
    loadProgress();
}

bool EarGymProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

void EarGymProcessor::prepareToPlay (double rate, int)
{
    sr = rate; engine.prepare (rate);
    sVol.reset (rate, 0.03); sVol.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pVol->load()));
    { const juce::SpinLock::ScopedLockType sl (boxLock); audioSeq = box.seq; }   // do not replay an old request
}

void EarGymProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), ch = juce::jmin (2, buf.getNumChannels());
    for (int c = ch; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (ch < 1 || n < 1) return;

    {
        const juce::SpinLock::ScopedTryLockType tl (boxLock);
        if (tl.isLocked() && box.seq != audioSeq)
        {
            audioSeq = box.seq;
            if (box.mode == 0) engine.stop();
            else if (eargym::isLoopExercise (box.q.ex)) engine.setLoop (box.q, box.mode);
            else engine.playNotes (box.q, box.mode == 1);
        }
    }

    float* d0 = buf.getWritePointer (0);
    float* d1 = ch > 1 ? buf.getWritePointer (1) : d0;
    const bool useInput = pSource->load() > 0.5f;
    sVol.setTargetValue (juce::Decibels::decibelsToGain (pVol->load()));
    // The volume smoother is stepped per block (training audio only needs a click-free level change).
    const float v0 = sVol.skip (n);
    engine.process (d0, d1, n, ch > 1, useInput, v0);

    float peak = 0.f; bool bad = false;
    for (int i = 0; i < n; ++i)
    {
        const float a = d0[i], b = ch > 1 ? d1[i] : a;
        if (! std::isfinite (a) || ! std::isfinite (b)) { bad = true; break; }
        peak = juce::jmax (peak, std::abs (a), std::abs (b));
    }
    if (bad) { buf.clear(); engine.prepare (sr); peak = 0.f; }   // safety net: never emit NaN/Inf
    outLevel.store (peak); enginePlaying.store (engine.isPlaying());
}

// ---- exercise flow (message thread) ----
int EarGymProcessor::exercise() const { return juce::jlimit (0, eargym::NumExercises - 1, juce::roundToInt (pEx->load())); }
bool EarGymProcessor::autoLevel() const { return pAuto->load() > 0.5f; }
int EarGymProcessor::effectiveLevel() const
{
    return autoLevel() ? trainer.stats[(size_t) exercise()].level : juce::jlimit (1, eargym::MaxLevel, juce::roundToInt (pLevel->load()));
}

void EarGymProcessor::send (int mode)
{
    const juce::SpinLock::ScopedLockType sl (boxLock);
    box.q = q; box.mode = mode; ++box.seq;
}

void EarGymProcessor::ensureQuestion()
{
    if (! q.valid || q.ex != exercise() || q.level != effectiveLevel()) newQuestion();
}

void EarGymProcessor::newQuestion()
{
    const bool wasLooping = loopState != 0;
    q = trainer.make (exercise(), effectiveLevel(), juce::roundToInt (pDir->load()));
    answered = false; lastPicked = -1; lastCorrect = false;
    statusText = "Listen, then pick your answer.";
    if (eargym::isLoopExercise (q.ex))
    {
        loopState = wasLooping || pAutoplay->load() > 0.5f ? 1 : 0;      // start on A (reference)
        send (loopState);
    }
    else
    {
        loopState = 0;
        if (pAutoplay->load() > 0.5f) send (2); else send (0);
    }
}

void EarGymProcessor::playQuestion()
{
    ensureQuestion();
    if (eargym::isLoopExercise (q.ex)) loopState = 2;
    send (2);
}
void EarGymProcessor::playReference()
{
    ensureQuestion();
    if (eargym::isLoopExercise (q.ex)) loopState = 1;
    send (1);
}
void EarGymProcessor::stopPlayback() { loopState = 0; send (0); }

bool EarGymProcessor::submit (int v)
{
    if (! q.valid || answered) return false;
    const bool ok = v == q.answer;
    answered = true; lastPicked = v; lastCorrect = ok;
    const int change = trainer.record (q.ex, v, ok, autoLevel());
    juce::String correctName = eargym::choiceLabel (q.ex, q.answer);
    if (q.ex == eargym::Intervals) correctName = eargym::intervalLong (q.answer);
    statusText = ok ? "Correct: " + correctName : "It was " + correctName;
    if (q.ex == eargym::EqFreq) statusText << (q.gainDb < 0 ? " (cut)" : " (boost)");
    if (change > 0) statusText << "   Level up!";
    if (change < 0) statusText << "   Dropped a level to rebuild.";
    saveProgress();
    // Let the user hear the answer: loops jump to B, notes replay.
    if (eargym::isLoopExercise (q.ex)) { loopState = 2; send (2); }
    return ok;
}

void EarGymProcessor::resetProgress() { trainer.reset(); saveProgress(); q = eargym::Question(); ensureQuestion(); }

// ---- progress file (shared across instances) ----
juce::File EarGymProcessor::progressFile()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Ear Gym").getChildFile ("progress.txt");
}
void EarGymProcessor::saveProgress()
{
    auto f = progressFile();
    if (f.getParentDirectory().createDirectory().wasOk()) f.replaceWithText (trainer.serialize());
}
void EarGymProcessor::loadProgress()
{
    auto f = progressFile();
    if (f.existsAsFile()) trainer.deserialize (f.loadFileAsString().trim().toStdString());
}

// ---- presets & state ----
int EarGymProcessor::getNumPrograms() { return (int) eargym::factoryPresets().size(); }
const juce::String EarGymProcessor::getProgramName (int i) { return eargym::factoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void EarGymProcessor::setCurrentProgram (int i) { applyFactory (i); }

void EarGymProcessor::applyFactory (int i)
{
    auto& all = eargym::factoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* r = apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    set ("exercise", (float) p.exercise); set ("level", (float) p.level); set ("auto", p.autoLevel ? 1.f : 0.f);
    set ("source", (float) p.source); set ("direction", (float) p.direction); set ("volume", p.volumeDb);
    set ("autoplay", p.autoplay ? 1.f : 0.f);
    currentPreset = i;
}

void EarGymProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("progress", juce::String (trainer.serialize()), nullptr);
    s.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void EarGymProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) s.getProperty ("preset", 0));
            if (s.hasProperty ("progress")) trainer.deserialize (s.getProperty ("progress").toString().toStdString());
            apvts.replaceState (s);
            q = eargym::Question();     // the editor (or the next play) makes a fresh question
        }
}

juce::AudioProcessorEditor* EarGymProcessor::createEditor() { return new EarGymEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EarGymProcessor(); }
