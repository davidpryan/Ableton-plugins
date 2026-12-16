#include "ReferenceTrack.h"

namespace sc
{
ReferenceLibrary::ReferenceLibrary() : juce::Thread ("Style Coach references")
{
    formats.registerBasicFormats();
    for (int i = 0; i < kSlots; ++i) { regStart[(size_t) i] = 0.0; regEnd[(size_t) i] = 0.0; matchLufs[(size_t) i] = (float) kSilenceDb; }
    startThread (juce::Thread::Priority::low);
}

ReferenceLibrary::~ReferenceLibrary()
{
    signalThreadShouldExit();
    notify();
    stopThread (10000);
}

juce::String ReferenceLibrary::wildcard() { return "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a;*.aac;*.caf"; }

void ReferenceLibrary::push (Job j)
{
    { std::lock_guard<std::mutex> g (mtx); jobs.push_back (std::move (j)); }
    notify();
}

void ReferenceLibrary::setSampleRate (double sr)
{
    if (sr <= 0 || std::abs (sr - sampleRate.load()) < 0.5) return;
    sampleRate = sr;
    for (int s = 0; s < kSlots; ++s)
    {
        juce::File f;
        { std::lock_guard<std::mutex> g (mtx); if (slots[(size_t) s] != nullptr) f = slots[(size_t) s]->file; }
        if (f.existsAsFile()) load (s, f);
    }
}

void ReferenceLibrary::load (int slot, const juce::File& file)
{
    if (slot < 0 || slot >= kSlots) return;
    int gen;
    {
        std::lock_guard<std::mutex> g (mtx);
        gen = ++generation[(size_t) slot];
        busy[(size_t) slot] = 1;
        status[(size_t) slot] = "Loading " + file.getFileName() + "...";
    }
    ++version;
    push ({ Job::Load, slot, file, 0, 0, gen });
}

void ReferenceLibrary::clear (int slot)
{
    if (slot < 0 || slot >= kSlots) return;
    { std::lock_guard<std::mutex> g (mtx); ++generation[(size_t) slot]; busy[(size_t) slot] = 0; status[(size_t) slot] = {}; regionValid[(size_t) slot] = false; pendingRegion[(size_t) slot] = {}; }
    publish (slot, nullptr);
}

ReferenceTrack::Ptr ReferenceLibrary::get (int slot) const
{
    std::lock_guard<std::mutex> g (mtx);
    return slots[(size_t) juce::jlimit (0, kSlots - 1, slot)];
}

juce::String ReferenceLibrary::getStatus (int slot) const
{
    std::lock_guard<std::mutex> g (mtx);
    return status[(size_t) juce::jlimit (0, kSlots - 1, slot)];
}

bool ReferenceLibrary::isBusy (int slot) const
{
    std::lock_guard<std::mutex> g (mtx);
    return busy[(size_t) juce::jlimit (0, kSlots - 1, slot)] != 0;
}

void ReferenceLibrary::setRegion (int slot, double startSec, double endSec)
{
    if (slot < 0 || slot >= kSlots) return;
    auto t = get (slot);
    if (t == nullptr) return;
    const double len = t->lengthSeconds();
    if (endSec <= startSec + 0.5) { startSec = 0; endSec = len; }
    startSec = juce::jlimit (0.0, len, startSec);
    endSec = juce::jlimit (startSec, len, endSec);
    regStart[(size_t) slot] = startSec; regEnd[(size_t) slot] = endSec;
    int gen;
    { std::lock_guard<std::mutex> g (mtx); gen = generation[(size_t) slot]; regionValid[(size_t) slot] = false; }
    ++version;
    push ({ Job::Region, slot, {}, startSec, endSec, gen });
}

juce::Range<double> ReferenceLibrary::getRegion (int slot) const
{
    slot = juce::jlimit (0, kSlots - 1, slot);
    return { regStart[(size_t) slot].load(), regEnd[(size_t) slot].load() };
}

bool ReferenceLibrary::getRegionSnapshot (int slot, Snapshot& out) const
{
    std::lock_guard<std::mutex> g (mtx);
    slot = juce::jlimit (0, kSlots - 1, slot);
    if (! regionValid[(size_t) slot]) return false;
    out = regionSnap[(size_t) slot];
    return true;
}

void ReferenceLibrary::publish (int slot, ReferenceTrack::Ptr t)
{
    ReferenceTrack::Ptr old;
    {
        std::lock_guard<std::mutex> g (mtx);
        old = slots[(size_t) slot];
        slots[(size_t) slot] = t;
        const juce::SpinLock::ScopedLockType sl (renderLock);
        audioSlots[(size_t) slot] = t.get();
    }
    if (t != nullptr)
    {
        regStart[(size_t) slot] = 0.0; regEnd[(size_t) slot] = t->lengthSeconds();
        matchLufs[(size_t) slot] = (float) t->full.integrated;
    }
    else matchLufs[(size_t) slot] = (float) kSilenceDb;
    { std::lock_guard<std::mutex> g (mtx); if (old != nullptr) graveyard.push_back (old); }
    ++version;
    notify();
}

void ReferenceLibrary::run()
{
    while (! threadShouldExit())
    {
        Job j; bool have = false;
        {
            std::lock_guard<std::mutex> g (mtx);
            graveyard.clear();
            if (! jobs.empty()) { j = jobs.front(); jobs.pop_front(); have = true; }
        }
        if (! have) { wait (200); continue; }
        if (j.type == Job::Load) doLoad (j); else doRegion (j);
    }
}

void ReferenceLibrary::doLoad (const Job& j)
{
    auto stillWanted = [&] { std::lock_guard<std::mutex> g (mtx); return generation[(size_t) j.slot] == j.generation; };
    auto fail = [&] (const juce::String& msg)
    {
        { std::lock_guard<std::mutex> g (mtx); if (generation[(size_t) j.slot] == j.generation) { status[(size_t) j.slot] = msg; busy[(size_t) j.slot] = 0; } }
        ++version;
    };

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (j.file));
    if (reader == nullptr) { fail ("Can't read " + j.file.getFileName() + " (unsupported format?)"); return; }
    const double srcRate = reader->sampleRate > 0 ? reader->sampleRate : 44100.0;
    const auto srcLen = (juce::int64) std::min ((double) reader->lengthInSamples, kMaxSeconds * srcRate);
    if (srcLen < (juce::int64) (srcRate * 2)) { fail (j.file.getFileName() + " is shorter than 2 seconds"); return; }

