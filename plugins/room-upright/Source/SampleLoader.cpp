#include "SampleLoader.h"

SampleLoader::SampleLoader(ru::KeysEngine& e) : juce::Thread("Room Upright sample loader"), engine(e)
{
    formats.registerBasicFormats();
}

SampleLoader::~SampleLoader() { stopThread(4000); }

void SampleLoader::load(const juce::File& f)
{
    stopThread(4000);
    {
        const juce::ScopedLock sl(lock);
        requested = f;
    }
    setStatus("Loading " + f.getFileName() + "...");
    startThread();
}

void SampleLoader::clear()
{
    stopThread(4000);
    {
        const juce::ScopedLock sl(lock);
        folder = juce::File();
        requested = juce::File();
    }
    auto* empty = new ru::SampleSet();
    empty->build();
    for (int tries = 0; tries < 200 && !engine.offerSampleSet(empty); ++tries) juce::Thread::sleep(5);
    setStatus("No samples loaded");
}

juce::File SampleLoader::getFolder() const { const juce::ScopedLock sl(lock); return folder; }
juce::File SampleLoader::getFolderToSave() const
{
    const bool loading = isThreadRunning();
    const juce::ScopedLock sl(lock);
    return (folder == juce::File() || loading) ? requested : folder;
}
juce::String SampleLoader::getStatus() const { const juce::ScopedLock sl(lock); return status; }
void SampleLoader::setStatus(const juce::String& s) { const juce::ScopedLock sl(lock); status = s; }

void SampleLoader::run()
{
    juce::File dir;
    {
        const juce::ScopedLock sl(lock);
        dir = requested;
    }
    if (!dir.isDirectory()) { setStatus("Folder not found: " + dir.getFullPathName()); return; }

    auto files = dir.findChildFiles(juce::File::findFiles, true, "*.wav;*.aif;*.aiff;*.flac;*.ogg");
    files.sort();
    auto set = std::make_unique<ru::SampleSet>();
    set->folder = dir.getFullPathName().toStdString();
    int skipped = 0;
    juce::int64 totalFrames = 0;
    const juce::int64 maxTotal = (juce::int64) 48000 * 60 * 40; // about 40 minutes of audio
    for (const auto& f : files)
    {
        if (threadShouldExit()) return;
        const auto info = ru::parseSampleName(f.getFileName().toStdString());
        if (!info.ok) { ++skipped; continue; }
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(f));
        if (reader == nullptr || reader->lengthInSamples <= 4 || reader->sampleRate <= 0) { ++skipped; continue; }
        const int frames = (int) std::min<juce::int64>(reader->lengthInSamples, (juce::int64) (reader->sampleRate * 40.0));
        if (totalFrames + frames > maxTotal) { ++skipped; continue; }
        juce::AudioBuffer<float> buf((int) juce::jmin(2u, reader->numChannels), frames);
        reader->read(&buf, 0, frames, 0, true, buf.getNumChannels() > 1);
        ru::SampleZone z;
        z.root = info.root;
        z.layer = info.layer;
        z.release = info.release;
        z.sampleRate = reader->sampleRate;
        z.name = f.getFileName().toStdString();
        z.left.assign(buf.getReadPointer(0), buf.getReadPointer(0) + frames);
        if (buf.getNumChannels() > 1) z.right.assign(buf.getReadPointer(1), buf.getReadPointer(1) + frames);
        totalFrames += frames;
        set->zones.push_back(std::move(z));
        if (set->zones.size() % 16 == 0) setStatus("Loading " + dir.getFileName() + ": " + juce::String((int) set->zones.size()) + " files");
    }
    const int playable = set->build();
    if (playable == 0)
    {
        setStatus("No usable samples in " + dir.getFileName() + " (name files like C4_v1.wav)");
        return;
    }
    const int layers = set->numLayers;
    auto* raw = set.release();
    while (!engine.offerSampleSet(raw))
    {
        if (threadShouldExit()) { delete raw; return; }
        juce::Thread::sleep(10);
    }
    {
        const juce::ScopedLock sl(lock);
        folder = dir;
    }
    juce::String msg = dir.getFileName() + ": " + juce::String(playable) + " samples, " + juce::String(layers) + (layers == 1 ? " layer" : " layers");
    if (skipped > 0) msg << " (" << skipped << " skipped)";
    setStatus(msg);
}
