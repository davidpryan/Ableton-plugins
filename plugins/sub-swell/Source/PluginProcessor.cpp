#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace {
juce::ParameterID pid(const juce::String& s) { return juce::ParameterID { s, 1 }; }
using Float = juce::AudioParameterFloat;
using Int = juce::AudioParameterInt;
using Bool = juce::AudioParameterBool;
using Choice = juce::AudioParameterChoice;
using Attr = juce::AudioParameterFloatAttributes;

std::unique_ptr<Float> fp(const juce::String& id, const juce::String& name, float lo, float hi, float def,
                          std::function<juce::String(float, int)> text = nullptr) {
    return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, hi), def, Attr().withStringFromValueFunction(text));
}
// range with its visual centre at `centre`
std::unique_ptr<Float> fpc(const juce::String& id, const juce::String& name, float lo, float hi, float centre, float def,
                           std::function<juce::String(float, int)> text) {
    juce::NormalisableRange<float> r(lo, hi);
    r.setSkewForCentre(centre);
    return std::make_unique<Float>(pid(id), name, r, def, Attr().withStringFromValueFunction(text));
}
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
juce::String msTxt(float v, int) { return v >= 1000.f ? juce::String(v / 1000.f, 2) + " s" : juce::String(v, v < 10.f ? 1 : 0) + " ms"; }
juce::String stTxt(float v, int) { return juce::String(v, 1) + " st"; }
juce::String dbTxt(float v, int) { return juce::String(v, 1) + " dB"; }
juce::String hzTxt(float v, int) { return v >= 1000.f ? juce::String(v / 1000.f, 1) + " kHz" : juce::String(juce::roundToInt(v)) + " Hz"; }
const float kGrid[5] = { 0.25f, 0.5f, 1.f, 2.f, 4.f };
const char* kGridNames[5] = { "1/16", "1/8", "1/4", "1/2", "1 bar" };
const float kSeqGrid[5] = { 0.125f, 0.25f, 0.5f, 1.f / 6.f, 1.f / 3.f };
const char* kSeqGridNames[5] = { "1/32", "1/16", "1/8", "1/16T", "1/8T" };
}

float SubSwellProcessor::gridBeats(int i) { return kGrid[juce::jlimit(0, 4, i)]; }
const char* SubSwellProcessor::gridName(int i) { return kGridNames[juce::jlimit(0, 4, i)]; }
float SubSwellProcessor::seqGridBeats(int i) { return kSeqGrid[juce::jlimit(0, 4, i)]; }
const char* SubSwellProcessor::seqGridName(int i) { return kSeqGridNames[juce::jlimit(0, 4, i)]; }

