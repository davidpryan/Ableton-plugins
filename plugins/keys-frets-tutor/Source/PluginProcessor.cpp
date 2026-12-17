#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;

static juce::StringArray keyNames() { return { "C", "C#/Db", "D", "Eb", "E", "F", "F#/Gb", "G", "Ab", "A", "Bb", "B" }; }

juce::AudioProcessorValueTreeState::ParameterLayout TutorProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    // Order matters: the first parameters appear first in Live's Configure mode / Push.
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("tab"), "Exercise",
        juce::StringArray { "Circle of Fifths", "Scales and Modes", "Sight-Reading", "Fretboard" }, 1));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("quiz"), "Quiz Mode", true));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("key"), "Key", keyNames(), 0));
    {
        juce::StringArray sc; for (const auto& s : kft::scales()) sc.add (s.name);
        l.add (std::make_unique<juce::AudioParameterChoice> (id ("scale"), "Scale", sc, 0));
    }
    l.add (std::make_unique<juce::AudioParameterInt> (id ("level"), "Level", 1, kft::MaxLevel, 1));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("auto"), "Auto Level", true));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("clef"), "Clef", juce::StringArray { "Treble", "Bass", "Grand Staff" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("direction"), "Scale Direction", juce::StringArray { "Ascending", "Descending", "Up and Down" }, 0));
    {
        juce::StringArray tn; for (const auto& t : kft::tunings()) tn.add (t.name);
        l.add (std::make_unique<juce::AudioParameterChoice> (id ("tuning"), "Tuning", tn, 0));
    }
    l.add (std::make_unique<juce::AudioParameterBool> (id ("strict"), "Exact Octave", false));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("lefty"), "Left-Handed", false));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("autonext"), "Next After Correct", true));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("sound"), "Sound", true));
    l.add (std::make_unique<APF> (id ("volume"), "Volume", juce::NormalisableRange<float> (-36.f, 6.f, 0.1f), -8.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<APF> (id ("tempo"), "Demo Tempo", juce::NormalisableRange<float> (40.f, 200.f, 1.f), 100.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("BPM")));
    return l;
}

TutorProcessor::TutorProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      trainer ((uint32_t) juce::Time::currentTimeMillis()),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pTab = apvts.getRawParameterValue ("tab"); pMode = apvts.getRawParameterValue ("quiz");
    pKey = apvts.getRawParameterValue ("key"); pScale = apvts.getRawParameterValue ("scale");
    pLevel = apvts.getRawParameterValue ("level"); pAuto = apvts.getRawParameterValue ("auto");
    pClef = apvts.getRawParameterValue ("clef"); pDir = apvts.getRawParameterValue ("direction");
    pTuning = apvts.getRawParameterValue ("tuning"); pStrict = apvts.getRawParameterValue ("strict");
    pLefty = apvts.getRawParameterValue ("lefty"); pAutoNext = apvts.getRawParameterValue ("autonext");
    pSound = apvts.getRawParameterValue ("sound"); pVol = apvts.getRawParameterValue ("volume");
    pTempo = apvts.getRawParameterValue ("tempo");
    loadProgress();
}

bool TutorProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void TutorProcessor::prepareToPlay (double rate, int)
{
    sr = rate; tone.prepare (rate);
    { const juce::SpinLock::ScopedLockType sl (demoLock); audioSeq = demo.seq; }   // do not replay an old demo
    heldLo = 0; heldHi = 0;
}

void TutorProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    buf.clear();
    const bool sound = pSound->load() > 0.5f;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const int note = m.getNoteNumber();
            if (note < 128) { if (note < 64) heldLo.fetch_or (1ull << note); else heldHi.fetch_or (1ull << (note - 64)); }
            int s1, n1, s2, n2; fifo.prepareToWrite (1, s1, n1, s2, n2);
            if (n1 > 0) { fifoData[(size_t) s1] = note; fifo.finishedWrite (1); }
            if (sound) tone.noteOn (note, m.getFloatVelocity());
        }
        else if (m.isNoteOff())
        {
            const int note = m.getNoteNumber();
            if (note < 64) heldLo.fetch_and (~(1ull << note)); else heldHi.fetch_and (~(1ull << (note - 64)));
            tone.noteOff (note);
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { heldLo = 0; heldHi = 0; tone.allOff(); }
    }

    {
        const juce::SpinLock::ScopedTryLockType tl (demoLock);
        if (tl.isLocked() && demo.seq != audioSeq)
        {
            audioSeq = demo.seq;
            if (sound && demo.count > 0) tone.schedule (demo.notes, demo.count, demo.gapMs, demo.lenMs, demo.chord);
        }
    }

    if (nch > 0)
    {
        float* l = buf.getWritePointer (0);
        float* r = nch > 1 ? buf.getWritePointer (1) : buf.getWritePointer (0);
        if (nch == 1) { tone.process (l, l, n, juce::Decibels::decibelsToGain (pVol->load())); for (int i = 0; i < n; ++i) l[i] *= 0.5f; }
        else tone.process (l, r, n, juce::Decibels::decibelsToGain (pVol->load()));
        for (int c = 2; c < nch; ++c) buf.clear (c, 0, n);
    }

    float peak = 0.f; bool bad = false;
    for (int c = 0; c < juce::jmin (2, nch) && ! bad; ++c)
    {
        auto* d = buf.getReadPointer (c);
        for (int i = 0; i < n; ++i)
        {
            if (! std::isfinite (d[i])) { bad = true; break; }
            peak = juce::jmax (peak, std::abs (d[i]));
        }
    }
    if (bad) { buf.clear(); tone.prepare (sr); peak = 0.f; }      // safety net: never emit NaN/Inf
    outLevel.store (peak);
}

// ---- state accessors ----
int TutorProcessor::tab() const { return juce::jlimit (0, kft::NumExercises - 1, juce::roundToInt (pTab->load())); }
bool TutorProcessor::quiz() const { return pMode->load() > 0.5f; }
int TutorProcessor::keyRoot() const { return juce::jlimit (0, 11, juce::roundToInt (pKey->load())); }
int TutorProcessor::scaleIndex() const { return juce::jlimit (0, kft::numScales() - 1, juce::roundToInt (pScale->load())); }
bool TutorProcessor::autoLevel() const { return pAuto->load() > 0.5f; }
bool TutorProcessor::strictOctave() const { return pStrict->load() > 0.5f; }
bool TutorProcessor::leftHanded() const { return pLefty->load() > 0.5f; }
bool TutorProcessor::autoNext() const { return pAutoNext->load() > 0.5f; }
bool TutorProcessor::flatsForDisplay() const
{
    if (quiz() && q.valid && q.ex == kft::Scales) return kft::keyPrefersFlats (q.root, kft::isMinorish (q.scale));
    if (quiz() && q.valid && q.ex == kft::Circle && q.circleHi >= 0) return kft::signedAccidentals (q.circleHi) < 0;
    return kft::keyPrefersFlats (keyRoot(), kft::isMinorish (scaleIndex()));
}
int TutorProcessor::effectiveLevel() const
{
    return autoLevel() ? trainer.stats[(size_t) tab()].level : juce::jlimit (1, kft::MaxLevel, juce::roundToInt (pLevel->load()));
}
kft::Opts TutorProcessor::opts() const
{
    kft::Opts o;
    o.clef = juce::jlimit (0, 2, juce::roundToInt (pClef->load()));
    o.dir = juce::jlimit (0, 2, juce::roundToInt (pDir->load()));
    o.tuning = juce::jlimit (0, (int) kft::tunings().size() - 1, juce::roundToInt (pTuning->load()));
    o.strictOctave = strictOctave();
    return o;
}
std::vector<int> TutorProcessor::heldNotes() const
{
    std::vector<int> v;
    const auto lo = heldLo.load(), hi = heldHi.load();
    for (int i = 0; i < 64; ++i) { if (lo & (1ull << i)) v.push_back (i); if (hi & (1ull << i)) v.push_back (64 + i); }
    return v;
}

// ---- exercise flow (message thread) ----
void TutorProcessor::ensureQuestion()
{
    if (! quiz()) return;
    if (! q.valid || q.ex != tab() || q.level != effectiveLevel()) newQuestion();
}

void TutorProcessor::newQuestion()
{
    q = trainer.make (tab(), effectiveLevel(), opts());
    lastResult = 0;
    statusText = quiz() ? "Play your answer on the MIDI keyboard, or click the piano, fretboard or circle." : "Explore mode: play any notes and watch them light up.";
}

