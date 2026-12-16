#pragma once
// The sample library: scans folders on a background thread, analyses every sound, lays them out
// on a 2D map and caches the results so re-opening is instant. Shared by all plug-in instances.
#include "Engine/Classifier.h"
#include "Engine/MapLayout.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>

namespace sm
{
struct LibEntry
{
    juce::String path, name;
    Category category = Category::Other;
    Features features;
    std::array<float, kFeatureDims> norm {};
    float x = 0.5f, y = 0.5f;
    juce::int64 size = 0, modified = 0;
    bool generated = false;
};

struct LibSnapshot
{
    std::vector<LibEntry> entries;
    FeatureSpace space;
    std::vector<std::array<float, kFeatureDims>> rows; // normalised vectors, same order as entries
    int indexOf(const juce::String& path) const;
    // Nearest entries to a feature set (for "find similar"), excluding a path.
    std::vector<int> similar(const Features& f, int k, const juce::String& excludePath = {}) const;
};

class Library : private juce::Thread
{
public:
    Library();
    ~Library() override;

    void setFolders(const juce::StringArray& folders, bool rescan = true);
    juce::StringArray getFolders() const;
    void addFolder(const juce::File& f);
    void removeFolder(const juce::String& path);
    void rescan();
    // Adds one file (e.g. a generated hit) without rescanning everything.
    void addFile(const juce::File& f);

    std::shared_ptr<const LibSnapshot> snapshot() const;
    int getVersion() const { return version.load(); }

    bool isBusy() const { return busy.load(); }
    juce::String getStatus() const;
    float getProgress() const { return progress.load(); }

    static juce::File dataFolder();      // per-user settings and cache
    static juce::File generatedFolder(); // where generated hits are saved
    static bool isAudioFile(const juce::File& f);
    // Reads up to maxSeconds into SampleData (stereo). Returns false when the file can't be read.
    static bool readSample(const juce::File& f, SampleData& out, double maxSeconds = 10.0);

private:
    void run() override;
    void loadSettings();
    void saveSettings() const;
    void loadCache(std::map<juce::String, LibEntry>& cache, juce::String& layoutKey, std::map<juce::String, std::pair<float, float>>& layoutPos) const;
    void saveCache(const std::vector<LibEntry>& entries, const juce::String& layoutKey) const;
    void publish(std::vector<LibEntry> entries);
    void setStatus(const juce::String& s);

    mutable juce::CriticalSection lock;
    juce::StringArray folders;
    juce::Array<juce::File> pendingFiles;
    std::shared_ptr<const LibSnapshot> current;
    juce::String status { "No library yet: add a folder of samples" };
    std::atomic<int> version { 0 };
    std::atomic<bool> busy { false }, cancelLayout { false }, fullScanRequested { false };
    std::atomic<float> progress { 0.0f };
    juce::AudioFormatManager formats;
};
} // namespace sm
