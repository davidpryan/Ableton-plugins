#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/DreamEngine.h"

namespace dp
{
    // parameter ids
    namespace id
    {
        inline constexpr const char* mode = "mode";         inline constexpr const char* voices = "voices";
        inline constexpr const char* uniDetune = "uniDetune"; inline constexpr const char* spread = "spread";
        inline constexpr const char* glide = "glide";       inline constexpr const char* legato = "legato";
        inline constexpr const char* bend = "bend";         inline constexpr const char* drift = "drift";
        inline constexpr const char* range = "range";       inline constexpr const char* saw = "saw";
        inline constexpr const char* pulse = "pulse";       inline constexpr const char* sub = "sub";
        inline constexpr const char* noise = "noise";       inline constexpr const char* pw = "pw";
        inline constexpr const char* pwm = "pwm";           inline constexpr const char* tune = "tune";
        inline constexpr const char* lfoRate = "lfoRate";   inline constexpr const char* lfoDelay = "lfoDelay";
        inline constexpr const char* lfoWave = "lfoWave";   inline constexpr const char* lfoPitch = "lfoPitch";
        inline constexpr const char* lfoFilter = "lfoFilter"; inline constexpr const char* lfoAmp = "lfoAmp";
        inline constexpr const char* hpf = "hpf";           inline constexpr const char* cutoff = "cutoff";
        inline constexpr const char* res = "res";           inline constexpr const char* fenv = "fenv";
        inline constexpr const char* key = "key";           inline constexpr const char* velF = "velF";
        inline constexpr const char* drive = "drive";
        inline constexpr const char* fA = "fA"; inline constexpr const char* fD = "fD"; inline constexpr const char* fS = "fS"; inline constexpr const char* fR = "fR";
        inline constexpr const char* aA = "aA"; inline constexpr const char* aD = "aD"; inline constexpr const char* aS = "aS"; inline constexpr const char* aR = "aR";
        inline constexpr const char* vca = "vca";           inline constexpr const char* velA = "velA";
        inline constexpr const char* chorus = "chorus";     inline constexpr const char* chorusMix = "chorusMix";
        inline constexpr const char* arpOn = "arpOn";       inline constexpr const char* arpHold = "arpHold";
        inline constexpr const char* arpMode = "arpMode";   inline constexpr const char* arpRate = "arpRate";
        inline constexpr const char* arpOct = "arpOct";     inline constexpr const char* arpGate = "arpGate";
        inline constexpr const char* arpSwing = "arpSwing"; inline constexpr const char* volume = "volume";
        inline constexpr const char* oscModel = "oscModel"; inline constexpr const char* oscShape = "oscShape";
        inline constexpr const char* filterModel = "filterModel"; inline constexpr const char* fMorph = "fMorph";
        inline constexpr const char* os = "os";             inline constexpr const char* mpe = "mpe";
        inline constexpr const char* mpeBend = "mpeBend";   inline constexpr const char* mpePress = "mpePress";
        inline constexpr const char* mpeSlide = "mpeSlide";
        // 1.1 classic voice models (appended so 1.0 sessions and automation load unchanged)
        inline constexpr const char* vModel = "vModel";     inline constexpr const char* osc2Wave = "osc2Wave";
        inline constexpr const char* osc2Level = "osc2Level"; inline constexpr const char* osc2Semi = "osc2Semi";
        inline constexpr const char* osc2Fine = "osc2Fine"; inline constexpr const char* osc1Sync = "osc1Sync";
        inline constexpr const char* xmod = "xmod";         inline constexpr const char* modEnv = "modEnv";
        inline constexpr const char* vChar = "vChar";       inline constexpr const char* touch = "touch";
        inline constexpr const char* vintage = "vintage";
    }

    // Display text for the model-dependent Character control
    juce::String characterText (int voiceModel, float v);

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    // cached raw pointers to every parameter, in the order of the layout
    struct Raw
    {
        void attach (juce::AudioProcessorValueTreeState&);
        dream::Settings read() const;
        std::atomic<float> *mode, *voices, *uniDetune, *spread, *glide, *legato, *bend, *drift,
            *range, *saw, *pulse, *sub, *noise, *pw, *pwm, *tune,
            *lfoRate, *lfoDelay, *lfoWave, *lfoPitch, *lfoFilter, *lfoAmp, *hpf,
            *cutoff, *res, *fenv, *key, *velF, *drive, *fA, *fD, *fS, *fR, *aA, *aD, *aS, *aR, *vca, *velA,
            *chorus, *chorusMix, *arpOn, *arpHold, *arpMode, *arpRate, *arpOct, *arpGate, *arpSwing, *volume,
            *oscModel, *oscShape, *filterModel, *fMorph, *os, *mpe, *mpeBend, *mpePress, *mpeSlide,
            *vModel, *osc2Wave, *osc2Level, *osc2Semi, *osc2Fine, *osc1Sync, *xmod, *modEnv, *vChar, *touch, *vintage;
    };
}
