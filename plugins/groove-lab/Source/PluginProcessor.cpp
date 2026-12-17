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
                          std::function<juce::String(float, int)> text = nullptr, float interval = 0.f) {
    return std::make_unique<Float>(pid(id), name, juce::NormalisableRange<float>(lo, hi, interval), def,
                                   Attr().withStringFromValueFunction(text));
}
juce::String pct(float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }
juce::String ms(float v, int) { return juce::String(v, 1) + " ms"; }
const double kGhostBeats[4] = { 0.125, 1.0 / 6.0, 0.25, 0.5 };
}

juce::AudioProcessorValueTreeState::ParameterLayout GrooveLabProcessor::createLayout() {
    using namespace ids;
    juce::AudioProcessorValueTreeState::ParameterLayout L;
    juce::StringArray modes { "Generator", "Humanizer", "Both" }, styles, rates, grids, rands, ghostPos { "1/32", "1/16T", "1/16", "1/8" },
                      kits { "Garage", "Dub", "Dirty" }, slots { "A", "B" };
    for (int i = 0; i < gl::kNumStyles; ++i) styles.add(gl::styleName(i));
    for (int i = 0; i < gl::kNumRates; ++i) rates.add(gl::rateName(i));
    for (int i = 0; i < gl::kNumGrids; ++i) grids.add(gl::gridName(i));
    for (int i = 0; i < gl::kNumRandModes; ++i) rands.add(gl::randModeName(i));

    L.add(std::make_unique<Choice>(pid(mode), "Mode", modes, 0));
    L.add(std::make_unique<Choice>(pid(style), "Style", styles, 0));
    L.add(fp(density, "Density", 0.f, 1.f, 0.6f, pct));
    L.add(fp(variation, "Variation", 0.f, 1.f, 0.3f, pct));
    L.add(fp(swing, "Swing", 0.f, 0.75f, 0.15f, pct));
    L.add(fp(hSwing, "Humanizer Swing", 0.f, 0.75f, 0.f, pct));
    L.add(fp(morph, "Morph A-B", 0.f, 1.f, 0.f, pct));
    L.add(std::make_unique<Int>(pid(steps), "Steps", 4, 32, 16));

    L.add(std::make_unique<Int>(pid(seed), "Seed", 1, 9999, 7));
    L.add(std::make_unique<Choice>(pid(rate), "Step Rate", rates, 1));
    L.add(std::make_unique<Choice>(pid(swingGrid), "Swing Grid", grids, 1));
    L.add(std::make_unique<Bool>(pid(genProb), "Probabilistic Generate", false));
    L.add(std::make_unique<Bool>(pid(reroll), "Re-roll Each Loop", true));
    L.add(std::make_unique<Choice>(pid(slot), "Edit Slot", slots, 0));
    L.add(std::make_unique<Bool>(pid(audition), "Audition", false));
    L.add(std::make_unique<Bool>(pid(live), "Live Generate", true));
    L.add(std::make_unique<Choice>(pid(randMode), "Lane Dice Mode", rands, 0));
    L.add(std::make_unique<Int>(pid(outChannel), "MIDI Channel", 1, 16, 1));
    L.add(std::make_unique<Bool>(pid(midiOut), "MIDI Out", true));
    L.add(std::make_unique<Int>(pid(exportBars), "Export Bars", 1, 16, 4));
    L.add(std::make_unique<Bool>(pid(synthOn), "Preview Synth", true));
    L.add(fp(synthVol, "Synth Volume", 0.f, 1.f, 0.7f, pct));
    L.add(std::make_unique<Choice>(pid(kit), "Kit", kits, 0));

    L.add(std::make_unique<Choice>(pid(hGrid), "Humanizer Grid", grids, 1));
    L.add(fp(hQuant, "Humanizer Quantize", 0.f, 1.f, 0.f, pct));
    L.add(fp(hSpread, "Humanizer Timing", 0.f, 40.f, 6.f, ms));
    L.add(fp(hVelSpread, "Humanizer Velocity Random", 0.f, 1.f, 0.15f, pct));
    L.add(fp(hVelGroove, "Humanizer Velocity Groove", -1.f, 1.f, 0.f, [](float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }));
    L.add(fp(hGhost, "Ghost Chance", 0.f, 1.f, 0.f, pct));
    L.add(fp(hGhostVel, "Ghost Velocity", 0.f, 1.f, 0.4f, pct));
    L.add(std::make_unique<Choice>(pid(hGhostPos), "Ghost Position", ghostPos, 2));
    L.add(fp(hLatency, "Humanizer Window", 0.f, 60.f, 20.f, ms));
    L.add(std::make_unique<Bool>(pid(humGen), "Humanize Generated", false));

    juce::StringArray chainNames { "Off" };
    for (int i = 0; i < gl::kLanes; ++i) chainNames.add(gl::laneName(i));
    for (int i = 0; i < gl::kLanes; ++i) {
        const juce::String n = gl::laneName(i);
        L.add(std::make_unique<Bool>(pid(laneId(i, sMute)), n + " Mute", false));
        L.add(std::make_unique<Bool>(pid(laneId(i, sSolo)), n + " Solo", false));
        L.add(std::make_unique<Bool>(pid(laneId(i, sLock)), n + " Lock", false));
        L.add(std::make_unique<Int>(pid(laneId(i, sNote)), n + " Note", 0, 127, gl::defaultLaneNote(i)));
        L.add(std::make_unique<Int>(pid(laneId(i, sLen)), n + " Length", 1, 32, 16));
        L.add(std::make_unique<Int>(pid(laneId(i, sRot)), n + " Rotate", -16, 16, 0));
        L.add(fp(laneId(i, sShift), n + " Push/Pull", -0.5f, 0.5f, 0.f, pct));
        L.add(fp(laneId(i, sLvl), n + " Level", 0.f, 1.5f, 0.8f, [](float v, int) { return juce::String(juce::roundToInt(v * 100.f)) + "%"; }));
        L.add(fp(laneId(i, sDec), n + " Decay", 0.f, 1.f, 0.5f, pct));
        L.add(std::make_unique<Choice>(pid(laneId(i, sChain)), n + " Follows", chainNames, 0));
        L.add(fp(laneId(i, sChainP), n + " Follow Chance", 0.f, 1.f, 0.5f, pct));
    }
    // beat school (1.1): appended last so 1.0 sessions, presets and automation keep their meaning
    juce::StringArray genres;
    for (int i = 0; i <= gl::kNumGenres; ++i) genres.add(gl::genreName(i));
    L.add(std::make_unique<Choice>(pid(genre), "Genre", genres, 0));
    L.add(std::make_unique<Int>(pid(lesson), "Lesson Step", 0, gl::kNumLessons, 0));
    return L;
}

