#include "PluginProcessor.h"
#include "UI/PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace {
juce::String idn(const char* base, int i) { return juce::String(base) + juce::String(i); }
juce::ParameterID pid(const juce::String& s) { return juce::ParameterID { s, 1 }; }
using Float = juce::AudioParameterFloat;
using Int = juce::AudioParameterInt;
using Bool = juce::AudioParameterBool;
using Choice = juce::AudioParameterChoice;
using Attr = juce::AudioParameterFloatAttributes;

std::unique_ptr<Float> fp(const char* id, const char* name, float lo, float hi, float def, const char* unit = "",
                          std::function<juce::String(float, int)> text = nullptr) {
    if (!text) text = [](float v, int) { return juce::String(v, 2); };
    return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, hi), def,
                                   Attr().withLabel(unit).withStringFromValueFunction(text));
}
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
juce::StringArray names(int n, const char* (*f)(int)) { juce::StringArray a; for (int i = 0; i < n; ++i) a.add(f(i)); return a; }
const char* keyNames(int i) { return ce::pcName(i, false); }
const char* scaleName(int i) { return ce::scaleDef(i).name; }
const char* kindName(int i) { return ce::chordKindName(i); }
const char* genre(int i) { return ce::genreName(i); }
const char* wavesName(int i) { static const char* n[] = { "Pad", "Keys", "Pluck", "Organ", "Glass" }; return n[i]; }
const char* progModeName(int i) { return i == 0 ? "Follow transport" : "Play from keys"; }
}

