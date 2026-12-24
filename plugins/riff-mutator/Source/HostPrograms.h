#pragma once
#include <juce_events/juce_events.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>

/** Exposes the factory presets to the host as programs, so they show in Live's
    device preset menu and on Push, and tools/ableton-presets can turn them into
    one-click Live presets. Presets always load on the message thread: a program
    change that arrives on the audio thread is handed over asynchronously. */
class HostPrograms : private juce::AsyncUpdater
{
public:
    std::function<int()> count;                 // number of factory presets
    std::function<juce::String (int)> name;     // factory preset name
    std::function<void (int)> load;             // load factory preset (message thread)
    std::function<int()> currentIndex;          // optional: the preset manager's current index

    ~HostPrograms() override { cancelPendingUpdate(); }

    int getNum() const { return juce::jmax (1, size()); }

    int getCurrent() const
    {
        const int p = pending.load();
        if (p >= 0) return p;
        const int c = currentIndex ? currentIndex() : last.load();
        return juce::jlimit (0, getNum() - 1, c);
    }

    juce::String getName (int i) const
    {
        return (i >= 0 && i < size()) ? name (i) : juce::String();
    }

    void select (int i)
    {
        if (i < 0 || i >= size() || ! load)
            return;

        last = i;

        if (juce::MessageManager::existsAndIsCurrentThread())
        {
            pending = -1;
            load (i);
        }
        else
        {
            pending = i;
            triggerAsyncUpdate();
        }
    }

private:
    int size() const { return count ? count() : 0; }

    void handleAsyncUpdate() override
    {
        const int i = pending.exchange (-1);
        if (i >= 0 && load) load (i);
    }

    std::atomic<int> pending { -1 }, last { 0 };
};
