#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;

namespace
{
constexpr double MaxRecordSeconds = 6 * 60, MaxFileSeconds = 20 * 60;

juce::StringArray focusNames()
{
    return { "Full Mix", "Bass", "Low Mids", "Vocal and Mids", "Highs", "Center Only", "Remove Center", "Left Only", "Right Only" };
}

// Copy of an analysis with the beat grid halved or doubled.
std::shared_ptr<const tl::Analysis> scaledAnalysis (const std::shared_ptr<const tl::Analysis>& base, double scale)
{
    if (! base || scale == 1.0 || base->beats.size() < 4) return base;
    auto a = std::make_shared<tl::Analysis> (*base);
    a->beats.clear();
    if (scale > 1.0)
    {
        for (size_t i = 0; i < base->beats.size(); ++i)
        {
            a->beats.push_back (base->beats[i]);
            if (i + 1 < base->beats.size()) a->beats.push_back (0.5 * (base->beats[i] + base->beats[i + 1]));
        }
        a->downbeat = base->downbeat * 2;
    }
    else
    {
        const int phase = base->downbeat % 2;
        for (size_t i = (size_t) phase; i < base->beats.size(); i += 2) a->beats.push_back (base->beats[i]);
        a->downbeat = (base->downbeat - phase) / 2;
    }
    a->bpm = base->bpm * scale;
    return a;
}
}

void Clip::computePeaks (int from)
{
    const int len = length.load();
    const int blocks = (len + PeakBlock - 1) / PeakBlock;
    peaks.resize ((size_t) blocks * 2);
    const float* l = audio.getReadPointer (0);
    const float* r = audio.getReadPointer (audio.getNumChannels() > 1 ? 1 : 0);
    for (int b = std::max (0, from / PeakBlock); b < blocks; ++b)
    {
        float lo = 0, hi = 0;
        for (int i = b * PeakBlock; i < std::min (len, (b + 1) * PeakBlock); ++i)
        {
            const float v = 0.5f * (l[i] + r[i]);
            lo = std::min (lo, v); hi = std::max (hi, v);
        }
        peaks[(size_t) b * 2] = lo; peaks[(size_t) b * 2 + 1] = hi;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout TranscribeProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    // The first parameters show first in Live's device view and on Push.
    l.add (std::make_unique<APF> (id ("speed"), "Speed", juce::NormalisableRange<float> (25.f, 150.f, 1.f), 100.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("pitch"), "Pitch", -12, 12, 0, juce::AudioParameterIntAttributes().withLabel ("st")));
    l.add (std::make_unique<APF> (id ("fine"), "Fine Tune", juce::NormalisableRange<float> (-50.f, 50.f, 1.f), 0.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("ct")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("a440"), "Match A440", false));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("focus"), "Focus", focusNames(), 0));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("loop"), "Loop", false));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("snap"), "Snap", juce::StringArray { "Off", "Beat", "Bar" }, 1));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("ramp"), "Speed Trainer", false));
    l.add (std::make_unique<APF> (id ("rampstep"), "Trainer Step", juce::NormalisableRange<float> (1.f, 10.f, 1.f), 2.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<APF> (id ("ramptarget"), "Trainer Target", juce::NormalisableRange<float> (50.f, 150.f, 1.f), 100.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("%")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("click"), "Click", false));
    l.add (std::make_unique<APF> (id ("clickvol"), "Click Volume", juce::NormalisableRange<float> (-36.f, 0.f, 0.1f), -12.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<APF> (id ("volume"), "Player Volume", juce::NormalisableRange<float> (-36.f, 12.f, 0.1f), 0.f,
                                  juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("muteinput"), "Mute Input While Playing", true));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("follow"), "Record With Live Transport", true));
    return l;
}

