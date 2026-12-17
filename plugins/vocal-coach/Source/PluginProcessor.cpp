#include "PluginProcessor.h"
#include "UI/PluginEditor.h"

using APF = juce::AudioParameterFloat;

juce::AudioProcessorValueTreeState::ParameterLayout VocalCoachProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    juce::StringArray exNames;
    for (auto& e : vc::exercises()) exNames.add (e.name);
    // Order matters: the first parameters appear first in Live's Configure mode / Push.
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("mode"), "Mode",
        juce::StringArray { "Exercise", "Follow MIDI", "Free Sing" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("exercise"), "Exercise", exNames, 0));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("root"), "Root Note", 36, 72, 55));
    l.add (std::make_unique<APF> (id ("bpm"), "Tempo", juce::NormalisableRange<float> (40.f, 160.f, 1.f), 80.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("bpm")));
    l.add (std::make_unique<APF> (id ("tolerance"), "Tolerance", juce::NormalisableRange<float> (10.f, 100.f, 1.f), 35.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("cents")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("octave"), "Octave Tolerant", true));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("guide"), "Guide Tone", true));
    l.add (std::make_unique<APF> (id ("guidevol"), "Guide Volume", juce::NormalisableRange<float> (-36.f, 0.f, 0.1f), -10.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("loop"), "Loop", false));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("range"), "Voice Range",
        juce::StringArray { "Low (bass, baritone)", "Mid", "High (soprano, whistle)" }, 1));
    l.add (std::make_unique<APF> (id ("gate"), "Gate", juce::NormalisableRange<float> (-70.f, -20.f, 0.5f), -50.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<APF> (id ("trim"), "Input Trim", juce::NormalisableRange<float> (-12.f, 24.f, 0.1f), 0.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("monitor"), "Monitor Input", false));
    l.add (std::make_unique<APF> (id ("monvol"), "Monitor Volume", juce::NormalisableRange<float> (-36.f, 6.f, 0.1f), -6.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

VocalCoachProcessor::VocalCoachProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pMode = apvts.getRawParameterValue ("mode"); pEx = apvts.getRawParameterValue ("exercise");
    pRoot = apvts.getRawParameterValue ("root"); pBpm = apvts.getRawParameterValue ("bpm");
    pTol = apvts.getRawParameterValue ("tolerance"); pOct = apvts.getRawParameterValue ("octave");
    pGuide = apvts.getRawParameterValue ("guide"); pGuideVol = apvts.getRawParameterValue ("guidevol");
    pLoop = apvts.getRawParameterValue ("loop"); pRange = apvts.getRawParameterValue ("range");
    pGate = apvts.getRawParameterValue ("gate"); pTrim = apvts.getRawParameterValue ("trim");
    pMonitor = apvts.getRawParameterValue ("monitor"); pMonVol = apvts.getRawParameterValue ("monvol");
    core.setParams (readParams());
    if (progressFile().existsAsFile()) loadProgress (progressFile().loadFileAsString());
}

bool VocalCoachProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono()) && o == l.getMainInputChannelSet();
}

vc::CoachParams VocalCoachProcessor::readParams() const
{
    vc::CoachParams p;
    p.mode = (vc::Mode) juce::jlimit (0, 2, juce::roundToInt (pMode->load()));
    p.exercise = juce::jlimit (0, vc::numExercises() - 1, juce::roundToInt (pEx->load()));
    p.root = juce::roundToInt (pRoot->load());
    p.bpm = pBpm->load(); p.toleranceCents = pTol->load();
    p.octaveTolerant = pOct->load() > 0.5f; p.guideOn = pGuide->load() > 0.5f;
    p.guideGainDb = pGuideVol->load(); p.loop = pLoop->load() > 0.5f;
    p.range = juce::jlimit (0, 2, juce::roundToInt (pRange->load())); p.gateDb = pGate->load();
    return p;
}

void VocalCoachProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    core.prepare (rate);
    core.setParams (readParams());
}

void VocalCoachProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (nch < 1 || n < 1) return;

    core.setParams (readParams());
    for (const auto m : midi) {
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) core.noteOn (msg.getNoteNumber());
        else if (msg.isNoteOff()) core.noteOff (msg.getNoteNumber());
        else if (msg.isAllNotesOff() || msg.isAllSoundOff()) core.noteOff (-1);
    }
    midi.clear();

    const float trim = juce::Decibels::decibelsToGain (pTrim->load());
    const bool monitor = pMonitor->load() > 0.5f;
    const float monGain = juce::Decibels::decibelsToGain (pMonVol->load());
    const int ch = juce::jmin (2, nch);
    std::array<float, 512> guide {};
    float peak = 0.f;

    for (int off = 0; off < n; off += 512) {
        const int cn = juce::jmin (512, n - off);
        for (int i = 0; i < cn; ++i) {
            float s = buf.getSample (0, off + i);
            if (ch > 1) s = 0.5f * (s + buf.getSample (1, off + i));
            if (! std::isfinite (s)) s = 0.f;
            s *= trim;
            mono[(size_t) i] = s;
            peak = juce::jmax (peak, std::abs (s));
        }
        core.process (mono.data(), guide.data(), cn);
        for (int c = 0; c < nch; ++c) {
            float* d = buf.getWritePointer (c) + off;
            for (int i = 0; i < cn; ++i) {
                float y = guide[(size_t) i] + (monitor && c < 2 ? d[i] * trim * monGain : 0.f);
                d[i] = std::isfinite (y) ? juce::jlimit (-1.f, 1.f, y) : 0.f;   // never emit NaN/Inf, never clip the speakers
            }
        }
    }
    inLevelDb.store (juce::Decibels::gainToDecibels (peak, -120.f));
}

