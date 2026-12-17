// Loads a folder of user samples on a background thread and hands it to the engine.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include "Engine/KeysEngine.h"

class SampleLoader : private juce::Thread
{
public:
    explicit SampleLoader(ru::KeysEngine& e);
    ~SampleLoader() override;

    void load(const juce::File& folder);
    void clear();
    juce::File getFolder() const;
    // The folder to save with the project: the loaded one, or the one being loaded / not found
    // (so a missing drive or a save during loading doesn't drop the path from the Live set).
    juce::File getFolderToSave() const;
    juce::String getStatus() const;
    bool isLoading() const { return isThreadRunning(); }

private:
    void run() override;
    void setStatus(const juce::String& s);

    ru::KeysEngine& engine;
    juce::AudioFormatManager formats;
    mutable juce::CriticalSection lock;
    juce::File folder, requested;
    juce::String status { "No samples loaded" };
};
