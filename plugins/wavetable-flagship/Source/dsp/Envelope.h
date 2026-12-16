#pragma once

#include <juce_core/juce_core.h>
#include <cmath>

namespace tessera
{

/** Attack-Hold-Decay-Sustain-Release envelope with curve control per segment. Runs at control rate. */
class Envelope
{
public:
    enum class Stage { Idle, Attack, Hold, Decay, Sustain, Release };

    struct Settings
    {
        float attack = 0.002f, hold = 0.0f, decay = 0.5f, sustain = 0.8f, release = 0.25f;
        float attackCurve = 0.0f, decayCurve = 0.5f, releaseCurve = 0.5f;
    };

    void noteOn (bool legatoRetrigger = false) noexcept
    {
        // restart from the current level so retriggers do not click
        startLevel = legatoRetrigger ? level : level;
        stage = Stage::Attack; t = 0.0f;
    }
    void noteOff() noexcept
    {
        if (stage != Stage::Idle && stage != Stage::Release) { stage = Stage::Release; startLevel = level; t = 0.0f; }
    }
    void kill() noexcept     { stage = Stage::Idle; level = 0.0f; }
    void fastRelease() noexcept { noteOff(); fastReleaseActive = true; }

    bool isActive() const noexcept   { return stage != Stage::Idle; }
    bool isReleasing() const noexcept { return stage == Stage::Release; }
    Stage getStage() const noexcept  { return stage; }
    float getLevel() const noexcept  { return level; }

    /** Advance by dt seconds and return the new level. */
    float advance (const Settings& s, float dt) noexcept
    {
        switch (stage)
        {
            case Stage::Idle: level = 0.0f; break;
            case Stage::Attack:
                t += dt;
                if (s.attack <= 1.0e-4f || t >= s.attack) { level = 1.0f; stage = s.hold > 0.0f ? Stage::Hold : Stage::Decay; t = 0.0f; }
                else level = startLevel + (1.0f - startLevel) * shape (t / s.attack, -s.attackCurve);
                break;
            case Stage::Hold:
                t += dt; level = 1.0f;
                if (t >= s.hold) { stage = Stage::Decay; t = 0.0f; }
                break;
            case Stage::Decay:
                t += dt;
                if (s.decay <= 1.0e-4f || t >= s.decay) { level = s.sustain; stage = Stage::Sustain; }
                else level = 1.0f + (s.sustain - 1.0f) * shape (t / s.decay, s.decayCurve);
                break;
            case Stage::Sustain:
                // follow sustain changes smoothly
                level += (s.sustain - level) * juce::jmin (1.0f, dt * 60.0f);
                break;
            case Stage::Release:
            {
                t += dt;
                const float rel = fastReleaseActive ? 0.004f : s.release;
                if (rel <= 1.0e-4f || t >= rel) { level = 0.0f; stage = Stage::Idle; fastReleaseActive = false; }
                else level = startLevel * (1.0f - shape (t / rel, s.releaseCurve));
                break;
            }
        }
        return level;
    }

    /** curve > 0: fast start (exponential-like), curve < 0: slow start. */
    static float shape (float x, float curve) noexcept
    {
        x = juce::jlimit (0.0f, 1.0f, x);
        if (std::abs (curve) < 1.0e-3f) return x;
        const float k = curve * 6.0f;
        return (1.0f - std::exp (-k * x)) / (1.0f - std::exp (-k));
    }

private:
    Stage stage = Stage::Idle;
    float level = 0.0f, startLevel = 0.0f, t = 0.0f;
    bool fastReleaseActive = false;
};

} // namespace tessera