juce::AudioProcessorValueTreeState::ParameterLayout ChordEngineProcessor::createLayout() {
    using namespace ids;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    L.add(std::make_unique<Choice>(pid(source), "Source", names(ce::kNumSources, ce::sourceName), ce::SrcScale));
    L.add(std::make_unique<Choice>(pid(style), "Play Style", names(ce::kNumStyles, ce::styleName), ce::StyleBlock));
    L.add(std::make_unique<Choice>(pid(keyRoot), "Key", names(12, keyNames), 0));
    L.add(std::make_unique<Choice>(pid(scale), "Scale", names(ce::numScales(), scaleName), 0));
    L.add(std::make_unique<Choice>(pid(chordKind), "Chord Size", names(ce::numChordKinds(), kindName), 0));
    L.add(std::make_unique<Int>(pid(inversion), "Inversion", -3, 3, 0));
    L.add(std::make_unique<Choice>(pid(spread), "Voicing", names(ce::numSpreads(), ce::spreadName), 0));
    L.add(std::make_unique<Int>(pid(octave), "Octave", -2, 2, 0));
    L.add(std::make_unique<Int>(pid(chordOct), "Chord Register", 0, 5, 2));
    L.add(std::make_unique<Choice>(pid(bass), "Bass Note", names(ce::numBassModes(), ce::bassName), 0));
    L.add(std::make_unique<Bool>(pid(voiceLead), "Voice Leading", true));
    L.add(std::make_unique<Bool>(pid(fixedVel), "Fixed Velocity", false));
    L.add(std::make_unique<Int>(pid(velFixed), "Velocity", 1, 127, 100));
    L.add(fp(humVel, "Humanize Velocity", 0.f, 1.f, 0.f, "%", pct));
    L.add(fp(humTime, "Humanize Timing", 0.f, 1.f, 0.f, "%", pct));
    L.add(fp(strumMs, "Strum Time", 0.f, 400.f, 60.f, "ms", [](float v, int) { return juce::String(juce::roundToInt(v)) + " ms"; }));
    L.add(std::make_unique<Choice>(pid(strumDir), "Strum Direction", names(4, ce::strumDirName), 0));
    L.add(fp(strumCurve, "Strum Curve", -1.f, 1.f, 0.f));
    L.add(std::make_unique<Int>(pid(trigLow), "Trigger Low", 0, 127, 36));
    L.add(std::make_unique<Int>(pid(trigHigh), "Trigger High", 0, 127, 96));
    L.add(std::make_unique<Bool>(pid(passThru), "Pass Through", false));
    L.add(std::make_unique<Bool>(pid(scaleLock), "Scale Lock", false));
    L.add(std::make_unique<Bool>(pid(hold), "Hold", false));
    L.add(std::make_unique<Bool>(pid(ksOn), "Keyswitches", false));
    L.add(std::make_unique<Int>(pid(ksBase), "Keyswitch Base", 0, 115, 24));
    L.add(std::make_unique<Bool>(pid(mapWrap), "Map Wrap Octaves", true));
    L.add(std::make_unique<Int>(pid(mapWrapBase), "Map Base Key", 0, 115, 60));

    L.add(std::make_unique<Choice>(pid(arpPattern), "Arp Pattern", names(ce::kNumArpPatterns, ce::arpPatternName), 0));
    L.add(std::make_unique<Choice>(pid(arpRate), "Arp Rate", names(4, ce::rateName), 2));
    L.add(std::make_unique<Choice>(pid(arpFeel), "Arp Feel", names(3, ce::feelName), 0));
    L.add(std::make_unique<Int>(pid(arpOctaves), "Arp Octaves", 1, 4, 1));
    L.add(std::make_unique<Int>(pid(arpLen), "Arp Steps", 1, 16, 16));
    L.add(fp(arpGate, "Arp Gate", 0.05f, 2.f, 0.6f, "x", [](float v, int) { return juce::String(v, 2) + "x"; }));
    L.add(fp(arpSwing, "Arp Swing", 0.f, 0.75f, 0.f, "%", pct));
    L.add(fp(arpHum, "Arp Humanize", 0.f, 1.f, 0.f, "%", pct));
    L.add(std::make_unique<Bool>(pid(arpRetrig), "Arp Restart On New Chord", true));
    for (int i = 0; i < ce::kSteps; ++i) {
        const auto n = juce::String(i + 1);
        L.add(std::make_unique<Bool>(pid(idn("aOn", i)), "Arp " + n + " On", true));
        L.add(std::make_unique<Int>(pid(idn("aOct", i)), "Arp " + n + " Octave", -2, 2, 0));
        L.add(std::make_unique<Int>(pid(idn("aIdx", i)), "Arp " + n + " Chord Note", 0, 8, 0));
        L.add(std::make_unique<Float>(pid(idn("aVel", i)), "Arp " + n + " Velocity", juce::NormalisableRange<float>(0.f, 1.f), 1.f, Attr().withStringFromValueFunction(pct)));
        L.add(std::make_unique<Float>(pid(idn("aGate", i)), "Arp " + n + " Gate", juce::NormalisableRange<float>(0.1f, 2.f), 1.f));
    }

    L.add(std::make_unique<Choice>(pid(gvRate), "Groove Rate", names(4, ce::rateName), 2));
    L.add(std::make_unique<Choice>(pid(gvFeel), "Groove Feel", names(3, ce::feelName), 0));
    L.add(std::make_unique<Int>(pid(gvLen), "Groove Steps", 1, 16, 16));
    L.add(fp(gvGate, "Groove Gate", 0.05f, 1.5f, 0.9f, "x", [](float v, int) { return juce::String(v, 2) + "x"; }));
    L.add(fp(gvSwing, "Groove Swing", 0.f, 0.75f, 0.f, "%", pct));
    for (int i = 0; i < ce::kSteps; ++i) {
        const auto n = juce::String(i + 1);
        L.add(std::make_unique<Bool>(pid(idn("gOn", i)), "Groove " + n + " On", i % 4 == 0));
        L.add(std::make_unique<Float>(pid(idn("gVel", i)), "Groove " + n + " Velocity", juce::NormalisableRange<float>(0.f, 1.f), 1.f, Attr().withStringFromValueFunction(pct)));
        L.add(std::make_unique<Int>(pid(idn("gLen", i)), "Groove " + n + " Length", 1, 8, 1));
    }

    L.add(std::make_unique<Choice>(pid(progMode), "Progression Mode", names(2, progModeName), 0));
    L.add(std::make_unique<Int>(pid(progLen), "Progression Length", 1, ce::kMaxProgSlots, 4));
    L.add(std::make_unique<Bool>(pid(audition), "Audition", false));
    L.add(std::make_unique<Int>(pid(seed), "Seed", 1, 9999, 1));
    L.add(std::make_unique<Choice>(pid(genGenre), "Generator Genre", names(ce::numGenres(), genre), 0));
    L.add(fp(genComplexity, "Generator Complexity", 0.f, 1.f, 0.3f, "%", pct));
    L.add(std::make_unique<Int>(pid(genBeats), "Generator Beats Per Chord", 1, 16, 4));
    const int offs[4] = { 0, 7, 9, 5 }, types[4] = { 1, 1, 2, 1 };
    for (int i = 0; i < ce::kMaxProgSlots; ++i) {
        const auto n = juce::String(i + 1);
        L.add(std::make_unique<Int>(pid(idn("pRoot", i)), "Chord " + n + " Root", 0, 11, offs[i % 4]));
        L.add(std::make_unique<Int>(pid(idn("pType", i)), "Chord " + n + " Type", 0, ce::numChordTypes(), types[i % 4]));
        L.add(std::make_unique<Int>(pid(idn("pBeats", i)), "Chord " + n + " Beats", 1, 16, 4));
        L.add(std::make_unique<Int>(pid(idn("pInv", i)), "Chord " + n + " Inversion", -2, 3, 0));
        L.add(std::make_unique<Bool>(pid(idn("pLock", i)), "Chord " + n + " Lock", false));
    }

    L.add(std::make_unique<Int>(pid(outChannel), "MIDI Channel", 1, 16, 1));
    L.add(std::make_unique<Bool>(pid(midiOut), "MIDI Out", true));
    L.add(std::make_unique<Int>(pid(exportBars), "Export Bars", 1, 32, 4));
    L.add(std::make_unique<Bool>(pid(synthOn), "Preview Synth", true));
    L.add(fp(synthVol, "Synth Volume", 0.f, 1.f, 0.6f, "%", pct));
    L.add(std::make_unique<Choice>(pid(synthWave), "Synth Sound", names(PolySynth::NumWaves, wavesName), 0));
    L.add(fp(synthCutoff, "Synth Brightness", 0.f, 1.f, 0.6f, "%", pct));
    L.add(fp(synthAttack, "Synth Attack", 0.f, 1.f, 0.1f, "%", pct));
    L.add(fp(synthRelease, "Synth Release", 0.f, 1.f, 0.3f, "%", pct));
    L.add(std::make_unique<Choice>(pid(voiceMode), "Voicing Mode", names(ce::kNumVoiceModes, ce::voiceModeName), 0));
    return L;
}