// ---------------------------------------------------------------------------------------------
GrooveLabProcessor::GrooveLabProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undo, "GrooveLab", createLayout()),
      presets(apvts, &undo)
{
    // Factory presets as host programs (Live's preset menu, Push, Ableton preset pack)
    programs.count = [this] { return presets.getNumFactory(); };
    programs.name  = [this] (int i) { return presets.getNames()[i]; };
    programs.load  = [this] (int i) { presets.loadIndex (i); };
    programs.currentIndex = [this] { return presets.getCurrentIndex(); };
    using namespace ids;
    auto g = [this](const juce::String& id) { return apvts.getRawParameterValue(id); };
    P.mode = g(mode); P.style = g(style); P.density = g(density); P.variation = g(variation); P.swing = g(swing);
    P.hSwing = g(hSwing); P.morph = g(morph); P.steps = g(steps); P.seed = g(seed); P.rate = g(rate);
    P.swingGrid = g(swingGrid); P.genProb = g(genProb); P.reroll = g(reroll); P.slot = g(slot); P.audition = g(audition);
    P.live = g(live); P.randMode = g(randMode); P.outChannel = g(outChannel); P.midiOut = g(midiOut);
    P.exportBars = g(exportBars); P.synthOn = g(synthOn); P.synthVol = g(synthVol); P.kit = g(kit);
    P.hGrid = g(hGrid); P.hQuant = g(hQuant); P.hSpread = g(hSpread); P.hVelSpread = g(hVelSpread);
    P.hVelGroove = g(hVelGroove); P.hGhost = g(hGhost); P.hGhostVel = g(hGhostVel); P.hGhostPos = g(hGhostPos);
    P.hLatency = g(hLatency); P.humGen = g(humGen); P.genre = g(genre); P.lesson = g(lesson);
    for (int i = 0; i < gl::kLanes; ++i) {
        auto& l = P.lane[(size_t) i];
        l.mute = g(laneId(i, sMute)); l.solo = g(laneId(i, sSolo)); l.lock = g(laneId(i, sLock));
        l.note = g(laneId(i, sNote)); l.len = g(laneId(i, sLen)); l.rot = g(laneId(i, sRot));
        l.shift = g(laneId(i, sShift)); l.lvl = g(laneId(i, sLvl)); l.dec = g(laneId(i, sDec));
        l.chain = g(laneId(i, sChain)); l.chainP = g(laneId(i, sChainP));
    }
    for (auto& h : laneHit) h.store(0.f);
    events.reserve(1024);

    presets.onFactoryLoaded = [this] { regenerateBoth(); };
    presets.onAnyLoaded = [this] { rebaselineLive(); };
    apvts.state.addListener(this);
    ensureDefaultBank();
    liveSnapshot = liveSnapshotNow();
    startTimerHz(30);
}