TranscribeProcessor::TranscribeProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      juce::Thread ("Transcribe Lab analysis"),
      apvts (*this, nullptr, "STATE", createLayout())
{
    formats.registerBasicFormats();
    pSpeed = apvts.getRawParameterValue ("speed"); pPitch = apvts.getRawParameterValue ("pitch");
    pFine = apvts.getRawParameterValue ("fine"); pA440 = apvts.getRawParameterValue ("a440");
    pFocus = apvts.getRawParameterValue ("focus"); pLoop = apvts.getRawParameterValue ("loop");
    pSnap = apvts.getRawParameterValue ("snap"); pRamp = apvts.getRawParameterValue ("ramp");
    pRampStep = apvts.getRawParameterValue ("rampstep"); pRampTarget = apvts.getRawParameterValue ("ramptarget");
    pClick = apvts.getRawParameterValue ("click"); pClickVol = apvts.getRawParameterValue ("clickvol");
    pVolume = apvts.getRawParameterValue ("volume"); pMute = apvts.getRawParameterValue ("muteinput");
    pFollow = apvts.getRawParameterValue ("follow");
    statusText = "Press Record and play the track, or drop an audio file here.";
    startThread (juce::Thread::Priority::low);
}

TranscribeProcessor::~TranscribeProcessor()
{
    cancelPendingUpdate();
    cancelJob = true;
    signalThreadShouldExit();
    notify();
    stopThread (10000);
}

bool TranscribeProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet(), i = l.getMainInputChannelSet();
    if (o != juce::AudioChannelSet::stereo() && o != juce::AudioChannelSet::mono()) return false;
    return i == o;
}

void TranscribeProcessor::prepareToPlay (double rate, int block)
{
    sr = rate > 0 ? rate : 44100;
    player.prepare (sr, std::max (block, 32));
    work.setSize (2, std::max (block, 32) * 2, false, true, false);
    focusMode = -1;
    clickLeft = 0;
}

void TranscribeProcessor::updateFocus (int mode)
{
    if (mode == focusMode) return;
    focusMode = mode;
    for (auto& ch : focusFilters)
    {
        using B = tl::Biquad;
        switch (mode)
        {
            case 1: ch[0].set (B::LowPass, sr, 260, 0.54); ch[1].set (B::LowPass, sr, 260, 1.31); break;
            case 2: ch[0].set (B::HighPass, sr, 140, 0.71); ch[1].set (B::LowPass, sr, 700, 0.71); break;
            case 3: ch[0].set (B::HighPass, sr, 220, 0.71); ch[1].set (B::LowPass, sr, 4500, 0.71); break;
            case 4: ch[0].set (B::HighPass, sr, 1800, 0.54); ch[1].set (B::HighPass, sr, 1800, 1.31); break;
            default: ch[0] = B(); ch[1] = B(); break;
        }
        ch[0].reset(); ch[1].reset();
    }
}

void TranscribeProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    midi.clear();
    const int n = buf.getNumSamples(), nch = buf.getNumChannels();
    if (n <= 0 || nch <= 0) return;
    if (work.getNumSamples() < n) work.setSize (2, n, false, false, true);
    float* L = buf.getWritePointer (0);
    float* R = nch > 1 ? buf.getWritePointer (1) : L;

    float pin = 0;
    for (int i = 0; i < n; ++i) pin = std::max ({ pin, std::abs (L[i]), std::abs (R[i]) });
    inLevel.store (std::isfinite (pin) ? pin : 0.f);

    bool hostPlaying = false;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) hostPlaying = pos->getIsPlaying();

    const juce::SpinLock::ScopedTryLockType lock (clipLock);
    Clip* c = lock.isLocked() ? clip.get() : nullptr;

    // ---- capture ----
    if (recording.load() && c != nullptr && ! stopRequest.load())
    {
        const bool follow = pFollow->load() > 0.5f;
        if (follow && ! hostPlaying)
        {
            if (wroteWhileHostPlaying.load() && wasHostPlaying) { stopRequest = true; triggerAsyncUpdate(); }
        }
        else
        {
            const int len = c->length.load(), cap = c->audio.getNumSamples();
            const int m = std::min (n, cap - len);
            if (m > 0)
            {
                c->audio.copyFrom (0, len, L, m);
                c->audio.copyFrom (1, len, R, m);
                c->length.store (len + m);
                if (hostPlaying) wroteWhileHostPlaying = true;
            }
            if (m < n) { stopRequest = true; triggerAsyncUpdate(); }
        }
    }
    wasHostPlaying = hostPlaying;

    const bool canPlay = c != nullptr && ! recording.load() && c->length.load() > 0;
    if (canPlay && (playerClip != c || playerClipVersion != clipCount.load()))
    {
        playerClip = c; playerClipVersion = clipCount.load();
        player.setSource (c->audio.getReadPointer (0), c->audio.getReadPointer (1), c->length.load(), c->rate);
    }
    if (! canPlay && playerClip != nullptr && ! lock.isLocked()) { /* keep last state while the clip is being swapped */ }
    else if (! canPlay) { player.clearSource(); playerClip = nullptr; }

    // ---- parameters to the player ----
    const double clipRate = canPlay ? c->rate : sr;
    const bool loopOn = pLoop->load() > 0.5f && loopEnd.load() > loopStart.load() + 0.05;
    player.setLoop (loopOn, loopStart.load() * clipRate, loopEnd.load() * clipRate);
    const float base = pSpeed->load() / 100.f;
    const bool ramp = pRamp->load() > 0.5f && loopOn;
    const float sig = base * 7.f + pRampStep->load() * 13.f + pRampTarget->load() * 17.f + (ramp ? 1.f : 0.f)
                      + (float) (loopStart.load() * 3.1 + loopEnd.load() * 5.3);
    if (sig != lastRampSig) { lastRampSig = sig; rampBase = player.loops(); }
    float speed = base;
    const int loopsNow = player.loops() - rampBase;
    loopCount.store (loopsNow);
    if (ramp)
    {
        const float target = pRampTarget->load() / 100.f;
        if (target > base) speed = std::min (target, base + pRampStep->load() / 100.f * (float) loopsNow);
    }
    effSpeed.store (speed);
    player.setSpeed (speed);
    player.setPitch (std::pow (2.0, pitchSemitones() / 12.0));

    if (canPlay)
    {
        const int req = startRequest.load();
        if (req != startSeen) { startSeen = req; player.start (playhead.load() * clipRate); rampBase = player.loops(); }
        const double st = seekTarget.exchange (-1.0);
        if (st >= 0) { if (playing.load()) player.seek (st * clipRate); else playhead.store (st); }
    }

    float* wl = work.getWritePointer (0);
    float* wr = work.getWritePointer (1);
    const bool play = canPlay && playing.load();
    if (play)
    {
        const double ph0 = player.playhead() / clipRate;
        player.render (wl, wr, n);
        const double ph1 = player.playhead() / clipRate;
        if (player.finished()) { playing = false; playhead.store (0.0); }
        else playhead.store (ph1);

        // Focus: mid/side or channel selection, then filters.
        const int fm = juce::jlimit (0, 8, juce::roundToInt (pFocus->load()));
        updateFocus (fm);
        for (int i = 0; i < n; ++i)
        {
            float l = wl[i], r = wr[i];
            switch (fm)
            {
                case 5: l = r = 0.5f * (l + r); break;
                case 6: l = 0.5f * (l - r); r = -l; break;
                case 7: r = l; break;
                case 8: l = r; break;
                default: break;
            }
            if (fm >= 1 && fm <= 4)
            {
                l = focusFilters[0][1].process (focusFilters[0][0].process (l));
                r = focusFilters[1][1].process (focusFilters[1][0].process (r));
                if (fm == 1) { l *= 1.6f; r *= 1.6f; }
            }
            wl[i] = l; wr[i] = r;
        }

        // Click on the detected beats.
        {
            const float g = juce::Decibels::decibelsToGain (pClickVol->load());
            const int len = (int) (0.03 * sr);
            auto renderClick = [&] (int from)
            {
                for (int i = from; i < n && clickLeft > 0; ++i, --clickLeft)
                {
                    const int k = len - clickLeft;
                    const float v = g * (float) std::sin (clickPhase) * std::exp (-(float) k / (float) (0.006 * sr));
                    clickPhase += 2 * tl::kPi * clickFreq / sr;
                    wl[i] += v; wr[i] += v;
                }
            };
            renderClick (0);
            if (pClick->load() > 0.5f && ph1 > ph0 && ph1 - ph0 < 0.5)
            {
                const juce::SpinLock::ScopedTryLockType al (analysisLock);
                const tl::Analysis* an = al.isLocked() ? analysis.get() : nullptr;
                if (an != nullptr)
                {
                    auto it = std::upper_bound (an->beats.begin(), an->beats.end(), ph0);
                    if (it != an->beats.end() && *it <= ph1)
                    {
                        const int at = juce::jlimit (0, n - 1, (int) ((*it - ph0) / (ph1 - ph0) * n));
                        clickFreq = an->isDownbeat ((int) (it - an->beats.begin())) ? 1600.0 : 1100.0;
                        clickPhase = 0; clickLeft = len;
                        renderClick (at);
                    }
                }
            }
        }

        const float vol = juce::Decibels::decibelsToGain (pVolume->load());
        const bool mute = pMute->load() > 0.5f;
        for (int i = 0; i < n; ++i)
        {
            const float il = mute ? 0.f : L[i], ir = mute ? 0.f : R[i];
            L[i] = il + wl[i] * vol;
            if (R != L) R[i] = ir + wr[i] * vol;
            else L[i] = il + 0.5f * (wl[i] + wr[i]) * vol;
        }
    }

    // Recent output for the note readout and the key spectrum.
    {
        int p = recentPos.load();
        for (int i = 0; i < n; ++i) { recent[(size_t) p] = 0.5f * (L[i] + R[i]); p = (p + 1) & (RecentSize - 1); }
        recentPos.store (p);
    }

    float peak = 0.f; bool bad = false;
    for (int ch = 0; ch < std::min (2, nch) && ! bad; ++ch)
    {
        const float* d = buf.getReadPointer (ch);
        for (int i = 0; i < n; ++i) { if (! std::isfinite (d[i])) { bad = true; break; } peak = std::max (peak, std::abs (d[i])); }
    }
    if (bad) { buf.clear(); peak = 0; if (playerClip) player.start (playhead.load() * clipRate); for (auto& f : focusFilters) for (auto& b : f) b.reset(); }
    for (int ch = 2; ch < nch; ++ch) buf.clear (ch, 0, n);
    outLevel.store (peak);
}