// ---------------------------------------------------------------------------------------------
ChordEngineProcessor::ChordEngineProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undo, "ChordEngine", createLayout()),
      presets(apvts, &undo)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { return presets.getNumFactory(); };
    programs.name  = [this] (int i) { return presets.getNames()[i]; };
    programs.load  = [this] (int i) { presets.loadIndex (i); };
    programs.currentIndex = [this] { return presets.getCurrentIndex(); };
    using namespace ids;
    auto R = [&](const char* id) { return apvts.getRawParameterValue(id); };
    p.source = R(source); p.style = R(style); p.keyRoot = R(keyRoot); p.scale = R(scale); p.chordKind = R(chordKind); p.chordOct = R(chordOct);
    p.inversion = R(inversion); p.spread = R(spread); p.octave = R(octave); p.bass = R(bass); p.voiceLead = R(voiceLead);
    p.fixedVel = R(fixedVel); p.velFixed = R(velFixed); p.humVel = R(humVel); p.humTime = R(humTime);
    p.strumMs = R(strumMs); p.strumDir = R(strumDir); p.strumCurve = R(strumCurve);
    p.trigLow = R(trigLow); p.trigHigh = R(trigHigh); p.passThru = R(passThru); p.scaleLock = R(scaleLock); p.hold = R(hold);
    p.ksOn = R(ksOn); p.ksBase = R(ksBase);
    p.arpPattern = R(arpPattern); p.arpRate = R(arpRate); p.arpFeel = R(arpFeel); p.arpOctaves = R(arpOctaves); p.arpLen = R(arpLen);
    p.arpGate = R(arpGate); p.arpSwing = R(arpSwing); p.arpHum = R(arpHum); p.arpRetrig = R(arpRetrig);
    p.gvRate = R(gvRate); p.gvFeel = R(gvFeel); p.gvLen = R(gvLen); p.gvGate = R(gvGate); p.gvSwing = R(gvSwing);
    p.progMode = R(progMode); p.progLen = R(progLen); p.audition = R(audition); p.seed = R(seed);
    p.outChannel = R(outChannel); p.midiOut = R(midiOut);
    p.synthOn = R(synthOn); p.synthVol = R(synthVol); p.synthWave = R(synthWave); p.synthCutoff = R(synthCutoff);
    p.synthAttack = R(synthAttack); p.synthRelease = R(synthRelease); p.mapWrap = R(mapWrap); p.mapWrapBase = R(mapWrapBase); p.voiceMode = R(voiceMode);
    for (int i = 0; i < ce::kSteps; ++i) {
        p.aOn[(size_t) i] = R(idn("aOn", i).toRawUTF8()); p.aOct[(size_t) i] = R(idn("aOct", i).toRawUTF8());
        p.aIdx[(size_t) i] = R(idn("aIdx", i).toRawUTF8()); p.aVel[(size_t) i] = R(idn("aVel", i).toRawUTF8());
        p.aGate[(size_t) i] = R(idn("aGate", i).toRawUTF8());
        p.gOn[(size_t) i] = R(idn("gOn", i).toRawUTF8()); p.gVel[(size_t) i] = R(idn("gVel", i).toRawUTF8());
        p.gLen[(size_t) i] = R(idn("gLen", i).toRawUTF8());
    }
    for (int i = 0; i < ce::kMaxProgSlots; ++i) {
        p.pRoot[(size_t) i] = R(idn("pRoot", i).toRawUTF8()); p.pType[(size_t) i] = R(idn("pType", i).toRawUTF8());
        p.pBeats[(size_t) i] = R(idn("pBeats", i).toRawUTF8()); p.pInv[(size_t) i] = R(idn("pInv", i).toRawUTF8());
        p.pLock[(size_t) i] = R(idn("pLock", i).toRawUTF8());
    }
    apvts.state.getOrCreateChildWithName("ChordMap", nullptr);
    inEvents.reserve(1024); outEvents.reserve(4096);
    sentOn.fill(0);
    refreshMapFromState();
    startTimerHz(30);
}