std::vector<int> TutorProcessor::scaleDemo (int root, int scale, bool octave) const
{
    std::vector<int> v;
    const int base = 60 + (root > 6 ? root - 12 : root);
    int prev = base - 1;
    for (int pc : kft::scalePcs (root, scale))
    {
        int m = base + kft::mod12 (pc - root);
        while (m <= prev) m += 12;
        v.push_back (m); prev = m;
    }
    if (octave) v.push_back (base + 12);
    return v;
}

void TutorProcessor::sendDemo (const std::vector<int>& notes, int gapMs, int lenMs, bool chord)
{
    const juce::SpinLock::ScopedLockType sl (demoLock);
    demo.count = juce::jmin ((int) notes.size(), kft::Tone::MaxEvents);
    for (int i = 0; i < demo.count; ++i) demo.notes[i] = notes[(size_t) i];
    demo.gapMs = gapMs; demo.lenMs = lenMs; demo.chord = chord; ++demo.seq;
}

void TutorProcessor::hear()
{
    const int beatMs = juce::roundToInt (60000.f / juce::jmax (30.f, pTempo->load()));
    const bool asking = quiz() && q.valid && ! q.done;
    if (quiz() && ! q.valid) ensureQuestion();
    if (quiz() && q.valid)
    {
        switch (q.ex)
        {
            case kft::Circle:
            {
                if (q.circleHi >= -12 && q.circleHi < 12)
                {
                    const int r = kft::circleMajorPc (q.circleHi);
                    sendDemo ({ 60 + r, 64 + r, 67 + r }, beatMs / 2, beatMs, false);   // the key's tonic triad, as a reference
                }
                else sendDemo ({ 60, 64, 67 }, beatMs / 2, beatMs, false);
                return;
            }
            case kft::Scales:
                if (asking) sendDemo ({ 60 + (q.root > 6 ? q.root - 12 : q.root) }, 0, beatMs, false);   // just the tonic until it is solved
                else { auto v = scaleDemo (q.root, q.scale, true); sendDemo (v, beatMs / 2, beatMs / 2 - 20, false); }
                return;
            case kft::SightRead: sendDemo ({ q.midi }, 0, beatMs, false); return;
            default:
            {
                const int open = kft::fretPitch (q.tuning, q.str, 0);
                if (asking && q.kind == kft::FindOnString) sendDemo ({ open }, 0, beatMs, false);          // the open string, as a reference
                else sendDemo ({ kft::fretPitch (q.tuning, q.str, q.fret) }, 0, beatMs, false);
                return;
            }
        }
    }
    const int r = keyRoot(), s = scaleIndex();
    if (tab() == kft::Circle)
    {
        const bool minor = kft::isMinorish (s);
        sendDemo ({ 60 + r, 60 + r + (minor ? 3 : 4), 60 + r + 7, 72 + r }, beatMs / 2, beatMs, false);
    }
    else sendDemo (scaleDemo (r, s, true), beatMs / 2, beatMs / 2 - 20, false);
}

juce::String TutorProcessor::answerText() const
{
    if (! q.valid) return {};
    switch (q.ex)
    {
        case kft::Circle:
        {
            const int pc = q.seq[0];
            const bool flats = q.circleHi >= 6 || (q.circleHi >= 0 && kft::signedAccidentals (q.circleHi) < 0);
            if (q.kind == kft::RelMinor) return kft::noteName (pc, flats) + "m";
            if (q.kind == kft::KeyFromSig) return kft::circleMajorLabel (kft::circlePosOfMajor (pc)) + " major";
            if (q.kind == kft::RelMajor) return kft::noteName (pc, flats) + " major";
            return kft::noteName (pc, flats);
        }
        case kft::SightRead:
        {
            const int letter = q.diatonic % 7, oct = q.diatonic / 7;
            const int alt = q.midi - (12 * (oct + 1) + kft::naturalPc[letter]);
            return std::string (1, kft::letterChar (letter)) + kft::accString (alt) + std::to_string (oct);
        }
        case kft::Fretboard: return kft::noteNameBoth (q.seq[0]);
        default:
        {
            juce::String s; for (auto& n : kft::spellScale (q.root, q.scale)) s << n << " ";
            return s.trim();
        }
    }
}