// ---- transport ----
void TranscribeProcessor::play()
{
    auto c = getClip();
    if (! c || c->length.load() == 0 || recording.load()) return;
    double t = playhead.load();
    if (loopEnabled() && (t < loopA() || t >= loopB())) t = loopA();
    if (t >= c->seconds() - 0.05) t = 0;
    playhead.store (t);
    ++startRequest;
    playing = true;
}
void TranscribeProcessor::pause() { playing = false; }
void TranscribeProcessor::seekSeconds (double t)
{
    auto c = getClip();
    if (! c) return;
    t = juce::jlimit (0.0, std::max (0.0, c->seconds() - 0.01), t);
    if (playing.load()) seekTarget.store (t); else playhead.store (t);
}
void TranscribeProcessor::stopToStart()
{
    playing = false;
    playhead.store (loopEnabled() ? loopA() : 0.0);
}

bool TranscribeProcessor::loopEnabled() const { return pLoop->load() > 0.5f && loopB() > loopA() + 0.05; }
void TranscribeProcessor::setLoopEnabled (bool on)
{
    if (auto* p = apvts.getParameter ("loop")) p->setValueNotifyingHost (on ? 1.f : 0.f);
}

double TranscribeProcessor::snapTime (double t, bool roundUp) const
{
    const int mode = juce::roundToInt (pSnap->load());
    auto an = getAnalysis();
    if (mode == 0 || ! an || an->beats.size() < 4) return t;
    std::vector<double> grid;
    if (mode == 1) grid = an->beats;
    else for (int i = 0; i < (int) an->beats.size(); ++i) if (an->isDownbeat (i)) grid.push_back (an->beats[(size_t) i]);
    if (grid.empty()) return t;
    auto it = std::lower_bound (grid.begin(), grid.end(), t);
    double best = it == grid.end() ? grid.back() : *it;
    if (it != grid.begin() && (it == grid.end() || (! roundUp && std::abs (*(it - 1) - t) < std::abs (best - t)))) best = *(it - 1);
    return best;
}

