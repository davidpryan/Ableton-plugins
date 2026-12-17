#include "PluginProcessor.h"
#include "PluginEditor.h"

using APF = juce::AudioParameterFloat;

juce::AudioProcessorValueTreeState::ParameterLayout PadProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const char* s) { return juce::ParameterID (s, 1); };
    l.add (std::make_unique<juce::AudioParameterBool> (id ("capture"), "Capture Melody", false));
    l.add (std::make_unique<juce::AudioParameterInt> (id ("bpb"), "Beats Per Bar", 2, 12, 4));
    l.add (std::make_unique<APF> (id ("gap"), "Phrase Gap", juce::NormalisableRange<float> (0.25f, 8.f, 0.25f), 1.5f,
                                  juce::AudioParameterFloatAttributes().withLabel ("beats")));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("grid"), "Quantise", juce::StringArray { "Off", "1/16", "1/8", "1/4" }, 1));
    l.add (std::make_unique<juce::AudioParameterChoice> (id ("rhyme"), "Rhymes", juce::StringArray { "Perfect", "Perfect and near", "Everything" }, 1));
    l.add (std::make_unique<juce::AudioParameterBool> (id ("rank"), "Rank Rhymes By Fit", true));
    return l;
}

PadProcessor::PadProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pBpb = apvts.getRawParameterValue ("bpb"); pGap = apvts.getRawParameterValue ("gap"); pGrid = apvts.getRawParameterValue ("grid");
    pRhyme = apvts.getRawParameterValue ("rhyme"); pRank = apvts.getRawParameterValue ("rank"); pCapture = apvts.getRawParameterValue ("capture");
    openIdx.fill (-1);
}

bool PadProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::stereo() || o == juce::AudioChannelSet::mono();
}

void PadProcessor::prepareToPlay (double rate, int) { sr = rate; }

// Capture runs on the audio thread so it works with the editor closed: note-ons and offs are written into a fixed array of
// atomics, and the message thread copies them out (syncCapture). The plug-in is silent; it only listens.
void PadProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    buf.clear();
    const int n = buf.getNumSamples();

    double ppq = -1, bpm = 120;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 400.0, *b);
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    const bool hostBeats = ppq >= 0 && playing;
    const double beatsPerSample = bpm / (60.0 * sr);

    const bool armed = pCapture->load() > 0.5f;
    if (armed && ! wasArmed)
    {
        recCount.store (0); openIdx.fill (-1); haveBase = false; lastPpq = -1; freeBeat = 0;
        session.fetch_add (1);
        capturingNow.store (true);
    }
    if (! armed && wasArmed) capturingNow.store (false);
    wasArmed = armed;

    if (capturingNow.load())
    {
        // the host looped back: one pass of the clip is captured, so stop (the editor then switches the Capture button off)
        if (hostBeats && lastPpq >= 0 && ppq < lastPpq - 0.25 && recCount.load() > 0) capturingNow.store(false);
        else
            for (const auto meta : midi)
            {
                const auto m = meta.getMessage();
                const double beat = hostBeats ? ppq + meta.samplePosition * beatsPerSample : freeBeat + meta.samplePosition * beatsPerSample;
                const int count = recCount.load();
                if (m.isNoteOn())
                {
                    if (count >= MaxRec) continue;
                    if (! haveBase) { haveBase = true; baseBeat = std::floor (beat / juce::jmax (1, juce::roundToInt (pBpb->load()))) * juce::jmax (1, juce::roundToInt (pBpb->load())); }
                    auto& r = rec[(size_t) count];
                    r.pitch.store (m.getNoteNumber()); r.start.store (beat - baseBeat); r.len.store (-1);
                    openIdx[(size_t) m.getNoteNumber()] = count;
                    recCount.store (count + 1, std::memory_order_release);
                }
                else if (m.isNoteOff())
                {
                    const int idx = openIdx[(size_t) m.getNoteNumber()];
                    if (idx >= 0 && idx < MaxRec) { rec[(size_t) idx].len.store (juce::jmax (0.05, beat - baseBeat - rec[(size_t) idx].start.load())); openIdx[(size_t) m.getNoteNumber()] = -1; }
                }
            }
    }
    if (hostBeats) lastPpq = ppq + n * beatsPerSample; else freeBeat += n * beatsPerSample;
}

// ---- settings ----
int PadProcessor::beatsPerBar() const { return juce::jlimit (2, 12, juce::roundToInt (pBpb->load())); }
double PadProcessor::phraseGap() const { return (double) pGap->load(); }
double PadProcessor::grid() const { static const double g[] = { 0.0, 0.25, 0.5, 1.0 }; return g[juce::jlimit (0, 3, juce::roundToInt (pGrid->load()))]; }
int PadProcessor::rhymeMode() const { return juce::jlimit (0, 2, juce::roundToInt (pRhyme->load())); }
bool PadProcessor::rankByFit() const { return pRank->load() > 0.5f; }
bool PadProcessor::captureArmed() const { return pCapture->load() > 0.5f; }

