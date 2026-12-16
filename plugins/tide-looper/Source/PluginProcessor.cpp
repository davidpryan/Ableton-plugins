#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;
using APB = juce::AudioParameterBool;
using APC = juce::AudioParameterChoice;
using NR = juce::NormalisableRange<float>;
using namespace tide;

static juce::ParameterID pid (const juce::String& s) { return juce::ParameterID (s, 1); }

static juce::StringArray fxChoices() { juce::StringArray a; for (int i = 0; i < FxCount; ++i) a.add (fxNames()[i]); return a; }

bool TideLooperProcessor::isButtonId (const juce::String& id)
{
    return id.endsWith ("_rec") || id.endsWith ("_stop") || id.endsWith ("_clear") || id == "undo" || id == "redo"
        || id == "stopall" || id == "playall" || id == "clearall";
}

juce::AudioProcessorValueTreeState::ParameterLayout TideLooperProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.f)) + " %"; };
    auto pctA = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct);
    auto dbA = juce::AudioParameterFloatAttributes().withLabel ("dB");
    auto panA = juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
    {
        const int p = juce::roundToInt (v * 100.f);
        return p == 0 ? juce::String ("C") : (p < 0 ? "L " : "R ") + juce::String (std::abs (p));
    }).withValueFromStringFunction ([] (const juce::String& t)
    {
        const auto u = t.trim().toUpperCase();
        const float v = juce::jlimit (0.f, 100.f, std::abs (u.retainCharacters ("0123456789.").getFloatValue())) / 100.f;
        return u.startsWith ("L") ? -v : u.startsWith ("R") ? v : u.getFloatValue();
    });
    auto btn = [&] (const juce::String& id, const juce::String& name) { l.add (std::make_unique<APB> (pid (id), name, false)); };

    // The first parameters are what Live shows first in Configure mode and on Push.
    for (int t = 1; t <= kTracks; ++t) btn ("t" + juce::String (t) + "_rec", "Track " + juce::String (t) + " Rec/Dub");
    btn ("undo", "Undo");
    btn ("stopall", "Stop All");
    l.add (std::make_unique<APF> (pid ("master"), "Master", NR (-24.f, 6.f, 0.1f), 0.f, dbA));

    btn ("redo", "Redo"); btn ("playall", "Play All"); btn ("clearall", "Clear All");
    l.add (std::make_unique<APC> (pid ("bars"), "Loop Length", juce::StringArray { "1 bar", "2 bars", "4 bars", "8 bars" }, 1));
    l.add (std::make_unique<APC> (pid ("quant"), "Quantize", juce::StringArray { "Off", "Beat", "Bar", "Loop" }, 2));
    l.add (std::make_unique<APB> (pid ("countin"), "Count-In", false));
    l.add (std::make_unique<APC> (pid ("afterrec"), "After Rec", juce::StringArray { "Overdub", "Play" }, 0));
    l.add (std::make_unique<APC> (pid ("mode"), "Play Mode", juce::StringArray { "Multi", "Single" }, 0));
    l.add (std::make_unique<APF> (pid ("feedback"), "Overdub Keep", NR (0.5f, 1.f, 0.001f), 1.f, pctA));
    l.add (std::make_unique<APF> (pid ("ingain"), "Input Gain", NR (-24.f, 12.f, 0.1f), 0.f, dbA));
    l.add (std::make_unique<APB> (pid ("monitor"), "Input Monitor", true));
    l.add (std::make_unique<APC> (pid ("guide"), "Rhythm Guide", juce::StringArray { "Off", "Count-in only", "Always" }, 1));
    {
        juce::StringArray pats; for (int i = 0; i < RhythmGuide::numPatterns(); ++i) pats.add (RhythmGuide::patternName (i));
        l.add (std::make_unique<APC> (pid ("gpattern"), "Guide Pattern", pats, 0));
    }
    l.add (std::make_unique<APF> (pid ("gvol"), "Guide Volume", NR (0.f, 1.f, 0.001f), 0.5f, pctA));
    l.add (std::make_unique<APC> (pid ("infx"), "Input FX", fxChoices(), 0));
    l.add (std::make_unique<APF> (pid ("infxamt"), "Input FX Amount", NR (0.f, 1.f, 0.001f), 0.5f, pctA));
    l.add (std::make_unique<APF> (pid ("infxrate"), "Input FX Rate", NR (0.f, 1.f, 0.001f), 0.5f, pctA));

    for (int t = 1; t <= kTracks; ++t)
    {
        const juce::String n = "t" + juce::String (t) + "_", nm = "Track " + juce::String (t) + " ";
        btn (n + "stop", nm + "Stop");
        btn (n + "clear", nm + "Clear");
        l.add (std::make_unique<APF> (pid (n + "level"), nm + "Level", NR (-60.f, 6.f, 0.1f), 0.f, dbA));
        l.add (std::make_unique<APF> (pid (n + "pan"), nm + "Pan", NR (-1.f, 1.f, 0.001f), 0.f, panA));
        l.add (std::make_unique<APB> (pid (n + "rev"), nm + "Reverse", false));
        l.add (std::make_unique<APC> (pid (n + "speed"), nm + "Speed", juce::StringArray { "Half", "Normal", "Double" }, 1));
        l.add (std::make_unique<APC> (pid (n + "fx"), nm + "FX", fxChoices(), 0));
        l.add (std::make_unique<APF> (pid (n + "fxamt"), nm + "FX Amount", NR (0.f, 1.f, 0.001f), 0.5f, pctA));
        l.add (std::make_unique<APF> (pid (n + "fxrate"), nm + "FX Rate", NR (0.f, 1.f, 0.001f), 0.5f, pctA));
        l.add (std::make_unique<APB> (pid (n + "infx"), nm + "Records Input FX", true));
        l.add (std::make_unique<APC> (pid (n + "src"), nm + "Input Source", juce::StringArray { "Stereo", "Left", "Right", "Mono", "Resample" }, 0));
    }
    return l;
}

