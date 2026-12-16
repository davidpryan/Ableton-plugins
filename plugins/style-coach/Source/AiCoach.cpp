#include "AiCoach.h"
#include "KnowledgeBase.h"

namespace sc
{
namespace
{
const char* kEndpoint = "https://api.anthropic.com/v1/messages";
const char* kApiVersion = "2026-10-21";
const char* kFallbackBeta = "server-side-fallback-2026-07-01";
const char* kModels[] = { "claude-opus-5-5", "claude-sonnet-5-5", "claude-haiku-5-5" };
const char* kModelNames[] = { "Claude Opus 5.5 (best advice)", "Claude Sonnet 5.5 (faster)", "Claude Haiku 5.5 (fastest, cheapest)" };

juce::var obj (std::initializer_list<std::pair<const char*, juce::var>> kv)
{
    auto* o = new juce::DynamicObject();
    for (auto& [k, v] : kv) o->setProperty (k, v);
    return juce::var (o);
}
}

AiCoach::AiCoach() : alive (std::make_shared<std::atomic<bool>> (true))
{
    juce::PropertiesFile::Options o;
    o.applicationName = "Style Coach";
    o.filenameSuffix = ".settings";
    o.folderName = "OlAudio" + juce::String (juce::File::getSeparatorString()) + "Style Coach";
    o.osxLibrarySubFolder = "Application Support";
    o.commonToAllUsers = false;
    o.millisecondsBeforeSaving = 0;
    props = std::make_unique<juce::PropertiesFile> (o);
}

AiCoach::~AiCoach()
{
    alive->store (false);
    pool.removeAllJobs (true, 2000);
}

AiCoach::Settings AiCoach::getSettings() const
{
    const juce::ScopedLock sl (lock);
    Settings s;
    s.apiKey = props->getValue ("apiKey");
    s.model = props->getValue ("model", kModels[0]);
    if (! models().contains (s.model)) s.model = kModels[0];
    return s;
}

void AiCoach::setSettings (const Settings& s)
{
    const juce::ScopedLock sl (lock);
    props->setValue ("apiKey", s.apiKey.trim());
    props->setValue ("model", s.model);
    props->saveIfNeeded();
}

bool AiCoach::hasKey() const
{
    return getSettings().apiKey.isNotEmpty() || juce::SystemStats::getEnvironmentVariable ("ANTHROPIC_API_KEY", {}).isNotEmpty();
}

juce::StringArray AiCoach::models() { return juce::StringArray (kModels, 3); }
juce::StringArray AiCoach::modelNames() { return juce::StringArray (kModelNames, 3); }

bool AiCoach::isNetworkAvailableInThisBuild()
{
   #if JUCE_LINUX && ! JUCE_USE_CURL
    return false;
   #else
    return true;
   #endif
}

void AiCoach::clearConversation()
{
    const juce::ScopedLock sl (lock);
    conversation.clear();
}

int AiCoach::turns() const
{
    const juce::ScopedLock sl (lock);
    return conversation.size() / 2;
}

juce::String AiCoach::buildRequest (const juce::String& model, const juce::var& messages)
{
    juce::Array<juce::var> system;
    system.add (obj ({ { "type", "text" }, { "text", kCoachSystemPrompt },
                       { "cache_control", obj ({ { "type", "ephemeral" } }) } }));
    auto body = obj ({
        { "model", model },
        { "max_tokens", 16000 },
        { "thinking", obj ({ { "type", "adaptive" } }) },
        { "output_config", obj ({ { "effort", "medium" } }) },
        { "system", system },
        { "messages", messages },
    });
    // Server-side fallback if a safety classifier declines (not offered for Haiku)
    if (! model.startsWith ("claude-haiku"))
        body.getDynamicObject()->setProperty ("fallbacks", "default");
    return juce::JSON::toString (body, true);
}

juce::String AiCoach::extractText (const juce::var& response, juce::String& stopReason)
{
    stopReason = response.getProperty ("stop_reason", {}).toString();
    juce::String text;
    if (auto* arr = response.getProperty ("content", {}).getArray())
        for (auto& block : *arr)
            if (block.getProperty ("type", {}).toString() == "text")
                text << block.getProperty ("text", {}).toString();
    return text.trim();
}

void AiCoach::ask (const juce::String& question, const juce::String& analysisJson,
                   std::function<void (bool, juce::String)> callback)
{
    if (busy.exchange (true)) { callback (false, "Still waiting for the previous answer."); return; }

    if (! isNetworkAvailableInThisBuild())
    {
        busy = false;
        callback (false, "The AI coach needs the Windows or macOS build (this build has no HTTPS support).");
        return;
    }

    auto settings = getSettings();
    juce::String key = settings.apiKey;
    if (key.isEmpty()) key = juce::SystemStats::getEnvironmentVariable ("ANTHROPIC_API_KEY", {});
    if (key.isEmpty())
    {
        busy = false;
        callback (false, "Add your Anthropic API key first (the key button above the chat).");
        return;
    }

    juce::String userText;
    userText << "Current Style Coach measurements:\n```json\n" << analysisJson << "\n```\n\n" << question.trim();
    auto userMsg = obj ({ { "role", "user" }, { "content", userText } });

    juce::Array<juce::var> messages;
    {
        const juce::ScopedLock sl (lock);
        // History is only ever appended to (earlier turns carry the model's thinking and must stay
        // unchanged), so after 10 exchanges start a fresh conversation instead of trimming.
        if (conversation.size() >= 20) conversation.clear();
        messages = conversation;
    }
    messages.add (userMsg);
    const auto body = buildRequest (settings.model, messages);
    auto aliveFlag = alive;

    pool.addJob ([this, aliveFlag, body, key, userMsg, callback]
    {
        juce::String headers;
        headers << "Content-Type: application/json\r\n"
                << "x-api-key: " << key << "\r\n"
                << "anthropic-version: " << kApiVersion << "\r\n"
                << "anthropic-beta: " << kFallbackBeta << "\r\n";
        int status = 0;
        juce::String raw, error;
        const auto url = juce::URL (kEndpoint).withPOSTData (body);
        auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inPostData)
                        .withExtraHeaders (headers)
                        .withConnectionTimeoutMs (180000)
                        .withStatusCode (&status)
                        .withHttpRequestCmd ("POST");
        if (auto stream = url.createInputStream (opts))
            raw = stream->readEntireStreamAsString();
        else
            error = "Couldn't reach the Claude API. Check your internet connection.";

        bool ok = false;
        juce::String reply;
        juce::var assistantContent;
        if (error.isEmpty())
        {
            const auto json = juce::JSON::parse (raw);
            if (status == 200 && json.isObject())
            {
                juce::String stop;
                reply = extractText (json, stop);
                if (stop == "refusal")
                    reply = "The model declined to answer that one. Try rephrasing the question about your mix.";
                else if (reply.isEmpty())
                    reply = "The answer came back empty (stop reason: " + stop + "). Try asking again.";
                else
                {
                    ok = true;
                    if (stop == "max_tokens") reply << "\n\n(Answer was cut off: ask it to continue.)";
                }
                assistantContent = json.getProperty ("content", {});
            }
            else
            {
                auto msg = json.getProperty ("error", {}).getProperty ("message", {}).toString();
                if (status == 401) error = "The API key was rejected (401). Check it in the key settings.";
                else if (status == 429) error = "Rate limited (429): wait a moment and try again. " + msg;
                else if (status == 529 || status == 503) error = "The Claude API is busy right now (" + juce::String (status) + "). Try again shortly.";
                else error = "Claude API error " + juce::String (status) + (msg.isNotEmpty() ? ": " + msg : juce::String());
            }
        }

        juce::MessageManager::callAsync ([this, aliveFlag, ok, reply, error, userMsg, assistantContent, callback]
        {
            if (! aliveFlag->load()) return;
            if (ok)
            {
                const juce::ScopedLock sl (lock);
                conversation.add (userMsg);
                conversation.add (obj ({ { "role", "assistant" }, { "content", assistantContent } }));
            }
            busy = false;
            callback (ok, ok ? reply : (error.isNotEmpty() ? error : reply));
        });
    });
}
}