void TranscribeProcessor::setLoopRange (double a, double b)
{
    if (b < a) std::swap (a, b);
    a = snapTime (a); b = snapTime (b);
    if (b - a < 0.05)
    {
        // Snapping collapsed it: take one grid step.
        auto an = getAnalysis();
        const double step = an && an->bpm > 0 ? 60.0 / an->bpm * (juce::roundToInt (pSnap->load()) == 2 ? an->beatsPerBar : 1) : 1.0;
        b = a + step;
    }
    if (auto c = getClip()) { a = juce::jlimit (0.0, c->seconds(), a); b = juce::jlimit (0.0, c->seconds(), b); }
    loopStart.store (a); loopEnd.store (b);
    setLoopEnabled (b > a + 0.05);
}
void TranscribeProcessor::setLoopPoint (bool isA, double t)
{
    t = snapTime (t);
    double a = loopA(), b = loopB();
    if (isA) { a = t; if (b <= a + 0.05) b = a + 2.0; } else { b = t; if (b <= a + 0.05) a = std::max (0.0, b - 2.0); }
    if (auto c = getClip()) b = std::min (b, c->seconds());
    loopStart.store (a); loopEnd.store (b);
    setLoopEnabled (true);
}
void TranscribeProcessor::loopBars (int bars)
{
    auto an = getAnalysis();
    const double t = playheadSeconds();
    if (an && an->bpm > 0 && an->beats.size() >= 4)
    {
        const double start = an->barStartAtOrBefore (t);
        int bi = an->beatIndexAt (start + 1e-6);
        const int endIdx = bi + bars * an->beatsPerBar;
        const double end = endIdx < (int) an->beats.size() ? an->beats[(size_t) endIdx]
                                                           : start + bars * an->beatsPerBar * 60.0 / an->bpm;
        loopStart.store (start); loopEnd.store (end);
    }
    else { loopStart.store (t); loopEnd.store (t + 2.0 * bars); }
    if (auto c = getClip()) loopEnd.store (std::min (loopEnd.load(), c->seconds()));
    setLoopEnabled (true);
}
void TranscribeProcessor::scaleLoop (double f)
{
    if (loopB() <= loopA()) return;
    const double a = loopA(), len = (loopB() - a) * f;
    double b = a + len;
    if (auto c = getClip()) b = std::min (b, c->seconds());
    if (b - a > 0.05) loopEnd.store (b);
}
void TranscribeProcessor::clearLoop() { setLoopEnabled (false); loopStart.store (0); loopEnd.store (0); }

float TranscribeProcessor::pitchSemitones() const
{
    float s = pPitch->load() + pFine->load() / 100.f;
    if (pA440->load() > 0.5f) s -= tuningCents.load() / 100.f;
    return s;
}

void TranscribeProcessor::setBpmScale (double s)
{
    tempoScale.store (juce::jlimit (0.5, 2.0, s));
    const juce::SpinLock::ScopedLockType al (analysisLock);
    auto old = analysis;
    analysis = scaledAnalysis (baseAnalysis, tempoScale.load());
    ++analysisCount;
}
double TranscribeProcessor::displayBpm() const { auto a = getAnalysis(); return a ? a->bpm : 0; }

// ---- clips ----
std::shared_ptr<Clip> TranscribeProcessor::getClip() const { const juce::SpinLock::ScopedLockType l (clipLock); return clip; }
std::shared_ptr<const tl::Analysis> TranscribeProcessor::getAnalysis() const { const juce::SpinLock::ScopedLockType l (analysisLock); return analysis; }

void TranscribeProcessor::setClip (std::shared_ptr<Clip> nc, bool analyseIt)
{
    playing = false;
    std::shared_ptr<Clip> old;
    {
        const juce::SpinLock::ScopedLockType l (clipLock);
        old = clip; clip = nc;
        ++clipCount;
    }
    {
        std::shared_ptr<const tl::Analysis> oldA;
        const juce::SpinLock::ScopedLockType al (analysisLock);
        oldA = analysis; analysis.reset(); baseAnalysis.reset();
    }
    tuningCents = 0;
    ++analysisCount;
    playhead.store (0);
    if (analyseIt && nc)
    {
        const juce::ScopedLock jl (jobLock);
        cancelJob = true;
        pendingAnalyse = nc;
        busy = true; progress = 0;
        notify();
    }
}

bool TranscribeProcessor::loadFile (const juce::File& f, juce::String& error)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (f));
    if (! reader) { error = "Can't read " + f.getFileName() + " (try WAV, AIFF, FLAC, OGG or MP3)."; return false; }
    const auto total = (juce::int64) std::min ((double) reader->lengthInSamples, MaxFileSeconds * reader->sampleRate);
    if (total <= 0) { error = f.getFileName() + " is empty."; return false; }
    auto nc = std::make_shared<Clip>();
    nc->audio.setSize (2, (int) total);
    reader->read (&nc->audio, 0, (int) total, 0, true, true);
    if (reader->numChannels == 1) nc->audio.copyFrom (1, 0, nc->audio, 0, 0, (int) total);
    nc->length.store ((int) total);
    nc->rate = reader->sampleRate;
    nc->name = f.getFileNameWithoutExtension();
    nc->file = f;
    nc->computePeaks();
    setClip (nc, true);
    clearLoop();
    statusText = "Loaded " + f.getFileName() + (reader->lengthInSamples > total ? " (first 20 minutes)" : "");
    return true;
}