GrooveLabProcessor::~GrooveLabProcessor() {
    stopTimer();
    apvts.state.removeListener(this);
}

float GrooveLabProcessor::raw(const juce::String& id) const { return apvts.getRawParameterValue(id)->load(); }

// ---- pattern bank -----------------------------------------------------------------------------
gl::Bank GrooveLabProcessor::getBank() const {
    const juce::SpinLock::ScopedLockType l(bankLock);
    return bank;
}

int GrooveLabProcessor::currentSlot() const { return juce::jlimit(0, 1, juce::roundToInt(P.slot->load())); }

void GrooveLabProcessor::applyBankString(const juce::String& s) {
    gl::Bank b;
    if (!gl::decodeBank(s.toStdString(), b)) return;
    const juce::SpinLock::ScopedLockType l(bankLock);
    bank = b;
    bankVersion.fetch_add(1);
}

void GrooveLabProcessor::commitBank(const gl::Bank& b) {
    apvts.state.setProperty(ids::bankProp, juce::String(gl::encodeBank(b)), &undo);
}

void GrooveLabProcessor::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& prop) {
    if (tree == apvts.state && prop == juce::Identifier(ids::bankProp)) {
        const auto s = tree.getProperty(prop).toString();
        if (s.isNotEmpty()) applyBankString(s);
    }
}

void GrooveLabProcessor::ensureDefaultBank() {
    if (apvts.state.hasProperty(ids::bankProp)) return;
    gl::Bank b;
    const auto o = buildGenOptions();
    gl::generate(b.p[0], o);
    auto o2 = o; o2.seed = o.seed * 7 + 101; o2.variation = std::min(1.f, o.variation + 0.25f);
    gl::generate(b.p[1], o2);
    apvts.state.setProperty(ids::bankProp, juce::String(gl::encodeBank(b)), nullptr);
}

void GrooveLabProcessor::regenerateBoth() {
    auto b = getBank();
    auto o = buildGenOptions();
    gl::generate(b.p[0], o);
    o.seed = o.seed * 7 + 101; o.variation = std::min(1.f, o.variation + 0.25f);
    gl::generate(b.p[1], o);
    commitBank(b);
    rebaselineLive();
}

void GrooveLabProcessor::actionGenerate(int slot, bool reseed) {
    undo.beginNewTransaction("Generate");
    if (reseed)
        if (auto* p = apvts.getParameter(ids::seed)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1((float) juce::Random::getSystemRandom().nextInt(juce::Range<int>(1, 10000))));
            p->endChangeGesture();
        }
    auto b = getBank();
    gl::generate(b.p[(size_t) juce::jlimit(0, 1, slot)], buildGenOptions());
    commitBank(b);
    rebaselineLive();
}

void GrooveLabProcessor::actionApplyGenreSetup() {
    const int g = juce::jlimit(0, gl::kNumGenres, juce::roundToInt(P.genre->load()));
    if (g <= 0) return;
    undo.beginNewTransaction("Genre setup");
    const auto& su = gl::genreSetup(g);
    auto set = [this](const juce::String& id, float real) {
        if (auto* p = apvts.getParameter(id)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(real));
            p->endChangeGesture();
        }
    };
    set(ids::swing, su.swing);
    set(ids::steps, (float) su.steps);
    set(ids::density, su.density);
    set(ids::variation, su.variation);
    set(ids::rate, 1.f);        // 1/16 steps
    set(ids::swingGrid, 1.f);   // swing on 1/16
    for (int i = 0; i < gl::kLanes; ++i) set(laneId(i, ids::sShift), su.shift[(size_t) i]);
    actionGenerate(currentSlot(), false);
}

