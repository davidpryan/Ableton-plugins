#include "PluginProcessor.h"
#include "Presets.h"
#include "UI/PluginEditor.h"
#include <cmath>

namespace {
juce::ParameterID pid (const juce::String& s) { return { s, 1 }; }
using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

juce::String percent (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + "%"; }

std::unique_ptr<juce::AudioParameterFloat> fl (const juce::String& id, const juce::String& name, float lo, float hi, float def,
                                               std::function<juce::String (float, int)> text = percent) {
    return std::make_unique<juce::AudioParameterFloat> (pid (id), name, juce::NormalisableRange<float> (lo, hi), def,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (std::move (text)));
}
std::unique_ptr<juce::AudioParameterInt> in (const juce::String& id, const juce::String& name, int lo, int hi, int def) {
    return std::make_unique<juce::AudioParameterInt> (pid (id), name, lo, hi, def);
}
std::unique_ptr<juce::AudioParameterBool> bo (const juce::String& id, const juce::String& name, bool def) {
    return std::make_unique<juce::AudioParameterBool> (pid (id), name, def);
}
std::unique_ptr<juce::AudioParameterChoice> ch (const juce::String& id, const juce::String& name, const juce::StringArray& c, int def) {
    return std::make_unique<juce::AudioParameterChoice> (pid (id), name, c, def);
}
}

Layout LowWalkerProcessor::createLayout() {
    Layout layout;
    // global controls first: these are what Push and Live's device panel show up front
    layout.add (in (ids::slot, "Pattern", 1, lw::kNumSlots, 1));
    layout.add (ch (ids::mode, "Playback Mode", { "Seq", "Seq + Key", "Key" }, 0));
    layout.add (in (ids::octave, "Octave", -3, 3, 0));
    layout.add (bo (ids::followPitch, "Follow Pitch", true));
    layout.add (bo (ids::followVel, "Follow Velocity", false));
    layout.add (bo (ids::matchChord, "Match Minor Chords", true));
    layout.add (bo (ids::followOct, "Follow Octave", false));
    layout.add (fl (ids::velAdjust, "Velocity Adjust", -1.f, 1.f, 0.f));
    layout.add (fl (ids::lenAdjust, "Length Adjust", -1.f, 1.f, 0.f));
    layout.add (in (ids::outChannel, "MIDI Channel", 1, 16, 1));
    layout.add (bo (ids::midiOut, "MIDI Out", true));
    layout.add (bo (ids::synthOn, "Preview Synth", true));
    layout.add (fl (ids::synthVol, "Synth Volume", 0.f, 1.f, 0.7f));
    layout.add (fl (ids::synthTone, "Synth Tone", 0.f, 1.f, 0.35f));

    juce::StringArray rates, shapes;
    for (int i = 0; i < lw::kNumRates; ++i) rates.add (lw::rateName (i));
    for (int i = 0; i < lw::kNumShapes; ++i) shapes.add (lw::shapeName (i));
    const juce::StringArray banks { "A", "B" };
    auto steps = [] (float v, int) { return juce::String (v, 2) + " st"; };

    for (int s = 0; s < lw::kNumSlots; ++s) {
        const auto d = lw::presetSettings (0, s);
        const auto n = "P" + juce::String (s + 1) + " ";
        auto id = [s] (ids::Field f) { return ids::slotId (s, f); };
        layout.add (std::make_unique<juce::AudioParameterInt> (pid (id (ids::Root)), n + "Root Note", 0, 127, d.root,
            juce::AudioParameterIntAttributes().withStringFromValueFunction (
                [] (int v, int) { return juce::MidiMessage::getMidiNoteName (v, true, true, 3); })));
        layout.add (in (id (ids::Steps), n + "Steps", lw::kMinSteps, lw::kMaxSteps, d.steps));
        layout.add (ch (id (ids::Rate), n + "Rate", rates, d.rate));
        layout.add (fl (id (ids::Shuffle), n + "Shuffle", 50.f, 75.f, d.shuffle,
                        [] (float v, int) { return v < 50.5f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + "%"; }));
        layout.add (in (id (ids::Shift), n + "Shift", -32, 32, d.shift));
        layout.add (ch (id (ids::OnBank), n + "Onbeat Bank", banks, d.onBank));
        layout.add (ch (id (ids::OffBank), n + "Offbeat Bank", banks, d.offBank));
        layout.add (in (id (ids::OnGroove), n + "Onbeat Pattern", 0, lw::kNumGrooves - 1, d.onGroove));
        layout.add (in (id (ids::OffGroove), n + "Offbeat Pattern", 0, lw::kNumGrooves - 1, d.offGroove));
        layout.add (in (id (ids::OnVel), n + "Onbeat Velocity", 0, 127, d.onVel));
        layout.add (in (id (ids::OffVel), n + "Offbeat Velocity", 0, 127, d.offVel));
        layout.add (fl (id (ids::OnLen), n + "Onbeat Length", 0.05f, 4.f, d.onLen, steps));
        layout.add (fl (id (ids::OffLen), n + "Offbeat Length", 0.05f, 4.f, d.offLen, steps));
        layout.add (ch (id (ids::Shape), n + "Variation Shape", shapes, d.shape));
        layout.add (fl (id (ids::OnVary), n + "Onbeat Variation", -1.f, 1.f, d.onVary));
        layout.add (fl (id (ids::OffVary), n + "Offbeat Variation", -1.f, 1.f, d.offVary));
        layout.add (fl (id (ids::Range), n + "Note Range", 0.f, 2.f, d.range));
        layout.add (in (id (ids::Minor), n + "Minorness", 0, 4, d.minorness));
        layout.add (in (id (ids::Line), n + "Line", 1, 999, d.line));
        layout.add (fl (id (ids::Movement), n + "Movement", 0.f, 1.f, d.movement));
        layout.add (fl (id (ids::Slide), n + "Slides", 0.f, 1.f, d.slide));
        layout.add (fl (id (ids::Accent), n + "Accents", 0.f, 1.f, d.accent));
    }
    return layout;
}