ChordEngineProcessor::~ChordEngineProcessor() { stopTimer(); }

// ---------------------------------------------------------------------------------------------
ce::Settings ChordEngineProcessor::buildSettings() const {
    ce::Settings s;
    auto I = [](std::atomic<float>* a) { return juce::roundToInt(a->load()); };
    auto B = [](std::atomic<float>* a) { return a->load() > 0.5f; };
    s.source = juce::jlimit(0, ce::kNumSources - 1, I(p.source)); s.style = juce::jlimit(0, ce::kNumStyles - 1, I(p.style));
    s.keyRoot = juce::jlimit(0, 11, I(p.keyRoot)); s.scale = juce::jlimit(0, ce::numScales() - 1, I(p.scale));
    s.chordKind = juce::jlimit(0, ce::numChordKinds() - 1, I(p.chordKind)); s.chordOct = juce::jlimit(0, 5, I(p.chordOct));
    s.inversion = I(p.inversion); s.spread = juce::jlimit(0, ce::numSpreads() - 1, I(p.spread)); s.octave = I(p.octave);
    s.bass = juce::jlimit(0, ce::numBassModes() - 1, I(p.bass)); s.voiceLead = B(p.voiceLead);
    s.voiceMode = juce::jlimit(0, ce::kNumVoiceModes - 1, I(p.voiceMode));
    s.fixedVel = B(p.fixedVel); s.velFixed = I(p.velFixed); s.humVel = p.humVel->load(); s.humTime = p.humTime->load();
    s.strumMs = p.strumMs->load(); s.strumDir = I(p.strumDir); s.strumCurve = p.strumCurve->load();
    s.trigLow = I(p.trigLow); s.trigHigh = I(p.trigHigh); s.passThru = B(p.passThru); s.scaleLock = B(p.scaleLock); s.hold = B(p.hold);
    s.ksOn = B(p.ksOn); s.ksBase = I(p.ksBase);
    s.arpPattern = juce::jlimit(0, ce::kNumArpPatterns - 1, I(p.arpPattern)); s.arpRate = I(p.arpRate); s.arpFeel = I(p.arpFeel);
    s.arpOctaves = I(p.arpOctaves); s.arpLen = I(p.arpLen); s.arpGate = p.arpGate->load(); s.arpSwing = p.arpSwing->load();
    s.arpHum = p.arpHum->load(); s.arpRetrig = B(p.arpRetrig);
    s.gvRate = I(p.gvRate); s.gvFeel = I(p.gvFeel); s.gvLen = I(p.gvLen); s.gvGate = p.gvGate->load(); s.gvSwing = p.gvSwing->load();
    for (size_t i = 0; i < (size_t) ce::kSteps; ++i) {
        s.aOn[i] = B(p.aOn[i]); s.aOct[i] = I(p.aOct[i]); s.aIdx[i] = I(p.aIdx[i]); s.aVel[i] = p.aVel[i]->load(); s.aGate[i] = p.aGate[i]->load();
        s.gOn[i] = B(p.gOn[i]); s.gVel[i] = p.gVel[i]->load(); s.gLen[i] = I(p.gLen[i]);
    }
    s.progMode = I(p.progMode); s.progLen = I(p.progLen); s.audition = B(p.audition); s.seed = (uint32_t) juce::jmax(1, I(p.seed));
    for (size_t i = 0; i < (size_t) ce::kMaxProgSlots; ++i) {
        auto& sl = s.prog[i];
        sl.rootOffset = I(p.pRoot[i]); sl.type = I(p.pType[i]) - 1; sl.beats = I(p.pBeats[i]); sl.inversion = I(p.pInv[i]); sl.locked = B(p.pLock[i]);
    }
    return s;
}