void GrooveLabProcessor::actionMutate(int slot) {
    undo.beginNewTransaction("Mutate");
    auto b = getBank();
    auto o = buildGenOptions();
    o.seed = (uint32_t) juce::Random::getSystemRandom().nextInt();
    gl::mutate(b.p[(size_t) juce::jlimit(0, 1, slot)], o, std::max(0.3f, o.variation));
    commitBank(b);
}

void GrooveLabProcessor::actionClear(int slot) {
    undo.beginNewTransaction("Clear pattern");
    auto b = getBank();
    gl::clearPattern(b.p[(size_t) juce::jlimit(0, 1, slot)], 0);
    commitBank(b);
}

void GrooveLabProcessor::actionRandomizeLane(int slot, int lane) {
    undo.beginNewTransaction("Randomize lane");
    auto b = getBank();
    gl::randomizeLane(b.p[(size_t) juce::jlimit(0, 1, slot)], lane, juce::roundToInt(P.randMode->load()), buildGenOptions(),
                      (uint32_t) juce::Random::getSystemRandom().nextInt());
    commitBank(b);
}

void GrooveLabProcessor::actionCopy(int from, int to) {
    undo.beginNewTransaction("Copy pattern");
    auto b = getBank();
    b.p[(size_t) juce::jlimit(0, 1, to)] = b.p[(size_t) juce::jlimit(0, 1, from)];
    commitBank(b);
}

void GrooveLabProcessor::actionSwap() {
    undo.beginNewTransaction("Swap A/B");
    auto b = getBank();
    std::swap(b.p[0], b.p[1]);
    commitBank(b);
}

std::vector<float> GrooveLabProcessor::liveSnapshotNow() const {
    return { P.style->load(), P.genre->load(), P.lesson->load(), P.density->load(), P.variation->load(), P.steps->load(), P.seed->load(), P.genProb->load() };
}

void GrooveLabProcessor::rebaselineLive() { liveSnapshot = liveSnapshotNow(); }

void GrooveLabProcessor::timerCallback() {
    const auto now_ = liveSnapshotNow();
    if (now_ == liveSnapshot) return;
    liveSnapshot = now_;
    if (P.live->load() > 0.5f) actionGenerate(currentSlot(), false);
}

// ---- settings ---------------------------------------------------------------------------------
gl::GenOptions GrooveLabProcessor::buildGenOptions() const {
    gl::GenOptions o;
    o.style = juce::jlimit(0, gl::kNumStyles - 1, juce::roundToInt(P.style->load()));
    o.genre = juce::jlimit(0, gl::kNumGenres, juce::roundToInt(P.genre->load()));
    const int lessonStep = juce::jlimit(0, gl::kNumLessons, juce::roundToInt(P.lesson->load()));
    if (o.genre > 0 && lessonStep > 0) o.laneMask = gl::lessonLaneMask(o.genre, lessonStep - 1);
    o.density = P.density->load();
    o.variation = P.variation->load();
    o.seed = (uint32_t) juce::jmax(1, juce::roundToInt(P.seed->load()));
    o.steps = juce::jlimit(4, gl::kMaxSteps, juce::roundToInt(P.steps->load()));
    o.probabilistic = P.genProb->load() > 0.5f;
    for (int i = 0; i < gl::kLanes; ++i)
        if (P.lane[(size_t) i].lock->load() > 0.5f) o.lockMask |= (1u << i);
    return o;
}

gl::SeqSettings GrooveLabProcessor::buildSeqSettings() const {
    gl::SeqSettings S;
    S.stepBeats = gl::rateBeats(juce::roundToInt(P.rate->load()));
    S.swingGrid = gl::gridBeats(juce::roundToInt(P.swingGrid->load()));
    S.swing = P.swing->load();
    S.morph = P.morph->load();
    S.reroll = P.reroll->load() > 0.5f;
    S.seed = (uint32_t) juce::jmax(1, juce::roundToInt(P.seed->load()));
    for (int i = 0; i < gl::kLanes; ++i) {
        const auto& p = P.lane[(size_t) i];
        auto& l = S.lane[(size_t) i];
        l.mute = p.mute->load() > 0.5f; l.solo = p.solo->load() > 0.5f;
        l.note = juce::jlimit(0, 127, juce::roundToInt(p.note->load()));
        l.len = juce::jlimit(1, gl::kMaxSteps, juce::roundToInt(p.len->load()));
        l.rotate = juce::roundToInt(p.rot->load());
        l.shift = p.shift->load();
        l.chainSrc = juce::jlimit(0, gl::kLanes, juce::roundToInt(p.chain->load()));
        l.chainProb = p.chainP->load();
    }
    return S;
}