juce::AudioProcessorValueTreeState::ParameterLayout SubSwellProcessor::createLayout() {
    using namespace ids;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    juce::StringArray waves, drives, shapes, glideModes { "Off", "Legato", "Always" }, trigs { "Off", "Host Beat", "MIDI" }, grids;
    for (int i = 0; i < ss::kNumWaves; ++i) waves.add(ss::waveName(i));
    for (int i = 0; i < ss::kNumDrives; ++i) drives.add(ss::driveName(i));
    for (int i = 0; i < ss::kNumShapes; ++i) shapes.add(ss::shapeName(i));
    for (int i = 0; i < 5; ++i) grids.add(kGridNames[i]);

    L.add(std::make_unique<Choice>(pid(wave), "Wave", waves, 0));
    L.add(fp(pitchAmt, "Punch", 0.f, 48.f, 12.f, stTxt));
    L.add(fpc(pitchTime, "Punch Time", 5.f, 500.f, 60.f, 60.f, msTxt));
    L.add(fpc(decay, "Decay", 10.f, 4000.f, 600.f, 900.f, msTxt));
    L.add(fpc(glide, "Glide", 0.f, 1000.f, 120.f, 60.f, msTxt));
    L.add(fp(drive, "Drive", 0.f, 1.f, 0.f, pct));
    L.add(fpc(tone, "Tone", 100.f, 20000.f, 2500.f, 8000.f, hzTxt));
    L.add(fp(level, "Level", -24.f, 6.f, -3.f, dbTxt));

    L.add(std::make_unique<Int>(pid(transpose), "Transpose", -24, 24, 0));
    L.add(fp(fine, "Fine Tune", -100.f, 100.f, 0.f, [](float v, int) { return juce::String(juce::roundToInt(v)) + " ct"; }));
    L.add(std::make_unique<Int>(pid(bendRange), "Bend Range", 0, 24, 2));
    L.add(std::make_unique<Bool>(pid(phaseReset), "Phase Reset", true));
    L.add(std::make_unique<Choice>(pid(glideMode), "Glide Mode", glideModes, 1));
    L.add(std::make_unique<Bool>(pid(legatoEnv), "Legato Envelope", false));
    L.add(fp(pitchCurve, "Punch Curve", 0.f, 1.f, 0.5f, pct));
    L.add(fpc(attack, "Attack", 0.5f, 500.f, 20.f, 1.f, msTxt));
    L.add(fp(sustain, "Sustain", 0.f, 1.f, 0.f, pct));
    L.add(fpc(release, "Release", 5.f, 4000.f, 300.f, 120.f, msTxt));
    L.add(fp(click, "Click", 0.f, 1.f, 0.f, pct));
    L.add(fp(clickTone, "Click Tone", 0.f, 1.f, 0.5f, pct));
    L.add(fp(harm, "Harmonics", 0.f, 1.f, 0.f, pct));
    L.add(std::make_unique<Choice>(pid(driveType), "Drive Type", drives, 0));
    L.add(fp(driveMix, "Drive Mix", 0.f, 1.f, 1.f, pct));
    L.add(fpc(hpf, "Sub Cut", 5.f, 200.f, 30.f, 20.f, hzTxt));
    L.add(fp(velLevel, "Velocity to Level", 0.f, 1.f, 0.6f, pct));
    L.add(fp(velPunch, "Velocity to Punch", 0.f, 1.f, 0.5f, pct));

    L.add(std::make_unique<Choice>(pid(duckTrig), "Duck Trigger", trigs, 0));
    L.add(fp(duckDepth, "Duck Depth", 0.f, 1.f, 0.8f, pct));
    L.add(std::make_unique<Choice>(pid(duckGrid), "Duck Step", grids, 2));
    L.add(std::make_unique<Int>(pid(duckSteps), "Duck Steps", 1, 16, 4));
    L.add(fp(duckLen, "Duck Length", 0.1f, 4.f, 1.f, [](float v, int) { return juce::String(v, 2) + " steps"; }));
    L.add(fpc(duckAttack, "Duck Attack", 0.1f, 50.f, 3.f, 2.f, msTxt));
    L.add(std::make_unique<Choice>(pid(duckShape), "Duck Shape", shapes, 0));
    L.add(std::make_unique<Bool>(pid(duckPreview), "Duck Preview (run while stopped)", false));
    L.add(std::make_unique<Int>(pid(duckMidiCh), "Trigger Channel", 1, 16, 10));
    L.add(std::make_unique<Int>(pid(duckMidiNote), "Trigger Note", -1, 127, -1,
                                 juce::AudioParameterIntAttributes().withStringFromValueFunction(
                                     [](int v, int) { return v < 0 ? juce::String("Any") : juce::MidiMessage::getMidiNoteName(v, true, true, 3); })));
    for (int i = 0; i < 16; ++i)
        L.add(std::make_unique<Bool>(pid(stepId(i)), "Duck Step " + juce::String(i + 1), i < 4));

    // ---- 808 glide sequencer ----
    juce::StringArray seqGrids;
    for (int i = 0; i < 5; ++i) seqGrids.add(kSeqGridNames[i]);
    L.add(std::make_unique<Bool>(pid(seqOn), "Glide Seq On", false));
    L.add(std::make_unique<Choice>(pid(seqGrid), "Glide Seq Step", seqGrids, 1));
    L.add(std::make_unique<Int>(pid(seqSteps), "Glide Seq Steps", 1, 16, 16));
    L.add(fp(seqGate, "Glide Seq Gate", 0.05f, 1.f, 0.6f, pct));
    L.add(fpc(seqSlide, "Glide Seq Slide Time", 0.f, 1000.f, 180.f, 180.f, msTxt));
    L.add(fp(seqAccent, "Glide Seq Accent", 0.f, 1.f, 1.f, pct));
    L.add(std::make_unique<Bool>(pid(seqPreview), "Glide Seq Preview (run while stopped)", false));
    // default pattern: a classic drill figure on the root with an octave slide and a minor-third slide
    const int defNote[16] = { 0, 0, 0, 12, 0, 0, 3, 0, 0, 0, 0, 7, 5, 3, 0, -5 };
    const unsigned defOn = 0xBFDB, defSlide = 0x8100, defAcc = 0x0049;
    for (int i = 0; i < 16; ++i) {
        L.add(std::make_unique<Bool>(pid(seqId(seqOnPrefix, i)), "Glide Seq Step " + juce::String(i + 1) + " On", ((defOn >> i) & 1u) != 0));
        L.add(std::make_unique<Int>(pid(seqId(seqNotePrefix, i)), "Glide Seq Step " + juce::String(i + 1) + " Note", -24, 24, defNote[i]));
        L.add(std::make_unique<Bool>(pid(seqId(seqSlidePrefix, i)), "Glide Seq Step " + juce::String(i + 1) + " Slide", ((defSlide >> i) & 1u) != 0));
        L.add(std::make_unique<Bool>(pid(seqId(seqAccPrefix, i)), "Glide Seq Step " + juce::String(i + 1) + " Accent", ((defAcc >> i) & 1u) != 0));
    }
    return L;
}

