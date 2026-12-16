#include "Library.h"

namespace sm
{
namespace
{
constexpr int kMaxFiles = 20000;
constexpr double kMaxAnalyseSeconds = 3.0;

juce::var featuresToVar(const Features& f)
{
    juce::Array<juce::var> a;
    for (float v : { f.peak, f.rms, f.attack, f.decay, f.length, f.centroid, f.spread, f.flatness, f.rolloff, f.zcr,
                     f.low, f.lowMid, f.mid, f.high, f.dominant, (float) f.onsets })
        a.add(v);
    for (float b : f.bands) a.add(b);
    return a;
}

bool varToFeatures(const juce::var& v, Features& f)
{
    auto* a = v.getArray();
    if (a == nullptr || a->size() != 16 + kNumBands) return false;
    float* fields[] = { &f.peak, &f.rms, &f.attack, &f.decay, &f.length, &f.centroid, &f.spread, &f.flatness, &f.rolloff, &f.zcr,
                        &f.low, &f.lowMid, &f.mid, &f.high, &f.dominant };
    for (int i = 0; i < 15; ++i) *fields[i] = (float) (double) (*a)[i];
    f.onsets = (int) (*a)[15];
    for (int b = 0; b < kNumBands; ++b) f.bands[(size_t) b] = (float) (double) (*a)[16 + b];
    f.valid = true;
    return true;
}
} // namespace

int LibSnapshot::indexOf(const juce::String& path) const
{
    for (int i = 0; i < (int) entries.size(); ++i)
        if (entries[(size_t) i].path == path) return i;
    return -1;
}

std::vector<int> LibSnapshot::similar(const Features& f, int k, const juce::String& excludePath) const
{
    if (entries.empty() || ! f.valid) return {};
    const int ex = excludePath.isEmpty() ? -1 : indexOf(excludePath);
    return nearest(rows, space.normalise(f.vector()), k, ex);
}

Library::Library() : juce::Thread("Sample Map library")
{
    formats.registerBasicFormats();
    current = std::make_shared<LibSnapshot>();
    loadSettings();
    if (! folders.isEmpty()) rescan();
}

Library::~Library()
{
    cancelLayout.store(true);
    stopThread(10000);
}

juce::File Library::dataFolder()
{
    auto d = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
#if JUCE_MAC
                 .getChildFile("Application Support")
#endif
                 .getChildFile("OlAudio").getChildFile("Sample Map");
    d.createDirectory();
    return d;
}

juce::File Library::generatedFolder()
{
    auto d = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Sample Map").getChildFile("Generated");
    return d;
}

bool Library::isAudioFile(const juce::File& f)
{
    return f.hasFileExtension("wav;aif;aiff;flac;ogg;mp3");
}

bool Library::readSample(const juce::File& f, SampleData& out, double maxSeconds)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(f));
    if (r == nullptr || r->sampleRate <= 0 || r->lengthInSamples <= 0) return false;
    const int n = (int) std::min<juce::int64>(r->lengthInSamples, (juce::int64) (maxSeconds * r->sampleRate));
    if (n <= 0) return false;
    juce::AudioBuffer<float> buf((int) juce::jmax(1u, juce::jmin(2u, r->numChannels)), n);
    if (! r->read(&buf, 0, n, 0, true, buf.getNumChannels() > 1)) return false;
    out.sampleRate = r->sampleRate;
    out.name = f.getFileNameWithoutExtension().toStdString();
    out.left.assign(buf.getReadPointer(0), buf.getReadPointer(0) + n);
    const float* rp = buf.getReadPointer(buf.getNumChannels() > 1 ? 1 : 0);
    out.right.assign(rp, rp + n);
    for (auto* v : { &out.left, &out.right })
        for (auto& x : *v) if (! std::isfinite(x)) x = 0.0f;
    return true;
}

void Library::loadSettings()
{
    auto f = dataFolder().getChildFile("settings.json");
    auto v = juce::JSON::parse(f);
    if (auto* a = v.getProperty("folders", {}).getArray())
        for (auto& p : *a) folders.addIfNotAlreadyThere(p.toString());
}

void Library::saveSettings() const
{
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    juce::Array<juce::var> a;
    for (auto& p : folders) a.add(p);
    o->setProperty("folders", a);
    dataFolder().getChildFile("settings.json").replaceWithText(juce::JSON::toString(juce::var(o.get())));
}