ce::ChordMap ChordEngineProcessor::getMap() const {
    ce::ChordMap m;
    ce::mapFromString(apvts.state.getChildWithName("ChordMap").getProperty("data").toString().toStdString(), m);
    m.wrap = p.mapWrap->load() > 0.5f;
    m.wrapBase = juce::roundToInt(p.mapWrapBase->load());
    return m;
}

void ChordEngineProcessor::setMapFromString(const juce::String& s) { PresetManager::setMapData(apvts, &undo, s); refreshMapFromState(); }

void ChordEngineProcessor::setMapChord(int key, const std::vector<int>& notes) {
    auto m = getMap();
    auto& mc = m.c[(size_t) juce::jlimit(0, 127, key)];
    mc = ce::MapChord {};
    for (int n : notes) if (mc.n < ce::kMaxChordNotes) mc.off[(size_t) mc.n++] = (int8_t) juce::jlimit(-127, 127, n - key);
    undo.beginNewTransaction("Edit chord map");
    setMapFromString(juce::String(ce::mapToString(m)));
}
void ChordEngineProcessor::clearMapChord(int key) {
    auto m = getMap(); m.c[(size_t) juce::jlimit(0, 127, key)] = ce::MapChord {};
    undo.beginNewTransaction("Clear chord");
    setMapFromString(juce::String(ce::mapToString(m)));
}
void ChordEngineProcessor::clearMap() { undo.beginNewTransaction("Clear chord map"); setMapFromString({}); }

void ChordEngineProcessor::refreshMapFromState() {
    const auto str = apvts.state.getChildWithName("ChordMap").getProperty("data").toString();
    if (str == lastMapString && mapVersion.load() > 0) return;
    lastMapString = str;
    ce::ChordMap m; ce::mapFromString(str.toStdString(), m);
    { const juce::SpinLock::ScopedLockType l(mapLock); pendingMap = m; }
    ++mapVersion;
}