TideLooperProcessor::TideLooperProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    auto P = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    pBars = P ("bars"); pQuant = P ("quant"); pCountIn = P ("countin"); pAfterRec = P ("afterrec"); pMode = P ("mode");
    pFeedback = P ("feedback"); pInGain = P ("ingain"); pMonitor = P ("monitor"); pMaster = P ("master");
    pGuide = P ("guide"); pGPattern = P ("gpattern"); pGVol = P ("gvol");
    pInFx = P ("infx"); pInFxAmt = P ("infxamt"); pInFxRate = P ("infxrate");
    undoBtn.p = P ("undo"); redoBtn.p = P ("redo"); stopAllBtn.p = P ("stopall"); playAllBtn.p = P ("playall"); clearAllBtn.p = P ("clearall");
    for (int t = 0; t < kTracks; ++t)
    {
        const juce::String n = "t" + juce::String (t + 1) + "_";
        recBtn[t].p = P (n + "rec"); stopBtn[t].p = P (n + "stop"); clearBtn[t].p = P (n + "clear");
        pLevel[t] = P (n + "level"); pPan[t] = P (n + "pan"); pRev[t] = P (n + "rev"); pSpeed[t] = P (n + "speed");
        pFx[t] = P (n + "fx"); pFxAmt[t] = P (n + "fxamt"); pFxRate[t] = P (n + "fxrate"); pTrkIn[t] = P (n + "infx"); pSrc[t] = P (n + "src");
        trackLevel[t] = 0.f;
    }
}

bool TideLooperProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() && l.getMainInputChannelSet() == juce::AudioChannelSet::stereo();
}

void TideLooperProcessor::prepareToPlay (double rate, int)
{
    sr = rate;
    // Hosts call prepareToPlay again on device / buffer-size changes: keep the loops. Only a
    // sample-rate change needs new buffers, and then the loops are carried over (resampled).
    if (! engine.isPreparedAt (rate))
    {
        std::array<LoopData, kTracks> keep; bool have[kTracks] = {};
        if (prepared)
            for (int t = 0; t < kTracks; ++t) have[t] = engine.snapshotLoop (t, keep[(size_t) t]);
        engine.prepare (rate, 20.0);
        for (int t = 0; t < kTracks; ++t) if (have[t]) engine.importLoop (t, keep[(size_t) t], true);
    }
    prepared = true;
    if (pendingLoops != nullptr) { applyLoops (*pendingLoops); pendingLoops.reset(); }
    inFx.prepare (rate); for (auto& f : trackFx) f.prepare (rate);
    guide.prepare (rate);
    for (int t = 0; t < kTracks; ++t)
    {
        sLevel[t].reset (rate, 0.03); sPan[t].reset (rate, 0.03);
        sLevel[t].setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((float) *pLevel[t], -59.9f));
        sPan[t].setCurrentAndTargetValue (*pPan[t]);
        recBtn[t].prev = stopBtn[t].prev = clearBtn[t].prev = true; // ignore a button that is already held on load
    }
    for (auto* b : { &undoBtn, &redoBtn, &stopAllBtn, &playAllBtn, &clearAllBtn }) b->prev = true;
    sIn.reset (rate, 0.03); sMaster.reset (rate, 0.03);
    sIn.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((float) *pInGain));
    sMaster.setCurrentAndTargetValue (juce::Decibels::decibelsToGain ((float) *pMaster));
}

void TideLooperProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples();
    for (int c = 2; c < buf.getNumChannels(); ++c) buf.clear (c, 0, n);
    if (buf.getNumChannels() < 2) return;

    // ---- host transport ----
    Transport tp; tp.bpm = lastBpm;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { tp.bpm = *b; lastBpm = *b; }
            if (auto ts = pos->getTimeSignature()) tp.beatsPerBar = (double) ts->numerator * 4.0 / (double) juce::jmax (1, ts->denominator);
            if (auto q = pos->getPpqPosition()) { tp.ppq = *q; tp.hostPlaying = pos->getIsPlaying(); }
        }
    uiBpm = tp.bpm; uiBeatsPerBar = tp.beatsPerBar; uiHostPlaying = tp.hostPlaying;

    // ---- settings ----
    EngineSettings s;
    static const int barsTable[4] = { 1, 2, 4, 8 };
    s.bars = barsTable[juce::jlimit (0, 3, (int) *pBars)];
    s.quant = (Quant) juce::jlimit (0, 3, (int) *pQuant);
    s.countIn = *pCountIn > 0.5f;
    s.afterRecOverdub = (int) *pAfterRec == 0;
    s.singleMode = (int) *pMode == 1;
    s.feedback = *pFeedback;
    for (int t = 0; t < kTracks; ++t)
    {
        s.speedIndex[t] = juce::jlimit (0, 2, (int) *pSpeed[t]);
        s.reverse[t] = *pRev[t] > 0.5f;
        s.source[t] = juce::jlimit (0, 4, (int) *pSrc[t]);
        engine.setUseInputFx (t, *pTrkIn[t] > 0.5f);
    }
    engine.setSettings (s);

    // ---- buttons and MIDI ----
    for (int t = 0; t < kTracks; ++t)
    {
        if (edge (recBtn[t])) engine.command (t, Cmd::RecDub);
        if (edge (stopBtn[t])) engine.command (t, Cmd::Stop);
        if (edge (clearBtn[t])) engine.command (t, Cmd::Clear);
    }
    if (edge (undoBtn)) engine.undo();
    if (edge (redoBtn)) engine.redo();
    if (edge (stopAllBtn)) engine.stopAll();
    if (edge (playAllBtn)) engine.playAll();
    if (edge (clearAllBtn)) engine.clearAll();
    // MIDI map: C1..E1 (36-40) rec/dub, C2..E2 (48-52) stop, C3..E3 (60-64) clear, F1 undo, F#1 redo, G1 stop all, G#1 play all
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (! msg.isNoteOn()) continue;
        const int note = msg.getNoteNumber();
        if (note >= 36 && note < 41) engine.command (note - 36, Cmd::RecDub);
        else if (note >= 48 && note < 53) engine.command (note - 48, Cmd::Stop);
        else if (note >= 60 && note < 65) engine.command (note - 60, Cmd::Clear);
        else if (note == 41) engine.undo();
        else if (note == 42) engine.redo();
        else if (note == 43) engine.stopAll();
        else if (note == 44) engine.playAll();
    }
    midi.clear();

    // ---- fx ----
    inFx.set ((int) *pInFx, *pInFxAmt, *pInFxRate, tp.bpm);
    for (int t = 0; t < kTracks; ++t)
    {
        trackFx[t].set ((int) *pFx[t], *pFxAmt[t], *pFxRate[t], tp.bpm);
        sLevel[t].setTargetValue (juce::Decibels::decibelsToGain ((float) *pLevel[t], -59.9f));
        sPan[t].setTargetValue (*pPan[t]);
    }
    sIn.setTargetValue (juce::Decibels::decibelsToGain ((float) *pInGain));
    sMaster.setTargetValue (juce::Decibels::decibelsToGain ((float) *pMaster));

    const bool monitor = *pMonitor > 0.5f;
    const int guideMode = (int) *pGuide, pattern = (int) *pGPattern;
    const float gvol = *pGVol;

    engine.beginBlock (tp);
    auto* dl = buf.getWritePointer (0);
    auto* dr = buf.getWritePointer (1);
    float peak = 0.f, tpk[kTracks] = {};
    float tl[kTracks], tr[kTracks];
    for (int i = 0; i < n; ++i)
    {
        const double beat = engine.currentBeat();
        const float ig = sIn.getNextValue(), mg = sMaster.getNextValue();
        const float rawL = dl[i] * ig, rawR = dr[i] * ig;
        float fl = rawL, fr = rawR;
        inFx.process (fl, fr, beat);
        engine.tick (fl, fr, rawL, rawR, tl, tr);

        float oL = 0.f, oR = 0.f;
        for (int t = 0; t < kTracks; ++t)
        {
            float l = tl[t], r = tr[t];
            trackFx[t].process (l, r, beat);
            const float lv = sLevel[t].getNextValue(), pn = sPan[t].getNextValue();
            if (pn != panLast[t])   // equal-power law, only recomputed while the pan moves
            {
                const float ang = (pn + 1.f) * 0.25f * juce::MathConstants<float>::pi;
                panL[t] = std::cos (ang) * 1.4142136f; panR[t] = std::sin (ang) * 1.4142136f; panLast[t] = pn;
            }
            const float gl = panL[t] * lv, gr = panR[t] * lv;
            const float a = l * gl, b = r * gr;
            tpk[t] = juce::jmax (tpk[t], std::abs (a), std::abs (b));
            oL += a; oR += b;
        }
        oL *= mg; oR *= mg;
        if (monitor) { oL += fl; oR += fr; }
        const bool guideOn = guideMode == 2 || (guideMode == 1 && engine.isCountingIn());
        const float gs = guide.process (beat, pattern, tp.beatsPerBar, guideOn) * gvol * (guideOn ? 1.f : 0.f);
        oL += gs; oR += gs;

        // gentle safety net: nothing leaves the plug-in non-finite or wildly hot
        auto sat = [] (float x)
        {
            if (! std::isfinite (x)) return 0.f;
            const float a = std::abs (x);
            return a < 0.95f ? x : std::copysign (0.95f + 0.05f * std::tanh ((a - 0.95f) / 0.05f), x);
        };
        oL = sat (oL); oR = sat (oR);
        dl[i] = oL; dr[i] = oR;
        peak = juce::jmax (peak, std::abs (oL), std::abs (oR));
    }
    engine.endBlock();
    outLevel.store (peak);
    for (int t = 0; t < kTracks; ++t) trackLevel[t].store (tpk[t]);
}