void Library::setFolders(const juce::StringArray& f, bool doRescan)
{
    {
        const juce::ScopedLock sl(lock);
        if (f == folders) { if (! doRescan) return; }
        folders = f;
        folders.removeEmptyStrings();
        folders.removeDuplicates(true);
    }
    saveSettings();
    if (doRescan) rescan();
}

juce::StringArray Library::getFolders() const { const juce::ScopedLock sl(lock); return folders; }

void Library::addFolder(const juce::File& f)
{
    auto list = getFolders();
    list.addIfNotAlreadyThere(f.getFullPathName());
    setFolders(list, true);
}

void Library::removeFolder(const juce::String& path)
{
    auto list = getFolders();
    list.removeString(path);
    setFolders(list, true);
}

void Library::rescan()
{
    fullScanRequested.store(true);
    cancelLayout.store(true);
    if (! isThreadRunning())
    {
        stopThread(100);
        cancelLayout.store(false);
        startThread(juce::Thread::Priority::low);
    }
}

void Library::addFile(const juce::File& f)
{
    {
        const juce::ScopedLock sl(lock);
        pendingFiles.addIfNotAlreadyThere(f);
    }
    if (! isThreadRunning()) startThread(juce::Thread::Priority::low);
}

std::shared_ptr<const LibSnapshot> Library::snapshot() const
{
    const juce::ScopedLock sl(lock);
    return current;
}

juce::String Library::getStatus() const { const juce::ScopedLock sl(lock); return status; }
void Library::setStatus(const juce::String& s) { const juce::ScopedLock sl(lock); status = s; }

void Library::loadCache(std::map<juce::String, LibEntry>& cache, juce::String& layoutKey,
                        std::map<juce::String, std::pair<float, float>>& layoutPos) const
{
    auto v = juce::JSON::parse(dataFolder().getChildFile("library-cache.json"));
    layoutKey = v.getProperty("layoutKey", "").toString();
    if (auto* a = v.getProperty("entries", {}).getArray())
        for (auto& e : *a)
        {
            LibEntry le;
            le.path = e.getProperty("path", "").toString();
            if (le.path.isEmpty() || ! varToFeatures(e.getProperty("f", {}), le.features)) continue;
            le.name = juce::File(le.path).getFileNameWithoutExtension();
            le.category = categoryFromKey(e.getProperty("cat", "other").toString().toStdString());
            le.size = (juce::int64) e.getProperty("size", 0);
            le.modified = (juce::int64) e.getProperty("mod", 0);
            le.generated = (bool) e.getProperty("gen", false);
            layoutPos[le.path] = { (float) (double) e.getProperty("x", 0.5), (float) (double) e.getProperty("y", 0.5) };
            cache[le.path] = le;
        }
}

void Library::saveCache(const std::vector<LibEntry>& entries, const juce::String& layoutKey) const
{
    juce::Array<juce::var> a;
    for (auto& e : entries)
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty("path", e.path);
        o->setProperty("cat", juce::String(categoryKey(e.category)));
        o->setProperty("size", e.size);
        o->setProperty("mod", e.modified);
        o->setProperty("gen", e.generated);
        o->setProperty("x", e.x);
        o->setProperty("y", e.y);
        o->setProperty("f", featuresToVar(e.features));
        a.add(juce::var(o.get()));
    }
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty("version", 1);
    root->setProperty("layoutKey", layoutKey);
    root->setProperty("entries", a);
    dataFolder().getChildFile("library-cache.json").replaceWithText(juce::JSON::toString(juce::var(root.get()), true));
}

void Library::publish(std::vector<LibEntry> entries)
{
    auto snap = std::make_shared<LibSnapshot>();
    std::vector<std::array<float, kFeatureDims>> raw;
    for (auto& e : entries) raw.push_back(e.features.vector());
    snap->space.fit(raw);
    for (auto& e : entries) { e.norm = snap->space.normalise(e.features.vector()); snap->rows.push_back(e.norm); }
    snap->entries = std::move(entries);
    {
        const juce::ScopedLock sl(lock);
        current = snap;
    }
    ++version;
}