LowWalkerProcessor::LowWalkerProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "LowWalker", createLayout())
{
    auto p = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    for (int s = 0; s < lw::kNumSlots; ++s)
        for (int f = 0; f < ids::numPerSlot; ++f)
            slotParams[(size_t) s][(size_t) f] = p (ids::slotId (s, f));
    pSlot = p (ids::slot); pMode = p (ids::mode); pFollowPitch = p (ids::followPitch); pFollowVel = p (ids::followVel);
    pMatchChord = p (ids::matchChord); pFollowOct = p (ids::followOct); pOctave = p (ids::octave);
    pVelAdj = p (ids::velAdjust); pLenAdj = p (ids::lenAdjust); pChan = p (ids::outChannel); pMidiOut = p (ids::midiOut);
    pSynthOn = p (ids::synthOn); pSynthVol = p (ids::synthVol); pSynthTone = p (ids::synthTone);

    programs.count = [] { return lw::numPresets(); };
    programs.name = [] (int i) { return juce::String (lw::presetName (i)); };
    programs.load = [this] (int i) { loadPreset (i); };
    programs.currentIndex = [this] { return currentPreset.load(); };
}

int LowWalkerProcessor::currentSlot() const { return juce::jlimit (0, lw::kNumSlots - 1, juce::roundToInt (pSlot->load()) - 1); }

lw::Settings LowWalkerProcessor::settingsFor (int slot) const {
    const auto& p = slotParams[(size_t) juce::jlimit (0, lw::kNumSlots - 1, slot)];
    auto f = [&p] (ids::Field k) { return p[(size_t) k]->load(); };
    auto i = [&f] (ids::Field k) { return juce::roundToInt (f (k)); };
    lw::Settings s;
    s.root = i (ids::Root); s.steps = i (ids::Steps); s.rate = i (ids::Rate); s.shuffle = f (ids::Shuffle); s.shift = i (ids::Shift);
    s.onBank = i (ids::OnBank); s.offBank = i (ids::OffBank); s.onGroove = i (ids::OnGroove); s.offGroove = i (ids::OffGroove);
    s.onVel = i (ids::OnVel); s.offVel = i (ids::OffVel); s.onLen = f (ids::OnLen); s.offLen = f (ids::OffLen);
    s.shape = i (ids::Shape); s.onVary = f (ids::OnVary); s.offVary = f (ids::OffVary); s.range = f (ids::Range);
    s.minorness = i (ids::Minor); s.line = i (ids::Line); s.movement = f (ids::Movement);
    s.slide = f (ids::Slide); s.accent = f (ids::Accent);
    return s;
}

