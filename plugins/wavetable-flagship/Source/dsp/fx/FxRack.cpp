#include "dsp/DspUtil.h"
#include "dsp/fx/FxRack.h"
#include "dsp/fx/Compressor.h"
#include "dsp/fx/Delay.h"
#include "dsp/fx/Distortion.h"
#include "dsp/fx/EqFilterLofi.h"
#include "dsp/fx/Flanger.h"
#include "dsp/fx/Hyper.h"
#include "dsp/fx/Reverb.h"

namespace tessera
{

juce::String fxName (FxType t)
{
    switch (t)
    {
        case FxType::Hyper:      return "Hyper";
        case FxType::Distortion: return "Distortion";
        case FxType::Flanger:    return "Flanger";
        case FxType::Phaser:     return "Phaser";
        case FxType::Chorus:     return "Chorus";
        case FxType::Delay:      return "Delay";
        case FxType::Compressor: return "Compressor";
        case FxType::Reverb:     return "Reverb";
        case FxType::EQ:         return "EQ";
        case FxType::Filter:     return "Filter";
        case FxType::LoFi:       return "Lo-Fi";
        default: break;
    }
    return {};
}

PID fxEnableParam (FxType t)
{
    switch (t)
    {
        case FxType::Hyper:      return PID::fxHyperOn;
        case FxType::Distortion: return PID::fxDistOn;
        case FxType::Flanger:    return PID::fxFlangerOn;
        case FxType::Phaser:     return PID::fxPhaserOn;
        case FxType::Chorus:     return PID::fxChorusOn;
        case FxType::Delay:      return PID::fxDelayOn;
        case FxType::Compressor: return PID::fxCompOn;
        case FxType::Reverb:     return PID::fxReverbOn;
        case FxType::EQ:         return PID::fxEqOn;
        case FxType::Filter:     return PID::fxFilterOn;
        case FxType::LoFi:       return PID::fxLofiOn;
        default: break;
    }
    return PID::fxHyperOn;
}

PID fxMixParam (FxType t)
{
    switch (t)
    {
        case FxType::Hyper:      return PID::fxHyperMix;
        case FxType::Distortion: return PID::fxDistMix;
        case FxType::Flanger:    return PID::fxFlangerMix;
        case FxType::Phaser:     return PID::fxPhaserMix;
        case FxType::Chorus:     return PID::fxChorusMix;
        case FxType::Delay:      return PID::fxDelayMix;
        case FxType::Compressor: return PID::fxCompMix;
        case FxType::Reverb:     return PID::fxReverbMix;
        case FxType::EQ:         return PID::fxEqOn;
        case FxType::Filter:     return PID::fxFilterMix;
        case FxType::LoFi:       return PID::fxLofiMix;
        default: break;
    }
    return PID::fxHyperMix;
}

//==============================================================================
namespace
{
    // Typed access to the two effects the rack treats specially.
    fx::DistortionEffect* asDist (Effect* e) { return static_cast<fx::DistortionEffect*> (e); }
    fx::CompressorEffect* asComp (Effect* e) { return static_cast<fx::CompressorEffect*> (e); }

    bool finiteBlock (const juce::AudioBuffer<float>& b, int n) noexcept
    {
        // Bit test, not "x * 0 == 0": the plug-in builds with -ffast-math / /fp:fast, which folds x * 0
        // to 0 and would make this check always pass, letting a NaN into an effect's feedback state.
        bool ok = true;
        for (int c = 0; c < 2; ++c)
        {
            const float* p = b.getReadPointer (c);
            for (int i = 0; i < n; ++i) ok &= isFiniteSafe (p[i]);
        }
        return ok;
    }

    void scrub (juce::AudioBuffer<float>& b, int n) noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            float* p = b.getWritePointer (c);
            for (int i = 0; i < n; ++i)
                if (! isFiniteSafe (p[i])) p[i] = 0.0f;
        }
    }
}

FxRack::FxRack()
{
    effects[(size_t) FxType::Hyper]      = std::make_unique<fx::HyperEffect>();
    effects[(size_t) FxType::Distortion] = std::make_unique<fx::DistortionEffect>();
    effects[(size_t) FxType::Flanger]    = std::make_unique<fx::FlangerEffect>();
    effects[(size_t) FxType::Phaser]     = std::make_unique<fx::PhaserEffect>();
    effects[(size_t) FxType::Chorus]     = std::make_unique<fx::ChorusEffect>();
    effects[(size_t) FxType::Delay]      = std::make_unique<fx::DelayEffect>();
    effects[(size_t) FxType::Compressor] = std::make_unique<fx::CompressorEffect>();
    effects[(size_t) FxType::Reverb]     = std::make_unique<fx::ReverbEffect>();
    effects[(size_t) FxType::EQ]         = std::make_unique<fx::EqEffect>();
    effects[(size_t) FxType::Filter]     = std::make_unique<fx::FilterEffect>();
    effects[(size_t) FxType::LoFi]       = std::make_unique<fx::LoFiEffect>();

    const auto def = defaultOrder();
    for (size_t i = 0; i < order.size(); ++i) order[i].store (def[i]);
}

FxRack::~FxRack() = default;

void FxRack::prepare (double sampleRate, int maxBlockSize)
{
    fadeStep = (float) (1.0 / (0.008 * sampleRate));   // 8 ms on/off crossfade
    for (auto& e : effects) e->prepare (sampleRate, maxBlockSize);
    reset();
}