void TutorProcessor::judge (int midi, int str, int fret)
{
    if (! quiz()) return;
    ensureQuestion();
    if (! q.valid || q.done) return;
    trainer.autoLevelFlag = autoLevel();
    std::string msg;
    const auto r = trainer.answer (q, midi, opts(), str, fret, &msg);
    switch (r)
    {
        case kft::Progress: statusText = "Good. Keep going."; lastResult = 1; break;
        case kft::Wrong:    statusText = msg; lastResult = 2; break;
        case kft::Correct:  statusText = juce::String ("Correct: ") + answerText(); lastResult = 1; if (! msg.empty()) statusText = juce::String (msg); break;
        case kft::Failed:   statusText = (q.ex == kft::Scales ? juce::String (msg) + "  It is: " : juce::String (msg.empty() ? "It was " : msg + "  It was ")) + answerText(); lastResult = 2; break;
        case kft::Ignored: return;
    }
    if (r == kft::Correct || r == kft::Failed)
    {
        if (trainer.lastChange > 0) statusText << "   Level up!";
        if (trainer.lastChange < 0) statusText << "   Dropped a level to rebuild.";
        saveProgress();
    }
}

void TutorProcessor::pump()
{
    int start1, n1, start2, n2;
    fifo.prepareToRead (fifo.getNumReady(), start1, n1, start2, n2);
    std::vector<int> got;
    for (int i = 0; i < n1; ++i) got.push_back (fifoData[(size_t) (start1 + i)]);
    for (int i = 0; i < n2; ++i) got.push_back (fifoData[(size_t) (start2 + i)]);
    fifo.finishedRead (n1 + n2);
    for (int midi : got)
    {
        lastNote = midi;
        keyFinder.noteOn (midi);
        judge (midi, -1, -1);
    }
}

void TutorProcessor::clickNote (int midi, int str, int fret)
{
    lastNote = midi;
    keyFinder.noteOn (midi);
    judge (midi, str, fret);
    sendDemo ({ midi }, 0, 450, false);      // hear what you clicked
}

void TutorProcessor::clearEvents() { fifo.finishedRead (fifo.getNumReady()); lastNote = -1; }

void TutorProcessor::resetProgress() { trainer.reset(); saveProgress(); q = kft::Question(); keyFinder.reset(); ensureQuestion(); }

// ---- progress file (shared across instances) ----
juce::File TutorProcessor::progressFile()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Keys and Frets Tutor").getChildFile ("progress.txt");
}
void TutorProcessor::saveProgress()
{
    auto f = progressFile();
    if (f.getParentDirectory().createDirectory().wasOk()) f.replaceWithText (trainer.serialize());
}
void TutorProcessor::loadProgress()
{
    auto f = progressFile();
    if (f.existsAsFile()) trainer.deserialize (f.loadFileAsString().trim().toStdString());
}

// ---- presets & state ----
int TutorProcessor::getNumPrograms() { return (int) kft::factoryPresets().size(); }
const juce::String TutorProcessor::getProgramName (int i) { return kft::factoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void TutorProcessor::setCurrentProgram (int i) { applyFactory (i); }

void TutorProcessor::applyFactory (int i)
{
    auto& all = kft::factoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* r = apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    set ("tab", (float) p.tab); set ("quiz", p.quiz ? 1.f : 0.f); set ("level", (float) p.level); set ("auto", p.autoLevel ? 1.f : 0.f);
    set ("key", (float) p.key); set ("scale", (float) p.scale); set ("clef", (float) p.clef); set ("direction", (float) p.dir);
    set ("tuning", (float) p.tuning); set ("strict", p.strict ? 1.f : 0.f);
    currentPreset = i;
}

void TutorProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("progress", juce::String (trainer.serialize()), nullptr);
    s.setProperty ("preset", currentPreset, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}
void TutorProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) s.getProperty ("preset", 0));
            if (s.hasProperty ("progress")) trainer.deserialize (s.getProperty ("progress").toString().toStdString());
            apvts.replaceState (s);
            q = kft::Question();     // the editor (or the next note) makes a fresh question
        }
}

juce::AudioProcessorEditor* TutorProcessor::createEditor() { return new TutorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TutorProcessor(); }
