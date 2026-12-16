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