//==============================================================================
SubSwellProcessor::SubSwellProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undo, "SubSwell", createLayout()),
      presets(apvts, &undo)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { return presets.getNumFactory(); };
    programs.name  = [this] (int i) { return presets.getNames()[i]; };
    programs.load  = [this] (int i) { presets.loadIndex (i); };
    programs.currentIndex = [this] { return presets.getCurrentIndex(); };
    for (int i = 0; i < 16; ++i) {
        stepPtr[(size_t) i] = apvts.getRawParameterValue(stepId(i));
        sqOnPtr[(size_t) i] = apvts.getRawParameterValue(seqId(ids::seqOnPrefix, i));
        sqNotePtr[(size_t) i] = apvts.getRawParameterValue(seqId(ids::seqNotePrefix, i));
        sqSlidePtr[(size_t) i] = apvts.getRawParameterValue(seqId(ids::seqSlidePrefix, i));
        sqAccPtr[(size_t) i] = apvts.getRawParameterValue(seqId(ids::seqAccPrefix, i));
    }
    float pts[ss::kCurvePoints];
    ss::shapePoints(ss::Pump, pts);
    for (int i = 0; i < ss::kCurvePoints; ++i) custom[(size_t) i].store(pts[i]);
    presets.onAnyLoaded = [this] { readCustomCurve(); };
    apvts.state.addListener(this);
    readCustomCurve();
}

SubSwellProcessor::~SubSwellProcessor() { apvts.state.removeListener(this); }

bool SubSwellProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void SubSwellProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    engine.prepare(sr);
    tableShape = -1;
    refreshTable();
}

void SubSwellProcessor::valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& id) {
    if (id == juce::Identifier(ids::curveProp)) readCustomCurve();
}

void SubSwellProcessor::readCustomCurve() {
    const auto s = apvts.state.getProperty(ids::curveProp).toString();
    if (s.isEmpty()) return;
    auto toks = juce::StringArray::fromTokens(s, " ", "");
    toks.removeEmptyStrings();
    if (toks.size() != ss::kCurvePoints) return;
    for (int i = 0; i < ss::kCurvePoints; ++i) custom[(size_t) i].store(juce::jlimit(0.f, 1.f, toks[i].getFloatValue()));
}