void ChordEngineProcessor::setParam(const juce::String& id, float v) {
    if (auto* prm = apvts.getParameter(id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost(prm->convertTo0to1(v)); prm->endChangeGesture(); }
}

void ChordEngineProcessor::applyRhythmPreset(int index) {
    const char* s = ce::rhythmPreset(index).steps;
    undo.beginNewTransaction("Rhythm preset");
    int last = -1; int lens[16] {};
    for (int i = 0; i < 16; ++i) {
        const char c = s[i];
        const bool on = c != '.' && c != '-';
        if (on) { last = i; lens[i] = 1; } else if (c == '-' && last >= 0) lens[last] = juce::jmin(8, lens[last] + 1);
        setParam(idn("gOn", i), on ? 1.f : 0.f);
        setParam(idn("gVel", i), c == 'g' ? 0.45f : (c == 'x' ? 0.8f : 1.f));
    }
    for (int i = 0; i < 16; ++i) setParam(idn("gLen", i), (float) juce::jmax(1, lens[i]));
}

void ChordEngineProcessor::randomizeGroove(float complexity) {
    juce::Random r((juce::int64) getInt(ids::seed) * 7919 + juce::Time::getMillisecondCounter());
    undo.beginNewTransaction("Randomize groove");
    const float dens = 0.25f + 0.6f * complexity;
    for (int i = 0; i < 16; ++i) {
        const bool strong = i % 4 == 0;
        const bool on = i == 0 || r.nextFloat() < (strong ? 0.5f + 0.4f * dens : dens * (i % 2 ? 0.45f : 0.7f));
        setParam(idn("gOn", i), on ? 1.f : 0.f);
        setParam(idn("gVel", i), strong ? 1.f : 0.5f + 0.4f * r.nextFloat());
        setParam(idn("gLen", i), (float) (r.nextFloat() < 0.25f ? 2 : 1));
    }
}

void ChordEngineProcessor::randomizeArp() {
    juce::Random r((juce::int64) getInt(ids::seed) * 104729 + juce::Time::getMillisecondCounter());
    undo.beginNewTransaction("Randomize arp");
    for (int i = 0; i < 16; ++i) {
        setParam(idn("aOn", i), (i % 4 == 0 || r.nextFloat() < 0.78f) ? 1.f : 0.f);
        setParam(idn("aVel", i), i % 4 == 0 ? 1.f : 0.4f + 0.6f * r.nextFloat());
        setParam(idn("aOct", i), r.nextFloat() < 0.2f ? (float) (r.nextBool() ? 1 : -1) : 0.f);
        setParam(idn("aGate", i), 0.5f + r.nextFloat());
    }
}

void ChordEngineProcessor::setProgSlot(int slot, int rootOffset, int type, int beats) {
    undo.beginNewTransaction("Edit chord");
    setParam(idn("pRoot", slot), (float) rootOffset); setParam(idn("pType", slot), (float) (type + 1)); setParam(idn("pBeats", slot), (float) beats);
}

int ChordEngineProcessor::reharmonizeProgression(float amount) {
    undo.beginNewTransaction("Reharmonize");
    const auto s = buildSettings();
    auto slots = s.prog;
    const int n = ce::reharmonizeProgression(slots, s.progLen, ce::scaleIsMinorish(s.scale), amount,
                                             (uint32_t) (1 + juce::Random::getSystemRandom().nextInt(100000)));
    for (int i = 0; i < s.progLen; ++i) {
        if (slots[(size_t) i].rootOffset == s.prog[(size_t) i].rootOffset && slots[(size_t) i].type == s.prog[(size_t) i].type) continue;
        setParam(idn("pRoot", i), (float) slots[(size_t) i].rootOffset); setParam(idn("pType", i), (float) (slots[(size_t) i].type + 1));
    }
    return n;
}

void ChordEngineProcessor::regenerateProgression(bool newSeed) {
    undo.beginNewTransaction("Generate progression");
    if (newSeed) setParam(ids::seed, (float) (1 + juce::Random::getSystemRandom().nextInt(9999)));
    const auto s = buildSettings();
    ce::GenParams g;
    g.genre = getInt(ids::genGenre); g.scale = s.scale; g.length = s.progLen; g.complexity = rawParam(ids::genComplexity);
    g.seed = s.seed; g.beatsPerChord = getInt(ids::genBeats);
    auto slots = s.prog;
    ce::generateProgression(g, slots);
    for (int i = 0; i < g.length; ++i) {
        if (slots[(size_t) i].locked) continue;
        const auto& sl = slots[(size_t) i];
        setParam(idn("pRoot", i), (float) sl.rootOffset); setParam(idn("pType", i), (float) (sl.type + 1));
        setParam(idn("pBeats", i), (float) sl.beats); setParam(idn("pInv", i), (float) sl.inversion);
    }
}

void ChordEngineProcessor::auditionNote(int note, bool on) {
    int s1, n1, s2, n2;
    auditionFifo.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 > 0) { auditionBuf[(size_t) s1] = { note, on }; auditionFifo.finishedWrite(1); }
}