// ---- message thread
void VocalCoachProcessor::fitToRange()
{
    const auto lo = core.comfLow.load(), hi = core.comfHigh.load();
    if (hi <= lo) return;
    vc::RangeFinder::Info r; r.valid = true; r.comfLow = lo; r.comfHigh = hi;
    const int ex = juce::jlimit (0, vc::numExercises() - 1, juce::roundToInt (pEx->load()));
    const int root = juce::jlimit (36, 72, vc::RangeFinder::fitRoot (r, vc::exercises()[(size_t) ex]));
    if (auto* p = apvts.getParameter ("root"))
        p->setValueNotifyingHost (p->convertTo0to1 ((float) root));
}

void VocalCoachProcessor::pollRun()
{
    const int fr = core.finishedRuns.load();
    if (fr != seenRuns) {
        seenRuns = fr;
        lastSummary = core.lastRun();
        const int ex = juce::jlimit (0, 63, juce::roundToInt (pEx->load()));
        ++runs[(size_t) ex];
        bests[(size_t) ex] = juce::jmax (bests[(size_t) ex], lastSummary.accuracy);
        finishedFlag = true; dirty = true;
    }
    const auto now = juce::Time::getMillisecondCounter();
    if (core.rangeHigh.load() > 0 && now - lastSaveMs > 15000) dirty = true;      // keep the measured range between sessions
    if (dirty) { dirty = false; lastSaveMs = now; saveProgress(); }
}

void VocalCoachProcessor::applyFactory (int index)
{
    const auto& all = vocalcoach::factoryPresets();
    if (index < 0 || index >= (int) all.size()) return;
    currentPreset = index;
    const auto& p = all[(size_t) index];
    auto set = [this] (const char* id, float v) {
        if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v));
    };
    set ("mode", (float) p.mode); set ("exercise", (float) p.exercise); set ("root", (float) p.root);
    set ("bpm", p.bpm); set ("tolerance", p.tolCents); set ("octave", p.octaveTol ? 1.f : 0.f);
    set ("guide", p.guide ? 1.f : 0.f); set ("loop", p.loop ? 1.f : 0.f);
    core.requestStop();
}

int VocalCoachProcessor::getNumPrograms() { return (int) vocalcoach::factoryPresets().size(); }
void VocalCoachProcessor::setCurrentProgram (int i) { applyFactory (i); }
const juce::String VocalCoachProcessor::getProgramName (int i)
{
    const auto& all = vocalcoach::factoryPresets();
    return i >= 0 && i < (int) all.size() ? juce::String (all[(size_t) i].name) : juce::String();
}

// ---- progress: best accuracy per exercise and the measured vocal range
juce::File VocalCoachProcessor::progressFile()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Vocal Coach").getChildFile ("progress.txt");
}

juce::String VocalCoachProcessor::progressText()
{
    juce::String t;
    for (int i = 0; i < vc::numExercises(); ++i)
        if (runs[(size_t) i] > 0) t << "best " << i << " " << juce::String (bests[(size_t) i], 4) << " " << runs[(size_t) i] << "\n";
    const auto range = core.rangeText();
    if (range.size() > 0) t << "range " << juce::String (range) << "\n";
    return t;
}

void VocalCoachProcessor::loadProgress (const juce::String& text)
{
    bests.fill (0.f); runs.fill (0);
    for (auto line : juce::StringArray::fromLines (text)) {
        auto tok = juce::StringArray::fromTokens (line, " ", "");
        if (tok.size() >= 4 && tok[0] == "best") {
            const int i = tok[1].getIntValue();
            if (i >= 0 && i < 64) { bests[(size_t) i] = juce::jlimit (0.f, 1.f, tok[2].getFloatValue()); runs[(size_t) i] = juce::jmax (0, tok[3].getIntValue()); }
        } else if (tok.size() >= 2 && tok[0] == "range") {
            core.loadRange (tok[1].toStdString());
        }
    }
}

void VocalCoachProcessor::saveProgress()
{
    const auto f = progressFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText (progressText());
}

void VocalCoachProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("progress", progressText(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void VocalCoachProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) {
            auto vt = juce::ValueTree::fromXml (*xml);
            const auto prog = vt.getProperty ("progress").toString();
            vt.removeProperty ("progress", nullptr);
            apvts.replaceState (vt);
            if (prog.isNotEmpty()) loadProgress (prog);
            core.setParams (readParams());
        }
}

juce::AudioProcessorEditor* VocalCoachProcessor::createEditor() { return new VocalCoachEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalCoachProcessor(); }