void TranscribeProcessor::loadAudio (const juce::AudioBuffer<float>& b, double rate, const juce::String& name)
{
    auto nc = std::make_shared<Clip>();
    nc->audio.setSize (2, b.getNumSamples());
    nc->audio.copyFrom (0, 0, b, 0, 0, b.getNumSamples());
    nc->audio.copyFrom (1, 0, b, b.getNumChannels() > 1 ? 1 : 0, 0, b.getNumSamples());
    nc->length.store (b.getNumSamples());
    nc->rate = rate; nc->name = name;
    nc->computePeaks();
    setClip (nc, true);
    clearLoop();
}

void TranscribeProcessor::startRecording()
{
    if (recording.load()) return;
    auto nc = std::make_shared<Clip>();
    nc->audio.setSize (2, (int) (MaxRecordSeconds * sr), false, true, false);
    nc->rate = sr;
    nc->name = "Capture " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M%S");
    stopRequest = false; wroteWhileHostPlaying = false;
    setClip (nc, false);
    clearLoop();
    recording = true;
    statusText = pFollow->load() > 0.5f ? "Armed: recording while Live plays. Press Stop when done."
                                        : "Recording the track input. Press Stop when done.";
}

void TranscribeProcessor::handleAsyncUpdate() { if (recording.load() && stopRequest.load()) stopRecording(); }

void TranscribeProcessor::stopRecording()
{
    if (! recording.load()) return;
    recording = false;
    stopRequest = false;
    auto c = getClip();
    if (! c) return;
    const int len = c->length.load();
    // Trim silence at both ends (keeps 100 ms of air).
    const float thr = juce::Decibels::decibelsToGain (-54.f);
    const float* l = c->audio.getReadPointer (0); const float* r = c->audio.getReadPointer (1);
    int a = 0, b = len;
    while (a < len && std::abs (l[a]) < thr && std::abs (r[a]) < thr) ++a;
    while (b > a && std::abs (l[b - 1]) < thr && std::abs (r[b - 1]) < thr) --b;
    if (b - a < (int) (0.5 * c->rate)) { setClip (nullptr, false); statusText = "Nothing was recorded. Is audio reaching this track?"; return; }
    a = std::max (0, a - (int) (0.1 * c->rate)); b = std::min (len, b + (int) (0.1 * c->rate));
    auto nc = std::make_shared<Clip>();
    nc->audio.setSize (2, b - a);
    nc->audio.copyFrom (0, 0, c->audio, 0, a, b - a);
    nc->audio.copyFrom (1, 0, c->audio, 1, a, b - a);
    nc->length.store (b - a);
    nc->rate = c->rate; nc->name = c->name;
    nc->computePeaks();
    saveCapture = true;
    setClip (nc, true);
    statusText = "Captured " + juce::String (nc->seconds(), 1) + " s. Analysing...";
}

juce::File TranscribeProcessor::captureFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Transcribe Lab").getChildFile ("Captures");
}