// ---- melody and lyrics (message thread) ----
void PadProcessor::syncCapture()
{
    const int s = session.load();
    if (s != lastSession) { lastSession = s; lastSyncCount = -1; setMelody ({}); }
    const int n = juce::jmin (MaxRec, recCount.load (std::memory_order_acquire));
    const bool running = capturingNow.load();
    if (n != lastSyncCount && n > 0)
    {
        std::vector<lp::Note> v;
        for (int i = 0; i < n; ++i)
        {
            const double len = rec[(size_t) i].len.load();
            v.push_back ({ rec[(size_t) i].pitch.load(), rec[(size_t) i].start.load(), len > 0 ? len : 0.25, 100 });
        }
        lastSyncCount = n;
        setMelody (lp::cleanMelody (std::move (v), grid()));
    }
    if (lastRunning && ! running && captureArmed())            // the loop wrapped: flip the button off
        if (auto* p = apvts.getParameter ("capture")) p->setValueNotifyingHost (0.f);
    lastRunning = running;
}

void PadProcessor::clearMelody() { setMelody ({}); }

void PadProcessor::setLyrics (const juce::String& t) { const juce::ScopedLock sl (dataLock); lyricsText = t; dirty = true; }
juce::String PadProcessor::lyrics() const { const juce::ScopedLock sl (dataLock); return lyricsText; }
void PadProcessor::setMelody (std::vector<lp::Note> m) { const juce::ScopedLock sl (dataLock); melodyNotes = std::move (m); dirty = true; }
std::vector<lp::Note> PadProcessor::melody() const { const juce::ScopedLock sl (dataLock); return melodyNotes; }

const PadProcessor::Analysis& PadProcessor::analysis()
{
    if (! dirty) return cache;
    juce::String text; std::vector<lp::Note> notes;
    { const juce::ScopedLock sl (dataLock); text = lyricsText; notes = melodyNotes; dirty = false; }
    cache.notes = std::move (notes);
    cache.lines = lp::parseLyrics (text.toStdString());
    cache.phrases = lp::splitPhrases (cache.notes, phraseGap());
    cache.reports = lp::fitAll (cache.lines, cache.notes, phraseGap(), beatsPerBar());
    cache.score = lp::overallScore (cache.reports);
    selectedLine = juce::jlimit (0, juce::jmax (0, (int) cache.lines.size() - 1), selectedLine);
    refreshRhymes();
    return cache;
}

void PadProcessor::refreshRhymes()
{
    rhymes.clear(); rhymeTarget = {};
    std::string word = rhymeQuery.trim().toStdString();
    const bool typed = ! word.empty();
    if (! typed && selectedLine >= 0 && selectedLine < (int) cache.lines.size() && ! cache.lines[(size_t) selectedLine].words.empty())
        word = cache.lines[(size_t) selectedLine].words.back().text;
    if (word.empty()) return;
    rhymeTarget = juce::String (lp::lowerStr (lp::trimPunct (word)));
    rhymes = lp::findRhymes (word, rhymeMode(), 150);
    if (rankByFit() && selectedLine >= 0 && selectedLine < (int) cache.lines.size())
    {
        const auto& rep = cache.reports[(size_t) selectedLine];
        if (rep.phrase >= 0 && rep.phrase < (int) cache.phrases.size())
            lp::rankByFit (rhymes, cache.lines[(size_t) selectedLine], cache.notes, &cache.phrases[(size_t) rep.phrase], beatsPerBar());
    }
}

void PadProcessor::useRhyme (const juce::String& word)
{
    if (selectedLine < 0 || selectedLine >= (int) cache.lines.size()) return;
    const int src = cache.lines[(size_t) selectedLine].sourceLine;
    auto rows = juce::StringArray::fromLines (lyrics());
    if (src < 0 || src >= rows.size()) return;
    rows.set (src, juce::String (lp::replaceLastWord (rows[src].toStdString(), word.toStdString())));
    setLyrics (rows.joinIntoString ("\n"));
    changeCounter.fetch_add (1);
}

// ---- presets and state ----
int PadProcessor::getNumPrograms() { return (int) lp::factoryPresets().size(); }
const juce::String PadProcessor::getProgramName (int i) { return lp::factoryPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void PadProcessor::setCurrentProgram (int i) { applyFactory (i); }

void PadProcessor::applyFactory (int i)
{
    auto& all = lp::factoryPresets();
    if (i < 0 || i >= (int) all.size()) return;
    auto& p = all[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* r = apvts.getParameter (id)) r->setValueNotifyingHost (r->convertTo0to1 (v)); };
    set ("capture", 0.f); set ("bpb", (float) p.bpb); set ("gap", p.gap); set ("rhyme", (float) p.rhyme);
    currentPreset = i;
    setLyrics (juce::String::fromUTF8 (p.lyrics));
    setMelody (lp::parseTune (p.tune));
    selectedLine = 0; rhymeQuery = {};
    changeCounter.fetch_add (1);
}

void PadProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    syncCapture();
    auto s = apvts.copyState();
    s.setProperty ("preset", currentPreset, nullptr);
    s.setProperty ("lyrics", lyrics(), nullptr);
    s.setProperty ("melody", juce::String (lp::serializeMelody (melody())), nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, dest);
}

void PadProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto s = juce::ValueTree::fromXml (*xml);
            currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) s.getProperty ("preset", 0));
            setLyrics (s.getProperty ("lyrics").toString());
            setMelody (lp::parseMelody (s.getProperty ("melody").toString().toStdString()));
            apvts.replaceState (s);
            selectedLine = 0; rhymeQuery = {};
            changeCounter.fetch_add (1);
        }
}

juce::AudioProcessorEditor* PadProcessor::createEditor() { return new PadEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PadProcessor(); }