void SubSwellProcessor::getCurvePoints(float* pts) const {
    const int shape = juce::roundToInt(raw(ids::duckShape));
    if (shape == ss::Custom) for (int i = 0; i < ss::kCurvePoints; ++i) pts[i] = custom[(size_t) i].load();
    else ss::shapePoints(shape, pts);
    pts[ss::kCurvePoints - 1] = 0.f;
}

void SubSwellProcessor::setShape(int shape) {
    if (auto* p = apvts.getParameter(ids::duckShape)) {
        undo.beginNewTransaction("Duck shape");
        p->setValueNotifyingHost(p->convertTo0to1((float) shape));
    }
}

void SubSwellProcessor::setCustomPoint(int index, float value) {
    float pts[ss::kCurvePoints];
    getCurvePoints(pts);
    pts[juce::jlimit(0, ss::kCurvePoints - 2, index)] = juce::jlimit(0.f, 1.f, value);
    juce::String s;
    for (int i = 0; i < ss::kCurvePoints; ++i) s << juce::String(pts[i], 4) << (i + 1 < ss::kCurvePoints ? " " : "");
    for (int i = 0; i < ss::kCurvePoints; ++i) custom[(size_t) i].store(pts[i]);
    apvts.state.setProperty(ids::curveProp, s, nullptr);
    if (juce::roundToInt(raw(ids::duckShape)) != ss::Custom)
        if (auto* p = apvts.getParameter(ids::duckShape)) p->setValueNotifyingHost(p->convertTo0to1((float) ss::Custom));
}

void SubSwellProcessor::fillParams(ss::Params& p) const {
    using namespace ids;
    p.wave = juce::roundToInt(raw(wave));
    p.transpose = raw(transpose); p.fine = raw(fine); p.bendRange = raw(bendRange);
    p.phaseReset = raw(phaseReset) > 0.5f;
    p.glideMode = juce::roundToInt(raw(glideMode)); p.glideMs = raw(glide); p.legatoEnv = raw(legatoEnv) > 0.5f;
    p.pitchAmt = raw(pitchAmt); p.pitchTimeMs = raw(pitchTime); p.pitchCurve = raw(pitchCurve);
    p.attackMs = raw(attack); p.decayMs = raw(decay); p.sustain = raw(sustain); p.releaseMs = raw(release);
    p.click = raw(click); p.clickTone = raw(clickTone); p.harm = raw(harm);
    p.driveType = juce::roundToInt(raw(driveType)); p.drive = raw(drive); p.driveMix = raw(driveMix);
    p.toneHz = raw(tone); p.hpHz = raw(hpf);
    p.levelDb = raw(level); p.velLevel = raw(velLevel); p.velPunch = raw(velPunch);
    p.duckTrig = juce::roundToInt(raw(duckTrig)); p.duckDepth = raw(duckDepth);
    p.duckStepBeats = gridBeats(juce::roundToInt(raw(duckGrid)));
    p.duckSteps = juce::roundToInt(raw(duckSteps));
    uint32_t mask = 0;
    for (int i = 0; i < 16; ++i) if (stepPtr[(size_t) i]->load() > 0.5f) mask |= (1u << i);
    p.duckMask = mask;
    p.duckLen = raw(duckLen); p.duckAttackMs = raw(duckAttack);
    p.duckMidiChannel = juce::roundToInt(raw(duckMidiCh));
    p.duckFreeRun = raw(duckPreview) > 0.5f;
    p.seqOn = raw(seqOn) > 0.5f;
    p.seqStepBeats = seqGridBeats(juce::roundToInt(raw(seqGrid)));
    p.seqSteps = juce::roundToInt(raw(seqSteps));
    p.seqGate = raw(seqGate); p.seqSlideMs = raw(seqSlide); p.seqAccent = raw(seqAccent);
    p.seqPreview = raw(seqPreview) > 0.5f;
    uint32_t on = 0, sl = 0, ac = 0;
    for (int i = 0; i < 16; ++i) {
        if (sqOnPtr[(size_t) i]->load() > 0.5f) on |= (1u << i);
        if (sqSlidePtr[(size_t) i]->load() > 0.5f) sl |= (1u << i);
        if (sqAccPtr[(size_t) i]->load() > 0.5f) ac |= (1u << i);
        p.seqNote[i] = (int8_t) juce::jlimit(-24, 24, juce::roundToInt(sqNotePtr[(size_t) i]->load()));
    }
    p.seqOnMask = on; p.seqSlideMask = sl; p.seqAccMask = ac;
}

