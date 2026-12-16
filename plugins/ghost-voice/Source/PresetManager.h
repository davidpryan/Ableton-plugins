#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <functional>
#include <vector>

namespace gv
{
// Factory + user preset handling. All methods except the (read-only) dirty check
// are intended for the message thread.
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    int getNumFactoryPresets() const;
    juce::String getFactoryName (int) const;
    juce::String getFactoryCategory (int) const;
    juce::StringArray getCategories() const;           // factory categories in display order, plus "User"

    void loadFactoryPreset (int index);
    juce::Array<juce::File> getUserPresets() const;     // *.gvpreset in getUserPresetFolder(), sorted by name
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::File&);
    bool deleteUserPreset (const juce::File&);

    void loadNext();                                    // steps through factory then user presets, wraps
    void loadPrevious();

    juce::String getCurrentPresetName() const;
    bool isCurrentPresetDirty() const;                  // any param changed since load/save
    int getCurrentFactoryIndex() const;                 // -1 if a user preset / none

    static juce::File getUserPresetFolder();            // Documents/OlAudio/Ghost Voice/Presets (created if missing)

    std::function<void()> onPresetChanged;              // invoked on the message thread

    // For the processor's state save/restore.
    void writeToState (juce::ValueTree& state) const;
    void readFromState (const juce::ValueTree& state);

private:
    struct Entry { juce::String id; float value; };

    void applyValues (const std::vector<Entry>& values);   // everything else -> default
    void finishLoad (const juce::String& name, int factoryIndex, const juce::File& userFile);
    void takeSnapshot() const;
    void notifyChanged();

    juce::AudioProcessorValueTreeState& apvts;

    juce::String currentName { "Init" };
    int currentFactory = 0;
    juce::String currentUserFile;                          // file name (with extension) when a user preset
    mutable std::vector<float> snapshot;                   // normalised values at load/save
    mutable bool snapshotPending = true;
    std::atomic<bool> forcedDirty { false };
    bool loading = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetManager)
};
} // namespace gv