juce::File ChordEngineProcessor::createMidiExportFile() const {
    const auto s = buildSettings();
    const int bars = juce::jlimit(1, 32, getInt(ids::exportBars));
    const auto data = ce::exportMidiFile(s, getMap(), bars, lastBpm.load());
    auto clean = [](juce::String t) { return t.replaceCharacters("/ .#", "-___").retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_"); };
    const juce::String name = "ChordEngine_" + clean(ce::pcName(s.keyRoot, ce::keyUsesFlats(s.keyRoot, s.scale))) + "_" + clean(ce::scaleDef(s.scale).name)
                              + "_" + clean(ce::styleName(s.style)) + ".mid";
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("ChordEngine");
    dir.createDirectory();
    auto f = dir.getChildFile(name);
    f.replaceWithData(data.data(), data.size());
    return f;
}

void ChordEngineProcessor::timerCallback() {
    refreshMapFromState();
    const int ks = engine.keyswitchStyle.exchange(-1);
    if (ks >= 0) setParam(ids::style, (float) ks);
    const int kr = engine.keyswitchRhythm.exchange(-1);
    if (kr >= 0) applyRhythmPreset(kr % ce::numRhythmPresets());
}

// ---------------------------------------------------------------------------------------------
void ChordEngineProcessor::prepareToPlay(double sr, int) {
    sampleRate = sr;
    synth.prepare(sr);
    engine.prepare(sr);
    sentOn.fill(0);
    audioMapVersion = -1; audioWrapSeen = -1;
}

bool ChordEngineProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void ChordEngineProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    scratch.clear();
    scratch.swapWith(midi);                 // `midi` is now empty and becomes our output

    // ---- settings + map ----
    engine.setSettings(buildSettings());
    bool mapChanged = false;
    if (audioMapVersion != mapVersion.load()) {
        const juce::SpinLock::ScopedTryLockType l(mapLock);
        if (l.isLocked()) { audioMap = pendingMap; audioMapVersion = mapVersion.load(); mapChanged = true; }
    }
    const bool wrap = p.mapWrap->load() > 0.5f; const int wrapBase = juce::roundToInt(p.mapWrapBase->load());
    if (mapChanged || (int) wrap != audioWrapSeen || wrapBase != audioWrapBaseSeen) {
        audioMap.wrap = wrap; audioMap.wrapBase = wrapBase; audioWrapSeen = (int) wrap; audioWrapBaseSeen = wrapBase;
        engine.setMap(audioMap);
    }

    const bool midiOut = p.midiOut->load() > 0.5f;
    const int channel = juce::jlimit(1, 16, juce::roundToInt(p.outChannel->load()));
    outEvents.clear();
    if (channel != soundingChannel || (!midiOut && prevMidiOut)) {
        for (int n = 0; n < 128; ++n) if (sentOn[(size_t) n] > 0 && prevMidiOut) midi.addEvent(juce::MidiMessage::noteOff(soundingChannel, n), 0);
        sentOn.fill(0);
        soundingChannel = channel;
    }
    prevMidiOut = midiOut;

    // ---- input events ----
    inEvents.clear();
    bool panic = false; int panicAt = 0;
    for (const auto meta : scratch) {
        const auto m = meta.getMessage();
        const int pos = juce::jlimit(0, numSamples - 1, meta.samplePosition);
        if (m.isNoteOn()) inEvents.push_back({ pos, m.getNoteNumber(), m.getVelocity(), true });
        else if (m.isNoteOff()) inEvents.push_back({ pos, m.getNoteNumber(), 0, false });
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { panic = true; panicAt = pos; }
        else if (midiOut) {
            auto copy = m; copy.setChannel(channel); midi.addEvent(copy, pos);      // forward CC, bend, aftertouch
        }
    }
    {   // clicks in the editor
        int s1, n1, s2, n2;
        const int ready = auditionFifo.getNumReady();
        auditionFifo.prepareToRead(ready, s1, n1, s2, n2);
        for (int i = 0; i < n1; ++i) { auto e = auditionBuf[(size_t) (s1 + i)]; inEvents.push_back({ 0, e.first, e.second ? 100 : 0, e.second }); }
        for (int i = 0; i < n2; ++i) { auto e = auditionBuf[(size_t) (s2 + i)]; inEvents.push_back({ 0, e.first, e.second ? 100 : 0, e.second }); }
        auditionFifo.finishedRead(n1 + n2);
    }
    for (size_t i = 1; i < inEvents.size(); ++i) {   // stable insertion sort (std::stable_sort allocates)
        const auto e = inEvents[i]; size_t j = i;
        while (j > 0 && inEvents[j - 1].sample > e.sample) { inEvents[j] = inEvents[j - 1]; --j; }
        inEvents[j] = e;
    }
    if (panic) engine.panic(outEvents, panicAt);

    // ---- transport ----
    ce::Transport tp;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            tp.playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) { tp.bpm = *b; lastBpm.store(*b); }
            if (auto pp = pos->getPpqPosition()) { tp.ppq = *pp; tp.hasPpq = true; }
        }
    if (tp.bpm <= 1.0) tp.bpm = lastBpm.load();
    hostPlaying.store(tp.playing);

    engine.process(inEvents.data(), (int) inEvents.size(), tp, numSamples, outEvents);
    for (size_t i = 1; i < outEvents.size(); ++i) {
        const auto e = outEvents[i]; size_t j = i;
        while (j > 0 && (outEvents[j - 1].sample != e.sample ? outEvents[j - 1].sample > e.sample : (!e.on && outEvents[j - 1].on))) { outEvents[j] = outEvents[j - 1]; --j; }
        outEvents[j] = e;
    }

    // ---- render ----
    const bool synthOn = p.synthOn->load() > 0.5f;
    synth.setParams(juce::roundToInt(p.synthWave->load()), p.synthCutoff->load(), p.synthAttack->load(), p.synthRelease->load(), p.synthVol->load());
    float* L = buffer.getNumChannels() > 0 ? buffer.getWritePointer(0) : nullptr;
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int pos = 0;
    auto renderTo = [&](int end) {
        end = juce::jlimit(pos, numSamples, end);
        if (synthOn && L && end > pos) synth.render(L + pos, R ? R + pos : nullptr, end - pos);
        pos = end;
    };
    for (const auto& e : outEvents) {
        renderTo(e.sample);
        const int n = juce::jlimit(0, 127, e.note);
        const int off = juce::jlimit(0, juce::jmax(0, numSamples - 1), e.sample);
        if (e.on) {
            if (midiOut) midi.addEvent(juce::MidiMessage::noteOn(channel, n, (juce::uint8) juce::jlimit(1, 127, e.vel)), off);
            if (synthOn) synth.noteOn(n, e.vel);
            ++sentOn[(size_t) n];
        } else {
            if (midiOut) midi.addEvent(juce::MidiMessage::noteOff(channel, n), off);
            synth.noteOff(n);
            if (sentOn[(size_t) n] > 0) --sentOn[(size_t) n];
        }
    }
    renderTo(numSamples);
    // keep the meter and output tidy
    float peak = 0.f;
    if (L) for (int i = 0; i < numSamples; ++i) { if (!std::isfinite(L[i])) L[i] = 0.f; L[i] = juce::jlimit(-1.f, 1.f, L[i]); peak = juce::jmax(peak, std::abs(L[i])); }
    if (R) for (int i = 0; i < numSamples; ++i) { if (!std::isfinite(R[i])) R[i] = 0.f; R[i] = juce::jlimit(-1.f, 1.f, R[i]); }
    outLevel.store(juce::jmax(peak, outLevel.load() * 0.9f));
}

// ---------------------------------------------------------------------------------------------
juce::AudioProcessorEditor* ChordEngineProcessor::createEditor() { return new ChordEngineEditor(*this); }

void ChordEngineProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    presets.writeExtra(*xml);
    copyXmlToBinary(*xml, dest);
}

void ChordEngineProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr) return;
    presets.readExtra(*xml);
    if (xml->hasTagName(apvts.state.getType())) {
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        apvts.state.getOrCreateChildWithName("ChordMap", nullptr);
    }
    lastMapString = "\x01";                 // force a reload
    refreshMapFromState();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChordEngineProcessor(); }