void SubSwellProcessor::refreshTable() {
    const int shape = juce::roundToInt(raw(ids::duckShape));
    float pts[ss::kCurvePoints];
    getCurvePoints(pts);
    bool changed = shape != tableShape;
    for (int i = 0; i < ss::kCurvePoints && !changed; ++i) changed = std::abs(pts[i] - tablePts[(size_t) i]) > 1e-7f;
    if (!changed) return;
    float table[ss::kDuckTable];
    ss::buildDuckTable(pts, table);
    engine.setDuckTable(table);
    tableShape = shape;
    std::copy(pts, pts + ss::kCurvePoints, tablePts.begin());
}

void SubSwellProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chans = buffer.getNumChannels();
    if (chans <= 0 || n <= 0) return;
    // render straight into channel 0 (no scratch that could need resizing on the audio thread)
    float* const out = buffer.getWritePointer(0);

    ss::Params p;
    fillParams(p);
    engine.setParams(p);
    refreshTable();

    bool playing = false;
    double ppq = 0.0, bpm = 120.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) ppq = *q; else playing = false;
            if (auto b = pos->getBpm()) bpm = *b;
        }
    hostPlaying.store(playing);
    lastBpm.store(bpm);
    const double beatsPerSample = bpm / (60.0 * sampleRate);

    const bool midiDuck = p.duckTrig == ss::DuckMidi;
    const int trigNote = juce::roundToInt(raw(ids::duckMidiNote));
    int pos = 0;
    auto it = midi.begin();
    // the last pass also drains events stamped at or beyond the block end, so no note-off is ever dropped
    while (pos < n || it != midi.end()) {
        // events at or before pos
        while (it != midi.end() && ((*it).samplePosition <= pos || pos >= n)) {
            const auto m = (*it).getMessage();
            if (m.isNoteOn()) {
                if (midiDuck && m.getChannel() == p.duckMidiChannel && (trigNote < 0 || m.getNoteNumber() == trigNote))
                    engine.duckTrigger();
                else if (!(midiDuck && m.getChannel() == p.duckMidiChannel)) {
                    engine.noteOn(m.getNoteNumber(), m.getFloatVelocity());
                    lastMidiNote.store(m.getNoteNumber());
                }
            } else if (m.isNoteOff()) {
                if (!(midiDuck && m.getChannel() == p.duckMidiChannel)) engine.noteOff(m.getNoteNumber());
            } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
                engine.allNotesOff();
            } else if (m.isPitchWheel()) {
                engine.setPitchBend((float) (m.getPitchWheelValue() - 8192) / 8192.f);
            } else if (m.isSustainPedalOn()) {
                engine.sustainPedal(true);
            } else if (m.isSustainPedalOff()) {
                engine.sustainPedal(false);
            }
            ++it;
        }
        if (pos >= n) break;
        int next = n;
        if (it != midi.end()) next = std::min(n, std::max(pos + 1, (*it).samplePosition));
        const int len = next - pos;
        engine.setTransport(playing, ppq + (double) pos * beatsPerSample, bpm);
        engine.process(out + pos, len);
        pos = next;
    }

    for (int c = 1; c < chans; ++c) buffer.copyFrom(c, 0, out, n);
}

juce::AudioProcessorEditor* SubSwellProcessor::createEditor() { return new SubSwellEditor(*this); }

void SubSwellProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    presets.writeExtra(*xml);
    copyXmlToBinary(*xml, dest);
}

void SubSwellProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr) return;
    presets.readExtra(*xml);
    if (xml->hasTagName(apvts.state.getType())) {
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        readCustomCurve();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SubSwellProcessor(); }