void LowWalkerProcessor::setParam (const juce::String& id, float value) {
    if (auto* p = apvts.getParameter (id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void LowWalkerProcessor::applySettings (int slot, const lw::Settings& s) {
    const float values[ids::numPerSlot] = {
        (float) s.root, (float) s.steps, (float) s.rate, s.shuffle, (float) s.shift, (float) s.onBank, (float) s.offBank,
        (float) s.onGroove, (float) s.offGroove, (float) s.onVel, (float) s.offVel, s.onLen, s.offLen, (float) s.shape,
        s.onVary, s.offVary, s.range, (float) s.minorness, (float) s.line, s.movement, s.slide, s.accent };
    for (int f = 0; f < ids::numPerSlot; ++f) setParam (ids::slotId (slot, f), values[f]);
}

lw::Edits LowWalkerProcessor::editsFor (int slot) const {
    const juce::SpinLock::ScopedLockType l (editLock);
    return edits[(size_t) slot];
}

void LowWalkerProcessor::setEdits (int slot, const lw::Edits& e) {
    { const juce::SpinLock::ScopedLockType l (editLock); edits[(size_t) slot] = e; }
    editVersion.fetch_add (1);
}

lw::Performance LowWalkerProcessor::livePerformance (const lw::Settings& s) const {
    lw::Performance p;
    p.octave = juce::roundToInt (pOctave->load());
    p.velocityAdjust = pVelAdj->load();
    p.lengthAdjust = pLenAdj->load();
    const int root = liveRoot.load();
    if (pFollowPitch->load() > 0.5f && root >= 0) {
        p.rootNote = pFollowOct->load() > 0.5f ? root : lw::placeRoot (root % 12, s.root);
        if (pMatchChord->load() > 0.5f && liveMinor.load()) p.minorFloor = 2;
    }
    if (pFollowVel->load() > 0.5f) p.velocityScale = liveVelocity.load();
    return p;
}

void LowWalkerProcessor::loadPreset (int index) {
    index = juce::jlimit (0, lw::numPresets() - 1, index);
    currentPreset = index;
    for (int s = 0; s < lw::kNumSlots; ++s) {
        setEdits (s, {});
        applySettings (s, lw::presetSettings (index, s));
    }
}

void LowWalkerProcessor::randomise (int slot) {
    applySettings (slot, lw::randomised (settingsFor (slot), (uint32_t) juce::Random::getSystemRandom().nextInt()));
}

void LowWalkerProcessor::clearPattern (int slot) {
    setEdits (slot, {});
    for (int f = 0; f < ids::numPerSlot; ++f)
        if (auto* p = apvts.getParameter (ids::slotId (slot, f)))
            setParam (p->getParameterID(), p->convertFrom0to1 (p->getDefaultValue()));
}

void LowWalkerProcessor::copyPattern (int from, int to) {
    if (from == to) return;
    setEdits (to, editsFor (from));
    applySettings (to, settingsFor (from));
}

juce::File LowWalkerProcessor::createMidiExportFile() const {
    const int slot = currentSlot();
    const auto s = settingsFor (slot);
    const auto loop = lw::render (s, editsFor (slot), livePerformance (s));
    // whole 4/4 bars, so the dropped clip loops cleanly
    int loops = 1;
    while (loops < 4 && std::fmod (loops * loop.length, 4.0) > 1.0e-6) ++loops;
    const auto data = lw::exportMidi (loop, loops, lastBpm.load(), juce::roundToInt (pChan->load()));
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LowWalker");
    dir.createDirectory();
    auto f = dir.getChildFile ("LowWalker_pattern" + juce::String (slot + 1) + ".mid");
    f.replaceWithData (data.data(), data.size());
    return f;
}

// ---- audio ------------------------------------------------------------------------------------
void LowWalkerProcessor::prepareToPlay (double sr, int) {
    sampleRate = sr;
    synth.prepare (sr);
    pending.fill ({});
    passing.fill (false);
    heldVelocity.fill (0);
    freeBeat = keyOrigin = 0.0;
    expectedBeat = -1.0;
    wasRunning = false;
    audioEditSlot = audioEditVersion = -1;
}

bool LowWalkerProcessor::isBusesLayoutSupported (const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void LowWalkerProcessor::flushOffs (juce::MidiBuffer& midi, double upTo, double blockStart, double samplesPerBeat,
                                    int numSamples, int channel, bool send) {
    for (;;) {
        Pending* first = nullptr;
        for (auto& p : pending)
            if (p.note >= 0 && p.off < upTo && (first == nullptr || p.off < first->off)) first = &p;
        if (first == nullptr) return;
        const int at = juce::jlimit (outputSample, juce::jmax (outputSample, numSamples - 1),
                                     (int) ((first->off - blockStart) * samplesPerBeat));
        outputSample = at;
        if (send) midi.addEvent (juce::MidiMessage::noteOff (channel, first->note), at);
        synth.noteOff (first->note);
        first->note = -1;
    }
}

void LowWalkerProcessor::allOff (juce::MidiBuffer& midi, int channel, bool send) {
    for (auto& p : pending) {
        if (p.note >= 0 && send) midi.addEvent (juce::MidiMessage::noteOff (channel, p.note), 0);
        p.note = -1;
    }
    synth.allNotesOff();
}

void LowWalkerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    const int channel = juce::jlimit (1, 16, juce::roundToInt (pChan->load()));
    const bool send = pMidiOut->load() > 0.5f;
    const int mode = juce::jlimit (0, 2, juce::roundToInt (pMode->load()));
    const bool followPitch = pFollowPitch->load() > 0.5f, followVel = pFollowVel->load() > 0.5f;
    const bool passThrough = mode == 0 && ! followPitch && ! followVel;

    juce::MidiBuffer input;
    input.swapWith (midi);
    outputSample = 0;

    if (channel != soundingChannel) { allOff (midi, soundingChannel, true); soundingChannel = channel; }
    if (! send) for (auto& p : pending) if (p.note >= 0) { midi.addEvent (juce::MidiMessage::noteOff (channel, p.note), 0); p.note = -1; }

    // host position
    bool hostPlaying = false;
    double bpm = lastBpm.load(), hostBeat = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            if (auto b = pos->getBpm()) if (*b > 1.0) { bpm = *b; lastBpm = bpm; }
            if (pos->getIsPlaying())
                if (auto pp = pos->getPpqPosition()) { hostBeat = *pp; hostPlaying = true; }
        }
    const double beatsPerSample = bpm / 60.0 / sampleRate;
    const double blockBeats = numSamples * beatsPerSample;

    // input notes
    int heldCount = 0;
    for (int n = 0; n < 128; ++n) if (heldVelocity[(size_t) n] > 0) ++heldCount;
    bool keyStarted = false;
    int keyStartSample = 0;
    for (const auto meta : input) {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) {
            if (heldCount == 0) { keyStarted = true; keyStartSample = meta.samplePosition; }
            if (heldVelocity[(size_t) m.getNoteNumber()] == 0) ++heldCount;
            heldVelocity[(size_t) m.getNoteNumber()] = m.getVelocity();
            liveVelocity = (float) m.getVelocity() / 100.f;
        } else if (m.isNoteOff()) {
            if (heldVelocity[(size_t) m.getNoteNumber()] > 0) --heldCount;
            heldVelocity[(size_t) m.getNoteNumber()] = 0;
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
            heldVelocity.fill (0);
            heldCount = 0;
        }

        // Pass-through: everything but notes always goes on; notes only when nothing listens to them.
        if (m.isNoteOn() && passThrough) { passing[(size_t) m.getNoteNumber()] = true; midi.addEvent (m, meta.samplePosition); }
        else if (m.isNoteOff()) {
            if (passing[(size_t) m.getNoteNumber()]) { passing[(size_t) m.getNoteNumber()] = false; midi.addEvent (m, meta.samplePosition); }
        }
        else if (! m.isNoteOn()) midi.addEvent (m, meta.samplePosition);
    }

    // follow the root of what is held; the last root stays after the keys are released
    {
        int notes[128], count = 0;
        for (int n = 0; n < 128; ++n) if (heldVelocity[(size_t) n] > 0) notes[count++] = n;
        if (count > 0) {
            const auto chord = lw::findChord (notes, count);
            liveRoot = chord.rootNote;
            liveMinor = chord.minor;
        }
    }

    // is the sequence running, and where are we
    const bool keys = heldCount > 0;
    const bool run = audition.load()
                  || (mode == 0 && hostPlaying) || (mode == 1 && hostPlaying && keys) || (mode == 2 && keys);
    const bool hostClock = hostPlaying;
    double beat = hostClock ? hostBeat : freeBeat;
    if (mode == 2 && ! audition.load()) {
        if (keyStarted) keyOrigin = (hostClock ? hostBeat : freeBeat) + keyStartSample * beatsPerSample;
        beat -= keyOrigin;
    }

    const bool jumped = expectedBeat >= 0.0 && std::abs (beat - expectedBeat) > 0.02;
    if (wasRunning && (! run || jumped || hostClock != wasHostClock)) { allOff (midi, soundingChannel, send); expectedBeat = -1.0; }
    if (! wasRunning && run && ! hostClock && (mode != 2 || audition.load())) { freeBeat = 0.0; beat = 0.0; expectedBeat = -1.0; }

    const int slot = currentSlot();
    const int ver = editVersion.load();
    if (ver != audioEditVersion || slot != audioEditSlot) {
        const juce::SpinLock::ScopedTryLockType l (editLock);
        if (l.isLocked()) { audioEdits = edits[(size_t) slot]; audioEditVersion = ver; audioEditSlot = slot; }
    }

    synth.setParams (PreviewSynth::Saw, pSynthTone->load(), 0.25f, 0.45f, 0.35f, 0.25f, pSynthVol->load());
    const bool synthOnV = pSynthOn->load() > 0.5f;
    if (! synthOnV) synth.allNotesOff();
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    int rendered = 0;
    auto renderTo = [&] (int end) {
        end = juce::jlimit (rendered, numSamples, end);
        if (synthOnV && end > rendered) synth.render (L + rendered, R != nullptr ? R + rendered : nullptr, end - rendered);
        rendered = end;
    };

    if (run && numSamples > 0) {
        const auto settings = settingsFor (slot);
        const auto loop = lw::render (settings, audioEdits, livePerformance (settings));
        // continue exactly where the last block ended so no note is doubled or lost
        const double from = std::max (0.0, expectedBeat >= 0.0 ? expectedBeat : beat);
        const double to = beat + blockBeats;
        const double spb = 1.0 / beatsPerSample;
        if (loop.count > 0 && to > from) {
            for (auto k = (int64_t) std::floor (from / loop.length); (double) k * loop.length < to; ++k) {
                for (int i = 0; i < loop.count; ++i) {
                    const auto& n = loop.notes[(size_t) i];
                    const double start = (double) k * loop.length + n.start;
                    if (start < from || start >= to) continue;
                    flushOffs (midi, start + 1.0e-9, beat, spb, numSamples, channel, send);
                    const int at = juce::jlimit (outputSample, numSamples - 1, (int) ((start - beat) * spb));
                    outputSample = at;
                    Pending* spare = nullptr;
                    for (auto& p : pending) {
                        if (p.note == n.pitch) {        // same pitch still sounding: end it first
                            if (send) midi.addEvent (juce::MidiMessage::noteOff (channel, p.note), at);
                            synth.noteOff (p.note);
                            p.note = -1;
                        }
                        if (p.note < 0 && spare == nullptr) spare = &p;
                    }
                    if (spare == nullptr) continue;
                    bool legato = false;
                    for (const auto& p : pending) legato |= p.note >= 0;
                    renderTo (at);
                    if (send) midi.addEvent (juce::MidiMessage::noteOn (channel, n.pitch, (juce::uint8) n.velocity), at);
                    if (synthOnV) synth.noteOn (n.pitch, n.velocity, legato);
                    *spare = { start + n.length, n.pitch };
                }
            }
        }
        flushOffs (midi, to, beat, spb, numSamples, channel, send);
        expectedBeat = to;

        const double stepLen = lw::rateBeats (settings.rate);
        playStep = (int) std::floor (std::fmod (std::max (0.0, beat), loop.length) / stepLen);
    } else {
        playStep = -1;
    }
    renderTo (numSamples);

    running = run;
    wasRunning = run;
    wasHostClock = hostClock;
    if (! run) expectedBeat = -1.0;
    freeBeat += blockBeats;
}

juce::AudioProcessorEditor* LowWalkerProcessor::createEditor() { return new LowWalkerEditor (*this); }

void LowWalkerProcessor::getStateInformation (juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    xml->setAttribute ("preset", currentPreset.load());
    for (int s = 0; s < lw::kNumSlots; ++s)
        xml->setAttribute ("edits" + juce::String (s + 1), juce::String (editsFor (s).toString()));
    copyXmlToBinary (*xml, dest);
}

void LowWalkerProcessor::setStateInformation (const void* data, int size) {
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    currentPreset = juce::jlimit (0, lw::numPresets() - 1, xml->getIntAttribute ("preset", 0));
    for (int s = 0; s < lw::kNumSlots; ++s) {
        const auto key = "edits" + juce::String (s + 1);
        lw::Edits e;
        e.fromString (xml->getStringAttribute (key).toStdString());
        setEdits (s, e);
        xml->removeAttribute (key);
    }
    xml->removeAttribute ("preset");
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new LowWalkerProcessor(); }