void TranscribeProcessor::run()
{
    while (! threadShouldExit())
    {
        wait (-1);
        if (threadShouldExit()) break;
        std::shared_ptr<Clip> job;
        bool save = false;
        {
            const juce::ScopedLock jl (jobLock);
            job = std::move (pendingAnalyse); pendingAnalyse.reset();
            cancelJob = false;
            save = saveCapture.exchange (false);
        }
        if (! job) continue;
        busy = true;
        const int len = job->length.load();
        std::vector<float> mono ((size_t) len);
        const float* l = job->audio.getReadPointer (0); const float* r = job->audio.getReadPointer (1);
        for (int i = 0; i < len; ++i) mono[(size_t) i] = 0.5f * (l[i] + r[i]);
        auto res = std::make_shared<tl::Analysis> (tl::analyse (mono.data(), len, job->rate, &cancelJob, &progress));
        if (cancelJob.load() || threadShouldExit()) { busy = false; continue; }
        if (getClip() == job)
        {
            std::shared_ptr<const tl::Analysis> old, oldBase;
            {
                const juce::SpinLock::ScopedLockType al (analysisLock);
                oldBase = baseAnalysis; old = analysis;
                baseAnalysis = res;
                analysis = scaledAnalysis (baseAnalysis, tempoScale.load());
            }
            tuningCents = res->tuningCents;
            ++analysisCount;
        }
        if (save)
        {
            auto dir = captureFolder();
            dir.createDirectory();
            auto f = dir.getChildFile (juce::File::createLegalFileName (job->name) + ".wav");
            juce::WavAudioFormat wav;
            if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream().release()))
            {
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), job->rate, 2, 24, {}, 0));
                if (w)
                {
                    os.release();
                    w->writeFromAudioSampleBuffer (job->audio, 0, len);
                    job->file = f;
                }
            }
        }
        busy = false;
    }
}

void TranscribeProcessor::readRecent (float* dest, int n) const
{
    n = std::min (n, RecentSize);
    const int p = recentPos.load();
    for (int i = 0; i < n; ++i) dest[i] = recent[(size_t) ((p - n + i + RecentSize) & (RecentSize - 1))];
}

// ---- presets and state ----
int TranscribeProcessor::getNumPrograms() { return (int) tl::factoryPresets().size(); }
const juce::String TranscribeProcessor::getProgramName (int i)
{
    const auto& p = tl::factoryPresets();
    return juce::isPositiveAndBelow (i, (int) p.size()) ? juce::String (p[(size_t) i].name) : juce::String();
}
void TranscribeProcessor::setCurrentProgram (int i) { applyFactory (i); }

void TranscribeProcessor::applyFactory (int i)
{
    const auto& ps = tl::factoryPresets();
    if (! juce::isPositiveAndBelow (i, (int) ps.size())) return;
    currentPreset = i;
    const auto& p = ps[(size_t) i];
    auto set = [&] (const char* id, float v) { if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v)); };
    set ("speed", p.speed); set ("pitch", (float) p.pitch); set ("fine", p.fine); set ("focus", (float) p.focus);
    set ("snap", (float) p.snap); set ("ramp", p.ramp ? 1.f : 0.f); set ("rampstep", p.rampStep); set ("ramptarget", p.rampTarget);
    set ("click", p.click ? 1.f : 0.f); set ("a440", p.a440 ? 1.f : 0.f);
    // A looping preset loops a couple of bars at the playhead if no loop is set yet.
    if (p.loop)
    {
        if (loopB() <= loopA() + 0.05 && getClip() != nullptr) loopBars (2);
        set ("loop", loopB() > loopA() + 0.05 ? 1.f : 0.f);
    }
    else set ("loop", 0.f);
}

void TranscribeProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    state.setProperty ("loopA", loopA(), nullptr);
    state.setProperty ("loopB", loopB(), nullptr);
    state.setProperty ("bpmScale", bpmScale(), nullptr);
    state.setProperty ("playhead", playheadSeconds(), nullptr);
    auto c = getClip();
    state.setProperty ("file", c && c->file.existsAsFile() ? c->file.getFullPathName() : juce::String(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void TranscribeProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("preset", 0));
    const double a = state.getProperty ("loopA", 0.0), b = state.getProperty ("loopB", 0.0);
    tempoScale.store (juce::jlimit (0.5, 2.0, (double) state.getProperty ("bpmScale", 1.0)));
    const double ph = state.getProperty ("playhead", 0.0);
    const juce::String path = state.getProperty ("file").toString();
    if (path.isNotEmpty() && juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile() && ! recording.load())
    {
        auto c = getClip();
        juce::String err;
        if (! (c && c->file == juce::File (path))) loadFile (juce::File (path), err);
        statusText = err.isNotEmpty() ? err : "Reopened " + juce::File (path).getFileName();
    }
    apvts.replaceState (state);
    loopStart.store (a); loopEnd.store (b);
    if (auto c = getClip()) playhead.store (juce::jlimit (0.0, c->seconds(), ph));
}

juce::AudioProcessorEditor* TranscribeProcessor::createEditor() { return new TranscribeEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TranscribeProcessor(); }