gl::HumSettings GrooveLabProcessor::buildHumSettings(bool generated) const {
    gl::HumSettings h;
    h.gridBeats = gl::gridBeats(juce::roundToInt(P.hGrid->load()));
    h.spreadMs = P.hSpread->load();
    h.velSpread = P.hVelSpread->load();
    h.velGroove = P.hVelGroove->load();
    h.latencyMs = P.hLatency->load();
    h.seed = (uint32_t) juce::jmax(1, juce::roundToInt(P.seed->load()));
    if (!generated) {
        h.swing = P.hSwing->load();
        h.quantize = P.hQuant->load();
        h.ghostChance = P.hGhost->load();
        h.ghostVel = P.hGhostVel->load();
        h.ghostOffsetBeats = kGhostBeats[juce::jlimit(0, 3, juce::roundToInt(P.hGhostPos->load()))];
    }
    return h;
}

juce::File GrooveLabProcessor::createMidiExportFile() const {
    const auto S = buildSeqSettings();
    const int bars = juce::jlimit(1, 16, juce::roundToInt(P.exportBars->load()));
    const auto data = gl::exportMidiFile(getBank(), S, bars, lastBpm.load());
    auto clean = [](juce::String t) { return t.replaceCharacters("/ .", "-__").retainCharacters("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_"); };
    const auto go = buildGenOptions();
    const juce::String name = "GrooveLab_" + clean(go.genre > 0 ? gl::genreName(go.genre) : gl::styleName(go.style)) + "_" + juce::String(bars) + "bars.mid";
    auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("GrooveLab");
    dir.createDirectory();
    auto f = dir.getChildFile(name);
    f.replaceWithData(data.data(), data.size());
    return f;
}

// ---- audio ------------------------------------------------------------------------------------
void GrooveLabProcessor::prepareToPlay(double sr, int blockSz) {
    sampleRate = sr;
    synth.prepare(sr);
    scratchIn.ensureSize((size_t) std::max(8192, blockSz * 8));
    queueCount = 0; now = 0; genCursor = 0; expectedPos = -1; auditionPpq = 0; freePpq = 0;
    wasGen = false; lastMode = -1; inputCounter = 0;
    for (auto& c : sounding) c.fill(0);
    inputDelay.fill(0); inputVoice.fill(6);
    for (auto& h : laneHit) h.store(0.f);
}

bool GrooveLabProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void GrooveLabProcessor::push(long long t, bool on, int note, int vel, int ch, int voice) {
    if (queueCount >= kQueue) return;   // overflow: drop (never allocate on the audio thread)
    queue[(size_t) queueCount++] = { t, (uint8_t) on, (uint8_t) juce::jlimit(0, 127, note), (uint8_t) juce::jlimit(0, 127, vel),
                                     (uint8_t) juce::jlimit(1, 16, ch), (uint8_t) voice };
}

void GrooveLabProcessor::flushQueue(long long t) {
    int keep = 0;
    for (int i = 0; i < queueCount; ++i) {
        auto q = queue[(size_t) i];
        if (q.on) continue;            // pending note-ons are dropped, pending note-offs are sent right now
        q.time = std::min(q.time, t);
        queue[(size_t) keep++] = q;
    }
    queueCount = keep;
}

void GrooveLabProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    scratchIn.clear();
    scratchIn.addEvents(midi, 0, numSamples, 0);
    midi.clear();

    const int mode = juce::jlimit(0, 2, juce::roundToInt(P.mode->load()));
    const bool genAllowed = mode != 1, humAllowed = mode != 0;
    const bool emit = P.midiOut->load() > 0.5f;
    const int outCh = juce::jlimit(1, 16, juce::roundToInt(P.outChannel->load()));
    const bool humG = P.humGen->load() > 0.5f;

    // newest pattern from the message thread
    if (audioBankVersion != bankVersion.load()) {
        const juce::SpinLock::ScopedTryLockType tl(bankLock);
        if (tl.isLocked()) { audioBank = bank; audioBankVersion = bankVersion.load(); }
    }
    const auto S = buildSeqSettings();
    const auto hg = buildHumSettings(true), hi = buildHumSettings(false);

    // ---- host timing ----
    bool hostPlay = false, hasPpq = false;
    double bpm = lastBpm.load(), ppq = 0.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition()) {
            hostPlay = pos->getIsPlaying();
            if (auto b = pos->getBpm()) if (*b > 1.0) bpm = *b;
            if (auto pp = pos->getPpqPosition()) { ppq = *pp; hasPpq = true; }
        }
    lastBpm.store(bpm);
    hostPlaying.store(hostPlay);
    const double bps = bpm / 60.0, bpsmp = bps / sampleRate;
    const double blockBeats = numSamples * bpsmp;
    const bool audition = P.audition->load() > 0.5f;
    const bool genOn = genAllowed && (hostPlay || audition);
    if (!audition) auditionPpq = 0.0;
    const double genPos = (hostPlay && hasPpq) ? ppq : auditionPpq;
    const double clockPpq = hasPpq ? ppq : freePpq;

    // MIDI out switched off: release everything we have sent so nothing hangs downstream
    if (prevMidiOut && !emit) {
        for (int c = 0; c < 16; ++c)
            for (int n = 0; n < 128; ++n)
                if (sounding[(size_t) c][(size_t) n] > 0) { midi.addEvent(juce::MidiMessage::noteOff(c + 1, n), 0); sounding[(size_t) c][(size_t) n] = 0; }
    }
    prevMidiOut = emit;

    const bool jumped = genOn && wasGen && expectedPos >= 0.0 && std::abs(genPos - expectedPos) > 0.02;
    if (mode != lastMode || genOn != wasGen || jumped) {
        flushQueue(now);
        if (genOn) genCursor = genPos;
    }
    lastMode = mode; wasGen = genOn;

    // ---- generator ----
    const double L = (double) hg.latencyMs / 1000.0 * bps;
    const double W = humG ? L : 0.0;
    if (genOn) {
        const double end = genPos + W + blockBeats;
        events.clear();
        if (end > genCursor) gl::collectEvents(audioBank, S, genCursor, end, events);
        genCursor = std::max(genCursor, end);
        for (const auto& e : events) {
            double d = 0.0; int vel = e.vel;
            if (humG) {
                const auto r = gl::humanize(hg, bpm, e.beat, e.vel, (uint32_t) std::llround(e.beat * 960.0) * 31u + (uint32_t) e.lane);
                d = r.delayBeats - L; vel = r.vel;
            }
            long long t = now + (long long) std::llround((e.beat + d - genPos) / bpsmp);
            if (t < now) t = now;
            const long long len = std::max(1LL, (long long) std::llround(e.lenBeats / bpsmp));
            push(t, true, e.note, vel, outCh, e.lane);
            push(t + len, false, e.note, 0, outCh, e.lane);
        }
        expectedPos = genPos + blockBeats;
        if (!(hostPlay && hasPpq)) auditionPpq += blockBeats;
    } else {
        expectedPos = -1.0;
    }

    // ---- humanizer (incoming MIDI) ----
    for (const auto meta : scratchIn) {
        const auto m = meta.getMessage();
        const int pos = juce::jlimit(0, juce::jmax(0, numSamples - 1), meta.samplePosition);
        if (m.isNoteOn()) {
            if (!humAllowed) continue;
            const int n = m.getNoteNumber(), ch = m.getChannel();
            const double beat = clockPpq + pos * bpsmp;
            const auto r = gl::humanize(hi, bpm, beat, m.getVelocity(), inputCounter++);
            const long long delay = (long long) std::llround(r.delayBeats / bpsmp);
            inputDelay[(size_t) n] = delay;
            const int voice = DrumSynth::voiceForNote(n);
            push(now + pos + delay, true, n, r.vel, ch, voice);
            if (r.ghost) {
                const long long gt = now + pos + (long long) std::llround(r.ghostDelayBeats / bpsmp);
                push(gt, true, n, r.ghostVel, ch, voice);
                push(gt + std::max(1LL, (long long) std::llround(r.ghostLenBeats / bpsmp)), false, n, 0, ch, voice);
            }
        } else if (m.isNoteOff()) {
            if (!humAllowed) continue;
            const int n = m.getNoteNumber();
            push(now + pos + inputDelay[(size_t) n], false, n, 0, m.getChannel(), 255);
        } else if (m.isAllNotesOff() || m.isAllSoundOff()) {
            flushQueue(now);
        } else if (humAllowed && m.getRawDataSize() <= 3) {
            midi.addEvent(m, pos);   // CC, pitch bend, aftertouch ... pass straight through
        }
    }

    // ---- emit what is due in this block ----
    const long long blockEnd = now + numSamples;
    int nd = 0, keep = 0;
    for (int i = 0; i < queueCount; ++i) {
        if (queue[(size_t) i].time < blockEnd) due[(size_t) nd++] = queue[(size_t) i];
        else queue[(size_t) keep++] = queue[(size_t) i];
    }
    queueCount = keep;
    std::sort(due.begin(), due.begin() + nd, [](const QEvt& a, const QEvt& b) {
        if (a.time != b.time) return a.time < b.time;
        return a.on < b.on;   // note-offs first
    });

    const bool synthOn = P.synthOn->load() > 0.5f;
    synth.setKit(juce::roundToInt(P.kit->load()));
    const float vol = P.synthVol->load();
    for (int i = 0; i < gl::kLanes; ++i)
        synth.setLane(i, vol * P.lane[(size_t) i].lvl->load(), P.lane[(size_t) i].dec->load());
    float* Lc = buffer.getNumChannels() > 0 ? buffer.getWritePointer(0) : nullptr;
    float* Rc = buffer.getNumChannels() > 1 ? buffer.getWritePointer(1) : nullptr;
    int rpos = 0;
    auto renderTo = [&](int end) {
        end = juce::jlimit(rpos, numSamples, end);
        if (synthOn && Lc && end > rpos) synth.render(Lc + rpos, Rc ? Rc + rpos : nullptr, end - rpos);
        rpos = end;
    };
    const float hitDecay = std::exp(-(float) numSamples / (0.12f * (float) sampleRate));
    for (auto& h : laneHit) h.store(h.load() * hitDecay);
    for (int i = 0; i < nd; ++i) {
        const auto& e = due[(size_t) i];
        const int off = (int) juce::jlimit(0LL, (long long) std::max(0, numSamples - 1), e.time - now);
        renderTo(off);
        auto& cnt = sounding[(size_t) (e.ch - 1)][e.note];
        if (e.on) {
            if (emit) {
                if (cnt > 0) { midi.addEvent(juce::MidiMessage::noteOff(e.ch, e.note), off); cnt = 0; }
                midi.addEvent(juce::MidiMessage::noteOn(e.ch, e.note, (juce::uint8) e.vel), off);
                ++cnt;
            }
            if (synthOn && e.voice < DrumSynth::kVoices) synth.trigger(e.voice, e.vel);
            if (e.voice < gl::kLanes) laneHit[e.voice].store(std::max(laneHit[e.voice].load(), e.vel / 127.f));
        } else if (cnt > 0) {
            if (emit) midi.addEvent(juce::MidiMessage::noteOff(e.ch, e.note), off);
            --cnt;
        }
    }
    renderTo(numSamples);

    gridStep.store(genOn ? (long long) std::floor(genPos / S.stepBeats) : -1);
    now += numSamples;
    freePpq += blockBeats;
}

// ---------------------------------------------------------------------------------------------
juce::AudioProcessorEditor* GrooveLabProcessor::createEditor() { return new GrooveLabEditor(*this); }

void GrooveLabProcessor::getStateInformation(juce::MemoryBlock& dest) {
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return;
    presets.writeExtra(*xml);
    copyXmlToBinary(*xml, dest);
}

void GrooveLabProcessor::setStateInformation(const void* data, int size) {
    auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr) return;
    presets.readExtra(*xml);
    if (xml->hasTagName(apvts.state.getType())) {
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
        ensureDefaultBank();
        const auto s = apvts.state.getProperty(ids::bankProp).toString();
        if (s.isNotEmpty()) applyBankString(s);
    }
    rebaselineLive();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GrooveLabProcessor(); }