void FxRack::reset()
{
    for (auto& e : effects) e->reset();
    wasEnabled.fill (false);
    fadeGain.fill (0.0f);
    compressorGainReductionDb.store (0.0f);
}

void FxRack::process (juce::AudioBuffer<float>& buffer, int numSamples, const float* values, const FxContext& ctx)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2 || numSamples <= 0) return;

    if (! finiteBlock (buffer, numSamples)) scrub (buffer, numSamples);   // never let upstream NaNs into the effect state

    const int distIdx = (int) FxType::Distortion;
    for (size_t slot = 0; slot < order.size(); ++slot)
    {
        const int t = order[slot].load();
        const auto type = (FxType) t;
        const bool on = values[idx (fxEnableParam (type))] >= 0.5f;
        Effect* e = effects[(size_t) t].get();

        auto& fade = fadeGain[(size_t) t];
        if (t == distIdx)
        {
            // Distortion carries the rack's constant latency (its dry path is delayed too), so it switches hard.
            if (! on) { wasEnabled[(size_t) t] = false; asDist (e)->processBypassed (buffer, 0, numSamples); continue; }
            if (! wasEnabled[(size_t) t]) { asDist (e)->resetKeepDelay(); wasEnabled[(size_t) t] = true; }
            fade = 1.0f;
        }
        else
        {
            if (! on && (! wasEnabled[(size_t) t] || fade <= 0.0f || numSamples > kMaxFadeBlock))
            {
                wasEnabled[(size_t) t] = false; fade = 0.0f;
                if (type == FxType::Compressor) compressorGainReductionDb.store (0.0f);
                continue;
            }
            if (on && ! wasEnabled[(size_t) t]) { e->reset(); wasEnabled[(size_t) t] = true; fade = 0.0f; }
            if (numSamples > kMaxFadeBlock) fade = 1.0f;
        }

        // switching on/off fades the effect in/out over a few ms instead of clicking (tails fade out too)
        const bool fading = on ? fade < 1.0f : true;
        float dryL[kMaxFadeBlock], dryR[kMaxFadeBlock];
        if (fading)
        {
            std::copy (buffer.getReadPointer (0), buffer.getReadPointer (0) + numSamples, dryL);
            std::copy (buffer.getReadPointer (1), buffer.getReadPointer (1) + numSamples, dryR);
        }

        e->process (buffer, 0, numSamples, values, ctx);

        if (fading)
        {
            float* l = buffer.getWritePointer (0);
            float* r = buffer.getWritePointer (1);
            const float step = on ? fadeStep : -fadeStep;
            for (int i = 0; i < numSamples; ++i)
            {
                fade = juce::jlimit (0.0f, 1.0f, fade + step);
                l[i] = dryL[i] + (l[i] - dryL[i]) * fade;
                r[i] = dryR[i] + (r[i] - dryR[i]) * fade;
            }
            if (! on && fade <= 0.0f) wasEnabled[(size_t) t] = false;
        }

        if (! finiteBlock (buffer, numSamples))
        {
            scrub (buffer, numSamples);
            e->reset();
        }
        if (type == FxType::Compressor) compressorGainReductionDb.store (asComp (e)->getGainReductionDb());
    }
}

//==============================================================================
FxRack::Order FxRack::defaultOrder()
{
    Order o {};
    for (int i = 0; i < kNumFx; ++i) o[(size_t) i] = i;
    return o;
}

void FxRack::setOrder (const Order& newOrder)
{
    std::array<bool, kNumFx> seen {};
    for (int v : newOrder)
    {
        if (v < 0 || v >= kNumFx || seen[(size_t) v]) return;   // not a permutation: ignore
        seen[(size_t) v] = true;
    }
    bool changed = false;
    for (size_t i = 0; i < order.size(); ++i)
        if (order[i].load() != newOrder[i]) { order[i].store (newOrder[i]); changed = true; }
    if (changed) ++version;
}

FxRack::Order FxRack::getOrder() const
{
    Order o {};
    for (size_t i = 0; i < order.size(); ++i) o[i] = order[i].load();
    return o;
}

void FxRack::moveEffect (FxType type, int newIndex)
{
    auto cur = getOrder();
    std::vector<int> v (cur.begin(), cur.end());
    v.erase (std::remove (v.begin(), v.end(), (int) type), v.end());
    v.insert (v.begin() + juce::jlimit (0, (int) v.size(), newIndex), (int) type);
    Order o {};
    std::copy (v.begin(), v.end(), o.begin());
    setOrder (o);
}

juce::ValueTree FxRack::toValueTree() const
{
    juce::ValueTree tree ("FxRack");
    juce::StringArray parts;
    for (int v : getOrder()) parts.add (juce::String (v));
    tree.setProperty ("order", parts.joinIntoString (","), nullptr);
    return tree;
}

void FxRack::fromValueTree (const juce::ValueTree& tree)
{
    if (! tree.isValid()) return;
    const auto tokens = juce::StringArray::fromTokens (tree.getProperty ("order").toString(), ",", "");
    if (tokens.size() != kNumFx) return;
    Order o {};
    for (int i = 0; i < kNumFx; ++i) o[(size_t) i] = tokens[i].getIntValue();
    setOrder (o);
}

int FxRack::getLatencySamples() const
{
    return effects[(size_t) FxType::Distortion]->getLatencySamples();
}

double FxRack::getTailSeconds() const
{
    double t = 0.0;
    for (auto& e : effects) t = std::max (t, e->getTailSeconds());
    return t;
}

} // namespace tessera