void Library::run()
{
    busy.store(true);
    while (! threadShouldExit())
    {
        const bool full = fullScanRequested.exchange(false);
        juce::Array<juce::File> extra;
        {
            const juce::ScopedLock sl(lock);
            extra.swapWith(pendingFiles);
        }
        if (! full && extra.isEmpty()) break;
        cancelLayout.store(false);

        std::map<juce::String, LibEntry> cache;
        std::map<juce::String, std::pair<float, float>> cachedPos;
        juce::String cachedKey;
        loadCache(cache, cachedKey, cachedPos);

        // Which files make up the library.
        juce::Array<juce::File> files;
        if (full)
        {
            setStatus("Finding samples...");
            progress.store(0.0f);
            juce::StringArray roots = getFolders();
            roots.add(generatedFolder().getFullPathName());
            for (auto& r : roots)
            {
                juce::File root(r);
                if (! root.isDirectory()) continue;
                for (const auto& it : juce::RangedDirectoryIterator(root, true, "*", juce::File::findFiles))
                {
                    if (threadShouldExit()) { busy.store(false); return; }
                    if (isAudioFile(it.getFile())) files.addIfNotAlreadyThere(it.getFile());
                    if (files.size() >= kMaxFiles) break;
                }
            }
        }
        else
        {
            auto snap = snapshot();
            for (auto& e : snap->entries) files.add(juce::File(e.path));
            for (auto& f : extra) files.addIfNotAlreadyThere(f);
            for (auto& e : snap->entries) { cache[e.path] = e; cachedPos[e.path] = { e.x, e.y }; }
        }

        // Analyse new or changed files; reuse cached analysis for the rest.
        std::vector<LibEntry> entries;
        entries.reserve((size_t) files.size());
        int done = 0, analysed = 0;
        for (auto& f : files)
        {
            if (threadShouldExit()) { busy.store(false); return; }
            ++done;
            const auto path = f.getFullPathName();
            const juce::int64 size = f.getSize(), mod = f.getLastModificationTime().toMilliseconds();
            auto it = cache.find(path);
            if (it != cache.end() && it->second.size == size && it->second.modified == mod)
            {
                entries.push_back(it->second);
                continue;
            }
            SampleData s;
            if (! readSample(f, s, kMaxAnalyseSeconds)) continue;
            LibEntry e;
            e.path = path;
            e.name = f.getFileNameWithoutExtension();
            e.features = analyse(s, kMaxAnalyseSeconds);
            if (! e.features.valid) continue;
            e.category = classify(path.toStdString(), e.features);
            e.size = size; e.modified = mod;
            e.generated = f.isAChildOf(generatedFolder());
            entries.push_back(e);
            ++analysed;
            if ((analysed % 25) == 0)
            {
                progress.store((float) done / (float) juce::jmax(1, files.size()));
                setStatus("Analysing " + juce::String(done) + " of " + juce::String(files.size()) + " sounds...");
            }
        }

        // Layout: reuse the cached map when the set of files hasn't changed.
        juce::StringArray paths;
        for (auto& e : entries) paths.add(e.path);
        const juce::String key = juce::String(paths.joinIntoString("|").hashCode64());
        bool reused = false;
        if (key == cachedKey)
        {
            reused = true;
            for (auto& e : entries)
            {
                auto p = cachedPos.find(e.path);
                if (p == cachedPos.end()) { reused = false; break; }
                e.x = p->second.first; e.y = p->second.second;
            }
        }
        if (! reused && ! entries.empty())
        {
            setStatus("Drawing the map for " + juce::String((int) entries.size()) + " sounds...");
            // Publish a quick PCA map first so the user sees something straight away.
            {
                std::vector<std::array<float, kFeatureDims>> raw;
                for (auto& e : entries) raw.push_back(e.features.vector());
                FeatureSpace sp; sp.fit(raw);
                std::vector<std::array<float, kFeatureDims>> rows;
                for (auto& r : raw) rows.push_back(sp.normalise(r));
                LayoutOptions quick; quick.tsne = false;
                auto pos = layout(rows, quick);
                for (size_t i = 0; i < entries.size() && i < pos.size(); ++i) { entries[i].x = pos[i].x; entries[i].y = pos[i].y; }
                publish(entries);
                LayoutOptions opt;
                auto tpos = layout(rows, opt, &cancelLayout);
                if (tpos.size() == entries.size())
                    for (size_t i = 0; i < entries.size(); ++i) { entries[i].x = tpos[i].x; entries[i].y = tpos[i].y; }
                else if (fullScanRequested.load() || threadShouldExit())
                    continue; // a newer scan replaces this one
            }
        }
        publish(entries);
        saveCache(entries, key);
        progress.store(1.0f);
        setStatus(entries.empty() ? juce::String("No audio files found in the library folders")
                                  : juce::String((int) entries.size()) + " sounds");
    }
    busy.store(false);
}
} // namespace sm
