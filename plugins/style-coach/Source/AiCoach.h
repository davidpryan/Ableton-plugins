#pragma once
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_data_structures/juce_data_structures.h>
#include <functional>

namespace sc
{
/**
    Optional AI mix coach. Sends the analysis numbers (never audio) plus your question to the
    Claude API and keeps the conversation for follow-ups. Needs your own Anthropic API key, which is
    stored in your user settings folder (not in the Live set or presets).
*/
class AiCoach
{
public:
    struct Settings { juce::String apiKey, model; };

    AiCoach();
    ~AiCoach();

    Settings getSettings() const;
    void setSettings (const Settings& s);
    bool hasKey() const;
    static juce::StringArray models();           // ids
    static juce::StringArray modelNames();       // labels for the UI
    static bool isNetworkAvailableInThisBuild();

    /** Sends a question with the current measurements (a JSON string). The callback runs on the
        message thread with the reply text, or an error message and ok = false. */
    void ask (const juce::String& question, const juce::String& analysisJson,
              std::function<void (bool ok, juce::String reply)> callback);

    bool isBusy() const noexcept { return busy.load(); }
    void clearConversation();
    int turns() const;

    /** Builds the request body (public for logging/tests). */
    static juce::String buildRequest (const juce::String& model, const juce::var& messages);
    static juce::String extractText (const juce::var& response, juce::String& stopReason);

private:
    std::unique_ptr<juce::PropertiesFile> props;
    juce::Array<juce::var> conversation;          // alternating user/assistant message objects
    mutable juce::CriticalSection lock;
    std::atomic<bool> busy { false };
    std::shared_ptr<std::atomic<bool>> alive;
    juce::ThreadPool pool { juce::ThreadPoolOptions().withThreadName ("Style Coach AI").withNumberOfThreads (1) };
};
}