// ---- presets & state ----
const juce::String TideLooperProcessor::getProgramName (int i)
{
    auto& all = factoryPresets();
    return all[(size_t) juce::jlimit (0, (int) all.size() - 1, i)].name;
}

void TideLooperProcessor::applyFactory (int i)
{
    auto& all = factoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    // reset everything except the transport-style buttons to defaults, then apply the preset values
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! isButtonId (rp->paramID)) rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& kv : all[(size_t) i].values)
        if (auto* q = apvts.getParameter (kv.first)) q->setValueNotifyingHost (q->convertTo0to1 (kv.second));
    currentPreset = i; currentPresetName = all[(size_t) i].name;
}

juce::File TideLooperProcessor::userPresetDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Tide Looper").getChildFile ("Presets");
    d.createDirectory(); return d;
}
juce::StringArray TideLooperProcessor::listUserPresets() const
{
    juce::StringArray a;
    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.tlpreset")) a.add (f.getFileNameWithoutExtension());
    a.sort (true); return a;
}
bool TideLooperProcessor::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto st = apvts.copyState();
    for (int i = st.getNumChildren(); --i >= 0;)
        if (isButtonId (st.getChild (i).getProperty ("id").toString())) st.removeChild (i, nullptr); // never store button presses
    if (auto xml = st.createXml()) { currentPresetName = clean; return xml->writeTo (userPresetDir().getChildFile (clean + ".tlpreset")); }
    return false;
}
bool TideLooperProcessor::loadUserPreset (const juce::String& name)
{
    auto xml = juce::XmlDocument::parse (userPresetDir().getChildFile (name + ".tlpreset"));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    auto st = juce::ValueTree::fromXml (*xml);
    for (int i = 0; i < st.getNumChildren(); ++i)
    {
        auto c = st.getChild (i);
        if (auto* q = apvts.getParameter (c.getProperty ("id").toString()))
            q->setValueNotifyingHost (q->convertTo0to1 ((float) c.getProperty ("value")));
    }
    currentPresetName = name; return true;
}