    juce::AudioBuffer<float> src (2, (int) srcLen);
    reader->read (&src, 0, (int) srcLen, 0, true, true);   // mono files are duplicated to both channels
    if (! stillWanted()) return;

    const double dstRate = sampleRate.load();
    auto t = juce::ReferenceCountedObjectPtr<ReferenceTrack> (new ReferenceTrack());
    t->name = j.file.getFileNameWithoutExtension();
    t->file = j.file;
    t->sampleRate = dstRate;
    if (std::abs (srcRate - dstRate) < 0.5)
        t->audio = std::move (src);
    else
    {
        const double ratio = srcRate / dstRate;
        const int dstLen = (int) std::floor ((double) srcLen / ratio) - 4;
        t->audio.setSize (2, std::max (1, dstLen));
        for (int c = 0; c < 2; ++c)
        {
            juce::WindowedSincInterpolator interp;
            interp.process (ratio, src.getReadPointer (c), t->audio.getWritePointer (c), t->audio.getNumSamples(), (int) srcLen, 0);
        }
    }
    if (! stillWanted()) return;

    {
        std::lock_guard<std::mutex> g (mtx);
        if (generation[(size_t) j.slot] == j.generation) status[(size_t) j.slot] = "Analysing " + j.file.getFileName() + "...";
    }
    ++version;

    Analyzer an;
    an.prepare (dstRate);
    const int n = t->audio.getNumSamples();
    for (int pos = 0; pos < n; pos += 8192)
    {
        const int m = std::min (8192, n - pos);
        an.process (t->audio.getReadPointer (0, pos), t->audio.getReadPointer (1, pos), m);
        if ((pos & 0xfffff) == 0 && (threadShouldExit() || ! stillWanted())) return;
    }
    t->full = an.snapshot (false);

