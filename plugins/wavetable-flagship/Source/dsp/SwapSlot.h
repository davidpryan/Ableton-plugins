#pragma once

#include <juce_core/juce_core.h>
#include <atomic>
#include <memory>
#include <vector>

namespace tessera
{

/**
    Holds one heavy object (a wavetable, a sample) that the message thread replaces
    and the audio thread reads without locking. Replaced objects are kept alive for a few
    seconds before deletion, so a pointer read at the start of an audio block stays valid.
*/
template <typename T>
class SwapSlot
{
public:
    SwapSlot() = default;
    ~SwapSlot() { current.store (nullptr); }

    /** Message thread. Passing nullptr clears the slot. */
    void set (std::unique_ptr<T> object)
    {
        const juce::ScopedLock sl (lock);
        current.store (object.get(), std::memory_order_release);
        if (owned != nullptr)
            retired.push_back ({ std::move (owned), juce::Time::getMillisecondCounter() });
        owned = std::move (object);
        version.fetch_add (1);
    }

    /** Audio or message thread. */
    const T* get() const noexcept { return current.load (std::memory_order_acquire); }

    /** Message thread, call periodically (e.g. from a timer). */
    void collectGarbage()
    {
        const juce::ScopedLock sl (lock);
        const auto now = juce::Time::getMillisecondCounter();
        retired.erase (std::remove_if (retired.begin(), retired.end(),
                                       [now] (const Retired& r) { return now - r.time > 3000; }),
                       retired.end());
    }

    /** Incremented on every change, so editors can tell when to redraw. */
    std::atomic<int> version { 0 };

private:
    std::atomic<T*> current { nullptr };
    std::unique_ptr<T> owned;
    struct Retired { std::unique_ptr<T> object; juce::uint32 time; };
    std::vector<Retired> retired;
    juce::CriticalSection lock;
};

} // namespace tessera