void TideLooperProcessor::applyLoops (std::array<LoopData, kTracks>& loops)
{
    engine.clearAll();
    for (int t = 0; t < kTracks; ++t)
        if (! loops[(size_t) t].l.empty()) engine.importLoop (t, loops[(size_t) t]);
}

void TideLooperProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto s = apvts.copyState();
    s.setProperty ("presetName", currentPresetName, nullptr);
    for (int i = s.getNumChildren(); --i >= 0;)
    {
        auto c = s.getChild (i);
        if (c.hasType ("LOOPS")) s.removeChild (i, nullptr);
        else if (isButtonId (c.getProperty ("id").toString())) c.setProperty ("value", 0.0f, nullptr); // a held button must not fire on load
    }

    // Loop audio: 16-bit PCM, normalised per track, at most kMaxSavedLoopBytes in total.
    juce::ValueTree loops ("LOOPS");
    size_t bytes = 0; bool truncated = false;
    if (prepared)
        for (int t = 0; t < kTracks; ++t)
        {
            LoopData d;
            if (! engine.snapshotLoop (t, d)) continue;
            const size_t n = d.l.size(), need = n * 2 * sizeof (juce::int16);
            if (bytes + need > kMaxSavedLoopBytes) { truncated = true; continue; }
            float peak = 0.f;
            for (size_t i = 0; i < n; ++i) peak = juce::jmax (peak, std::abs (d.l[i]), std::abs (d.r[i]));
            if (! std::isfinite (peak)) continue;
            const float scale = peak > 1.0e-9f ? peak : 1.f;
            juce::MemoryBlock mb (need);
            auto* p = static_cast<juce::int16*> (mb.getData());
            for (size_t i = 0; i < n; ++i)
            {
                p[i]     = (juce::int16) juce::jlimit (-32767, 32767, juce::roundToInt (d.l[i] / scale * 32767.f));
                p[n + i] = (juce::int16) juce::jlimit (-32767, 32767, juce::roundToInt (d.r[i] / scale * 32767.f));
            }
            juce::ValueTree c ("LOOP");
            c.setProperty ("track", t, nullptr);
            c.setProperty ("beats", d.loopBeats, nullptr);
            c.setProperty ("rate", d.sampleRate, nullptr);
            c.setProperty ("playing", d.playing, nullptr);
            c.setProperty ("scale", scale, nullptr);
            c.setProperty ("pcm", juce::var (std::move (mb)), nullptr);
            loops.appendChild (c, nullptr);
            bytes += need;
        }
    loopsSaveTruncated = truncated;
    s.appendChild (loops, nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}

void TideLooperProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPresetName = s.getProperty ("presetName", "Init").toString();

            const auto loopsTree = s.getChildWithName ("LOOPS");
            std::unique_ptr<std::array<LoopData, kTracks>> loops;
            if (loopsTree.isValid())
            {
                loops = std::make_unique<std::array<LoopData, kTracks>>();
                for (const auto& c : loopsTree)
                {
                    const int t = c.getProperty ("track", -1);
                    const auto* mb = c.getProperty ("pcm").getBinaryData();
                    if (t < 0 || t >= kTracks || mb == nullptr || mb->getSize() < 4) continue;
                    const size_t n = mb->getSize() / (2 * sizeof (juce::int16));
                    const float scale = (float) c.getProperty ("scale", 1.0) / 32767.f;
                    const auto* p = static_cast<const juce::int16*> (mb->getData());
                    auto& d = (*loops)[(size_t) t];
                    d.l.resize (n); d.r.resize (n);
                    for (size_t i = 0; i < n; ++i) { d.l[i] = (float) p[i] * scale; d.r[i] = (float) p[n + i] * scale; }
                    d.loopBeats = (double) c.getProperty ("beats", 0.0);
                    d.sampleRate = (double) c.getProperty ("rate", 0.0);
                    d.playing = (bool) c.getProperty ("playing", false);
                }
                s.removeChild (loopsTree, nullptr);
            }
            for (const auto& c : s)   // never restore a button as pressed
                if (isButtonId (c.getProperty ("id").toString())) juce::ValueTree (c).setProperty ("value", 0.0f, nullptr);
            apvts.replaceState (s);

            if (loops != nullptr)
            {
                if (prepared)
                {
                    suspendProcessing (true);   // waits for the current audio callback to finish
                    applyLoops (*loops);
                    suspendProcessing (false);
                }
                else pendingLoops = std::move (loops);
            }
        }
}

juce::AudioProcessorEditor* TideLooperProcessor::createEditor() { return new TideLooperEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TideLooperProcessor(); }