    t->thumbMin.assign (ReferenceTrack::kThumbColumns, 0.f);
    t->thumbMax.assign (ReferenceTrack::kThumbColumns, 0.f);
    for (int c = 0; c < ReferenceTrack::kThumbColumns; ++c)
    {
        const int a = (int) ((juce::int64) n * c / ReferenceTrack::kThumbColumns);
        const int b = std::max (a + 1, (int) ((juce::int64) n * (c + 1) / ReferenceTrack::kThumbColumns));
        float lo = 0, hi = 0;
        for (int i = a; i < b && i < n; ++i)
        {
            const float v = 0.5f * (t->audio.getSample (0, i) + t->audio.getSample (1, i));
            lo = std::min (lo, v); hi = std::max (hi, v);
        }
        t->thumbMin[(size_t) c] = lo; t->thumbMax[(size_t) c] = hi;
    }

    if (! stillWanted()) return;
    juce::Range<double> pending;
    {
        std::lock_guard<std::mutex> g (mtx);
        status[(size_t) j.slot] = {}; busy[(size_t) j.slot] = 0; regionValid[(size_t) j.slot] = false;
        pending = pendingRegion[(size_t) j.slot];
        pendingRegion[(size_t) j.slot] = {};
    }
    publish (j.slot, t);
    if (! pending.isEmpty()) setRegion (j.slot, pending.getStart(), pending.getEnd());
}

void ReferenceLibrary::doRegion (const Job& j)
{
    ReferenceTrack::Ptr t;
    {
        std::lock_guard<std::mutex> g (mtx);
        if (generation[(size_t) j.slot] != j.generation) return;
        // only the newest region request for this slot matters
        for (auto& other : jobs) if (other.type == Job::Region && other.slot == j.slot) return;
        t = slots[(size_t) j.slot];
    }
    if (t == nullptr) return;
    const int a = juce::jlimit (0, t->audio.getNumSamples(), (int) (j.start * t->sampleRate));
    const int b = juce::jlimit (a, t->audio.getNumSamples(), (int) (j.end * t->sampleRate));
    if (b - a < (int) (t->sampleRate * 1.0)) return;

    Analyzer an;
    an.prepare (t->sampleRate);
    for (int pos = a; pos < b; pos += 8192)
    {
        const int m = std::min (8192, b - pos);
        an.process (t->audio.getReadPointer (0, pos), t->audio.getReadPointer (1, pos), m);
        if (threadShouldExit()) return;
    }
    const auto s = an.snapshot (false);
    {
        std::lock_guard<std::mutex> g (mtx);
        if (generation[(size_t) j.slot] != j.generation) return;
        regionSnap[(size_t) j.slot] = s;
        regionValid[(size_t) j.slot] = true;
    }
    if (s.integrated > -70) matchLufs[(size_t) j.slot] = (float) s.integrated;
    ++version;
}

juce::ValueTree ReferenceLibrary::toState() const
{
    juce::ValueTree v ("References");
    for (int s = 0; s < kSlots; ++s)
    {
        auto t = get (s);
        if (t == nullptr) continue;
        juce::ValueTree c ("Slot");
        c.setProperty ("index", s, nullptr);
        c.setProperty ("file", t->file.getFullPathName(), nullptr);
        c.setProperty ("start", regStart[(size_t) s].load(), nullptr);
        c.setProperty ("end", regEnd[(size_t) s].load(), nullptr);
        v.appendChild (c, nullptr);
    }
    return v;
}

void ReferenceLibrary::fromState (const juce::ValueTree& v)
{
    for (int s = 0; s < kSlots; ++s) clear (s);
    for (auto c : v)
    {
        const int s = c.getProperty ("index", -1);
        const juce::File f (c.getProperty ("file").toString());
        if (s < 0 || s >= kSlots || ! juce::File::isAbsolutePath (f.getFullPathName()) || ! f.existsAsFile()) continue;
        {
            std::lock_guard<std::mutex> g (mtx);
            pendingRegion[(size_t) s] = { (double) c.getProperty ("start", 0.0), (double) c.getProperty ("end", 0.0) };
        }
        load (s, f);
    }
}
}
