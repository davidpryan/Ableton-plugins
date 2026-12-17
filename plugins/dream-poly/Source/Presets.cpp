#include "Presets.h"
#include "Params.h"

namespace dp
{
using namespace id;

// Choices: mode 0 Poly 1 Unison 2 Mono | range 0 16' 1 8' 2 4' | lfoWave 0 Tri 1 Sine 2 Sq 3 S&H 4 Ramp
// hpf 0 Boost 1 Flat 2 250 3 700 | chorus 0 Off 1 I 2 II 3 I+II | arpMode 0 Up 1 Down 2 UpDn 3 Rnd 4 AsPl 5 Chord
// arpRate 0 1/4 1/8 1/8T 1/16 1/16T 1/32
// 1.1: vModel 0 Dream 1 Jupiter 2 Prophet 3 OB 4 CS | osc2Wave 0 Saw 1 Pulse 2 Tri 3 Sine 4 Noise
const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> bank = {
        // ----- Pads -----
        { "Warm Dream Pad", "Pad", { { saw, .7f }, { pulse, .5f }, { pwm, .6f }, { lfoRate, .35f }, { sub, .2f }, { cutoff, 1800 }, { res, .15f }, { fenv, .25f },
            { fA, .9f }, { fD, 1.5f }, { fS, .5f }, { fR, 1.6f }, { aA, .7f }, { aD, 1 }, { aS, .85f }, { aR, 1.8f }, { chorus, 2 }, { chorusMix, .65f } } },
        { "Juno Strings", "Pad", { { saw, 1 }, { pulse, .2f }, { sub, 0 }, { cutoff, 5200 }, { res, .05f }, { fenv, 0 }, { key, .4f }, { aA, .35f }, { aD, .8f }, { aS, .9f }, { aR, .9f },
            { lfoRate, 5.f }, { lfoPitch, .08f }, { lfoDelay, 1.2f }, { chorus, 3 }, { chorusMix, .55f }, { uniDetune, 10 } } },
        { "Glass Cathedral", "Pad", { { saw, .3f }, { pulse, .8f }, { pw, .3f }, { pwm, .8f }, { lfoRate, .2f }, { range, 2 }, { sub, 0 }, { cutoff, 7500 }, { res, .3f }, { fenv, .2f },
            { fA, 1.4f }, { fD, 2 }, { fS, .6f }, { fR, 2.5f }, { aA, 1.2f }, { aD, 1.5f }, { aS, .9f }, { aR, 3 }, { chorus, 2 }, { chorusMix, .7f } } },
        { "Slow Ocean", "Pad", { { saw, .9f }, { sub, .5f }, { cutoff, 700 }, { res, .35f }, { fenv, .6f }, { lfoRate, .12f }, { lfoFilter, 1.2f }, { lfoWave, 1 },
            { fA, 2.5f }, { fD, 3 }, { fS, .3f }, { fR, 3 }, { aA, 1.8f }, { aD, 2 }, { aS, .9f }, { aR, 3.5f }, { chorus, 2 }, { drift, .6f } } },
        { "Tape Choir", "Pad", { { saw, .6f }, { pulse, .6f }, { pw, .38f }, { pwm, .35f }, { lfoRate, 4.5f }, { lfoPitch, .15f }, { lfoDelay, .9f }, { cutoff, 1400 }, { res, .45f },
            { fenv, .3f }, { key, .8f }, { fA, .5f }, { fS, .55f }, { aA, .55f }, { aS, .9f }, { aR, 1.4f }, { chorus, 1 }, { chorusMix, .6f }, { hpf, 2 } } },
        { "Moonlit Haze", "Pad", { { saw, .5f }, { pulse, .5f }, { pwm, 1 }, { lfoRate, .5f }, { sub, .35f }, { cutoff, 2400 }, { res, .1f }, { fenv, 0 }, { aA, 1 }, { aS, 1 }, { aR, 2.2f },
            { chorus, 3 }, { chorusMix, .5f }, { drift, .5f } } },
        { "Soft Focus", "Pad", { { saw, .4f }, { pulse, .5f }, { pw, .45f }, { cutoff, 1100 }, { res, .1f }, { fenv, .15f }, { fA, 1.5f }, { fS, .6f }, { aA, .9f }, { aS, 1 }, { aR, 1.4f }, { chorus, 2 }, { chorusMix, .5f } } },
        { "Evolving Sweep", "Pad", { { saw, 1 }, { sub, .2f }, { cutoff, 400 }, { res, .4f }, { fenv, .9f }, { fA, 3.5f }, { fD, 4 }, { fS, .4f }, { fR, 3 }, { aA, 1.4f }, { aS, .9f }, { aR, 2.5f },
            { chorus, 3 }, { chorusMix, .45f }, { uniDetune, 8 } } },
        { "Hushed Voices", "Pad", { { saw, .3f }, { pulse, .7f }, { pw, .25f }, { pwm, .5f }, { lfoRate, .8f }, { cutoff, 900 }, { res, .55f }, { fenv, .1f }, { key, .7f },
            { aA, .8f }, { aS, .9f }, { aR, 1.2f }, { chorus, 2 }, { chorusMix, .55f }, { hpf, 2 } } },
        { "Lush 80s Wash", "Pad", { { saw, 1 }, { pulse, .4f }, { pwm, .4f }, { lfoRate, .3f }, { cutoff, 3000 }, { res, .2f }, { fenv, .3f }, { fA, .6f }, { fD, 2 }, { fS, .5f },
            { aA, .5f }, { aS, 1 }, { aR, 2.5f }, { chorus, 3 }, { chorusMix, .75f }, { mode, 1 }, { voices, 4 }, { uniDetune, 14 }, { spread, .9f } } },

        // ----- Keys -----
        { "Classic Poly Keys", "Keys", { { saw, .6f }, { pulse, .5f }, { cutoff, 2800 }, { res, .15f }, { fenv, .35f }, { key, .6f }, { fD, .5f }, { fS, .2f }, { aA, .004f }, { aD, .7f }, { aS, .5f }, { aR, .35f }, { chorus, 1 } } },
        { "Soft E-Piano", "Keys", { { saw, 0 }, { pulse, 1 }, { pw, .5f }, { sub, .3f }, { cutoff, 1600 }, { res, .1f }, { fenv, .25f }, { key, .7f }, { velF, .6f }, { fD, .9f }, { fS, .15f },
            { aA, .003f }, { aD, 1.6f }, { aS, .25f }, { aR, .5f }, { velA, .8f }, { chorus, 2 }, { chorusMix, .45f } } },
        { "Square Organ", "Keys", { { saw, 0 }, { pulse, 1 }, { pw, .5f }, { sub, .8f }, { range, 1 }, { cutoff, 3400 }, { res, 0 }, { fenv, 0 }, { key, .5f }, { aA, .005f }, { aS, 1 }, { aR, .08f }, { vca, 1 }, { chorus, 3 }, { chorusMix, .4f } } },
        { "Dream Clav", "Keys", { { saw, .3f }, { pulse, 1 }, { pw, .2f }, { cutoff, 900 }, { res, .35f }, { fenv, .6f }, { key, 1 }, { fD, .18f }, { fS, 0 }, { aA, .002f }, { aD, .25f }, { aS, .0f }, { aR, .12f }, { hpf, 2 }, { chorus, 0 } } },
        { "Honky Bell Keys", "Keys", { { saw, .2f }, { pulse, .9f }, { pw, .12f }, { range, 2 }, { cutoff, 5000 }, { res, .25f }, { fenv, .3f }, { key, .8f }, { fD, .8f }, { fS, .1f },
            { aA, .002f }, { aD, 1.8f }, { aS, 0 }, { aR, .9f }, { chorus, 2 }, { chorusMix, .5f } } },
        { "Warm Rhodes-ish", "Keys", { { saw, 0 }, { pulse, .8f }, { pw, .5f }, { sub, .5f }, { cutoff, 1100 }, { res, .05f }, { fenv, .2f }, { velF, .7f }, { fD, 1.2f }, { fS, .1f }, { aA, .003f }, { aD, 2.2f }, { aS, .15f }, { aR, .6f }, { velA, .85f }, { chorus, 1 }, { chorusMix, .55f } } },
        { "Stab Chord", "Keys", { { saw, 1 }, { pulse, .5f }, { cutoff, 1600 }, { res, .3f }, { fenv, .7f }, { fD, .25f }, { fS, 0 }, { aA, .002f }, { aD, .3f }, { aS, 0 }, { aR, .2f }, { chorus, 3 }, { hpf, 2 } } },

        // ----- Brass -----
        { "Poly Brass", "Brass", { { saw, 1 }, { pulse, .3f }, { sub, .2f }, { cutoff, 900 }, { res, .12f }, { fenv, .65f }, { fA, .09f }, { fD, .6f }, { fS, .6f }, { fR, .25f },
            { aA, .03f }, { aD, .4f }, { aS, .9f }, { aR, .2f }, { velF, .5f }, { chorus, 1 }, { uniDetune, 6 } } },
        { "Synth Horns", "Brass", { { saw, .9f }, { pulse, .6f }, { pw, .4f }, { cutoff, 1100 }, { res, .15f }, { fenv, .7f }, { fA, .12f }, { fD, .5f }, { fS, .7f },
            { aA, .05f }, { aS, 1 }, { aR, .25f }, { chorus, 3 }, { chorusMix, .35f } } },
        { "Octave Brass Stab", "Brass", { { saw, 1 }, { range, 1 }, { sub, .6f }, { cutoff, 700 }, { res, .2f }, { fenv, .85f }, { fA, .01f }, { fD, .3f }, { fS, .2f }, { aA, .008f }, { aD, .5f }, { aS, .6f }, { aR, .18f }, { chorus, 1 } } },
        { "Fanfare", "Brass", { { saw, 1 }, { pulse, .4f }, { pw, .45f }, { cutoff, 1500 }, { res, .1f }, { fenv, .6f }, { fA, .08f }, { fS, .7f }, { aA, .04f }, { aS, 1 }, { aR, .4f }, { lfoRate, 5.5f }, { lfoPitch, .1f }, { lfoDelay, .8f }, { chorus, 2 }, { chorusMix, .45f } } },

        // ----- Bass -----
        { "Sub Pump Bass", "Bass", { { mode, 2 }, { voices, 1 }, { range, 0 }, { saw, .4f }, { pulse, .4f }, { sub, 1 }, { cutoff, 380 }, { res, .25f }, { fenv, .5f }, { fD, .25f }, { fS, .2f },
            { aA, .003f }, { aD, .4f }, { aS, .9f }, { aR, .1f }, { chorus, 0 }, { hpf, 0 } } },
        { "Resonant Acid-ish", "Bass", { { mode, 2 }, { range, 0 }, { saw, 1 }, { sub, .3f }, { cutoff, 300 }, { res, .75f }, { fenv, .8f }, { fD, .2f }, { fS, 0 }, { aA, .002f }, { aD, .3f }, { aS, .7f }, { aR, .08f }, { drive, .5f }, { glide, .06f }, { chorus, 0 } } },
        { "Round Bass", "Bass", { { mode, 2 }, { range, 0 }, { saw, .3f }, { pulse, .6f }, { pw, .5f }, { sub, .8f }, { cutoff, 500 }, { res, .1f }, { fenv, .3f }, { key, .7f }, { fD, .3f }, { fS, .3f }, { aA, .004f }, { aS, 1 }, { aR, .15f }, { chorus, 0 }, { hpf, 0 } } },
        { "Wobble Bass", "Bass", { { mode, 2 }, { range, 0 }, { saw, 1 }, { sub, .6f }, { cutoff, 450 }, { res, .5f }, { fenv, .2f }, { lfoRate, 2.5f }, { lfoWave, 1 }, { lfoFilter, 2.2f }, { aA, .004f }, { aS, 1 }, { aR, .15f }, { drive, .4f }, { chorus, 0 } } },
        { "Poly Bass Stack", "Bass", { { range, 0 }, { saw, .9f }, { pulse, .3f }, { sub, .7f }, { cutoff, 650 }, { res, .2f }, { fenv, .45f }, { fD, .35f }, { fS, .25f }, { aA, .003f }, { aD, .5f }, { aS, .8f }, { aR, .2f }, { chorus, 1 }, { chorusMix, .3f } } },

        // ----- Leads -----
        { "Dreamy Lead", "Lead", { { mode, 2 }, { saw, .8f }, { pulse, .4f }, { pwm, .4f }, { lfoRate, 5.f }, { lfoPitch, .12f }, { lfoDelay, .5f }, { cutoff, 2800 }, { res, .25f }, { fenv, .4f },
            { fA, .02f }, { fD, .6f }, { fS, .6f }, { aA, .01f }, { aS, 1 }, { aR, .35f }, { glide, .08f }, { chorus, 2 }, { chorusMix, .55f } } },
        { "Supersaw-ish Unison", "Lead", { { mode, 1 }, { voices, 8 }, { uniDetune, 22 }, { spread, 1 }, { saw, 1 }, { sub, .1f }, { cutoff, 5200 }, { res, .1f }, { fenv, .3f }, { fD, .5f }, { fS, .6f },
            { aA, .01f }, { aS, 1 }, { aR, .4f }, { chorus, 1 }, { chorusMix, .4f } } },
        { "Sync-ish Scream", "Lead", { { mode, 2 }, { saw, .6f }, { pulse, .7f }, { pw, .15f }, { pwm, .6f }, { lfoRate, 6 }, { cutoff, 3200 }, { res, .5f }, { fenv, .5f }, { key, 1 }, { drive, .6f }, { aA, .005f }, { aS, 1 }, { aR, .25f }, { chorus, 3 }, { chorusMix, .3f } } },
        { "Soft Whistle", "Lead", { { mode, 2 }, { range, 2 }, { saw, 0 }, { pulse, 0 }, { sub, 1 }, { noise, .05f }, { cutoff, 4200 }, { res, .1f }, { fenv, 0 }, { lfoRate, 5.5f }, { lfoPitch, .25f }, { lfoDelay, 1 },
            { aA, .06f }, { aS, 1 }, { aR, .4f }, { glide, .1f }, { chorus, 2 }, { chorusMix, .35f } } },
        { "Hoover Thing", "Lead", { { mode, 1 }, { voices, 6 }, { uniDetune, 40 }, { spread, 1 }, { saw, .8f }, { pulse, .8f }, { pwm, 1 }, { lfoRate, 1.2f }, { sub, .5f }, { cutoff, 1800 }, { res, .35f }, { fenv, .3f },
            { aA, .02f }, { aS, 1 }, { aR, .5f }, { chorus, 3 }, { chorusMix, .7f }, { glide, .12f } } },
        { "Pulse Lead", "Lead", { { mode, 2 }, { saw, 0 }, { pulse, 1 }, { pw, .3f }, { pwm, .3f }, { lfoRate, 4 }, { cutoff, 3600 }, { res, .15f }, { fenv, .3f }, { key, .8f }, { aA, .004f }, { aS, 1 }, { aR, .2f }, { chorus, 1 } } },

        // ----- Plucks -----
        { "Glass Pluck", "Pluck", { { saw, .3f }, { pulse, .8f }, { pw, .35f }, { range, 2 }, { cutoff, 1800 }, { res, .3f }, { fenv, .6f }, { key, 1 }, { fD, .3f }, { fS, 0 }, { aA, .002f }, { aD, .5f }, { aS, 0 }, { aR, .4f }, { chorus, 2 }, { chorusMix, .5f } } },
        { "Analog Pluck", "Pluck", { { saw, 1 }, { cutoff, 600 }, { res, .35f }, { fenv, .8f }, { key, .8f }, { fD, .2f }, { fS, 0 }, { aA, .002f }, { aD, .35f }, { aS, 0 }, { aR, .2f }, { chorus, 1 } } },
        { "Pizzicato Poly", "Pluck", { { saw, .6f }, { pulse, .4f }, { cutoff, 1100 }, { res, .15f }, { fenv, .5f }, { key, .9f }, { fD, .15f }, { fS, 0 }, { aA, .001f }, { aD, .22f }, { aS, 0 }, { aR, .15f }, { chorus, 0 } } },
        { "Marimba Dream", "Pluck", { { saw, 0 }, { pulse, 0 }, { sub, 1 }, { range, 2 }, { noise, .04f }, { cutoff, 2200 }, { res, .2f }, { fenv, .4f }, { key, 1 }, { fD, .2f }, { fS, 0 }, { aA, .001f }, { aD, .6f }, { aS, 0 }, { aR, .4f }, { chorus, 2 }, { chorusMix, .35f } } },
        { "Harp Gliss", "Pluck", { { saw, .5f }, { pulse, .5f }, { pw, .4f }, { cutoff, 2600 }, { res, .1f }, { fenv, .3f }, { key, 1 }, { fD, .5f }, { fS, 0 }, { aA, .002f }, { aD, 1.4f }, { aS, 0 }, { aR, 1 }, { chorus, 2 }, { chorusMix, .6f } } },

        // ----- Arp / Sequence -----
        { "Moonlight Arp", "Arp", { { arpOn, 1 }, { arpMode, 0 }, { arpRate, 3 }, { arpOct, 2 }, { arpGate, .5f }, { saw, .6f }, { pulse, .5f }, { cutoff, 1700 }, { res, .3f }, { fenv, .5f },
            { fD, .25f }, { fS, .1f }, { aA, .002f }, { aD, .3f }, { aS, .3f }, { aR, .25f }, { chorus, 2 }, { chorusMix, .55f } } },
        { "Pulse Runner", "Arp", { { arpOn, 1 }, { arpMode, 2 }, { arpRate, 3 }, { arpOct, 3 }, { arpGate, .4f }, { saw, 0 }, { pulse, 1 }, { pw, .3f }, { cutoff, 1500 }, { res, .35f }, { fenv, .6f },
            { fD, .15f }, { fS, 0 }, { aA, .001f }, { aD, .2f }, { aS, 0 }, { aR, .12f }, { chorus, 1 } } },
        { "Chord Throb", "Arp", { { arpOn, 1 }, { arpMode, 5 }, { arpRate, 1 }, { arpGate, .35f }, { saw, 1 }, { pulse, .3f }, { cutoff, 1400 }, { res, .2f }, { fenv, .7f }, { fD, .2f }, { fS, 0 }, { aD, .3f }, { aS, .5f }, { chorus, 3 } } },
        { "Triplet Cascade", "Arp", { { arpOn, 1 }, { arpMode, 1 }, { arpRate, 4 }, { arpOct, 2 }, { arpGate, .7f }, { saw, .5f }, { pulse, .6f }, { cutoff, 2400 }, { res, .25f }, { fenv, .4f }, { fD, .3f }, { fS, .2f }, { aA, .002f }, { aD, .4f }, { aS, .2f }, { aR, .5f }, { chorus, 2 }, { chorusMix, .6f } } },
        { "Random Fairy Dust", "Arp", { { arpOn, 1 }, { arpMode, 3 }, { arpRate, 5 }, { arpOct, 3 }, { arpGate, .5f }, { range, 2 }, { saw, .3f }, { pulse, .7f }, { pw, .25f }, { cutoff, 3500 }, { res, .2f }, { fenv, .3f }, { fD, .15f }, { fS, 0 }, { aD, .25f }, { aS, 0 }, { aR, .4f }, { chorus, 2 }, { chorusMix, .7f } } },
        { "Swung Bounce", "Arp", { { arpOn, 1 }, { arpMode, 0 }, { arpRate, 1 }, { arpSwing, .3f }, { arpOct, 1 }, { arpGate, .5f }, { saw, 1 }, { sub, .4f }, { cutoff, 800 }, { res, .3f }, { fenv, .7f }, { fD, .18f }, { fS, 0 }, { aD, .22f }, { aS, 0 }, { aR, .1f }, { chorus, 1 } } },

        // ----- FX / Special -----
        { "Sci-Fi Sample&Hold", "FX", { { saw, .6f }, { pulse, .6f }, { lfoWave, 3 }, { lfoRate, 8 }, { lfoFilter, 2.5f }, { lfoPitch, 3 }, { cutoff, 1400 }, { res, .5f }, { fenv, .2f }, { aA, .01f }, { aS, 1 }, { aR, 1 }, { chorus, 3 }, { chorusMix, .5f }, { noise, .1f } } },
        { "Tidal Noise", "FX", { { saw, 0 }, { sub, 0 }, { noise, 1 }, { cutoff, 900 }, { res, .5f }, { fenv, .7f }, { lfoRate, .2f }, { lfoWave, 1 }, { lfoFilter, 1.5f }, { fA, 3 }, { fD, 3 }, { fS, .4f }, { fR, 3 }, { aA, 2.5f }, { aS, 1 }, { aR, 3 }, { chorus, 2 } } },
        { "Tremolo Ghost", "FX", { { saw, .5f }, { pulse, .5f }, { pwm, .5f }, { lfoRate, 6 }, { lfoWave, 1 }, { lfoAmp, .8f }, { cutoff, 1300 }, { res, .3f }, { fenv, .2f }, { aA, .4f }, { aS, 1 }, { aR, 1.5f }, { chorus, 2 }, { chorusMix, .7f }, { drift, .8f } } },
        { "Detuned Radio", "FX", { { saw, 1 }, { pulse, .5f }, { drift, 1 }, { mode, 1 }, { voices, 3 }, { uniDetune, 35 }, { cutoff, 1000 }, { res, .45f }, { hpf, 3 }, { aA, .1f }, { aS, 1 }, { aR, .6f }, { chorus, 3 }, { chorusMix, .6f }, { noise, .08f } } },
        { "Riser Sweep", "FX", { { saw, 1 }, { noise, .3f }, { cutoff, 150 }, { res, .5f }, { fenv, 1 }, { fA, 4.5f }, { fD, 5 }, { fS, 1 }, { fR, 2 }, { aA, 3 }, { aS, 1 }, { aR, 2 }, { chorus, 3 }, { mode, 1 }, { uniDetune, 20 } } },
        { "Drift Machine", "FX", { { saw, .7f }, { pulse, .5f }, { pwm, 1 }, { lfoRate, .18f }, { lfoWave, 3 }, { lfoPitch, .5f }, { lfoFilter, 1 }, { drift, 1 }, { cutoff, 1500 }, { res, .3f }, { aA, .6f }, { aS, 1 }, { aR, 2 }, { chorus, 2 } } },
        // ----- Models / MPE -----
        { "Sync Scream Lead", "Lead", { { oscModel, 2 }, { oscShape, .45f }, { mode, 2 }, { saw, 1 }, { sub, 0 }, { cutoff, 4500 }, { res, .2f }, { fenv, .4f }, { fD, .5f }, { fS, .6f },
            { lfoRate, 5.f }, { lfoPitch, .1f }, { lfoDelay, .6f }, { aA, .005f }, { aS, 1 }, { aR, .3f }, { glide, .05f }, { chorus, 3 }, { chorusMix, .35f } } },
        { "FM Glass Bell", "Keys", { { oscModel, 3 }, { oscShape, .55f }, { range, 2 }, { saw, .9f }, { sub, 0 }, { cutoff, 9000 }, { res, 0 }, { fenv, 0 }, { aA, .002f }, { aD, 1.8f }, { aS, 0 }, { aR, 1.2f }, { chorus, 2 }, { chorusMix, .5f } } },
        { "FM Dream Pad", "Pad", { { oscModel, 3 }, { oscShape, .25f }, { saw, .8f }, { pulse, .15f }, { cutoff, 3200 }, { res, .1f }, { fenv, .2f }, { lfoRate, .3f }, { lfoPitch, .05f }, { aA, 1 }, { aS, .9f }, { aR, 2 }, { chorus, 3 }, { chorusMix, .6f } } },
        { "VCO Brass Section", "Brass", { { oscModel, 1 }, { oscShape, .25f }, { saw, 1 }, { pulse, .3f }, { drift, .7f }, { cutoff, 800 }, { res, .15f }, { fenv, .7f }, { fA, .1f }, { fD, .5f }, { fS, .65f }, { aA, .05f }, { aS, 1 }, { aR, .25f }, { chorus, 1 } } },
        { "Thick DCO Pad", "Pad", { { oscModel, 0 }, { oscShape, .6f }, { saw, .6f }, { pulse, .3f }, { cutoff, 2200 }, { res, .1f }, { fenv, .3f }, { fA, .8f }, { aA, .6f }, { aS, 1 }, { aR, 1.6f }, { chorus, 2 }, { chorusMix, .6f }, { drift, .5f } } },
        { "Diode Acid Line", "Bass", { { filterModel, 1 }, { mode, 2 }, { range, 0 }, { saw, 1 }, { cutoff, 350 }, { res, .7f }, { fenv, .85f }, { fD, .22f }, { fS, 0 }, { aA, .002f }, { aD, .3f }, { aS, .8f }, { aR, .08f }, { drive, .6f }, { glide, .05f }, { chorus, 0 } } },
        { "SVF Band Sweep", "Pad", { { filterModel, 3 }, { fMorph, .5f }, { saw, 1 }, { sub, .2f }, { cutoff, 600 }, { res, .55f }, { fenv, .8f }, { fA, 2.5f }, { fD, 3 }, { fS, .4f }, { fR, 3 }, { aA, 1.2f }, { aS, 1 }, { aR, 2.5f }, { chorus, 3 }, { chorusMix, .5f } } },
        { "MS-20 Screamer", "Lead", { { filterModel, 4 }, { mode, 2 }, { saw, .7f }, { pulse, .6f }, { cutoff, 1800 }, { res, .75f }, { fenv, .5f }, { fD, .4f }, { fS, .3f }, { drive, .5f }, { aA, .004f }, { aS, 1 }, { aR, .2f }, { chorus, 1 } } },
        { "OTA Pluck 12", "Pluck", { { filterModel, 2 }, { saw, 1 }, { cutoff, 700 }, { res, .5f }, { fenv, .8f }, { key, .9f }, { fD, .18f }, { fS, 0 }, { aA, .001f }, { aD, .35f }, { aS, 0 }, { aR, .2f }, { chorus, 2 }, { chorusMix, .4f } } },
        { "MPE Glass Strings", "Pad", { { mpe, 1 }, { mpeBend, 48 }, { mpePress, 2 }, { mpeSlide, 1.5f }, { saw, .8f }, { pulse, .3f }, { cutoff, 1400 }, { res, .2f }, { fenv, .2f }, { aA, .3f }, { aS, 1 }, { aR, 1.2f }, { chorus, 3 }, { chorusMix, .5f } } },
        { "MPE Expressive Lead", "Lead", { { mpe, 1 }, { mpePress, 2.5f }, { mpeSlide, 2 }, { saw, .8f }, { pulse, .4f }, { pwm, .3f }, { cutoff, 1500 }, { res, .3f }, { fenv, .3f }, { aA, .01f }, { aS, 1 }, { aR, .4f }, { chorus, 2 }, { chorusMix, .4f } } },
        { "Init Saw", "Init", { { saw, 1 }, { sub, 0 }, { cutoff, 8000 }, { res, 0 }, { fenv, 0 }, { aA, .003f }, { aD, .3f }, { aS, 1 }, { aR, .2f }, { chorus, 0 } } },
        { "Init Chorus Poly", "Init", { { saw, .8f }, { pulse, .4f }, { sub, .3f }, { cutoff, 3500 }, { res, .15f }, { fenv, .3f }, { chorus, 1 } } },

        // ----- 1.1 classic voice models (appended so 1.0 program numbers stay the same) -----
        // vModel 1 Jupiter 2 Prophet 3 OB 4 CS | osc2Wave 0 Saw 1 Pulse 2 Tri 3 Sine 4 Noise
        { "JP Brass", "Jupiter", { { vModel, 1 }, { saw, 1 }, { sub, 0 }, { osc2Level, .8f }, { osc2Fine, 9 }, { cutoff, 700 }, { res, .1f }, { fenv, .6f }, { fA, .15f }, { fD, .8f }, { fS, .5f },
            { aA, .06f }, { aS, .9f }, { aR, .35f }, { vChar, 1 }, { chorus, 0 }, { vintage, .3f } } },
        { "JP Sync Sweep", "Jupiter", { { vModel, 1 }, { mode, 2 }, { osc1Sync, 1 }, { osc2Level, 0 }, { modEnv, .5f }, { saw, 1 }, { sub, 0 }, { cutoff, 3500 }, { res, .2f }, { fenv, .2f },
            { fA, .001f }, { fD, 1.2f }, { fS, 0 }, { aA, .003f }, { aS, 1 }, { aR, .3f }, { vChar, 1 }, { glide, .05f }, { chorus, 0 } } },
        { "JP Cross-Mod Bell", "Jupiter", { { vModel, 1 }, { xmod, .45f }, { osc2Wave, 3 }, { osc2Semi, 19 }, { osc2Fine, 0 }, { osc2Level, 0 }, { saw, 0 }, { pulse, .8f }, { sub, 0 },
            { cutoff, 6000 }, { res, .05f }, { fenv, .3f }, { fD, .8f }, { fS, 0 }, { aA, .002f }, { aD, 2.2f }, { aS, 0 }, { aR, 1.5f }, { vChar, 1 }, { chorus, 2 }, { chorusMix, .3f } } },
        { "JP Unison Lead", "Jupiter", { { vModel, 1 }, { mode, 1 }, { voices, 8 }, { uniDetune, 18 }, { spread, .9f }, { saw, 1 }, { sub, 0 }, { osc2Level, .7f }, { osc2Semi, -12 },
            { cutoff, 2800 }, { res, .25f }, { fenv, .35f }, { fD, .6f }, { fS, .5f }, { vChar, 1 }, { aS, 1 }, { aR, .35f }, { chorus, 0 }, { glide, .04f } } },
        { "JP 12 dB Strings", "Jupiter", { { vModel, 1 }, { vChar, 0 }, { saw, 1 }, { pulse, .3f }, { sub, 0 }, { osc2Level, .6f }, { osc2Fine, 12 }, { pwm, .4f }, { lfoRate, .6f },
            { cutoff, 3800 }, { res, .25f }, { fenv, .1f }, { aA, .5f }, { aS, .9f }, { aR, 1.4f }, { chorus, 2 }, { chorusMix, .5f }, { hpf, 2 } } },

        { "Prophet Brass", "Prophet", { { vModel, 2 }, { saw, 1 }, { sub, 0 }, { osc2Level, .8f }, { osc2Fine, 6 }, { cutoff, 650 }, { res, .15f }, { fenv, .55f }, { fA, .08f }, { fD, .9f },
            { fS, .55f }, { aA, .04f }, { aS, .9f }, { aR, .3f }, { chorus, 0 }, { drift, .4f } } },
        { "Prophet Sync Lead", "Prophet", { { vModel, 2 }, { mode, 2 }, { osc1Sync, 1 }, { modEnv, .55f }, { vChar, 0 }, { osc2Level, 0 }, { saw, 1 }, { pulse, .3f }, { sub, 0 },
            { fA, .001f }, { fD, 1.5f }, { fS, .1f }, { fenv, .25f }, { cutoff, 2500 }, { res, .2f }, { aS, 1 }, { aR, .3f }, { glide, .06f }, { chorus, 0 } } },
        { "Poly-Mod Bell", "Prophet", { { vModel, 2 }, { xmod, .55f }, { osc2Semi, 7 }, { osc2Fine, 0 }, { osc2Level, 0 }, { vChar, 0 }, { saw, .9f }, { sub, 0 }, { cutoff, 5000 },
            { fenv, .2f }, { fD, .8f }, { fS, 0 }, { aA, .002f }, { aD, 1.6f }, { aS, 0 }, { aR, 1.2f }, { chorus, 0 } } },
        { "Poly-Mod Growl Bass", "Prophet", { { vModel, 2 }, { xmod, .5f }, { vChar, 1 }, { osc2Wave, 2 }, { osc2Semi, -12 }, { osc2Fine, 0 }, { osc2Level, .4f }, { mode, 2 }, { range, 0 },
            { saw, 1 }, { sub, .3f }, { cutoff, 400 }, { res, .45f }, { fenv, .5f }, { fD, .3f }, { fS, .3f }, { aA, .002f }, { aS, 1 }, { aR, .15f }, { chorus, 0 } } },
        { "Poly-Mod PWM Strings", "Prophet", { { vModel, 2 }, { vChar, .5f }, { modEnv, .3f }, { saw, .3f }, { pulse, .8f }, { pwm, .5f }, { lfoRate, .8f }, { sub, 0 }, { osc2Level, .5f },
            { osc2Fine, 8 }, { cutoff, 3000 }, { res, .1f }, { fenv, .15f }, { fA, .6f }, { fD, 2 }, { aA, .45f }, { aS, .95f }, { aR, 1.2f }, { chorus, 2 }, { chorusMix, .4f } } },

        { "OB Jump Brass", "OB", { { vModel, 3 }, { saw, 1 }, { sub, 0 }, { osc2Level, .9f }, { osc2Fine, 10 }, { cutoff, 900 }, { res, .2f }, { fenv, .55f }, { fA, .02f }, { fD, .6f },
            { fS, .45f }, { aA, .01f }, { aS, .95f }, { aR, .3f }, { vChar, 0 }, { vintage, .5f }, { chorus, 0 }, { drift, .5f } } },
        { "OB Big Pad", "OB", { { vModel, 3 }, { saw, 1 }, { pulse, .3f }, { pwm, .4f }, { lfoRate, .4f }, { sub, 0 }, { osc2Level, .9f }, { osc2Fine, 14 }, { cutoff, 1800 }, { res, .2f },
            { fenv, .25f }, { fA, 1 }, { fD, 2 }, { fS, .5f }, { aA, .9f }, { aS, .9f }, { aR, 2.2f }, { vChar, 0 }, { vintage, .6f }, { chorus, 1 }, { chorusMix, .35f }, { drift, .6f } } },
        { "SEM Notch Sweep", "OB", { { vModel, 3 }, { vChar, .33f }, { saw, 1 }, { sub, 0 }, { osc2Level, .7f }, { osc2Semi, 12 }, { cutoff, 600 }, { res, .7f }, { fenv, .6f }, { fA, 2 },
            { fD, 3 }, { fS, .3f }, { fR, 2 }, { aA, .5f }, { aS, 1 }, { aR, 2 }, { lfoFilter, .5f }, { lfoRate, .2f }, { lfoWave, 1 }, { chorus, 2 }, { chorusMix, .3f } } },
        { "OB Bass", "OB", { { vModel, 3 }, { mode, 2 }, { range, 0 }, { saw, 1 }, { pulse, .5f }, { sub, 0 }, { osc2Level, .8f }, { osc2Semi, -12 }, { osc2Fine, 4 }, { cutoff, 380 },
            { res, .3f }, { fenv, .5f }, { fD, .3f }, { fS, .2f }, { aA, .002f }, { aS, .9f }, { aR, .12f }, { vChar, 0 }, { chorus, 0 }, { vintage, .3f }, { glide, .03f } } },
        { "OB Band Lead", "OB", { { vModel, 3 }, { mode, 2 }, { vChar, .66f }, { saw, 1 }, { sub, 0 }, { osc2Level, .8f }, { osc2Fine, 9 }, { cutoff, 1400 }, { res, .55f }, { fenv, .35f },
            { fD, .5f }, { fS, .5f }, { aS, 1 }, { aR, .3f }, { glide, .07f }, { lfoRate, 5.2f }, { lfoPitch, .1f }, { lfoDelay, .6f }, { chorus, 0 }, { drift, .5f } } },

        { "CS Blade Brass", "CS", { { vModel, 4 }, { saw, 1 }, { sub, 0 }, { osc2Level, .8f }, { osc2Fine, 8 }, { cutoff, 900 }, { res, .25f }, { fenv, .45f }, { fA, .8f }, { fD, 2 },
            { fS, .6f }, { fR, 1.5f }, { aA, .5f }, { aS, .95f }, { aR, 2.5f }, { vChar, .25f }, { touch, .8f }, { lfoRate, 5.5f }, { lfoPitch, .05f }, { lfoDelay, 1 },
            { chorus, 2 }, { chorusMix, .3f } } },
        { "CS Touch Lead", "CS", { { vModel, 4 }, { mode, 2 }, { saw, .8f }, { pulse, .4f }, { sub, 0 }, { osc2Level, .4f }, { osc2Semi, 12 }, { cutoff, 1000 }, { res, .3f }, { fenv, .2f },
            { touch, 1 }, { velF, .5f }, { aA, .02f }, { aS, 1 }, { aR, .4f }, { glide, .08f }, { lfoRate, 5.5f }, { vChar, .3f }, { chorus, 0 } } },
        { "CS Ring Bells", "CS", { { vModel, 4 }, { xmod, .7f }, { osc2Wave, 3 }, { osc2Semi, 17 }, { osc2Fine, 0 }, { saw, 0 }, { pulse, .9f }, { sub, 0 }, { range, 2 }, { cutoff, 7000 },
            { res, .1f }, { fenv, 0 }, { aA, .002f }, { aD, 2.5f }, { aS, 0 }, { aR, 2 }, { vChar, .2f }, { chorus, 2 }, { chorusMix, .5f } } },
        { "CS Sine Strings", "CS", { { vModel, 4 }, { osc2Wave, 3 }, { osc2Level, .9f }, { saw, .7f }, { pulse, .3f }, { pwm, .3f }, { sub, 0 }, { cutoff, 2500 }, { res, .15f }, { fenv, .1f },
            { vChar, .45f }, { aA, .7f }, { aS, .9f }, { aR, 2 }, { lfoRate, 5 }, { lfoPitch, .06f }, { lfoDelay, 1.4f }, { touch, .6f }, { chorus, 3 }, { chorusMix, .4f } } },
        { "CS Resonant Sweep", "CS", { { vModel, 4 }, { res, .75f }, { vChar, .55f }, { saw, 1 }, { sub, 0 }, { osc2Level, .6f }, { osc2Fine, 6 }, { cutoff, 500 }, { fenv, .7f }, { fA, 3 },
            { fD, 3 }, { fS, .3f }, { fR, 3 }, { aA, 2 }, { aS, 1 }, { aR, 3 }, { touch, .7f }, { chorus, 2 } } },
    };
    return bank;
}

void resetToDefaults (juce::AudioProcessorValueTreeState& apvts)
{
    for (auto* p : apvts.processor.getParameters())
        p->setValueNotifyingHost (p->getDefaultValue());
}

void applyPreset (juce::AudioProcessorValueTreeState& apvts, const FactoryPreset& preset)
{
    resetToDefaults (apvts);
    for (auto& kv : preset.values)
        if (auto* p = apvts.getParameter (kv.first))
            p->setValueNotifyingHost (p->convertTo0to1 (kv.second));
}
}
