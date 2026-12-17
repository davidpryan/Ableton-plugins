#include "PresetManager.h"
#include "GrowlMacros.h"

namespace tessera
{

//==============================================================================
// Tessera factory library. Every preset starts from the init patch (Osc A "Analog Saw" only,
// filters off, no FX) and is described with the small helpers below. All values are PLAIN values;
// modulation amounts are normalised parameter units (see PresetBuilder::route).
//==============================================================================
namespace
{
using B = PresetBuilder;

// SyncDivisions indices
enum Div { d1_64 = 0, d1_32T, d1_32, d1_16T, d1_16, d1_16D, d1_8T, d1_8, d1_8D, d1_4T, d1_4, d1_4D, d1_2T, d1_2, d1_2D,
           d1bar, d2bar, d4bar, d8bar, d16bar, d32bar };

ModSource LFO (int n) { return (ModSource) ((int) ModSource::Lfo1 + n - 1); }   // 1..8
ModSource ENV (int n) { return (ModSource) ((int) ModSource::Env1 + n - 1); }   // 1..4
ModSource MAC (int n) { return (ModSource) ((int) ModSource::Macro1 + n - 1); } // 1..8

// ---- oscillators ----------------------------------------------------------------------
B& osc (B& b, int o, const char* table, float level = 0.7f, float pos = 0.0f, int uni = 1, float detune = 0.2f)
{
    b.set (oscParam (o, PID::oscAOn), 1).set (oscParam (o, PID::oscALevel), level).set (oscParam (o, PID::oscAPos), pos)
     .set (oscParam (o, PID::oscAVoices), (float) uni).set (oscParam (o, PID::oscADetune), detune).wavetable (o, table);
    return b;
}
B& op (B& b, int o, PID baseForOscA, float v) { return b.set (oscParam (o, baseForOscA), v); }
B& oscOff (B& b, int o) { return b.set (oscParam (o, PID::oscAOn), 0); }
B& warp (B& b, int o, WarpMode m, float amt, WarpSource src = WarpSource::OscA)
{
    return b.set (oscParam (o, PID::oscAWarpMode), (float) m).set (oscParam (o, PID::oscAWarpAmt), amt).set (oscParam (o, PID::oscAWarpSrc), (float) src);
}
B& tune (B& b, int o, int oct, int semi, float fine = 0.0f)
{
    return b.set (oscParam (o, PID::oscAOctave), (float) oct).set (oscParam (o, PID::oscASemi), (float) semi).set (oscParam (o, PID::oscAFine), fine);
}
B& grain (B& b, int o, float level, float size, float dens, float spray, int uni = 1, float detune = 0.2f)
{
    b.set (oscParam (o, PID::oscAOn), 1).set (oscParam (o, PID::oscAEngine), (float) OscEngine::Granular).set (oscParam (o, PID::oscALevel), level)
     .set (oscParam (o, PID::oscAGrainSize), size).set (oscParam (o, PID::oscAGrainDens), dens).set (oscParam (o, PID::oscAGrainSpray), spray)
     .set (oscParam (o, PID::oscAVoices), (float) uni).set (oscParam (o, PID::oscADetune), detune);
    return b;
}
B& sub (B& b, SubShape s, float level = 0.6f, int oct = -1)
{
    return b.set (PID::subOn, 1).set (PID::subShape, (float) s).set (PID::subLevel, level).set (PID::subOctave, (float) oct);
}
B& noise (B& b, NoiseType t, float level, float colour = 0.5f, FilterRoute r = FilterRoute::F1)
{
    return b.set (PID::noiseOn, 1).set (PID::noiseType, (float) t).set (PID::noiseLevel, level).set (PID::noiseColor, colour).set (PID::noiseRoute, (float) r);
}

// ---- filters / envelopes / LFOs ---------------------------------------------------------
B& flt (B& b, int f, FilterType t, float cutoff, float res = 0.15f, float drive = 0.0f, float key = 0.0f)
{
    return b.set (filterParam (f - 1, PID::flt1On), 1).set (filterParam (f - 1, PID::flt1Type), (float) t).set (filterParam (f - 1, PID::flt1Cutoff), cutoff)
            .set (filterParam (f - 1, PID::flt1Res), res).set (filterParam (f - 1, PID::flt1Drive), drive).set (filterParam (f - 1, PID::flt1Key), key);
}
B& amp (B& b, float a, float d, float s, float r)
{
    return b.set (PID::env1Attack, a).set (PID::env1Decay, d).set (PID::env1Sustain, s).set (PID::env1Release, r);
}
B& env (B& b, int n, float a, float d, float s, float r)   // n = 2..4
{
    return b.set (envParam (n - 1, PID::env1Attack), a).set (envParam (n - 1, PID::env1Decay), d)
            .set (envParam (n - 1, PID::env1Sustain), s).set (envParam (n - 1, PID::env1Release), r);
}
B& lfo (B& b, int n, int div, const LfoShape& shape, LfoMode m = LfoMode::Retrigger)
{
    return b.lfoShape (n - 1, shape).set (lfoParam (n - 1, PID::lfo1Sync), 1).set (lfoParam (n - 1, PID::lfo1Div), (float) div).set (lfoParam (n - 1, PID::lfo1Mode), (float) m);
}
B& lfoHz (B& b, int n, float hz, const LfoShape& shape, LfoMode m = LfoMode::Retrigger)
{
    return b.lfoShape (n - 1, shape).set (lfoParam (n - 1, PID::lfo1Sync), 0).set (lfoParam (n - 1, PID::lfo1Rate), hz).set (lfoParam (n - 1, PID::lfo1Mode), (float) m);
}
B& lfoFx (B& b, int n, float delay, float rise) { return b.set (lfoParam (n - 1, PID::lfo1Delay), delay).set (lfoParam (n - 1, PID::lfo1Rise), rise); }

// ---- modulation shortcuts ---------------------------------------------------------------
B& M (B& b, int m, const char* name, PID dest, float amt, bool bipolar = false)
{
    return b.route (MAC (m), dest, amt, bipolar).macroName (m - 1, name);
}
B& M2 (B& b, int m, PID dest, float amt) { return b.route (MAC (m), dest, amt); }   // extra target for an already-named macro
B& wheel (B& b, PID dest, float amt, bool bipolar = false) { return b.route (ModSource::ModWheel, dest, amt, bipolar); }
B& at (B& b, PID dest, float amt) { return b.route (ModSource::Aftertouch, dest, amt); }
B& vel (B& b, PID dest, float amt) { return b.route (ModSource::Velocity, dest, amt); }
B& mod (B& b, ModSource s, PID dest, float amt, bool bipolar = false, ModSource aux = ModSource::None) { return b.route (s, dest, amt, bipolar, aux); }
// Macro that scales how much a source (e.g. an LFO) modulates a destination
B& MA (B& b, int m, const char* name, ModSource src, PID dest, float amt, bool bipolar = true) { return b.route (src, dest, amt, bipolar, MAC (m)).macroName (m - 1, name); }

// Growl macro: wires macro `m` to growl style `style` for oscillator `o` (0..2) and filter `f` (1..2)
B& growlM (B& b, int m, int style, int o = 0, int f = 1)
{
    growl::forEachRoute (style, o, f - 1, [&] (PID dest, float amt) { b.route (MAC (m), dest, amt); });
    return b.macroName (m - 1, growl::style (style).name);
}

// ---- voicing -----------------------------------------------------------------------------
B& mono (B& b, float glide = 0.0f, bool legato = true)
{
    b.set (PID::monoMode, 1).set (PID::legato, legato ? 1 : 0);
    if (glide > 0.0f) b.set (PID::portaTime, glide);
    return b;
}
B& vol (B& b, float dB) { return b.set (PID::masterVolume, dB); }
B& arp (B& b, ArpMode m, int div, int octaves = 1, float gate = 0.6f, float swing = 0.0f)
{
    return b.set (PID::arpOn, 1).set (PID::arpMode, (float) m).set (PID::arpDiv, (float) div).set (PID::arpOctaves, (float) octaves)
            .set (PID::arpGate, gate).set (PID::arpSwing, swing);
}

// ---- effects ------------------------------------------------------------------------------
B& reverb (B& b, float mix, float decay = 2.5f, float size = 0.6f, float damp = 0.5f, float pre = 10.0f)
{
    return b.set (PID::fxReverbOn, 1).set (PID::fxReverbMix, mix).set (PID::fxReverbDecay, decay).set (PID::fxReverbSize, size)
            .set (PID::fxReverbDamp, damp).set (PID::fxReverbPre, pre);
}
B& delay (B& b, float mix, float fb = 0.35f, int divL = d1_8D, int divR = d1_4, int mode = 1, float hi = 7000.0f)
{
    return b.set (PID::fxDelayOn, 1).set (PID::fxDelayMix, mix).set (PID::fxDelayFb, fb).set (PID::fxDelayDivL, (float) divL)
            .set (PID::fxDelayDivR, (float) divR).set (PID::fxDelayMode, (float) mode).set (PID::fxDelayHigh, hi);
}
B& chorus (B& b, float mix, float depth = 0.4f, float rate = 0.5f, int voices = 2)
{
    return b.set (PID::fxChorusOn, 1).set (PID::fxChorusMix, mix).set (PID::fxChorusDepth, depth).set (PID::fxChorusRate, rate).set (PID::fxChorusVoices, (float) voices);
}
B& hyper (B& b, float mix, float detune = 0.3f, int voices = 4)
{
    return b.set (PID::fxHyperOn, 1).set (PID::fxHyperMix, mix).set (PID::fxHyperDetune, detune).set (PID::fxHyperVoices, (float) voices);
}
B& dist (B& b, DistMode m, float drive, float mix = 1.0f, float tone = 0.5f, float outDb = 0.0f)
{
    return b.set (PID::fxDistOn, 1).set (PID::fxDistMode, (float) m).set (PID::fxDistDrive, drive).set (PID::fxDistMix, mix)
            .set (PID::fxDistTone, tone).set (PID::fxDistOut, outDb);
}
// Multiband "OTT"-style compression (mix = how much squash is blended in)
B& ott (B& b, float mix = 0.4f, float depth = 0.8f, float makeup = 3.0f)
{
    return b.set (PID::fxCompOn, 1).set (PID::fxCompMode, 1).set (PID::fxCompThresh, -30).set (PID::fxCompRatio, 6)
            .set (PID::fxCompAttack, 4).set (PID::fxCompRelease, 80).set (PID::fxCompGain, makeup).set (PID::fxCompDepth, depth).set (PID::fxCompMix, mix);
}
B& glue (B& b, float thresh = -14.0f, float ratio = 3.0f, float makeup = 2.0f)
{
    return b.set (PID::fxCompOn, 1).set (PID::fxCompMode, 0).set (PID::fxCompThresh, thresh).set (PID::fxCompRatio, ratio)
            .set (PID::fxCompAttack, 12).set (PID::fxCompRelease, 160).set (PID::fxCompGain, makeup);
}
B& eq (B& b, float lowDb, float midDb, float midHz, float highDb, float lowHz = 120.0f, float highHz = 6000.0f)
{
    return b.set (PID::fxEqOn, 1).set (PID::fxEqLowGain, lowDb).set (PID::fxEqMidGain, midDb).set (PID::fxEqMidFreq, midHz)
            .set (PID::fxEqHighGain, highDb).set (PID::fxEqLowFreq, lowHz).set (PID::fxEqHighFreq, highHz);
}
B& phaser (B& b, float mix, float rate = 0.3f, float depth = 0.6f)
{
    return b.set (PID::fxPhaserOn, 1).set (PID::fxPhaserMix, mix).set (PID::fxPhaserRate, rate).set (PID::fxPhaserDepth, depth);
}
B& flanger (B& b, float mix, float rate = 0.2f, float depth = 0.7f, float fb = 0.5f)
{
    return b.set (PID::fxFlangerOn, 1).set (PID::fxFlangerMix, mix).set (PID::fxFlangerRate, rate).set (PID::fxFlangerDepth, depth).set (PID::fxFlangerFb, fb);
}
B& lofi (B& b, float mix, float bits = 10.0f, float rate = 22050.0f, float noise = 0.0f, float wow = 0.0f)
{
    return b.set (PID::fxLofiOn, 1).set (PID::fxLofiMix, mix).set (PID::fxLofiBits, bits).set (PID::fxLofiRate, rate)
            .set (PID::fxLofiNoise, noise).set (PID::fxLofiWow, wow);
}
B& fxFilter (B& b, FilterType t, float cutoff, float res = 0.2f, float mix = 1.0f)
{
    return b.set (PID::fxFilterOn, 1).set (PID::fxFilterType, (float) t).set (PID::fxFilterCutoff, cutoff).set (PID::fxFilterRes, res).set (PID::fxFilterMix, mix);
}

} // namespace

const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        { "Init Saw", "Init", [] (B&) {} },

//==============================================================================
// BASS
//==============================================================================
        { "Dusk Reese", "Bass", [] (B& b)
          {
              osc (b, 0, "Reese Stack", 0.6f, 0.2f, 3, 0.25f); osc (b, 1, "Analog Saw", 0.5f, 0.3f, 3, 0.3f); tune (b, 1, 0, 0, 12);
              sub (b, SubShape::Sine, 0.55f);
              flt (b, 1, FilterType::LP24, 700, 0.2f, 0.15f, 0.4f);
              amp (b, 0.003f, 0.5f, 0.9f, 0.18f);
              lfo (b, 1, d1bar, LfoShape::triangle()); mod (b, LFO (1), PID::flt1Cutoff, 0.08f); mod (b, LFO (1), PID::oscAPos, 0.15f);
              dist (b, DistMode::SoftClip, 0.35f, 0.7f); ott (b, 0.3f); eq (b, 0, 0, 1000, -2, 120, 5000);
              M (b, 1, "Cutoff", PID::flt1Cutoff, 0.35f); M (b, 2, "Detune", PID::oscADetune, 0.4f); M2 (b, 2, PID::oscBDetune, 0.4f);
              M (b, 3, "Grit", PID::fxDistDrive, 0.5f); M (b, 4, "Movement", PID::oscAPos, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.25f); vel (b, PID::flt1Cutoff, 0.08f);
              vol (b, -8.0f);
              b.description ("Thick detuned reese with a sub underneath and a slow breathing filter for deep, rolling basslines.");
          } },

        { "Rubber Growl", "Bass", [] (B& b)
          {
              osc (b, 0, "Growl", 0.7f, 0.25f, 2, 0.12f); sub (b, SubShape::Sine, 0.5f);
              flt (b, 1, FilterType::LP24, 1400, 0.3f, 0.25f, 0.3f);
              mono (b); amp (b, 0.002f, 0.4f, 0.9f, 0.12f);
              lfo (b, 1, d1_8, LfoShape::sine()); mod (b, LFO (1), PID::oscAPos, 0.3f); mod (b, LFO (1), PID::flt1Cutoff, 0.12f);
              dist (b, DistMode::Tube, 0.45f, 0.8f); ott (b, 0.35f);
              M (b, 1, "Wobble Depth", PID::oscAPos, 0.35f); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Drive", PID::fxDistDrive, 0.5f); M (b, 4, "Resonance", PID::flt1Res, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); wheel (b, PID::oscAPos, 0.2f);
              vol (b, -2.5f);
              b.description ("Vocal-ish growl bass whose wavetable position wobbles in eighth notes; mod wheel opens the filter.");
          } },

        { "FM Wobbler", "Bass", [] (B& b)
          {
              osc (b, 0, "FM 1:2", 0.7f, 0.2f, 1); sub (b, SubShape::Sine, 0.55f);
              flt (b, 1, FilterType::LadderLP, 1800, 0.25f, 0.2f, 0.35f);
              mono (b); amp (b, 0.002f, 0.4f, 0.9f, 0.1f);
              lfo (b, 1, d1_8T, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.35f); mod (b, LFO (1), PID::flt1Cutoff, 0.15f);
              dist (b, DistMode::Diode, 0.3f, 0.6f); ott (b, 0.3f);
              M (b, 1, "FM Amount", PID::oscAPos, 0.5f); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Drive", PID::fxDistDrive, 0.5f); M (b, 4, "Wobble Depth", PID::oscAPos, 0.3f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.15f);
              vol (b, -4.0f);
              b.description ("Triplet FM wobble: the modulation index sweeps with a tempo-synced triangle LFO.");
          } },

        { "Pure Sub", "Bass", [] (B& b)
          {
              osc (b, 0, "Basic Shapes", 0.55f, 0.0f, 1); sub (b, SubShape::Sine, 0.6f, -1);
              flt (b, 1, FilterType::LP24, 400, 0.05f, 0.0f, 0.3f);
              mono (b); amp (b, 0.004f, 0.3f, 1.0f, 0.12f);
              glue (b, -12, 2.5f, 1.0f);
              M (b, 1, "Harmonics", PID::oscAPos, 0.4f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.35f);
              M (b, 3, "Sub Level", PID::subLevel, 0.4f); M (b, 4, "Saturation", PID::fxDistMix, 0.5f);
              dist (b, DistMode::Tube, 0.25f, 0.0f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -8.5f);
              b.description ("Clean, round sub bass for sine-pure low end; macros add harmonics and saturation when it needs to cut through.");
          } },

        { "Slide 808", "Bass", [] (B& b)
          {
              osc (b, 0, "Basic Shapes", 0.65f, 0.0f); sub (b, SubShape::Sine, 0.4f);
              tune (b, 0, -1, 0);
              flt (b, 1, FilterType::LP12, 900, 0.1f, 0.0f, 0.3f);
              mono (b, 0.09f); b.set (PID::portaAlways, 1);
              amp (b, 0.001f, 1.6f, 0.0f, 0.5f); b.set (PID::env1DCurve, 0.1f);
              env (b, 2, 0.0f, 0.06f, 0.0f, 0.1f); mod (b, ENV (2), PID::oscAOctave, 0.07f);
              dist (b, DistMode::SoftClip, 0.5f, 0.6f, 0.4f); eq (b, 2, 0, 1000, -3, 90, 5000);
              M (b, 1, "Click Pitch", PID::oscAOctave, 0.06f); M (b, 2, "Saturation", PID::fxDistDrive, 0.5f);
              M (b, 3, "Tone", PID::flt1Cutoff, 0.3f); M (b, 4, "Harmonics", PID::oscAPos, 0.6f);
              wheel (b, PID::fxDistDrive, 0.3f);
              vol (b, -5.5f);
              b.description ("Long sliding 808-style bass with a pitch-drop transient; overlap notes to glide between them.");
          } },

        { "Neuro Chew", "Bass", [] (B& b)
          {
              osc (b, 0, "Reese Stack", 0.6f, 0.3f, 2, 0.15f); osc (b, 1, "Digital Harsh", 0.4f, 0.1f, 1); tune (b, 1, -1, 0, 7);
              warp (b, 1, WarpMode::FM, 0.25f, WarpSource::OscA);
              flt (b, 1, FilterType::Formant, 900, 0.4f, 0.2f, 0.2f); b.set (PID::flt1Var, 0.2f);
              flt (b, 2, FilterType::DirtyLP, 3500, 0.2f, 0.3f);
              mono (b); amp (b, 0.002f, 0.4f, 0.9f, 0.1f);
              lfo (b, 1, d1_8, LfoShape::smoothRandom()); lfo (b, 2, d1_16, LfoShape::triangle());
              mod (b, LFO (1), PID::flt1Var, 0.5f); mod (b, LFO (2), PID::oscAPos, 0.25f); mod (b, LFO (1), PID::oscBWarpAmt, 0.3f);
              dist (b, DistMode::SineFold, 0.5f, 0.7f); ott (b, 0.5f);
              M (b, 1, "Vowel", PID::flt1Var, 0.6f); M (b, 2, "FM Chew", PID::oscBWarpAmt, 0.6f);
              M (b, 3, "Fold", PID::fxDistDrive, 0.5f); M (b, 4, "Cutoff", PID::flt2Cutoff, 0.3f);
              wheel (b, PID::flt1Var, 0.4f); wheel (b, PID::oscAPos, 0.2f);
              vol (b, 0.0f);
              b.description ("Modern neuro bass: a formant filter chews through detuned reese and FM layers with random motion.");
          } },

        { "Zip Pluck Bass", "Bass", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.7f, 0.1f, 2, 0.1f); sub (b, SubShape::Sine, 0.5f);
              flt (b, 1, FilterType::LadderLP, 250, 0.3f, 0.1f, 0.3f);
              mono (b); amp (b, 0.001f, 0.28f, 0.0f, 0.15f);
              env (b, 2, 0.0f, 0.22f, 0.0f, 0.1f); mod (b, ENV (2), PID::flt1Cutoff, 0.45f); mod (b, ENV (2), PID::oscAPos, 0.2f);
              dist (b, DistMode::SoftClip, 0.25f, 0.5f);
              M (b, 1, "Zip", PID::flt1Cutoff, 0.3f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Decay Bright", PID::oscAPos, 0.5f); M (b, 4, "Grit", PID::fxDistMix, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.2f);
              vol (b, 0.0f);
              b.description ("Short, snappy filter-pluck bass; velocity opens the zip for punchy funk and house lines.");
          } },

        { "Rave Hoover", "Bass", [] (B& b)
          {
              osc (b, 0, "Hard Sync", 0.55f, 0.35f, 5, 0.55f); osc (b, 1, "Analog Saw", 0.4f, 0.4f, 3, 0.5f); tune (b, 1, 0, 0, 5);
              sub (b, SubShape::Saw, 0.3f, -1);
              flt (b, 1, FilterType::LP24, 5000, 0.2f, 0.1f, 0.2f);
              mono (b, 0.05f); amp (b, 0.004f, 0.3f, 0.9f, 0.25f);
              env (b, 2, 0.0f, 0.5f, 0.0f, 0.2f); mod (b, ENV (2), PID::oscAOctave, -0.1f); mod (b, ENV (2), PID::oscBOctave, -0.1f);
              lfo (b, 1, d1_4, LfoShape::sawDown()); mod (b, LFO (1), PID::oscAPos, 0.3f);
              chorus (b, 0.4f, 0.5f); dist (b, DistMode::Tube, 0.4f, 0.7f); reverb (b, 0.12f, 1.2f); ott (b, 0.3f);
              M (b, 1, "Dive", PID::oscAOctave, 0.15f); M2 (b, 1, PID::oscBOctave, 0.15f);
              M (b, 2, "Sync Sweep", PID::oscAPos, 0.5f); M (b, 3, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 4, "Chorus", PID::fxChorusMix, 0.5f);
              wheel (b, PID::oscAPos, 0.3f);
              vol (b, -1.0f);
              b.description ("Swooping hoover-style rave bass: detuned sync saws dive in pitch on every note.");
          } },

        { "Squelch Acid", "Bass", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.7f, 0.15f, 1); sub (b, SubShape::Square, 0.2f);
              flt (b, 1, FilterType::LadderLP, 300, 0.75f, 0.35f, 0.4f);
              mono (b, 0.07f); b.set (PID::portaAlways, 0); amp (b, 0.002f, 0.35f, 0.7f, 0.1f);
              env (b, 2, 0.0f, 0.25f, 0.1f, 0.12f); mod (b, ENV (2), PID::flt1Cutoff, 0.4f);
              dist (b, DistMode::Diode, 0.35f, 0.8f); delay (b, 0.15f, 0.35f, d1_8D, d1_8D, 0);
              M (b, 1, "Cutoff", PID::flt1Cutoff, 0.4f); M (b, 2, "Resonance", PID::flt1Res, 0.25f);
              M (b, 3, "Drive", PID::flt1Drive, 0.4f);
              M (b, 4, "Delay", PID::fxDelayMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f); vel (b, PID::flt1Cutoff, 0.2f);
              vol (b, -5.5f);
              b.description ("Resonant ladder-filter acid line with legato glide; play overlapping notes for the classic slide.");
          } },

        { "Dub Wobble", "Bass", [] (B& b)
          {
              osc (b, 0, "Analog Square", 0.7f, 0.2f, 2, 0.1f); sub (b, SubShape::Sine, 0.5f);
              flt (b, 1, FilterType::LP24, 300, 0.45f, 0.15f, 0.3f);
              mono (b); amp (b, 0.003f, 0.4f, 0.95f, 0.15f);
              lfo (b, 1, d1_4, LfoShape::triangle()); mod (b, LFO (1), PID::flt1Cutoff, 0.35f);
              dist (b, DistMode::SoftClip, 0.3f, 0.6f); delay (b, 0.12f, 0.4f, d1_4D, d1_4, 1, 4500); reverb (b, 0.1f, 1.5f);
              M (b, 1, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 2, "Resonance", PID::flt1Res, 0.35f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.35f); M (b, 4, "Grit", PID::fxDistDrive, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f);
              vol (b, -11.5f);
              b.description ("Slow dubstep half-time wobble on a square-wave core, tail ringing into dub echoes.");
          } },

        { "Brute Fold", "Bass", [] (B& b)
          {
              osc (b, 0, "Digital Harsh", 0.55f, 0.2f, 2, 0.1f); osc (b, 1, "Triangle Fold", 0.4f, 0.4f, 1); tune (b, 1, -1, 0);
              sub (b, SubShape::Sine, 0.5f);
              flt (b, 1, FilterType::DirtyLP, 2500, 0.25f, 0.4f, 0.3f);
              mono (b); amp (b, 0.002f, 0.4f, 0.9f, 0.1f);
              env (b, 2, 0.0f, 0.3f, 0.2f, 0.1f); mod (b, ENV (2), PID::oscBPos, 0.4f); mod (b, ENV (2), PID::flt1Cutoff, 0.2f);
              dist (b, DistMode::LinearFold, 0.55f, 0.8f); ott (b, 0.4f);
              M (b, 1, "Fold", PID::fxDistDrive, 0.45f); M (b, 2, "Wave Morph", PID::oscAPos, 0.6f);
              M (b, 3, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 4, "OTT", PID::fxCompMix, 0.5f);
              wheel (b, PID::fxDistDrive, 0.3f); vel (b, PID::oscBPos, 0.2f);
              vol (b, -1.0f);
              b.description ("Aggressive wavefolded bass with a harsh digital core; velocity pushes it into overdrive.");
          } },

        { "Sidechain Sub", "Bass", [] (B& b)
          {
              osc (b, 0, "Sub Harmonics", 0.6f, 0.2f, 1); sub (b, SubShape::Sine, 0.45f);
              flt (b, 1, FilterType::LP24, 600, 0.1f, 0.0f, 0.3f);
              mono (b); amp (b, 0.003f, 0.3f, 1.0f, 0.15f);
              lfo (b, 1, d1_4, LfoShape::decayExp(), LfoMode::Free); lfo (b, 2, d1_4, LfoShape::decayExp(), LfoMode::Free);
              mod (b, LFO (1), PID::oscALevel, -0.55f); mod (b, LFO (2), PID::subLevel, -0.55f);
              ott (b, 0.2f); eq (b, 1, 0, 1000, -3, 100, 6000);
              M (b, 1, "Level", PID::oscALevel, 0.4f); M2 (b, 1, PID::subLevel, 0.4f);
              M (b, 2, "Brightness", PID::flt1Cutoff, 0.35f); M (b, 3, "Harmonics", PID::oscAPos, 0.5f); M (b, 4, "Sub Level", PID::subLevel, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f);
              vol (b, -5.5f);
              b.description ("Sub bass with built-in quarter-note sidechain ducking, no compressor routing needed.");
          } },

        { "Bite Bass", "Bass", [] (B& b)
          {
              osc (b, 0, "Phase Distortion", 0.7f, 0.1f, 2, 0.08f); sub (b, SubShape::Sine, 0.45f);
              flt (b, 1, FilterType::LP24, 1200, 0.2f, 0.15f, 0.4f);
              mono (b); amp (b, 0.002f, 0.35f, 0.7f, 0.12f);
              env (b, 2, 0.0f, 0.25f, 0.15f, 0.1f); mod (b, ENV (2), PID::oscAPos, 0.5f); mod (b, ENV (2), PID::flt1Cutoff, 0.15f);
              dist (b, DistMode::Asymmetric, 0.35f, 0.6f);
              M (b, 1, "Bite", PID::oscAPos, 0.5f); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Drive", PID::fxDistDrive, 0.5f); M (b, 4, "Detune", PID::oscADetune, 0.4f);
              wheel (b, PID::oscAPos, 0.35f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -5.5f);
              b.description ("Punchy phase-distortion bass with a snarl on the attack that mellows as the note settles.");
          } },

        { "Metal Pipe Bass", "Bass", [] (B& b)
          {
              osc (b, 0, "FM 1:7 Metal", 0.55f, 0.15f, 1); sub (b, SubShape::Sine, 0.55f);
              flt (b, 1, FilterType::LP24, 1500, 0.15f, 0.1f, 0.4f);
              mono (b); amp (b, 0.002f, 0.5f, 0.6f, 0.2f);
              env (b, 2, 0.0f, 0.4f, 0.1f, 0.2f); mod (b, ENV (2), PID::oscAPos, 0.45f);
              lfo (b, 1, d1_2, LfoShape::sine()); mod (b, LFO (1), PID::oscAPos, 0.1f);
              reverb (b, 0.1f, 1.5f); dist (b, DistMode::SoftClip, 0.2f, 0.5f);
              M (b, 1, "Metal", PID::oscAPos, 0.5f); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.35f);
              M (b, 3, "Sub", PID::subLevel, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.15f);
              vol (b, -4.5f);
              b.description ("Clangorous metallic FM bass: inharmonic overtones ring above a solid sine sub.");
          } },

        { "Fold Over Bass", "Bass", [] (B& b)
          {
              osc (b, 0, "Triangle Fold", 0.7f, 0.2f, 2, 0.1f); sub (b, SubShape::Rounded, 0.4f);
              flt (b, 1, FilterType::LP12, 3000, 0.1f, 0.1f, 0.3f);
              mono (b); amp (b, 0.003f, 0.4f, 0.9f, 0.12f);
              lfo (b, 1, d1_16, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.3f);
              lfo (b, 2, d1bar, LfoShape::sine()); mod (b, LFO (2), PID::flt1Cutoff, 0.15f);
              dist (b, DistMode::SineFold, 0.3f, 0.5f);
              M (b, 1, "Fold Depth", PID::oscAPos, 0.5f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 4, "Drive", PID::fxDistDrive, 0.5f);
              wheel (b, PID::oscAPos, 0.3f);
              vol (b, -2.0f);
              b.description ("Rapid wavefold shimmer wrapped around a sub, with a slow filter drift underneath.");
          } },

        { "Warm Analog Bass", "Bass", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.55f, 0.35f, 2, 0.08f); osc (b, 1, "Analog Square", 0.45f, 0.3f, 1); tune (b, 1, -1, 0, 4);
              b.set (PID::voiceSpread, 0.4f);
              flt (b, 1, FilterType::LadderLP, 500, 0.2f, 0.15f, 0.5f);
              mono (b, 0.03f); amp (b, 0.004f, 0.4f, 0.8f, 0.14f);
              env (b, 2, 0.0f, 0.35f, 0.25f, 0.15f); mod (b, ENV (2), PID::flt1Cutoff, 0.25f);
              chorus (b, 0.2f, 0.3f, 0.3f); eq (b, 2, 0, 1000, -2, 100, 5000);
              M (b, 1, "Cutoff", PID::flt1Cutoff, 0.4f); M (b, 2, "Resonance", PID::flt1Res, 0.3f);
              M (b, 3, "Drive", PID::flt1Drive, 0.5f); M (b, 4, "Chorus", PID::fxChorusMix, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.15f);
              vol (b, -2.5f);
              b.description ("Round, slightly drifting analog-style mono bass for synthwave, house and disco grooves.");
          } },

        { "Mouth Bass", "Bass", [] (B& b)
          {
              osc (b, 0, "Vowels", 0.65f, 0.0f, 2, 0.1f); sub (b, SubShape::Sine, 0.5f);
              flt (b, 1, FilterType::LP24, 2500, 0.15f, 0.1f, 0.3f);
              mono (b); amp (b, 0.003f, 0.4f, 0.9f, 0.1f);
              lfo (b, 1, d1_4, LfoShape::sine()); mod (b, LFO (1), PID::oscAPos, 0.45f);
              lfo (b, 2, d1_8, LfoShape::sampleAndHold()); mod (b, LFO (2), PID::flt1Cutoff, 0.06f);
              dist (b, DistMode::Tube, 0.4f, 0.7f); ott (b, 0.3f);
              M (b, 1, "Vowel", PID::oscAPos, 0.5f); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Drive", PID::fxDistDrive, 0.4f);
              M (b, 4, "Grit", PID::fxDistMix, 0.4f);
              wheel (b, PID::oscAPos, 0.4f);
              vol (b, -2.5f);
              b.description ("A bass that talks: the Vowels table glides ah-eh-ee-oh in quarter notes over a pure sub.");
          } },

        { "Future Wub", "Bass", [] (B& b)
          {
              osc (b, 0, "Growl", 0.6f, 0.3f, 2, 0.14f); osc (b, 1, "Reese Stack", 0.5f, 0.2f, 2, 0.2f);
              sub (b, SubShape::Sine, 0.45f);
              flt (b, 1, FilterType::LP24, 900, 0.4f, 0.25f, 0.3f);
              mono (b); amp (b, 0.002f, 0.4f, 0.95f, 0.1f);
              lfo (b, 1, d1_8T, LfoShape::sine()); mod (b, LFO (1), PID::flt1Cutoff, 0.22f); mod (b, LFO (1), PID::oscAPos, 0.3f);
              lfo (b, 2, d1_4, LfoShape::sawDown()); mod (b, LFO (2), PID::oscBPos, 0.4f);
              dist (b, DistMode::SineFold, 0.35f, 0.6f); ott (b, 0.4f); reverb (b, 0.08f, 1.2f);
              M (b, 1, "Wub Cutoff", PID::flt1Cutoff, 0.3f); M2 (b, 1, PID::flt1Res, 0.3f);
              M (b, 2, "Growl", PID::oscAPos, 0.5f); M (b, 3, "Reese Mix", PID::oscBLevel, 0.4f); M (b, 4, "Fold", PID::fxDistDrive, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f); wheel (b, PID::oscAPos, 0.15f);
              vol (b, -2.5f);
              b.description ("Layered growl and reese with triplet wubs and a falling position sweep; heavy modern bass-music weapon.");
          } },

        { "Tidal Bass", "Bass", [] (B& b)
          {
              osc (b, 0, "Harmonic Sweep", 0.6f, 0.15f, 2, 0.1f); sub (b, SubShape::Sine, 0.5f);
              flt (b, 1, FilterType::LP24, 800, 0.2f, 0.1f, 0.4f);
              mono (b); amp (b, 0.004f, 0.4f, 0.95f, 0.2f);
              lfo (b, 1, d1_2, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.35f);
              lfo (b, 2, d1_8, LfoShape::smoothRandom()); mod (b, LFO (2), PID::flt1Cutoff, 0.1f);
              chorus (b, 0.25f, 0.3f); glue (b, -16, 2.5f, 2.0f); reverb (b, 0.08f, 1.5f);
              M (b, 1, "Tide", PID::oscAPos, 0.5f); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.35f);
              M (b, 3, "Width", PID::fxChorusMix, 0.5f); M (b, 4, "Resonance", PID::flt1Res, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -3.5f);
              b.description ("Smooth evolving bass where a slow harmonic sweep rises and falls, ideal under long chords.");
          } },

//==============================================================================
// GROWL AND SPECTRAL (wave 2): spectral warps, growl macros and the new mod sources
//==============================================================================
        { "Spectral Growler", "Bass", [] (B& b)
          {
              osc (b, 0, "Growl", 0.7f, 0.3f, 2, 0.1f); sub (b, SubShape::Sine, 0.5f);
              warp (b, 0, WarpMode::HarmShift, 0.15f);
              flt (b, 1, FilterType::LadderLP, 2200, 0.25f, 0.15f, 0.3f);
              mono (b); amp (b, 0.002f, 0.4f, 0.9f, 0.12f);
              lfo (b, 1, d1_8, LfoShape::sine()); mod (b, LFO (1), PID::oscAWarpAmt, 0.3f); mod (b, LFO (1), PID::flt1Cutoff, 0.1f);
              dist (b, DistMode::Tube, 0.4f, 0.8f); ott (b, 0.3f);
              growlM (b, 1, 0); M (b, 2, "Sub", PID::subLevel, 0.4f); M (b, 3, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 4, "Grit", PID::fxDistDrive, 0.5f);
              wheel (b, PID::oscAWarpAmt, 0.4f);
              vol (b, -4.0f);
              b.description ("Growl bass built on the Harm Shift spectral warp. Macro 1 swells the warp, the drive and the filter together.");
          } },

        { "Formant Snarl", "Bass", [] (B& b)
          {
              osc (b, 0, "Reese Stack", 0.65f, 0.25f, 3, 0.2f); sub (b, SubShape::Sine, 0.45f);
              warp (b, 0, WarpMode::Smear, 0.2f);
              flt (b, 1, FilterType::Formant, 900, 0.35f, 0.1f, 0.2f); b.set (PID::flt1Var, 0.2f);
              mono (b); amp (b, 0.003f, 0.4f, 0.9f, 0.15f);
              lfo (b, 1, d1_4D, LfoShape::triangle()); mod (b, LFO (1), PID::flt1Var, 0.45f);
              dist (b, DistMode::SoftClip, 0.35f, 0.7f); ott (b, 0.3f);
              growlM (b, 1, 1); M (b, 2, "Smear", PID::oscAWarpAmt, 0.5f); M (b, 3, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 4, "Grit", PID::fxDistDrive, 0.5f);
              wheel (b, PID::flt1Var, 0.5f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -4.5f);
              b.description ("A talking reese: the vowel formants sweep on a dotted-quarter triangle, and Spec Smear blurs the harmonics.");
          } },

        { "Screamer", "Bass", [] (B& b)
          {
              osc (b, 0, "Digital Harsh", 0.6f, 0.2f, 2, 0.1f); sub (b, SubShape::Sine, 0.5f);
              warp (b, 0, WarpMode::HarmStretch, 0.1f);
              flt (b, 1, FilterType::DiodeLP, 3500, 0.35f, 0.2f, 0.3f);
              mono (b); amp (b, 0.002f, 0.3f, 0.9f, 0.1f);
              lfo (b, 1, d1_8T, LfoShape::sawDown()); mod (b, LFO (1), PID::oscAWarpAmt, 0.35f);
              dist (b, DistMode::Diode, 0.5f, 0.8f); ott (b, 0.35f);
              growlM (b, 1, 2); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 3, "Sub", PID::subLevel, 0.4f); M (b, 4, "Crush", PID::fxDistMix, 0.2f);
              wheel (b, PID::oscAWarpAmt, 0.4f); at (b, PID::flt1Res, 0.2f);
              vol (b, -5.0f);
              b.description ("Dubstep-style screech: Harm Stretch pulls the overtones apart, macro 1 adds resonance and drive.");
          } },

        { "Hollow Rattle", "Bass", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.65f, 0.3f, 3, 0.2f); sub (b, SubShape::Triangle, 0.45f);
              warp (b, 0, WarpMode::Comb, 0.3f);
              flt (b, 1, FilterType::LP24, 2800, 0.2f, 0.1f, 0.3f);
              mono (b); amp (b, 0.002f, 0.35f, 0.85f, 0.12f);
              lfo (b, 1, d1_16, LfoShape::square()); mod (b, LFO (1), PID::oscAWarpAmt, 0.15f);
              dist (b, DistMode::Tube, 0.35f, 0.7f); ott (b, 0.3f);
              growlM (b, 1, 3); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 3, "Detune", PID::oscADetune, 0.4f); M (b, 4, "Grit", PID::fxDistDrive, 0.5f);
              wheel (b, PID::oscAWarpAmt, 0.4f);
              vol (b, -4.5f);
              b.description ("A hollow, buzzing bass: Spec Comb notches the harmonics while sixteenth gates make it rattle.");
          } },

        { "Fold Fury", "Bass", [] (B& b)
          {
              osc (b, 0, "FM 1:2", 0.65f, 0.35f, 2, 0.08f); sub (b, SubShape::Sine, 0.5f);
              warp (b, 0, WarpMode::SpecFold, 0.2f);
              flt (b, 1, FilterType::LadderLP, 4000, 0.3f, 0.15f, 0.3f);
              mono (b); amp (b, 0.002f, 0.3f, 0.9f, 0.1f);
              lfo (b, 1, d1_8, LfoShape::sine()); mod (b, LFO (1), PID::oscAWarpAmt, 0.4f); mod (b, LFO (1), PID::oscAPos, 0.15f);
              dist (b, DistMode::LinearFold, 0.35f, 0.7f); ott (b, 0.35f);
              growlM (b, 1, 5); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 3, "Sub", PID::subLevel, 0.4f); M (b, 4, "Mix", PID::fxDistMix, 0.2f);
              wheel (b, PID::oscAWarpAmt, 0.35f);
              vol (b, -5.0f);
              b.description ("Harsh folded growl: Spec Fold reflects the top of the spectrum back down, with wavefolding after it.");
          } },

        { "Wobble Speedup", "Bass", [] (B& b)
          {
              osc (b, 0, "Growl", 0.7f, 0.25f, 2, 0.1f); sub (b, SubShape::Sine, 0.5f);
              warp (b, 0, WarpMode::TiltBright, 0.15f);
              flt (b, 1, FilterType::LadderLP, 1200, 0.3f, 0.15f, 0.3f);
              mono (b); amp (b, 0.002f, 0.4f, 0.9f, 0.12f);
              lfo (b, 1, d1_8, LfoShape::triangle()); mod (b, LFO (1), PID::flt1Cutoff, 0.3f); mod (b, LFO (1), PID::oscAWarpAmt, 0.25f);
              dist (b, DistMode::SoftClip, 0.35f, 0.7f); ott (b, 0.3f);
              growlM (b, 1, 4); M (b, 2, "Resonance", PID::flt1Res, 0.4f); M (b, 3, "Sub", PID::subLevel, 0.4f); M (b, 4, "Grit", PID::fxDistDrive, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f);
              vol (b, -3.5f);
              b.description ("Wobble bass where macro 1 speeds up the LFO, from a slow throb into a fast snarl.");
          } },

        { "Wander Reese", "Bass", [] (B& b)
          {
              osc (b, 0, "Reese Stack", 0.6f, 0.2f, 3, 0.25f); osc (b, 1, "Analog Saw", 0.45f, 0.3f, 3, 0.3f); tune (b, 1, 0, 0, 12);
              warp (b, 0, WarpMode::PhaseScatter, 0.2f);
              sub (b, SubShape::Sine, 0.5f);
              flt (b, 1, FilterType::LP24, 900, 0.2f, 0.15f, 0.4f);
              amp (b, 0.003f, 0.5f, 0.9f, 0.18f);
              mod (b, ModSource::Wander, PID::flt1Cutoff, 0.2f, true); mod (b, ModSource::Wander, PID::oscAWarpAmt, 0.35f, true);
              mod (b, ModSource::Random2, PID::oscAPos, 0.15f, true);
              dist (b, DistMode::SoftClip, 0.35f, 0.7f); ott (b, 0.3f);
              M (b, 1, "Phase Scatter", PID::oscAWarpAmt, 0.5f); M (b, 2, "Detune", PID::oscADetune, 0.4f); M2 (b, 2, PID::oscBDetune, 0.4f);
              M (b, 3, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 4, "Grit", PID::fxDistDrive, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.25f);
              vol (b, -8.0f);
              b.description ("A reese that never repeats: the Wander source drifts the filter and the phase scatter on its own, Random 2 picks a fresh timbre per note.");
          } },

        { "Gate Gnash", "Bass", [] (B& b)
          {
              osc (b, 0, "Growl", 0.7f, 0.3f, 2, 0.1f); sub (b, SubShape::Sine, 0.5f);
              warp (b, 0, WarpMode::HarmShift, 0.1f);
              flt (b, 1, FilterType::DiodeLP, 1800, 0.3f, 0.2f, 0.3f);
              mono (b); amp (b, 0.002f, 0.4f, 0.9f, 0.12f);
              mod (b, ModSource::VoiceAge, PID::oscAWarpAmt, 0.5f); mod (b, ModSource::Lift, PID::fxDistDrive, 0.2f);
              mod (b, ModSource::Gate, PID::subLevel, 0.15f);
              lfo (b, 1, d1_16, LfoShape::trianceGate()); mod (b, LFO (1), PID::oscAWarpAmt, 0.25f);
              dist (b, DistMode::Tube, 0.4f, 0.8f); ott (b, 0.3f);
              growlM (b, 1, 0); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.3f); M (b, 3, "Sub", PID::subLevel, 0.4f); M (b, 4, "Grit", PID::fxDistDrive, 0.5f);
              wheel (b, PID::oscAWarpAmt, 0.3f);
              vol (b, -4.0f);
              b.description ("A growl that opens up as the note ages (Voice Age) and gates in sixteenths, with the Lift source adding grit when keys are released fast.");
          } },

        { "Odd Man Out", "Lead", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.6f, 0.3f, 4, 0.2f);
              warp (b, 0, WarpMode::OddHarm, 0.5f);
              flt (b, 1, FilterType::LP12, 7000, 0.15f, 0.0f, 0.5f);
              amp (b, 0.01f, 0.5f, 0.8f, 0.3f);
              lfoHz (b, 1, 4.5f, LfoShape::sine()); lfoFx (b, 1, 0.3f, 0.6f); mod (b, LFO (1), PID::oscAWarpAmt, 0.12f);
              mod (b, ModSource::Random3, PID::oscAFine, 0.04f, true);
              chorus (b, 0.3f); delay (b, 0.2f); reverb (b, 0.2f, 2.5f);
              M (b, 1, "Hollow", PID::oscAWarpAmt, 0.5f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Width", PID::fxChorusMix, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAWarpAmt, 0.3f); at (b, PID::flt1Cutoff, 0.2f);
              vol (b, -6.0f);
              b.description ("A clarinet-like lead: Odd Harmonics fades the even partials out, the mod wheel hollows it further.");
          } },

        { "Phase Cloud", "Pad", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.45f, 0.3f, 5, 0.3f); osc (b, 1, "Choir", 0.3f, 0.3f, 3, 0.25f);
              warp (b, 0, WarpMode::PhaseScatter, 0.35f); warp (b, 1, WarpMode::EvenHarm, 0.4f);
              flt (b, 1, FilterType::LP12, 5000, 0.15f, 0.0f, 0.3f);
              amp (b, 0.9f, 1.0f, 0.9f, 2.0f);
              mod (b, ModSource::Wander, PID::oscAWarpAmt, 0.3f, true); mod (b, ModSource::Wander, PID::oscBPos, 0.25f, true);
              mod (b, ModSource::VoiceAge, PID::flt1Cutoff, 0.15f);
              chorus (b, 0.3f); reverb (b, 0.4f, 5.0f, 0.85f);
              M (b, 1, "Scatter", PID::oscAWarpAmt, 0.5f); M (b, 2, "Hollow", PID::oscBWarpAmt, 0.5f);
              M (b, 3, "Brightness", PID::flt1Cutoff, 0.3f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f);
              vol (b, -4.0f);
              b.description ("A slow pad whose phases scatter and drift: the Wander source keeps the spectrum moving without any LFO.");
          } },

//==============================================================================
// LEAD
//==============================================================================
        { "Halo Supersaw", "Lead", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.55f, 0.15f, 7, 0.4f); osc (b, 1, "Analog Saw", 0.35f, 0.25f, 5, 0.3f); tune (b, 1, 1, 0, 3);
              flt (b, 1, FilterType::LP24, 7000, 0.15f, 0.0f, 0.4f);
              amp (b, 0.004f, 0.5f, 0.85f, 0.35f);
              chorus (b, 0.3f, 0.35f); delay (b, 0.2f, 0.35f); reverb (b, 0.2f, 2.5f); glue (b, -16, 2.5f, 2.0f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Detune", PID::oscADetune, 0.5f); M2 (b, 2, PID::oscBDetune, 0.5f);
              M (b, 3, "Space", PID::fxReverbMix, 0.4f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscADetune, 0.3f); wheel (b, PID::flt1Cutoff, 0.15f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -6.0f);
              b.description ("Huge detuned supersaw lead with a shimmering octave layer, chorus and tempo-synced echoes.");
          } },

        { "Sync Scream", "Lead", [] (B& b)
          {
              osc (b, 0, "Hard Sync", 0.7f, 0.2f, 3, 0.12f);
              flt (b, 1, FilterType::LP24, 9000, 0.2f, 0.1f, 0.5f);
              mono (b, 0.05f); amp (b, 0.003f, 0.4f, 0.85f, 0.2f);
              env (b, 2, 0.0f, 0.5f, 0.4f, 0.3f); mod (b, ENV (2), PID::oscAPos, 0.3f);
              lfoHz (b, 1, 5.5f, LfoShape::sine()); lfoFx (b, 1, 0.3f, 0.5f); mod (b, LFO (1), PID::oscAPos, 0.06f); mod (b, LFO (1), PID::oscASemi, 0.004f, true);
              dist (b, DistMode::Tube, 0.4f, 0.6f); delay (b, 0.18f, 0.3f); reverb (b, 0.15f, 1.8f);
              M (b, 1, "Sync Sweep", PID::oscAPos, 0.6f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Scream", PID::fxDistDrive, 0.5f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscAPos, 0.45f); at (b, PID::fxDistDrive, 0.3f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -6.5f);
              b.description ("Cutting hard-sync mono lead; push the mod wheel to sweep the sync ratio for a screaming solo.");
          } },

        { "Glide Mono", "Lead", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.6f, 0.2f, 3, 0.12f); osc (b, 1, "Analog Square", 0.35f, 0.3f, 1); tune (b, 1, 0, 0, -6);
              flt (b, 1, FilterType::LP24, 4000, 0.25f, 0.15f, 0.5f);
              mono (b, 0.12f); amp (b, 0.004f, 0.4f, 0.85f, 0.25f);
              lfoHz (b, 1, 5.0f, LfoShape::sine()); lfoFx (b, 1, 0.35f, 0.6f); mod (b, LFO (1), PID::oscASemi, 0.006f, true); mod (b, LFO (1), PID::oscBSemi, 0.006f, true);
              env (b, 2, 0.002f, 0.4f, 0.5f, 0.3f); mod (b, ENV (2), PID::flt1Cutoff, 0.12f);
              delay (b, 0.22f, 0.4f); reverb (b, 0.15f, 2.0f); chorus (b, 0.2f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.35f); MA (b, 2, "Vibrato", LFO (1), PID::oscASemi, 0.03f); mod (b, LFO (1), PID::oscBSemi, 0.03f, true, MAC (2));
              M (b, 3, "Echo", PID::fxDelayMix, 0.35f); M (b, 4, "Resonance", PID::flt1Res, 0.35f);
              wheel (b, PID::flt1Cutoff, 0.25f); at (b, PID::oscASemi, 0.01f); vel (b, PID::flt1Cutoff, 0.15f);
              vol (b, -6.0f);
              b.description ("Expressive legato mono lead with portamento and delayed vibrato for singing melodic lines.");
          } },

        { "Screamer", "Lead", [] (B& b)
          {
              osc (b, 0, "Digital Harsh", 0.55f, 0.15f, 3, 0.18f); osc (b, 1, "Hard Sync", 0.4f, 0.3f, 2, 0.2f);
              warp (b, 0, WarpMode::BendPlus, 0.3f);
              flt (b, 1, FilterType::BP12, 2200, 0.4f, 0.2f, 0.7f); b.set (PID::flt1Mix, 0.8f);
              mono (b, 0.04f); amp (b, 0.003f, 0.3f, 0.9f, 0.2f);
              lfo (b, 1, d1_16T, LfoShape::triangle()); mod (b, LFO (1), PID::oscBPos, 0.2f);
              dist (b, DistMode::HardClip, 0.5f, 0.7f, 0.6f); delay (b, 0.15f, 0.3f, d1_8, d1_8D); ott (b, 0.35f);
              M (b, 1, "Scream", PID::fxDistDrive, 0.5f); M (b, 2, "Focus", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Bend", PID::oscAWarpAmt, 0.6f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); wheel (b, PID::oscBPos, 0.3f);
              vol (b, -1.0f);
              b.description ("Overdriven bandpassed mono lead for hard dance and bass-music drops with a piercing top end.");
          } },

        { "Pulse Hero", "Lead", [] (B& b)
          {
              osc (b, 0, "Pulse Width", 0.6f, 0.3f, 3, 0.15f); osc (b, 1, "Analog Saw", 0.35f, 0.2f, 2, 0.15f); tune (b, 1, 0, 0, 7);
              flt (b, 1, FilterType::LP24, 6000, 0.2f, 0.1f, 0.5f);
              amp (b, 0.005f, 0.4f, 0.8f, 0.3f);
              lfo (b, 1, d1_2, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.3f);
              chorus (b, 0.3f, 0.4f); delay (b, 0.2f, 0.35f); reverb (b, 0.15f, 2.0f);
              M (b, 1, "Pulse Width", PID::oscAPos, 0.5f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.35f);
              M (b, 3, "Chorus", PID::fxChorusMix, 0.5f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -7.5f);
              b.description ("Swirling pulse-width lead with a fifth-detuned saw behind it, heroic and 80s-flavoured.");
          } },

        { "Vowel Lead", "Lead", [] (B& b)
          {
              osc (b, 0, "Vowels", 0.6f, 0.0f, 3, 0.1f);
              flt (b, 1, FilterType::LP12, 7000, 0.1f, 0.0f, 0.5f);
              mono (b, 0.06f); amp (b, 0.01f, 0.4f, 0.9f, 0.3f);
              lfoHz (b, 1, 0.4f, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.35f);
              lfoHz (b, 2, 5.0f, LfoShape::sine()); lfoFx (b, 2, 0.4f, 0.5f); mod (b, LFO (2), PID::oscASemi, 0.005f, true);
              reverb (b, 0.2f, 2.2f); delay (b, 0.15f, 0.3f);
              M (b, 1, "Vowel", PID::oscAPos, 0.6f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Space", PID::fxReverbMix, 0.4f); MA (b, 4, "Vibrato", LFO (2), PID::oscASemi, 0.03f);
              wheel (b, PID::oscAPos, 0.4f); at (b, PID::oscAPos, 0.2f);
              vol (b, 0.0f);
              b.description ("A singing lead whose vowel slowly morphs; use the mod wheel to steer the mouth shape by hand.");
          } },

        { "Glass FM Lead", "Lead", [] (B& b)
          {
              osc (b, 0, "FM 1:1", 0.6f, 0.3f, 2, 0.08f); osc (b, 1, "FM 2:1", 0.3f, 0.2f, 1); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::LP12, 12000, 0.1f, 0.0f, 0.5f);
              mono (b, 0.05f); amp (b, 0.003f, 0.5f, 0.75f, 0.3f);
              env (b, 2, 0.0f, 0.6f, 0.2f, 0.3f); mod (b, ENV (2), PID::oscAPos, 0.3f); mod (b, ENV (2), PID::oscBPos, 0.3f);
              delay (b, 0.25f, 0.4f); reverb (b, 0.22f, 2.5f); chorus (b, 0.15f);
              M (b, 1, "FM Depth", PID::oscAPos, 0.5f); M (b, 2, "Sparkle", PID::oscBLevel, 0.4f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.4f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -6.0f);
              b.description ("Bright, glassy FM lead that begins sparkling and settles into a smooth tone; velocity adds metal.");
          } },

        { "Dream Hook", "Lead", [] (B& b)
          {
              osc (b, 0, "Sine to Saw", 0.6f, 0.45f, 5, 0.25f); osc (b, 1, "Basic Shapes", 0.3f, 0.0f, 1); tune (b, 1, 0, 0, 0);
              flt (b, 1, FilterType::LP24, 5500, 0.12f, 0.0f, 0.4f);
              amp (b, 0.01f, 0.5f, 0.8f, 0.5f);
              lfo (b, 1, d1_2, LfoShape::sine()); mod (b, LFO (1), PID::oscAPos, 0.15f);
              chorus (b, 0.35f, 0.45f); delay (b, 0.3f, 0.45f, d1_8D, d1_4); reverb (b, 0.3f, 3.5f, 0.75f); glue (b, -18, 2.0f, 2.0f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Tone Morph", PID::oscAPos, 0.4f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.2f); wheel (b, PID::oscAPos, 0.15f);
              vol (b, -7.5f);
              b.description ("Soft, floating melodic lead drenched in chorus, echo and reverb for emotional hooks.");
          } },

        { "Brass Stab Lead", "Lead", [] (B& b)
          {
              osc (b, 0, "Odd Harmonics", 0.55f, 0.35f, 3, 0.14f); osc (b, 1, "Analog Saw", 0.4f, 0.3f, 3, 0.14f);
              flt (b, 1, FilterType::LP24, 1200, 0.15f, 0.1f, 0.5f);
              amp (b, 0.03f, 0.4f, 0.8f, 0.25f);
              env (b, 2, 0.04f, 0.5f, 0.35f, 0.3f); mod (b, ENV (2), PID::flt1Cutoff, 0.3f); mod (b, ENV (2), PID::oscAPos, 0.15f);
              chorus (b, 0.25f); reverb (b, 0.15f, 1.8f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Blare", PID::oscAPos, 0.5f);
              M (b, 3, "Attack", PID::flt1Res, 0.3f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.25f);
              vol (b, -11.5f);
              b.description ("Synth-brass lead with a swelling filter attack; hit harder for brighter, bolder stabs.");
          } },

        { "Whistle Sine", "Lead", [] (B& b)
          {
              osc (b, 0, "Basic Shapes", 0.65f, 0.0f, 2, 0.04f); osc (b, 1, "Basic Shapes", 0.2f, 0.0f, 1); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::LP12, 8000, 0.05f, 0.0f, 0.5f);
              mono (b, 0.08f); amp (b, 0.015f, 0.4f, 0.9f, 0.3f);
              lfoHz (b, 1, 5.2f, LfoShape::sine()); lfoFx (b, 1, 0.5f, 0.7f); mod (b, LFO (1), PID::oscASemi, 0.007f, true); mod (b, LFO (1), PID::oscBSemi, 0.007f, true);
              delay (b, 0.25f, 0.4f); reverb (b, 0.25f, 2.8f);
              MA (b, 1, "Vibrato", LFO (1), PID::oscASemi, 0.03f); mod (b, LFO (1), PID::oscBSemi, 0.03f, true, MAC (1));
              M (b, 2, "Overtone", PID::oscAPos, 0.3f); M2 (b, 2, PID::oscBLevel, 0.3f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.25f); at (b, PID::oscASemi, 0.02f);
              vol (b, -10.5f);
              b.description ("Pure, airy whistle lead with delayed vibrato; ethereal for ambient and cinematic melodies.");
          } },

        { "Reed Solo", "Lead", [] (B& b)
          {
              osc (b, 0, "Reed", 0.65f, 0.3f, 2, 0.05f); sub (b, SubShape::Rounded, 0.15f, -1);
              flt (b, 1, FilterType::LP12, 3500, 0.2f, 0.05f, 0.6f);
              mono (b, 0.05f); amp (b, 0.02f, 0.4f, 0.85f, 0.2f);
              lfoHz (b, 1, 5.0f, LfoShape::sine()); lfoFx (b, 1, 0.4f, 0.5f); mod (b, LFO (1), PID::oscASemi, 0.005f, true);
              env (b, 2, 0.03f, 0.5f, 0.5f, 0.2f); mod (b, ENV (2), PID::flt1Cutoff, 0.15f);
              reverb (b, 0.2f, 2.0f);
              M (b, 1, "Breath", PID::flt1Cutoff, 0.35f); M (b, 2, "Reediness", PID::oscAPos, 0.5f);
              MA (b, 3, "Vibrato", LFO (1), PID::oscASemi, 0.03f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); at (b, PID::flt1Cutoff, 0.2f); vel (b, PID::flt1Cutoff, 0.2f);
              vol (b, -5.5f);
              b.description ("Warm, nasal reed-instrument solo voice with breath-like filter swells and subtle vibrato.");
          } },

        { "Laser Dive", "Lead", [] (B& b)
          {
              osc (b, 0, "Sync Square", 0.55f, 0.3f, 3, 0.15f);
              flt (b, 1, FilterType::LP24, 8000, 0.25f, 0.1f, 0.5f);
              mono (b); amp (b, 0.001f, 0.45f, 0.7f, 0.2f);
              env (b, 2, 0.0f, 0.15f, 0.0f, 0.1f); mod (b, ENV (2), PID::oscAOctave, 0.2f);
              env (b, 3, 0.0f, 0.5f, 0.2f, 0.2f); mod (b, ENV (3), PID::oscAPos, 0.4f);
              delay (b, 0.25f, 0.4f, d1_8, d1_8D); reverb (b, 0.15f, 1.8f); dist (b, DistMode::SoftClip, 0.25f, 0.5f);
              M (b, 1, "Zap Depth", PID::oscAOctave, 0.2f); M (b, 2, "Sync Amount", PID::oscAPos, 0.5f);
              M (b, 3, "Brightness", PID::flt1Cutoff, 0.3f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAOctave, 0.05f);
              vol (b, -7.0f);
              b.description ("Retro sci-fi lead: every note zaps down from a high pitch into a sync-swept square.");
          } },

        { "Hyper Pulse", "Lead", [] (B& b)
          {
              osc (b, 0, "Analog Square", 0.6f, 0.4f, 4, 0.3f); osc (b, 1, "Analog Saw", 0.3f, 0.3f, 3, 0.25f); tune (b, 1, -1, 0);
              flt (b, 1, FilterType::LP24, 5000, 0.2f, 0.1f, 0.5f);
              amp (b, 0.003f, 0.3f, 0.75f, 0.2f);
              env (b, 2, 0.0f, 0.35f, 0.2f, 0.2f); mod (b, ENV (2), PID::flt1Cutoff, 0.2f);
              hyper (b, 0.45f, 0.35f, 6); delay (b, 0.18f, 0.3f); reverb (b, 0.12f, 1.5f); ott (b, 0.25f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Hyper", PID::fxHyperMix, 0.5f);
              M (b, 3, "Pulse Width", PID::oscAPos, 0.5f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::fxHyperDetune, 0.4f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -8.0f);
              b.description ("Festival-ready pulse lead stacked through the Hyper effect for an enormous, shimmering width.");
          } },

        { "Stadium Anthem", "Lead", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.5f, 0.2f, 9, 0.45f); osc (b, 1, "Analog Square", 0.3f, 0.3f, 3, 0.2f); tune (b, 1, -1, 0);
              sub (b, SubShape::Saw, 0.15f, -1);
              flt (b, 1, FilterType::LP24, 6500, 0.15f, 0.05f, 0.5f);
              amp (b, 0.006f, 0.5f, 0.85f, 0.45f);
              env (b, 2, 0.0f, 0.6f, 0.3f, 0.3f); mod (b, ENV (2), PID::flt1Cutoff, 0.1f);
              chorus (b, 0.25f); delay (b, 0.22f, 0.4f, d1_4D, d1_4); reverb (b, 0.28f, 3.5f, 0.8f); glue (b, -15, 3.0f, 2.0f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Spread", PID::oscADetune, 0.5f);
              M (b, 3, "Space", PID::fxReverbMix, 0.45f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscADetune, 0.25f); wheel (b, PID::flt1Cutoff, 0.15f);
              vol (b, -6.5f);
              b.description ("Nine-voice unison saw anthem lead with an octave-down square for stadium-sized choruses.");
          } },

//==============================================================================
// PAD
//==============================================================================
        { "Slow Tide", "Pad", [] (B& b)
          {
              osc (b, 0, "Harmonic Sweep", 0.5f, 0.2f, 4, 0.25f); osc (b, 1, "Analog Saw", 0.3f, 0.5f, 3, 0.3f); tune (b, 1, 0, 0, 5);
              flt (b, 1, FilterType::LP24, 3500, 0.12f, 0.0f, 0.4f);
              amp (b, 1.2f, 1.0f, 0.85f, 1.8f);
              lfoHz (b, 1, 0.12f, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.5f); mod (b, LFO (1), PID::flt1Cutoff, 0.1f);
              lfoHz (b, 2, 0.08f, LfoShape::sine()); mod (b, LFO (2), PID::oscBPos, 0.4f);
              chorus (b, 0.3f, 0.4f, 0.3f); reverb (b, 0.35f, 5.0f, 0.8f, 0.55f, 25);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Evolve", PID::oscAPos, 0.5f);
              M (b, 3, "Width", PID::fxChorusMix, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f); at (b, PID::oscAPos, 0.2f);
              vol (b, -5.0f);
              b.description ("Slowly evolving wavetable pad whose harmonic sweep rises and falls like a tide.");
          } },

        { "Glass Cathedral", "Pad", [] (B& b)
          {
              osc (b, 0, "Bell Partials", 0.45f, 0.6f, 3, 0.12f); osc (b, 1, "Basic Shapes", 0.35f, 0.0f, 2, 0.1f);
              flt (b, 1, FilterType::LP12, 7000, 0.1f, 0.0f, 0.4f);
              amp (b, 0.8f, 1.0f, 0.8f, 2.5f);
              lfoHz (b, 1, 0.15f, LfoShape::sine()); mod (b, LFO (1), PID::oscAPos, 0.3f);
              chorus (b, 0.3f, 0.35f, 0.25f); reverb (b, 0.45f, 8.0f, 0.9f, 0.4f, 30); delay (b, 0.15f, 0.4f, d1_4D, d1_4, 1, 5000);
              M (b, 1, "Shimmer", PID::oscAPos, 0.4f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.4f);
              M (b, 3, "Reverb", PID::fxReverbMix, 0.4f); M (b, 4, "Sine Layer", PID::oscBLevel, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); at (b, PID::flt1Cutoff, 0.2f);
              vol (b, -10.0f);
              b.description ("Crystalline bell-partial pad blooming into a huge cathedral reverb.");
          } },

        { "Warm Drift", "Pad", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.5f, 0.3f, 5, 0.3f); osc (b, 1, "Analog Square", 0.3f, 0.4f, 3, 0.25f); tune (b, 1, 0, 0, -7);
              b.set (PID::voiceSpread, 0.5f);
              flt (b, 1, FilterType::LP24, 1800, 0.15f, 0.05f, 0.5f);
              amp (b, 0.6f, 1.0f, 0.85f, 1.2f);
              env (b, 2, 0.8f, 1.5f, 0.6f, 1.0f); mod (b, ENV (2), PID::flt1Cutoff, 0.15f);
              lfoHz (b, 1, 0.2f, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (1), PID::flt1Cutoff, 0.06f);
              chorus (b, 0.4f, 0.45f, 0.35f); reverb (b, 0.25f, 3.5f, 0.7f); eq (b, 0, 0, 1000, -2, 120, 6000);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Detune", PID::oscADetune, 0.5f);
              M (b, 3, "Chorus", PID::fxChorusMix, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -8.5f);
              b.description ("Lush analog-style pad with drifting oscillators and a slow filter swell, perfect for warm chords.");
          } },

        { "Grain Cloud", "Pad", [] (B& b)
          {
              grain (b, 0, 0.6f, 0.12f, 0.6f, 0.25f, 2, 0.15f);
              flt (b, 1, FilterType::LP12, 5000, 0.1f, 0.0f, 0.3f);
              amp (b, 1.0f, 1.0f, 0.9f, 2.0f);
              lfoHz (b, 1, 0.1f, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (1), PID::oscAGrainSpray, 0.25f); mod (b, LFO (1), PID::oscAGrainSize, 0.1f);
              chorus (b, 0.25f, 0.3f); reverb (b, 0.4f, 6.0f, 0.85f); delay (b, 0.18f, 0.4f, d1_4D, d1_4, 1, 5000);
              M (b, 1, "Grain Size", PID::oscAGrainSize, 0.4f); M (b, 2, "Spray", PID::oscAGrainSpray, 0.5f);
              M (b, 3, "Density", PID::oscAGrainDens, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAGrainSpray, 0.4f); at (b, PID::flt1Cutoff, 0.2f);
              vol (b, -1.5f);
              b.description ("Granular cloud of the built-in glass sample, shimmering and diffuse with drifting grain scatter.");
          } },

        { "Frozen Grains", "Pad", [] (B& b)
          {
              grain (b, 0, 0.55f, 0.25f, 0.8f, 0.1f, 3, 0.1f); osc (b, 1, "Sine to Saw", 0.2f, 0.2f, 2, 0.1f);
              flt (b, 1, FilterType::LP24, 2500, 0.2f, 0.0f, 0.5f);
              amp (b, 1.5f, 1.0f, 0.9f, 3.0f);
              lfoHz (b, 1, 0.07f, LfoShape::sine()); mod (b, LFO (1), PID::flt1Cutoff, 0.15f); mod (b, LFO (1), PID::oscAGrainSpray, 0.15f);
              reverb (b, 0.45f, 9.0f, 0.9f, 0.6f, 40); b.set (PID::fxReverbMod, 0.5f); chorus (b, 0.2f);
              M (b, 1, "Thaw", PID::flt1Cutoff, 0.4f); M (b, 2, "Grain Size", PID::oscAGrainSize, 0.4f);
              M (b, 3, "Spray", PID::oscAGrainSpray, 0.6f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); wheel (b, PID::oscAGrainSpray, 0.2f);
              vol (b, -4.5f);
              b.description ("Slow, large-grain texture that feels frozen in time, with a subtle saw layer for body.");
          } },

        { "Choir Mist", "Pad", [] (B& b)
          {
              osc (b, 0, "Choir", 0.55f, 0.2f, 5, 0.2f); osc (b, 1, "Vowels", 0.2f, 0.3f, 2, 0.15f);
              flt (b, 1, FilterType::LP12, 5500, 0.1f, 0.0f, 0.4f);
              amp (b, 0.9f, 1.0f, 0.85f, 1.8f);
              lfoHz (b, 1, 0.13f, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.4f);
              lfoHz (b, 2, 0.09f, LfoShape::sine()); mod (b, LFO (2), PID::oscBPos, 0.4f);
              chorus (b, 0.25f, 0.35f); reverb (b, 0.4f, 5.5f, 0.85f);
              M (b, 1, "Vowel", PID::oscAPos, 0.5f); M (b, 2, "Air", PID::flt1Cutoff, 0.4f);
              M (b, 3, "Layer", PID::oscBLevel, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); at (b, PID::flt1Cutoff, 0.2f);
              vol (b, -5.0f);
              b.description ("Misty choral pad with two vowel layers drifting in and out of phase.");
          } },

        { "String Machine", "Pad", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.5f, 0.35f, 6, 0.22f); osc (b, 1, "Analog Saw", 0.3f, 0.4f, 3, 0.2f); tune (b, 1, 1, 0, 4);
              flt (b, 1, FilterType::LP12, 3500, 0.1f, 0.0f, 0.5f);
              amp (b, 0.35f, 0.8f, 0.85f, 0.8f);
              chorus (b, 0.5f, 0.55f, 0.4f, 3); phaser (b, 0.18f, 0.15f, 0.5f); reverb (b, 0.22f, 3.0f, 0.7f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.45f); M (b, 2, "Ensemble", PID::fxChorusMix, 0.4f);
              M (b, 3, "Phase", PID::fxPhaserMix, 0.5f); M (b, 4, "Octave Layer", PID::oscBLevel, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -4.0f);
              b.description ("Vintage string-ensemble pad: layered saws, triple chorus and a touch of phaser.");
          } },

        { "Spectrum Bloom", "Pad", [] (B& b)
          {
              osc (b, 0, "Resonant Sweep", 0.5f, 0.1f, 4, 0.2f); osc (b, 1, "Spectral Tilt", 0.35f, 0.3f, 3, 0.2f);
              flt (b, 1, FilterType::LP24, 5000, 0.12f, 0.0f, 0.4f);
              amp (b, 1.0f, 1.0f, 0.85f, 2.0f);
              env (b, 2, 2.0f, 2.0f, 0.5f, 2.0f); mod (b, ENV (2), PID::oscAPos, 0.45f);
              lfoHz (b, 1, 0.11f, LfoShape::triangle()); mod (b, LFO (1), PID::oscBPos, 0.4f);
              chorus (b, 0.3f); reverb (b, 0.35f, 5.0f, 0.8f); delay (b, 0.12f, 0.35f, d1_4D, d1_4, 1, 5000);
              M (b, 1, "Bloom", PID::oscAPos, 0.5f); M (b, 2, "Tilt", PID::oscBPos, 0.5f);
              M (b, 3, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); at (b, PID::oscBPos, 0.2f);
              vol (b, 0.0f);
              b.description ("Each chord blossoms as a resonant spectral peak sweeps up through the harmonics.");
          } },

        { "Sunset Keys Pad", "Pad", [] (B& b)
          {
              osc (b, 0, "Even Harmonics", 0.5f, 0.3f, 4, 0.18f); osc (b, 1, "Basic Shapes", 0.3f, 0.3f, 2, 0.1f);
              flt (b, 1, FilterType::LadderLP, 2800, 0.15f, 0.1f, 0.5f);
              amp (b, 0.25f, 1.2f, 0.7f, 1.2f);
              env (b, 2, 0.2f, 1.5f, 0.3f, 1.0f); mod (b, ENV (2), PID::flt1Cutoff, 0.2f);
              chorus (b, 0.35f, 0.4f, 0.3f); reverb (b, 0.28f, 3.5f); delay (b, 0.12f, 0.35f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Warmth", PID::oscBLevel, 0.4f);
              M (b, 3, "Chorus", PID::fxChorusMix, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.15f);
              vol (b, -5.5f);
              b.description ("Mellow golden-hour pad with a gentle pluck of filter on each chord change.");
          } },

        { "Dark Matter", "Pad", [] (B& b)
          {
              osc (b, 0, "Spectral Tilt", 0.5f, 0.1f, 5, 0.25f); osc (b, 1, "Reese Stack", 0.3f, 0.2f, 2, 0.2f); tune (b, 1, -1, 0);
              sub (b, SubShape::Sine, 0.25f);
              flt (b, 1, FilterType::LP24, 900, 0.3f, 0.1f, 0.4f);
              amp (b, 1.5f, 1.0f, 0.9f, 3.0f);
              lfoHz (b, 1, 0.07f, LfoShape::sine()); mod (b, LFO (1), PID::flt1Cutoff, 0.18f);
              lfoHz (b, 2, 0.05f, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (2), PID::oscAPos, 0.3f);
              reverb (b, 0.4f, 7.0f, 0.9f, 0.7f, 20); dist (b, DistMode::SoftClip, 0.2f, 0.4f); chorus (b, 0.2f);
              M (b, 1, "Cutoff", PID::flt1Cutoff, 0.5f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Darkness", PID::oscAPos, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.35f); at (b, PID::flt1Res, 0.2f);
              vol (b, -8.5f);
              b.description ("Brooding, low-passed pad with an unsettled undertow, made for cinematic tension.");
          } },

        { "Shimmer Veil", "Pad", [] (B& b)
          {
              osc (b, 0, "Sine to Saw", 0.4f, 0.25f, 5, 0.2f); osc (b, 1, "Bell Partials", 0.25f, 0.5f, 2, 0.1f); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::LP12, 9000, 0.1f, 0.0f, 0.4f);
              amp (b, 1.0f, 1.0f, 0.85f, 2.5f);
              lfoHz (b, 1, 0.18f, LfoShape::sine()); mod (b, LFO (1), PID::oscAPos, 0.3f);
              hyper (b, 0.3f, 0.25f, 5); chorus (b, 0.2f); reverb (b, 0.5f, 8.0f, 0.9f, 0.35f, 30); delay (b, 0.15f, 0.45f, d1_4D, d1_2T, 1, 6000);
              M (b, 1, "Shimmer", PID::oscBLevel, 0.4f); M (b, 2, "Hyper", PID::fxHyperMix, 0.5f);
              M (b, 3, "Brightness", PID::flt1Cutoff, 0.3f); M (b, 4, "Reverb", PID::fxReverbMix, 0.35f);
              wheel (b, PID::oscBLevel, 0.3f); at (b, PID::fxHyperMix, 0.2f);
              vol (b, -5.5f);
              b.description ("Airy veil of detuned sines and bell harmonics with a wide hyper chorus and long tail.");
          } },

        { "Reed Organ Pad", "Pad", [] (B& b)
          {
              osc (b, 0, "Reed", 0.5f, 0.3f, 3, 0.1f); osc (b, 1, "Odd Harmonics", 0.3f, 0.25f, 2, 0.1f); tune (b, 1, 0, 0, 3);
              flt (b, 1, FilterType::LP12, 3200, 0.1f, 0.0f, 0.5f);
              amp (b, 0.4f, 0.8f, 0.9f, 0.9f);
              lfoHz (b, 1, 0.3f, LfoShape::sine()); mod (b, LFO (1), PID::oscAPos, 0.2f);
              chorus (b, 0.3f); reverb (b, 0.28f, 3.5f); eq (b, 0, 1, 700, -2, 120, 7000);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Reediness", PID::oscAPos, 0.5f);
              M (b, 3, "Hollow", PID::oscBPos, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); at (b, PID::flt1Cutoff, 0.2f);
              vol (b, -10.0f);
              b.description ("Breathy accordion-like pad built from reed and hollow odd-harmonic layers.");
          } },

        { "Sine Bloom", "Pad", [] (B& b)
          {
              osc (b, 0, "Sine to Saw", 0.5f, 0.1f, 4, 0.15f); sub (b, SubShape::Sine, 0.2f, -1);
              flt (b, 1, FilterType::LP12, 4500, 0.08f, 0.0f, 0.4f);
              amp (b, 0.9f, 1.0f, 0.9f, 2.0f);
              env (b, 2, 1.5f, 3.0f, 0.4f, 2.0f); mod (b, ENV (2), PID::oscAPos, 0.5f);
              chorus (b, 0.3f, 0.4f, 0.3f); reverb (b, 0.35f, 5.0f, 0.8f);
              M (b, 1, "Harmonics", PID::oscAPos, 0.5f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.4f);
              M (b, 3, "Sub", PID::subLevel, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); at (b, PID::flt1Cutoff, 0.2f);
              vol (b, -7.0f);
              b.description ("Pure sine pad that slowly grows overtones after each key press, soft and meditative.");
          } },

        { "Breathing Walk", "Pad", [] (B& b)
          {
              osc (b, 0, "Random Walk", 0.5f, 0.2f, 3, 0.18f); osc (b, 1, "Hollow Pulse", 0.3f, 0.3f, 3, 0.2f);
              flt (b, 1, FilterType::LP24, 2200, 0.2f, 0.05f, 0.5f);
              amp (b, 0.9f, 1.0f, 0.85f, 1.8f);
              lfo (b, 1, d2bar, LfoShape::sine()); mod (b, LFO (1), PID::flt1Cutoff, 0.15f); mod (b, LFO (1), PID::oscAPos, 0.25f);
              lfo (b, 2, d4bar, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (2), PID::oscBPos, 0.4f);
              chorus (b, 0.3f); reverb (b, 0.3f, 4.5f, 0.8f);
              M (b, 1, "Breath Depth", PID::flt1Cutoff, 0.35f); M (b, 2, "Walk", PID::oscAPos, 0.5f);
              M (b, 3, "Hollow", PID::oscBLevel, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f); vel (b, PID::oscAPos, 0.1f);
              vol (b, -3.5f);
              b.description ("Organic pad that inhales and exhales on a two-bar cycle while wavetables wander on their own.");
          } },

//==============================================================================
// PLUCK
//==============================================================================
        { "Glass Pluck", "Pluck", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.6f, 0.0f, 2, 0.1f);
              flt (b, 1, FilterType::LP24, 400, 0.2f, 0.0f, 0.5f);
              amp (b, 0.001f, 0.45f, 0.0f, 0.4f);
              env (b, 2, 0.0f, 0.35f, 0.0f, 0.3f); mod (b, ENV (2), PID::flt1Cutoff, 0.5f); mod (b, ENV (2), PID::oscAPos, 0.4f);
              delay (b, 0.25f, 0.4f); reverb (b, 0.2f, 2.0f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.35f); M (b, 2, "Decay Tone", PID::oscAPos, 0.5f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.25f);
              vol (b, -7.5f);
              b.description ("Classic filter-envelope pluck, bright on the attack and quickly mellowing, with tempo echoes.");
          } },

        { "Marimba Wood", "Pluck", [] (B& b)
          {
              osc (b, 0, "Sine Fold", 0.6f, 0.15f, 1); osc (b, 1, "Basic Shapes", 0.25f, 0.0f, 1); tune (b, 1, 2, 0);
              flt (b, 1, FilterType::LP12, 5000, 0.1f, 0.0f, 0.6f);
              amp (b, 0.001f, 0.35f, 0.0f, 0.35f);
              env (b, 2, 0.0f, 0.2f, 0.0f, 0.2f); mod (b, ENV (2), PID::oscAPos, 0.5f);
              reverb (b, 0.2f, 1.8f); eq (b, 0, 2, 1500, 0);
              M (b, 1, "Hardness", PID::oscAPos, 0.5f); M (b, 2, "Tone", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Overtone", PID::oscBLevel, 0.4f); M (b, 4, "Room", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.25f); vel (b, PID::oscAPos, 0.25f);
              vol (b, -10.0f);
              b.description ("Mallet-struck wooden tone: folded sine body with a short harmonic strike.");
          } },

        { "Pizzicato Saw", "Pluck", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.6f, 0.2f, 3, 0.12f);
              flt (b, 1, FilterType::LadderLP, 600, 0.25f, 0.1f, 0.6f);
              amp (b, 0.001f, 0.28f, 0.0f, 0.2f);
              env (b, 2, 0.0f, 0.2f, 0.0f, 0.2f); mod (b, ENV (2), PID::flt1Cutoff, 0.4f);
              chorus (b, 0.2f); reverb (b, 0.15f, 1.5f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Detune", PID::oscADetune, 0.5f); M (b, 4, "Chorus", PID::fxChorusMix, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.25f);
              vol (b, -2.5f);
              b.description ("Short staccato saw pluck, a rhythmic workhorse for stabs and arpeggio lines.");
          } },

        { "Kalimba Tine", "Pluck", [] (B& b)
          {
              osc (b, 0, "Bell Partials", 0.55f, 0.3f, 1); tune (b, 0, 0, 0);
              flt (b, 1, FilterType::LP12, 6000, 0.1f, 0.0f, 0.6f);
              amp (b, 0.001f, 0.9f, 0.0f, 0.6f); b.set (PID::env1DCurve, 0.7f);
              env (b, 2, 0.0f, 0.15f, 0.0f, 0.15f); mod (b, ENV (2), PID::oscAPos, 0.35f);
              delay (b, 0.25f, 0.4f, d1_8D, d1_4, 1, 6000); reverb (b, 0.25f, 2.5f);
              M (b, 1, "Metallic", PID::oscAPos, 0.5f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -5.0f);
              b.description ("Plucked metal tines with a soft ring, sweet and toy-like for lofi and chill melodies.");
          } },

        { "Harp Strings", "Pluck", [] (B& b)
          {
              osc (b, 0, "Odd Harmonics", 0.6f, 0.3f, 2, 0.06f);
              flt (b, 1, FilterType::LP24, 1500, 0.1f, 0.0f, 0.7f);
              amp (b, 0.001f, 1.2f, 0.0f, 0.8f); b.set (PID::env1DCurve, 0.65f);
              env (b, 2, 0.0f, 0.5f, 0.0f, 0.3f); mod (b, ENV (2), PID::flt1Cutoff, 0.3f); mod (b, ENV (2), PID::oscAPos, -0.2f);
              chorus (b, 0.2f, 0.3f); reverb (b, 0.3f, 3.5f, 0.75f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Pick Position", PID::oscAPos, 0.5f);
              M (b, 3, "Sustain", PID::env1Decay, 0.25f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.2f);
              vol (b, -6.0f);
              b.description ("Soft plucked strings with a long gentle decay and warm, airy reverb.");
          } },

        { "FM Droplet", "Pluck", [] (B& b)
          {
              osc (b, 0, "FM 1:2", 0.6f, 0.05f, 1);
              flt (b, 1, FilterType::LP12, 10000, 0.05f, 0.0f, 0.4f);
              amp (b, 0.001f, 0.4f, 0.0f, 0.35f);
              env (b, 2, 0.0f, 0.18f, 0.0f, 0.15f); mod (b, ENV (2), PID::oscAPos, 0.6f);
              delay (b, 0.3f, 0.45f, d1_8D, d1_8, 1, 6000); reverb (b, 0.2f, 2.2f);
              M (b, 1, "FM Amount", PID::oscAPos, 0.6f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.3f);
              vol (b, -7.0f);
              b.description ("Plinky FM pluck whose modulation index collapses with each note, like a water drop.");
          } },

        { "Sync Stab Pluck", "Pluck", [] (B& b)
          {
              osc (b, 0, "Hard Sync", 0.55f, 0.1f, 3, 0.15f);
              flt (b, 1, FilterType::LP24, 1500, 0.2f, 0.1f, 0.5f);
              amp (b, 0.001f, 0.25f, 0.0f, 0.2f);
              env (b, 2, 0.0f, 0.2f, 0.0f, 0.15f); mod (b, ENV (2), PID::oscAPos, 0.4f); mod (b, ENV (2), PID::flt1Cutoff, 0.25f);
              delay (b, 0.18f, 0.3f); reverb (b, 0.12f, 1.4f); dist (b, DistMode::SoftClip, 0.2f, 0.5f);
              M (b, 1, "Sync Sweep", PID::oscAPos, 0.5f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Drive", PID::fxDistDrive, 0.5f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -3.5f);
              b.description ("Zappy sync-sweep stab for electro and techno; short, sharp and slightly dirty.");
          } },

        { "Rubber Band", "Pluck", [] (B& b)
          {
              osc (b, 0, "Analog Square", 0.6f, 0.4f, 2, 0.08f); sub (b, SubShape::Sine, 0.25f);
              flt (b, 1, FilterType::LadderLP, 350, 0.4f, 0.15f, 0.5f);
              amp (b, 0.001f, 0.3f, 0.0f, 0.2f);
              env (b, 2, 0.0f, 0.18f, 0.0f, 0.15f); mod (b, ENV (2), PID::flt1Cutoff, 0.45f); mod (b, ENV (2), PID::oscASemi, 0.2f);
              chorus (b, 0.2f); reverb (b, 0.12f, 1.2f);
              M (b, 1, "Boing", PID::flt1Cutoff, 0.4f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Sub", PID::subLevel, 0.4f); M (b, 4, "Chorus", PID::fxChorusMix, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.2f);
              vol (b, -7.0f);
              b.description ("Boingy rubbery pluck with a tiny pitch bend into the note and a resonant filter snap.");
          } },

        { "Wire Brush", "Pluck", [] (B& b)
          {
              osc (b, 0, "Comb Spectrum", 0.6f, 0.2f, 2, 0.08f);
              flt (b, 1, FilterType::LP12, 7000, 0.1f, 0.0f, 0.6f);
              amp (b, 0.001f, 0.5f, 0.0f, 0.4f);
              env (b, 2, 0.0f, 0.4f, 0.0f, 0.3f); mod (b, ENV (2), PID::oscAPos, 0.5f);
              reverb (b, 0.25f, 2.5f); delay (b, 0.18f, 0.35f, d1_8D, d1_4, 1, 5500);
              M (b, 1, "Comb Spread", PID::oscAPos, 0.5f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -7.0f);
              b.description ("Brittle, comb-filtered string pluck reminiscent of a wire-strung zither.");
          } },

        { "Mallet Echo", "Pluck", [] (B& b)
          {
              osc (b, 0, "Even Harmonics", 0.6f, 0.2f, 2, 0.08f); osc (b, 1, "Bell Partials", 0.2f, 0.4f, 1); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::LP12, 5500, 0.1f, 0.0f, 0.6f);
              amp (b, 0.001f, 0.45f, 0.0f, 0.35f);
              env (b, 2, 0.0f, 0.25f, 0.0f, 0.2f); mod (b, ENV (2), PID::oscAPos, 0.4f);
              delay (b, 0.38f, 0.55f, d1_8D, d1_8, 1, 5000); reverb (b, 0.25f, 3.0f, 0.7f);
              M (b, 1, "Strike", PID::oscAPos, 0.5f); M (b, 2, "Bell Layer", PID::oscBLevel, 0.4f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Feedback", PID::fxDelayFb, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -5.0f);
              b.description ("Soft mallet pluck with a bell shimmer, feeding a long dotted ping-pong echo.");
          } },

//==============================================================================
// KEYS
//==============================================================================
        { "Tine Piano", "Keys", [] (B& b)
          {
              osc (b, 0, "FM 1:1", 0.55f, 0.15f, 1); osc (b, 1, "FM 2:1", 0.2f, 0.2f, 1); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::LP12, 7000, 0.05f, 0.0f, 0.5f);
              amp (b, 0.002f, 1.6f, 0.25f, 0.5f); b.set (PID::env1DCurve, 0.5f); b.set (PID::velToAmp, 0.6f);
              env (b, 2, 0.0f, 0.5f, 0.1f, 0.3f); mod (b, ENV (2), PID::oscAPos, 0.3f); mod (b, ENV (2), PID::oscBPos, 0.3f);
              chorus (b, 0.3f, 0.3f, 0.5f); phaser (b, 0.15f, 0.25f, 0.4f); reverb (b, 0.18f, 2.0f); eq (b, 1, 0, 1000, 0);
              M (b, 1, "Bark", PID::oscAPos, 0.5f); M (b, 2, "Tine Layer", PID::oscBLevel, 0.4f);
              M (b, 3, "Chorus", PID::fxChorusMix, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.35f); vel (b, PID::oscBLevel, 0.2f);
              vol (b, -7.0f);
              b.description ("Electric-piano voice: velocity-sensitive FM tines with a soft bark and a lush chorus.");
          } },

        { "Velvet Rhodes", "Keys", [] (B& b)
          {
              osc (b, 0, "FM 2:1", 0.55f, 0.12f, 2, 0.04f); sub (b, SubShape::Sine, 0.2f, -1);
              flt (b, 1, FilterType::LP12, 4500, 0.05f, 0.0f, 0.5f);
              amp (b, 0.003f, 1.8f, 0.2f, 0.45f); b.set (PID::velToAmp, 0.55f);
              env (b, 2, 0.0f, 0.6f, 0.05f, 0.3f); mod (b, ENV (2), PID::oscAPos, 0.25f);
              chorus (b, 0.4f, 0.4f, 0.55f); reverb (b, 0.2f, 2.2f); delay (b, 0.1f, 0.3f);
              M (b, 1, "Warmth", PID::flt1Cutoff, 0.4f); M (b, 2, "Bell", PID::oscAPos, 0.5f);
              M (b, 3, "Chorus", PID::fxChorusMix, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.3f); vel (b, PID::flt1Cutoff, 0.15f);
              vol (b, -4.5f);
              b.description ("Warm, smoky electric piano with sub-weight and wide stereo chorus for neo-soul chords.");
          } },

        { "Drawbar Organ", "Keys", [] (B& b)
          {
              osc (b, 0, "Organ Drawbars", 0.55f, 0.3f, 1);
              flt (b, 1, FilterType::LP12, 9000, 0.05f, 0.0f, 0.5f);
              amp (b, 0.004f, 0.3f, 1.0f, 0.06f); b.set (PID::velToAmp, 0.1f);
              lfoHz (b, 1, 6.0f, LfoShape::sine(), LfoMode::Free); mod (b, LFO (1), PID::oscAPos, 0.02f);
              chorus (b, 0.35f, 0.35f, 5.5f, 2); phaser (b, 0.15f, 0.8f, 0.3f); reverb (b, 0.15f, 1.5f); dist (b, DistMode::Tube, 0.2f, 0.5f);
              M (b, 1, "Drawbars", PID::oscAPos, 0.6f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Rotary", PID::fxChorusMix, 0.5f); M (b, 4, "Drive", PID::fxDistDrive, 0.5f);
              wheel (b, PID::oscAPos, 0.3f); wheel (b, PID::fxChorusMix, 0.2f);
              vol (b, -2.5f);
              b.description ("Tonewheel organ: drawbar harmonics via wavetable position, rotary-style chorus and gentle tube warmth.");
          } },

        { "Rock Organ", "Keys", [] (B& b)
          {
              osc (b, 0, "Organ Drawbars", 0.5f, 0.55f, 1); osc (b, 1, "Odd Harmonics", 0.2f, 0.2f, 1); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::HP12, 80, 0.05f);
              amp (b, 0.002f, 0.3f, 1.0f, 0.06f);
              env (b, 2, 0.0f, 0.1f, 0.0f, 0.1f); mod (b, ENV (2), PID::oscBLevel, 0.3f);
              dist (b, DistMode::Tube, 0.5f, 0.8f); chorus (b, 0.3f, 0.4f, 6.5f, 2); phaser (b, 0.2f, 0.9f, 0.4f); reverb (b, 0.12f, 1.3f);
              M (b, 1, "Drawbars", PID::oscAPos, 0.45f); M (b, 2, "Key Click", PID::oscBLevel, 0.5f);
              M (b, 3, "Overdrive", PID::fxDistDrive, 0.45f); M (b, 4, "Leslie", PID::fxPhaserMix, 0.5f);
              wheel (b, PID::fxDistDrive, 0.3f); wheel (b, PID::oscAPos, 0.15f);
              vol (b, -3.5f);
              b.description ("Overdriven drawbar organ with percussive key-click and fast rotary swirl for rock and gospel.");
          } },

        { "Bell Tower", "Keys", [] (B& b)
          {
              osc (b, 0, "Bell Partials", 0.55f, 0.6f, 1); osc (b, 1, "FM 1:7 Metal", 0.2f, 0.1f, 1); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::LP12, 9000, 0.05f, 0.0f, 0.6f);
              amp (b, 0.001f, 3.0f, 0.0f, 2.0f); b.set (PID::env1DCurve, 0.6f);
              env (b, 2, 0.0f, 1.5f, 0.0f, 0.5f); mod (b, ENV (2), PID::oscAPos, -0.4f); mod (b, ENV (2), PID::oscBPos, 0.3f);
              reverb (b, 0.35f, 5.0f, 0.85f, 0.4f); delay (b, 0.12f, 0.35f, d1_4D, d1_4, 1, 5000);
              M (b, 1, "Brightness", PID::oscAPos, 0.4f); M (b, 2, "Metal Strike", PID::oscBLevel, 0.5f);
              M (b, 3, "Space", PID::fxReverbMix, 0.4f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscBLevel, 0.3f);
              vol (b, -10.5f);
              b.description ("Resonant struck bell with a long, inharmonic ring and a metallic initial clang.");
          } },

        { "Metal Chimes", "Keys", [] (B& b)
          {
              osc (b, 0, "FM 1:7 Metal", 0.5f, 0.3f, 2, 0.05f);
              flt (b, 1, FilterType::HP12, 300, 0.05f, 0.0f, 0.3f);
              amp (b, 0.001f, 2.0f, 0.0f, 1.5f);
              env (b, 2, 0.0f, 0.8f, 0.0f, 0.4f); mod (b, ENV (2), PID::oscAPos, 0.5f);
              chorus (b, 0.25f, 0.3f); reverb (b, 0.35f, 4.0f, 0.8f); delay (b, 0.15f, 0.4f, d1_8D, d1_4);
              M (b, 1, "Metal", PID::oscAPos, 0.5f); M (b, 2, "Body", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Shimmer", PID::fxChorusMix, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.3f);
              vol (b, -6.0f);
              b.description ("Glittering wind-chime keys with dense FM overtones that decay into reverb.");
          } },

        { "Clav Snap", "Keys", [] (B& b)
          {
              osc (b, 0, "Pulse Width", 0.8f, 0.45f, 1); osc (b, 1, "Analog Square", 0.3f, 0.2f, 1); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::BP12, 2500, 0.2f, 0.0f, 0.6f); b.set (PID::flt1Level, 2.0f);
              amp (b, 0.001f, 0.35f, 0.15f, 0.12f);
              env (b, 2, 0.0f, 0.12f, 0.0f, 0.1f); mod (b, ENV (2), PID::flt1Cutoff, 0.3f);
              phaser (b, 0.25f, 0.4f, 0.6f); reverb (b, 0.1f, 1.2f); eq (b, 0, 2, 2500, 1);
              M (b, 1, "Snap", PID::flt1Cutoff, 0.35f); M (b, 2, "Pulse Width", PID::oscAPos, 0.4f);
              M (b, 3, "Phaser", PID::fxPhaserMix, 0.5f); M (b, 4, "Octave", PID::oscBLevel, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.3f);
              vol (b, 0.0f);
              b.description ("Funky clavinet-style keys with a snappy bandpass attack that digs in with velocity.");
          } },

        { "Wurly Dust", "Keys", [] (B& b)
          {
              osc (b, 0, "Triangle Fold", 0.6f, 0.25f, 1);
              flt (b, 1, FilterType::LP12, 3500, 0.1f, 0.0f, 0.5f);
              amp (b, 0.003f, 1.4f, 0.25f, 0.4f); b.set (PID::velToAmp, 0.6f);
              env (b, 2, 0.0f, 0.5f, 0.1f, 0.2f); mod (b, ENV (2), PID::oscAPos, 0.3f);
              dist (b, DistMode::Asymmetric, 0.25f, 0.5f); lofi (b, 0.5f, 12.0f, 26000.0f, 0.1f, 0.25f); chorus (b, 0.25f); reverb (b, 0.18f, 2.0f);
              M (b, 1, "Bark", PID::oscAPos, 0.5f); M (b, 2, "Tone", PID::flt1Cutoff, 0.4f);
              M (b, 3, "Dust", PID::fxLofiMix, 0.4f); M (b, 4, "Drive", PID::fxDistDrive, 0.5f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.3f);
              vol (b, -2.5f);
              b.description ("Dusty tape-worn electric piano with asymmetric grit and a little wow, great for lofi beats.");
          } },

        { "Music Box", "Keys", [] (B& b)
          {
              osc (b, 0, "Bell Partials", 0.5f, 0.35f, 1); tune (b, 0, 1, 0); osc (b, 1, "Basic Shapes", 0.2f, 0.0f, 1); tune (b, 1, 2, 0);
              flt (b, 1, FilterType::LP12, 12000, 0.05f, 0.0f, 0.5f);
              amp (b, 0.001f, 0.9f, 0.0f, 0.5f);
              env (b, 2, 0.0f, 0.2f, 0.0f, 0.2f); mod (b, ENV (2), PID::oscAPos, 0.3f);
              delay (b, 0.2f, 0.35f, d1_8D, d1_4, 1, 7000); reverb (b, 0.3f, 3.0f, 0.7f); lofi (b, 0.15f, 14.0f, 30000.0f, 0.0f, 0.3f);
              M (b, 1, "Tine Tone", PID::oscAPos, 0.5f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Wobble", PID::fxLofiMix, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -3.5f);
              b.description ("Tiny wind-up music box: bright comb tines, a little tape wobble and a wistful tail.");
          } },

//==============================================================================
// ARP
//==============================================================================
        { "Neon Run", "Arp", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.6f, 0.1f, 3, 0.15f);
              flt (b, 1, FilterType::LP24, 700, 0.25f, 0.1f, 0.5f);
              amp (b, 0.001f, 0.2f, 0.0f, 0.15f);
              env (b, 2, 0.0f, 0.18f, 0.0f, 0.12f); mod (b, ENV (2), PID::flt1Cutoff, 0.45f);
              arp (b, ArpMode::Up, d1_16, 2, 0.5f);
              delay (b, 0.3f, 0.4f, d1_8D, d1_8, 1, 7000); reverb (b, 0.18f, 2.0f); chorus (b, 0.2f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Detune", PID::oscADetune, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.2f);
              vol (b, 0.0f);
              b.description ("Driving synthwave sixteenth-note arpeggio over two octaves with a plucky filter envelope.");
          } },

        { "Pulse Climb", "Arp", [] (B& b)
          {
              osc (b, 0, "Analog Square", 0.6f, 0.4f, 2, 0.1f);
              flt (b, 1, FilterType::LadderLP, 900, 0.3f, 0.1f, 0.5f);
              amp (b, 0.001f, 0.25f, 0.0f, 0.15f);
              env (b, 2, 0.0f, 0.2f, 0.0f, 0.12f); mod (b, ENV (2), PID::flt1Cutoff, 0.35f);
              lfo (b, 1, d1bar, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.3f);
              arp (b, ArpMode::UpDown, d1_8, 2, 0.55f);
              delay (b, 0.25f, 0.4f, d1_8D, d1_4); reverb (b, 0.15f, 1.8f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Pulse Width", PID::oscAPos, 0.5f);
              M (b, 3, "Gate Length", PID::env1Decay, 0.3f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f); vel (b, PID::flt1Cutoff, 0.15f);
              vol (b, 0.0f);
              b.description ("Up-and-down eighth-note pulse arpeggio with a slowly breathing pulse width.");
          } },

        { "Bell Cascade", "Arp", [] (B& b)
          {
              osc (b, 0, "Bell Partials", 0.55f, 0.4f, 1);
              flt (b, 1, FilterType::LP12, 9000, 0.05f, 0.0f, 0.5f);
              amp (b, 0.001f, 0.6f, 0.0f, 0.5f);
              env (b, 2, 0.0f, 0.2f, 0.0f, 0.2f); mod (b, ENV (2), PID::oscAPos, 0.3f);
              arp (b, ArpMode::UpDown, d1_16, 3, 0.45f);
              delay (b, 0.3f, 0.45f, d1_8D, d1_4, 1, 6000); reverb (b, 0.3f, 3.5f, 0.75f);
              M (b, 1, "Brightness", PID::oscAPos, 0.5f); M (b, 2, "Cutoff", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -5.5f);
              b.description ("Shimmering bell notes cascading across three octaves into ping-pong echoes.");
          } },

        { "Trance Spiral", "Arp", [] (B& b)
          {
              osc (b, 0, "Hard Sync", 0.55f, 0.2f, 3, 0.18f);
              flt (b, 1, FilterType::LP24, 1200, 0.3f, 0.1f, 0.5f);
              amp (b, 0.001f, 0.22f, 0.0f, 0.12f);
              env (b, 2, 0.0f, 0.16f, 0.0f, 0.1f); mod (b, ENV (2), PID::flt1Cutoff, 0.35f); mod (b, ENV (2), PID::oscAPos, 0.2f);
              arp (b, ArpMode::Down, d1_16, 2, 0.5f);
              hyper (b, 0.25f, 0.25f); delay (b, 0.3f, 0.4f, d1_8D, d1_8); reverb (b, 0.18f, 2.0f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Sync", PID::oscAPos, 0.5f);
              M (b, 3, "Hyper", PID::fxHyperMix, 0.5f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::oscAPos, 0.2f);
              vol (b, 0.0f);
              b.description ("Descending sync-saw spiral with hyper-wide width for trance and progressive builds.");
          } },

        { "Slow Cascade", "Arp", [] (B& b)
          {
              osc (b, 0, "Sine to Saw", 0.55f, 0.3f, 2, 0.12f); sub (b, SubShape::Sine, 0.15f, -1);
              flt (b, 1, FilterType::LP12, 3500, 0.1f, 0.0f, 0.5f);
              amp (b, 0.005f, 0.7f, 0.2f, 0.8f);
              env (b, 2, 0.0f, 0.5f, 0.0f, 0.3f); mod (b, ENV (2), PID::flt1Cutoff, 0.25f);
              arp (b, ArpMode::Converge, d1_8, 2, 0.8f);
              chorus (b, 0.3f); delay (b, 0.3f, 0.5f, d1_4D, d1_4, 1, 5500); reverb (b, 0.35f, 4.5f, 0.8f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Tone Morph", PID::oscAPos, 0.5f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -0.5f);
              b.description ("Gently converging arpeggio with long notes and deep echoes, ideal under an ambient melody.");
          } },

        { "Chord Chop", "Arp", [] (B& b)
          {
              osc (b, 0, "Analog Square", 0.5f, 0.3f, 3, 0.2f); osc (b, 1, "Analog Saw", 0.3f, 0.3f, 3, 0.2f);
              flt (b, 1, FilterType::LP24, 1500, 0.2f, 0.1f, 0.5f);
              amp (b, 0.001f, 0.25f, 0.0f, 0.12f);
              env (b, 2, 0.0f, 0.2f, 0.0f, 0.12f); mod (b, ENV (2), PID::flt1Cutoff, 0.3f);
              arp (b, ArpMode::Chord, d1_8, 1, 0.4f, 0.2f);
              chorus (b, 0.25f); delay (b, 0.2f, 0.35f, d1_8D, d1_4); reverb (b, 0.15f, 1.6f); glue (b, -16, 2.5f, 2.0f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Detune", PID::oscADetune, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.2f);
              vol (b, -8.0f);
              b.description ("Swung chord stabs from the arpeggiator's chord mode, a ready-made house piano-stab rhythm.");
          } },

//==============================================================================
// SEQUENCE
//==============================================================================
        { "Gate Runner", "Sequence", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.0f, 0.15f, 3, 0.2f); osc (b, 1, "Analog Square", 0.0f, 0.3f, 2, 0.15f); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::LP24, 3000, 0.2f, 0.1f, 0.5f);
              amp (b, 0.002f, 0.5f, 1.0f, 0.2f);
              lfo (b, 1, d1bar, LfoShape::trianceGate()); mod (b, LFO (1), PID::oscALevel, 0.7f); mod (b, LFO (1), PID::oscBLevel, 0.5f);
              lfo (b, 2, d4bar, LfoShape::triangle()); mod (b, LFO (2), PID::flt1Cutoff, 0.15f);
              delay (b, 0.25f, 0.4f, d1_8D, d1_8); reverb (b, 0.18f, 2.0f); chorus (b, 0.2f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.35f); M (b, 2, "Octave Layer", PID::oscBLevel, 0.5f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Resonance", PID::flt1Res, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f);
              vol (b, -13.0f);
              b.description ("Trance gate: hold a chord and the LFO chops it into a syncopated 16-step rhythm.");
          } },

        { "Step Filter", "Sequence", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.65f, 0.1f, 4, 0.2f); sub (b, SubShape::Square, 0.2f);
              flt (b, 1, FilterType::LadderLP, 300, 0.4f, 0.15f, 0.4f);
              amp (b, 0.002f, 0.5f, 1.0f, 0.2f);
              lfo (b, 1, d1bar, LfoShape::steps (16, 11)); mod (b, LFO (1), PID::flt1Cutoff, 0.45f);
              lfo (b, 2, d1bar, LfoShape::steps (16, 5)); mod (b, LFO (2), PID::oscAPos, 0.3f);
              delay (b, 0.2f, 0.35f, d1_8D, d1_4); reverb (b, 0.15f, 1.8f);
              M (b, 1, "Cutoff", PID::flt1Cutoff, 0.35f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Pattern Mix", PID::oscAPos, 0.5f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -12.5f);
              b.description ("A drawn 16-step pattern opens and closes a resonant ladder filter over sustained notes.");
          } },

        { "Random Cascade", "Sequence", [] (B& b)
          {
              osc (b, 0, "Harmonic Sweep", 0.55f, 0.3f, 3, 0.15f);
              flt (b, 1, FilterType::LP12, 1800, 0.2f, 0.05f, 0.5f);
              amp (b, 0.002f, 0.4f, 0.9f, 0.3f);
              lfo (b, 1, d1_16, LfoShape::sampleAndHold()); mod (b, LFO (1), PID::oscAPos, 0.6f); mod (b, LFO (1), PID::flt1Cutoff, 0.3f);
              lfo (b, 2, d1_8, LfoShape::sampleAndHold()); mod (b, LFO (2), PID::oscAPan, 0.9f, true);
              delay (b, 0.3f, 0.45f, d1_8D, d1_8T); reverb (b, 0.25f, 3.0f);
              M (b, 1, "Cutoff", PID::flt1Cutoff, 0.35f);
              M (b, 2, "Wave Range", PID::oscAPos, 0.5f); M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f);
              vol (b, -3.0f);
              b.description ("Sample-and-hold sixteenths scatter wavetable position and brightness, auto-panning each note of a held chord.");
          } },

        { "Offbeat Chopper", "Sequence", [] (B& b)
          {
              osc (b, 0, "Sync Square", 0.0f, 0.2f, 3, 0.2f); sub (b, SubShape::Saw, 0.25f);
              flt (b, 1, FilterType::LP24, 2500, 0.2f, 0.1f, 0.5f);
              amp (b, 0.001f, 0.5f, 1.0f, 0.1f);
              lfo (b, 1, d1_4, LfoShape::pulse (0.4f)); mod (b, LFO (1), PID::oscALevel, 0.75f);
              lfo (b, 2, d1_8, LfoShape::sawDown()); mod (b, LFO (2), PID::flt1Cutoff, 0.2f);
              chorus (b, 0.2f); reverb (b, 0.15f, 1.8f); glue (b, -16, 3.0f, 2.0f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.35f); M (b, 2, "Sync", PID::oscAPos, 0.5f);
              M (b, 3, "Resonance", PID::flt1Res, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f);
              vol (b, -7.5f);
              b.description ("Rhythmic quarter-note chop with a decaying filter bite on every hit, built for house-style stabs.");
          } },

        { "Pulse Weave", "Sequence", [] (B& b)
          {
              osc (b, 0, "Pulse Width", 0.55f, 0.2f, 3, 0.15f); osc (b, 1, "Bit Steps", 0.3f, 0.2f, 1); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::LP24, 2500, 0.25f, 0.1f, 0.5f);
              amp (b, 0.002f, 0.5f, 0.95f, 0.2f);
              lfo (b, 1, d1_16, LfoShape::steps (8, 21)); mod (b, LFO (1), PID::oscAPos, 0.6f); mod (b, LFO (1), PID::oscBPos, 0.5f);
              lfo (b, 2, d1_8, LfoShape::steps (4, 8)); mod (b, LFO (2), PID::flt1Cutoff, 0.25f); mod (b, LFO (2), PID::oscBPan, 0.8f, true);
              delay (b, 0.25f, 0.4f, d1_8D, d1_8); reverb (b, 0.15f, 1.8f); chorus (b, 0.2f);
              M (b, 1, "Weave", PID::oscAPos, 0.5f); M (b, 2, "Bit Layer", PID::oscBLevel, 0.4f);
              M (b, 3, "Brightness", PID::flt1Cutoff, 0.35f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscBPos, 0.3f);
              vol (b, -10.5f);
              b.description ("Two stepped LFOs at different rates weave interlocking timbral patterns through a pulse and a bit-crushed layer.");
          } },

//==============================================================================
// CHORD
//==============================================================================
        { "House Stab Stack", "Chord", [] (B& b)
          {
              osc (b, 0, "Sync Square", 0.5f, 0.3f, 3, 0.2f); osc (b, 1, "Analog Saw", 0.4f, 0.3f, 3, 0.2f); tune (b, 1, 0, 0, 7);
              flt (b, 1, FilterType::LP24, 900, 0.2f, 0.1f, 0.5f);
              amp (b, 0.001f, 0.35f, 0.1f, 0.2f);
              env (b, 2, 0.0f, 0.3f, 0.1f, 0.2f); mod (b, ENV (2), PID::flt1Cutoff, 0.35f); mod (b, ENV (2), PID::oscAPos, 0.15f);
              chorus (b, 0.35f, 0.45f); delay (b, 0.2f, 0.35f, d1_8D, d1_4); reverb (b, 0.18f, 1.8f); glue (b, -16, 2.5f, 2.0f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Sync", PID::oscAPos, 0.5f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Chorus", PID::fxChorusMix, 0.5f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.25f);
              vol (b, -6.5f);
              b.description ("Detuned two-oscillator chord stab with a quick filter snap, the house-music classic.");
          } },

        { "Neo Soul Chord", "Chord", [] (B& b)
          {
              osc (b, 0, "Even Harmonics", 0.5f, 0.35f, 2, 0.1f); osc (b, 1, "FM 2:1", 0.25f, 0.15f, 1);
              flt (b, 1, FilterType::LP12, 3500, 0.1f, 0.0f, 0.5f);
              amp (b, 0.004f, 1.2f, 0.4f, 0.6f); b.set (PID::velToAmp, 0.5f);
              env (b, 2, 0.0f, 0.6f, 0.1f, 0.3f); mod (b, ENV (2), PID::flt1Cutoff, 0.15f); mod (b, ENV (2), PID::oscBPos, 0.2f);
              chorus (b, 0.4f, 0.4f, 0.4f); reverb (b, 0.25f, 2.8f); eq (b, 1, 0, 1000, -1);
              M (b, 1, "Warmth", PID::flt1Cutoff, 0.4f); M (b, 2, "Tine Layer", PID::oscBLevel, 0.4f);
              M (b, 3, "Chorus", PID::fxChorusMix, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::oscBPos, 0.3f);
              vol (b, -6.0f);
              b.description ("Smooth jazzy chord voicing that rewards extended chords; warm body with a soft FM tine on top.");
          } },

        { "Dub Techno Chord", "Chord", [] (B& b)
          {
              osc (b, 0, "Analog Square", 0.55f, 0.3f, 2, 0.12f); osc (b, 1, "Analog Saw", 0.3f, 0.2f, 2, 0.1f); tune (b, 1, 0, 0, 5);
              flt (b, 1, FilterType::LP24, 450, 0.3f, 0.1f, 0.5f);
              amp (b, 0.001f, 0.4f, 0.0f, 0.3f);
              env (b, 2, 0.0f, 0.3f, 0.0f, 0.2f); mod (b, ENV (2), PID::flt1Cutoff, 0.3f);
              delay (b, 0.4f, 0.65f, d1_4D, d1_4, 1, 3500); b.set (PID::fxDelayMod, 0.15f); reverb (b, 0.35f, 4.5f, 0.85f, 0.6f, 20); phaser (b, 0.1f, 0.2f, 0.4f);
              M (b, 1, "Filter", PID::flt1Cutoff, 0.4f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Dub Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Feedback", PID::fxDelayFb, 0.3f);
              wheel (b, PID::flt1Cutoff, 0.3f); vel (b, PID::flt1Cutoff, 0.2f);
              vol (b, -9.0f);
              b.description ("Deep dub-techno chord stab: muffled filter pluck feeding long, dark, saturated echoes.");
          } },

        { "Vapor Chord", "Chord", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.45f, 0.3f, 5, 0.3f); osc (b, 1, "Sine to Saw", 0.3f, 0.4f, 3, 0.2f); tune (b, 1, 1, 0, -5);
              flt (b, 1, FilterType::LP24, 2800, 0.15f, 0.05f, 0.5f);
              amp (b, 0.03f, 1.0f, 0.55f, 0.9f);
              env (b, 2, 0.05f, 1.0f, 0.2f, 0.5f); mod (b, ENV (2), PID::flt1Cutoff, 0.2f);
              chorus (b, 0.5f, 0.55f, 0.35f, 3); hyper (b, 0.2f, 0.2f); reverb (b, 0.3f, 4.0f, 0.8f); delay (b, 0.15f, 0.35f, d1_4D, d1_4, 1, 5000);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 2, "Detune", PID::oscADetune, 0.5f);
              M (b, 3, "Chorus", PID::fxChorusMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f); vel (b, PID::flt1Cutoff, 0.15f);
              vol (b, -4.0f);
              b.description ("Washed-out nostalgic chords with a soft swell, wide chorus and a dreamy tail.");
          } },

//==============================================================================
// FX
//==============================================================================
        { "Tension Riser", "FX", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.4f, 0.1f, 5, 0.5f); noise (b, NoiseType::White, 0.3f, 0.6f);
              flt (b, 1, FilterType::BP12, 300, 0.45f, 0.1f, 0.0f);
              amp (b, 1.6f, 0.5f, 1.0f, 0.4f); b.set (PID::env1ACurve, 0.6f);
              lfo (b, 1, d1bar, LfoShape::rampUpExp(), LfoMode::Envelope);
              mod (b, LFO (1), PID::flt1Cutoff, 0.6f); mod (b, LFO (1), PID::oscAOctave, 0.08f); mod (b, LFO (1), PID::noiseLevel, 0.4f);
              hyper (b, 0.3f, 0.4f); reverb (b, 0.3f, 3.0f); dist (b, DistMode::SoftClip, 0.25f, 0.5f);
              M (b, 1, "Sweep", PID::flt1Cutoff, 0.3f); M (b, 2, "Noise", PID::noiseLevel, 0.4f);
              M (b, 3, "Resonance", PID::flt1Res, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f);
              vol (b, 0.0f);
              b.description ("Classic build-up riser: noise and detuned saws sweep up through a resonant filter and climb in pitch.");
          } },

        { "Noise Sweep Up", "FX", [] (B& b)
          {
              noise (b, NoiseType::White, 0.9f, 0.5f); oscOff (b, 0);
              flt (b, 1, FilterType::BP12, 600, 0.4f, 0.0f, 0.0f); b.set (PID::flt1Level, 1.6f);
              amp (b, 0.5f, 0.5f, 1.0f, 0.8f); b.set (PID::env1ACurve, 0.5f);
              lfo (b, 1, d2bar, LfoShape::rampUpExp(), LfoMode::Envelope); mod (b, LFO (1), PID::flt1Cutoff, 0.75f);
              lfo (b, 2, d1bar, LfoShape::triangle(), LfoMode::Free); mod (b, LFO (2), PID::flt1Res, 0.15f);
              reverb (b, 0.4f, 4.0f, 0.8f); delay (b, 0.2f, 0.4f, d1_8D, d1_8);
              M (b, 1, "Sweep Range", PID::flt1Cutoff, 0.25f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Noise Colour", PID::noiseColor, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f);
              vol (b, -4.5f);
              b.description ("Resonant bandpass noise sweeping from low rumble to hiss, a clean transition for any drop.");
          } },

        { "Falling Downlifter", "FX", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.4f, 0.0f, 5, 0.45f); noise (b, NoiseType::Pink, 0.3f, 0.5f);
              tune (b, 0, 1, 0);
              flt (b, 1, FilterType::LP24, 12000, 0.35f, 0.1f, 0.0f);
              amp (b, 0.003f, 0.5f, 1.0f, 0.8f);
              lfo (b, 1, d1bar, LfoShape::sawDown(), LfoMode::Envelope);
              mod (b, LFO (1), PID::flt1Cutoff, -0.7f); mod (b, LFO (1), PID::oscAOctave, 0.2f);
              reverb (b, 0.35f, 3.5f); chorus (b, 0.2f);
              M (b, 1, "Dive Cutoff", PID::flt1Cutoff, 0.3f); M (b, 2, "Noise", PID::noiseLevel, 0.4f);
              M (b, 3, "Resonance", PID::flt1Res, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Res, 0.3f);
              vol (b, -8.5f);
              b.description ("Descending downlifter: pitch and filter fall together, perfect for post-drop decays.");
          } },

        { "Sub Drop Impact", "FX", [] (B& b)
          {
              osc (b, 0, "Basic Shapes", 0.7f, 0.0f, 1); tune (b, 0, -3, 0); b.set (PID::oscAKeyTrack, 0);
              noise (b, NoiseType::Brown, 0.25f, 0.3f);
              flt (b, 1, FilterType::LP24, 600, 0.15f, 0.1f, 0.0f);
              amp (b, 0.001f, 1.4f, 0.0f, 1.2f); b.set (PID::env1DCurve, 0.3f);
              env (b, 2, 0.0f, 0.5f, 0.0f, 0.3f); mod (b, ENV (2), PID::oscAOctave, 0.35f); mod (b, ENV (2), PID::flt1Cutoff, 0.1f);
              reverb (b, 0.35f, 5.0f, 0.9f); dist (b, DistMode::SoftClip, 0.35f, 0.6f); glue (b, -14, 3.0f, 2.0f);
              M (b, 1, "Drop Depth", PID::oscAOctave, 0.2f); M (b, 2, "Rumble", PID::noiseLevel, 0.4f);
              M (b, 3, "Drive", PID::fxDistDrive, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::fxDistDrive, 0.3f);
              vol (b, -8.5f);
              b.description ("Cinematic sub drop: a sine plunges several octaves with a rumbling noise tail.");
          } },

        { "Reverse Swell", "FX", [] (B& b)
          {
              osc (b, 0, "Spectral Tilt", 0.7f, 0.2f, 4, 0.3f); osc (b, 1, "Choir", 0.5f, 0.2f, 3, 0.2f);
              flt (b, 1, FilterType::LP24, 900, 0.25f, 0.0f, 0.4f);
              amp (b, 1.1f, 0.3f, 1.0f, 0.15f); b.set (PID::env1ACurve, 0.7f); b.set (PID::env1RCurve, -0.5f);
              env (b, 2, 1.1f, 0.3f, 1.0f, 0.15f); mod (b, ENV (2), PID::flt1Cutoff, 0.45f); mod (b, ENV (2), PID::oscAPos, 0.4f);
              reverb (b, 0.3f, 4.0f, 0.8f); chorus (b, 0.3f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.3f); M (b, 2, "Morph", PID::oscAPos, 0.5f);
              M (b, 3, "Choir", PID::oscBLevel, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.25f);
              vol (b, -1.0f);
              b.description ("Backwards-style swell: sound blooms in slowly with a rising filter and drops off cleanly on release.");
          } },

        { "Laser Zap", "FX", [] (B& b)
          {
              osc (b, 0, "Hard Sync", 0.6f, 0.4f, 2, 0.15f);
              flt (b, 1, FilterType::LP12, 12000, 0.2f, 0.1f, 0.0f);
              amp (b, 0.001f, 0.28f, 0.0f, 0.2f);
              env (b, 2, 0.0f, 0.22f, 0.0f, 0.1f); mod (b, ENV (2), PID::oscAOctave, 0.4f); mod (b, ENV (2), PID::oscAPos, 0.3f);
              delay (b, 0.25f, 0.4f, d1_8, d1_8D); reverb (b, 0.2f, 1.8f); b.set (PID::oscARandPhase, 0);
              M (b, 1, "Zap Depth", PID::oscAOctave, 0.2f); M (b, 2, "Sync", PID::oscAPos, 0.5f);
              M (b, 3, "Brightness", PID::flt1Cutoff, 0.3f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::oscAOctave, 0.05f);
              vol (b, -2.5f);
              b.description ("Sci-fi laser blast: a rapid pitch plunge with a snapping sync sweep.");
          } },

        { "White Wash", "FX", [] (B& b)
          {
              noise (b, NoiseType::White, 0.5f, 0.7f); oscOff (b, 0);
              flt (b, 1, FilterType::HP24, 300, 0.2f, 0.0f, 0.0f);
              amp (b, 0.8f, 1.0f, 1.0f, 2.0f);
              lfo (b, 1, d1bar, LfoShape::triangle(), LfoMode::Envelope); mod (b, LFO (1), PID::flt1Cutoff, 0.5f);
              flanger (b, 0.4f, 0.15f, 0.8f, 0.6f); reverb (b, 0.45f, 6.0f, 0.9f);
              M (b, 1, "Sweep", PID::flt1Cutoff, 0.35f); M (b, 2, "Flange", PID::fxFlangerMix, 0.5f);
              M (b, 3, "Noise Level", PID::noiseLevel, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::fxFlangerFb, 0.3f);
              vol (b, 0.0f);
              b.description ("Washy flanged white-noise transition that swells in and tails out into reverb.");
          } },

        { "Siren Alarm", "FX", [] (B& b)
          {
              osc (b, 0, "Analog Square", 0.5f, 0.3f, 2, 0.05f);
              flt (b, 1, FilterType::LP24, 5000, 0.3f, 0.1f, 0.3f);
              mono (b, 0.0f); amp (b, 0.01f, 0.5f, 1.0f, 0.3f);
              lfo (b, 1, d1_2, LfoShape::triangle(), LfoMode::Free); mod (b, LFO (1), PID::oscAOctave, 0.1f);
              lfo (b, 2, d1_2, LfoShape::triangle(), LfoMode::Free); mod (b, LFO (2), PID::flt1Cutoff, 0.1f);
              dist (b, DistMode::HardClip, 0.35f, 0.5f); delay (b, 0.25f, 0.45f, d1_8D, d1_8); reverb (b, 0.2f, 2.5f);
              M (b, 1, "Brightness", PID::flt1Cutoff, 0.3f);
              MA (b, 2, "Siren Depth", LFO (1), PID::oscAOctave, 0.1f); M (b, 3, "Grit", PID::fxDistDrive, 0.5f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscAOctave, 0.1f);
              vol (b, -8.5f);
              b.description ("Warbling emergency siren with a gritty edge; the mod wheel pushes the pitch upward for panic.");
          } },

        { "Boom Impact", "FX", [] (B& b)
          {
              osc (b, 0, "Sub Harmonics", 0.6f, 0.0f, 1); tune (b, 0, -3, 0); b.set (PID::oscAKeyTrack, 0);
              noise (b, NoiseType::Brown, 0.5f, 0.2f, FilterRoute::F1);
              flt (b, 1, FilterType::LP24, 1500, 0.1f, 0.1f, 0.0f);
              amp (b, 0.001f, 1.8f, 0.0f, 1.5f); b.set (PID::env1DCurve, 0.2f);
              env (b, 2, 0.0f, 0.7f, 0.0f, 0.3f); mod (b, ENV (2), PID::flt1Cutoff, -0.25f); mod (b, ENV (2), PID::oscAOctave, 0.25f);
              reverb (b, 0.5f, 7.0f, 0.95f, 0.5f, 5); dist (b, DistMode::SoftClip, 0.4f, 0.6f); glue (b, -12, 4.0f, 2.0f);
              M (b, 1, "Boom", PID::oscALevel, 0.3f); M (b, 2, "Rumble", PID::noiseLevel, 0.4f);
              M (b, 3, "Drive", PID::fxDistDrive, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::fxReverbMix, 0.3f);
              vol (b, -10.0f);
              b.description ("Cinematic impact hit: thunderous sub and noise burst thrown into a huge hall reverb.");
          } },

//==============================================================================
// ATMOSPHERE
//==============================================================================
        { "Wind Tunnel", "Atmosphere", [] (B& b)
          {
              noise (b, NoiseType::Wind, 0.9f, 0.5f); osc (b, 0, "Spectral Tilt", 0.3f, 0.3f, 2, 0.2f);
              flt (b, 1, FilterType::BP12, 900, 0.5f, 0.0f, 0.3f); b.set (PID::flt1Level, 1.6f);
              amp (b, 1.5f, 1.0f, 1.0f, 2.5f);
              lfoHz (b, 1, 0.09f, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (1), PID::flt1Cutoff, 0.3f);
              lfoHz (b, 2, 0.13f, LfoShape::sine()); mod (b, LFO (2), PID::noisePan, 0.8f, true);
              reverb (b, 0.4f, 6.0f, 0.9f, 0.5f); chorus (b, 0.2f);
              M (b, 1, "Wind Speed", PID::flt1Cutoff, 0.45f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Noise Level", PID::noiseLevel, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.35f); at (b, PID::flt1Res, 0.2f);
              vol (b, 0.0f);
              b.description ("Howling resonant wind that gusts on its own; play low notes for a hollow, tonal tunnel.");
          } },

        { "Ice Cave", "Atmosphere", [] (B& b)
          {
              osc (b, 0, "Bell Partials", 0.4f, 0.7f, 3, 0.2f); osc (b, 1, "Harmonic Sweep", 0.25f, 0.8f, 3, 0.2f); tune (b, 1, 1, 0);
              flt (b, 1, FilterType::HP12, 400, 0.1f, 0.0f, 0.3f);
              amp (b, 1.5f, 1.0f, 0.9f, 3.5f);
              lfoHz (b, 1, 0.11f, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.3f);
              lfoHz (b, 2, 0.07f, LfoShape::sine()); mod (b, LFO (2), PID::oscBPos, 0.4f);
              hyper (b, 0.25f, 0.2f, 5); reverb (b, 0.5f, 10.0f, 0.95f, 0.3f, 40); b.set (PID::fxReverbMod, 0.5f); delay (b, 0.15f, 0.5f, d1_4D, d1_2T, 1, 5000);
              M (b, 1, "Frost", PID::oscAPos, 0.4f); M (b, 2, "Harmonics", PID::oscBLevel, 0.4f);
              M (b, 3, "Low Cut", PID::flt1Cutoff, 0.3f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); at (b, PID::fxHyperMix, 0.3f);
              vol (b, -3.0f);
              b.description ("Frozen, glassy overtones ringing in an enormous cavern of reverb and slow echoes.");
          } },

        { "Deep Space Hum", "Atmosphere", [] (B& b)
          {
              osc (b, 0, "Reese Stack", 0.4f, 0.1f, 4, 0.3f); osc (b, 1, "Basic Shapes", 0.3f, 0.0f, 2, 0.1f); tune (b, 1, -1, 0);
              flt (b, 1, FilterType::LP24, 500, 0.35f, 0.1f, 0.2f);
              amp (b, 2.5f, 1.0f, 1.0f, 4.0f);
              lfoHz (b, 1, 0.05f, LfoShape::sine()); mod (b, LFO (1), PID::flt1Cutoff, 0.25f);
              lfoHz (b, 2, 0.17f, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (2), PID::oscAPos, 0.3f);
              reverb (b, 0.45f, 9.0f, 0.95f, 0.65f, 15); phaser (b, 0.15f, 0.1f, 0.5f);
              M (b, 1, "Cutoff", PID::flt1Cutoff, 0.5f); M (b, 2, "Resonance", PID::flt1Res, 0.4f);
              M (b, 3, "Texture", PID::oscAPos, 0.5f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.4f);
              vol (b, -3.0f);
              b.description ("A slowly pulsing low drone like the hull of a distant ship, with a hint of phaser.");
          } },

        { "Vinyl Dust", "Atmosphere", [] (B& b)
          {
              noise (b, NoiseType::Vinyl, 0.35f, 0.5f, FilterRoute::Direct);
              osc (b, 0, "Sine to Saw", 0.4f, 0.3f, 3, 0.15f); osc (b, 1, "Even Harmonics", 0.2f, 0.4f, 2, 0.1f);
              flt (b, 1, FilterType::LP12, 2200, 0.1f, 0.0f, 0.4f);
              amp (b, 0.9f, 1.0f, 0.95f, 2.0f);
              lfoHz (b, 1, 0.14f, LfoShape::sine()); mod (b, LFO (1), PID::oscAPos, 0.25f);
              lofi (b, 0.5f, 11.0f, 18000.0f, 0.15f, 0.35f); chorus (b, 0.25f); reverb (b, 0.3f, 4.0f, 0.75f);
              M (b, 1, "Dust", PID::noiseLevel, 0.4f); M (b, 2, "Warble", PID::fxLofiWow, 0.5f);
              M (b, 3, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f); at (b, PID::fxLofiMix, 0.2f);
              vol (b, -2.0f);
              b.description ("Warbling, crackling tape-and-vinyl atmosphere with a soft chord bed underneath.");
          } },

        { "Machine Room", "Atmosphere", [] (B& b)
          {
              osc (b, 0, "Digital Harsh", 0.35f, 0.2f, 2, 0.1f); noise (b, NoiseType::Digital, 0.15f, 0.4f);
              tune (b, 0, -1, 0);
              flt (b, 1, FilterType::BP12, 700, 0.5f, 0.1f, 0.3f);
              amp (b, 1.0f, 1.0f, 1.0f, 2.0f);
              lfo (b, 1, d1_16, LfoShape::steps (16, 2), LfoMode::Free); mod (b, LFO (1), PID::flt1Cutoff, 0.2f); mod (b, LFO (1), PID::oscAPos, 0.3f);
              lfoHz (b, 2, 0.1f, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (2), PID::flt1Res, 0.15f);
              reverb (b, 0.35f, 4.0f, 0.7f); delay (b, 0.2f, 0.5f, d1_8D, d1_8); lofi (b, 0.3f, 8.0f, 12000.0f);
              M (b, 1, "Machinery", PID::oscAPos, 0.5f); M (b, 2, "Frequency", PID::flt1Cutoff, 0.4f);
              M (b, 3, "Crunch", PID::fxLofiMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Cutoff, 0.3f);
              vol (b, 0.0f);
              b.description ("Industrial hum with stuttering digital clicks, like walking through a humming server hall.");
          } },

        { "Haunted Hall", "Atmosphere", [] (B& b)
          {
              osc (b, 0, "Choir", 0.4f, 0.4f, 4, 0.3f); osc (b, 1, "Random Walk", 0.2f, 0.1f, 3, 0.3f); tune (b, 1, 1, 0, -12);
              flt (b, 1, FilterType::Formant, 1200, 0.35f, 0.0f, 0.2f); b.set (PID::flt1Var, 0.3f); b.set (PID::flt1Level, 2.0f);
              amp (b, 1.5f, 1.0f, 1.0f, 3.5f);
              lfoHz (b, 1, 0.08f, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (1), PID::flt1Var, 0.6f);
              lfoHz (b, 2, 0.12f, LfoShape::sine()); mod (b, LFO (2), PID::oscAPos, 0.3f);
              reverb (b, 0.5f, 9.0f, 0.95f, 0.5f, 30); delay (b, 0.2f, 0.55f, d1_4D, d1_2T, 1, 4500); chorus (b, 0.2f);
              M (b, 1, "Whisper", PID::flt1Var, 0.5f); M (b, 2, "Choir Morph", PID::oscAPos, 0.5f);
              M (b, 3, "Echo", PID::fxDelayMix, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.35f);
              wheel (b, PID::flt1Var, 0.4f); at (b, PID::oscBLevel, 0.3f);
              vol (b, 0.0f);
              b.description ("Ghostly vocal formants breathe through a vast hall; eerie and slowly shifting.");
          } },

        { "Aurora Drift", "Atmosphere", [] (B& b)
          {
              grain (b, 0, 0.45f, 0.18f, 0.7f, 0.35f, 3, 0.2f); osc (b, 1, "Harmonic Sweep", 0.25f, 0.5f, 3, 0.2f);
              flt (b, 1, FilterType::LP12, 6000, 0.1f, 0.0f, 0.4f);
              amp (b, 2.0f, 1.0f, 1.0f, 3.0f);
              lfoHz (b, 1, 0.06f, LfoShape::triangle()); mod (b, LFO (1), PID::oscBPos, 0.5f); mod (b, LFO (1), PID::oscAGrainSize, 0.2f);
              lfoHz (b, 2, 0.1f, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (2), PID::flt1Cutoff, 0.15f); mod (b, LFO (2), PID::oscAGrainSpray, 0.2f);
              hyper (b, 0.2f, 0.25f, 5); reverb (b, 0.45f, 8.0f, 0.9f); delay (b, 0.15f, 0.5f, d1_4D, d1_2T, 1, 5000);
              M (b, 1, "Grain Size", PID::oscAGrainSize, 0.4f); M (b, 2, "Scatter", PID::oscAGrainSpray, 0.6f);
              M (b, 3, "Brightness", PID::flt1Cutoff, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.35f);
              wheel (b, PID::oscAGrainSpray, 0.4f); at (b, PID::oscBLevel, 0.3f);
              vol (b, 0.0f);
              b.description ("Shimmering granular curtains drifting over a slow harmonic sweep, like light on the polar sky.");
          } },

//==============================================================================
// VOCAL
//==============================================================================
        { "Ah Choir", "Vocal", [] (B& b)
          {
              osc (b, 0, "Choir", 0.55f, 0.15f, 5, 0.2f); osc (b, 1, "Vowels", 0.2f, 0.0f, 3, 0.15f);
              flt (b, 1, FilterType::Formant, 1100, 0.3f, 0.0f, 0.3f); b.set (PID::flt1Var, 0.2f);
              amp (b, 0.4f, 0.8f, 0.9f, 0.9f);
              lfoHz (b, 1, 0.2f, LfoShape::triangle()); mod (b, LFO (1), PID::oscAPos, 0.4f); mod (b, LFO (1), PID::flt1Var, 0.2f);
              lfoHz (b, 2, 5.0f, LfoShape::sine()); lfoFx (b, 2, 0.5f, 0.6f); mod (b, LFO (2), PID::oscASemi, 0.004f, true);
              chorus (b, 0.3f); reverb (b, 0.35f, 4.0f, 0.8f);
              M (b, 1, "Vowel", PID::flt1Var, 0.6f); M (b, 2, "Choir Morph", PID::oscAPos, 0.5f);
              MA (b, 3, "Vibrato", LFO (2), PID::oscASemi, 0.03f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Var, 0.5f); at (b, PID::oscAPos, 0.2f);
              vol (b, 0.0f);
              b.description ("Soft ensemble voices with a formant filter; sweep the vowel macro from 'oo' to 'ah' to 'ee'.");
          } },

        { "Vowel Morph", "Vocal", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.5f, 0.1f, 3, 0.1f); sub (b, SubShape::Rounded, 0.15f, -1);
              flt (b, 1, FilterType::Formant, 900, 0.45f, 0.1f, 0.3f);
              flt (b, 2, FilterType::Formant, 2400, 0.35f, 0.0f, 0.3f);
              b.set (PID::filterRouting, 1); op (b, 0, PID::oscARoute, (float) FilterRoute::Both);
              amp (b, 0.05f, 0.5f, 0.9f, 0.4f);
              lfo (b, 1, d1_2, LfoShape::triangle()); mod (b, LFO (1), PID::flt1Var, 0.7f); mod (b, LFO (1), PID::flt2Var, -0.5f);
              chorus (b, 0.25f); reverb (b, 0.25f, 3.0f);
              M (b, 1, "Vowel A", PID::flt1Var, 0.6f); M (b, 2, "Vowel B", PID::flt2Var, 0.6f);
              M (b, 3, "Resonance", PID::flt1Res, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Var, 0.5f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -3.5f);
              b.description ("Two stacked formant filters morph in opposite directions, giving a tempo-synced talking synth.");
          } },

        { "Talk Box Lead", "Vocal", [] (B& b)
          {
              osc (b, 0, "Talk Box", 0.6f, 0.0f, 2, 0.08f); osc (b, 1, "Analog Saw", 0.25f, 0.2f, 2, 0.1f);
              flt (b, 1, FilterType::Formant, 1500, 0.4f, 0.15f, 0.3f); b.set (PID::flt1Var, 0.4f);
              mono (b, 0.06f); amp (b, 0.005f, 0.4f, 0.9f, 0.2f);
              lfo (b, 1, d1_4, LfoShape::sine()); mod (b, LFO (1), PID::oscAPos, 0.4f); mod (b, LFO (1), PID::flt1Var, 0.3f);
              dist (b, DistMode::Tube, 0.4f, 0.6f); delay (b, 0.15f, 0.3f); reverb (b, 0.15f, 1.8f);
              M (b, 1, "Mouth", PID::oscAPos, 0.6f); M (b, 2, "Formant", PID::flt1Var, 0.5f);
              M (b, 3, "Drive", PID::fxDistDrive, 0.5f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscAPos, 0.5f); vel (b, PID::flt1Var, 0.2f);
              vol (b, -1.0f);
              b.description ("Overdriven talk-box lead that chatters through vowels in quarter notes; the mod wheel works the mouth.");
          } },

        { "Robot Voice", "Vocal", [] (B& b)
          {
              osc (b, 0, "Vowels", 0.55f, 0.3f, 2, 0.05f); osc (b, 1, "Analog Square", 0.3f, 0.3f, 1);
              warp (b, 0, WarpMode::RM, 0.4f, WarpSource::OscB);
              flt (b, 1, FilterType::Formant, 1300, 0.5f, 0.1f, 0.3f); b.set (PID::flt1Var, 0.6f); b.set (PID::flt1Level, 1.6f);
              mono (b); amp (b, 0.003f, 0.3f, 0.85f, 0.15f);
              lfo (b, 1, d1_8, LfoShape::steps (8, 14)); mod (b, LFO (1), PID::flt1Var, 0.5f); mod (b, LFO (1), PID::oscAPos, 0.3f);
              lofi (b, 0.4f, 9.0f, 14000.0f); delay (b, 0.15f, 0.3f, d1_8, d1_8D); reverb (b, 0.12f, 1.4f);
              M (b, 1, "Ring Mod", PID::oscAWarpAmt, 0.6f); M (b, 2, "Vowel", PID::flt1Var, 0.5f);
              M (b, 3, "Crush", PID::fxLofiMix, 0.5f); M (b, 4, "Echo", PID::fxDelayMix, 0.4f);
              wheel (b, PID::oscAWarpAmt, 0.4f);
              vol (b, 0.0f);
              b.description ("Stepped, ring-modulated robot chatter built from vowel formants and a bit-crushed edge.");
          } },

        { "Formant Pad", "Vocal", [] (B& b)
          {
              osc (b, 0, "Analog Saw", 0.45f, 0.3f, 6, 0.25f); osc (b, 1, "Choir", 0.25f, 0.3f, 3, 0.2f);
              flt (b, 1, FilterType::Formant, 1000, 0.3f, 0.0f, 0.3f);
              amp (b, 0.8f, 1.0f, 0.9f, 1.8f);
              lfoHz (b, 1, 0.1f, LfoShape::sine()); mod (b, LFO (1), PID::flt1Var, 0.6f);
              lfoHz (b, 2, 0.07f, LfoShape::smoothRandom(), LfoMode::Free); mod (b, LFO (2), PID::oscBPos, 0.4f);
              chorus (b, 0.3f); reverb (b, 0.4f, 5.0f, 0.85f);
              M (b, 1, "Vowel", PID::flt1Var, 0.6f); M (b, 2, "Brightness", PID::flt1Cutoff, 0.3f);
              M (b, 3, "Choir Layer", PID::oscBLevel, 0.4f); M (b, 4, "Space", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt1Var, 0.5f); at (b, PID::flt1Res, 0.2f);
              vol (b, -1.0f);
              b.description ("Sawtooth chord pad whose vowel formants drift slowly, a vocal wash without any sample.");
          } },

//==============================================================================
// DRUM
//==============================================================================
        { "Deep Kick", "Drum", [] (B& b)
          {
              osc (b, 0, "Basic Shapes", 0.8f, 0.0f, 1); tune (b, 0, -3, 0); b.set (PID::oscAKeyTrack, 0); b.set (PID::oscARandPhase, 0);
              noise (b, NoiseType::Pink, 0.12f, 0.6f, FilterRoute::F1);
              flt (b, 1, FilterType::LP24, 1500, 0.1f, 0.0f, 0.0f);
              amp (b, 0.0005f, 0.45f, 0.0f, 0.15f); b.set (PID::env1DCurve, 0.4f);
              env (b, 2, 0.0f, 0.07f, 0.0f, 0.1f); mod (b, ENV (2), PID::oscAOctave, 0.35f);
              env (b, 3, 0.0f, 0.02f, 0.0f, 0.05f); mod (b, ENV (3), PID::noiseLevel, 0.5f);
              dist (b, DistMode::SoftClip, 0.35f, 0.6f); glue (b, -12, 3.0f, 1.0f);
              M (b, 1, "Pitch Drop", PID::oscAOctave, 0.15f); M (b, 2, "Decay", PID::env1Decay, 0.15f);
              M (b, 3, "Click", PID::noiseLevel, 0.4f); M (b, 4, "Drive", PID::fxDistDrive, 0.5f);
              wheel (b, PID::fxDistDrive, 0.3f); vel (b, PID::flt1Cutoff, 0.15f);
              vol (b, -7.0f);
              b.description ("Round club kick: a sine with a fast pitch envelope and a short click, tuned by the keyboard.");
          } },

        { "Punch Kick", "Drum", [] (B& b)
          {
              osc (b, 0, "Triangle Fold", 0.75f, 0.1f, 1); tune (b, 0, -3, 0); b.set (PID::oscAKeyTrack, 0); b.set (PID::oscARandPhase, 0);
              noise (b, NoiseType::White, 0.18f, 0.7f);
              flt (b, 1, FilterType::LP24, 2500, 0.15f, 0.1f, 0.0f);
              amp (b, 0.0005f, 0.28f, 0.0f, 0.1f);
              env (b, 2, 0.0f, 0.05f, 0.0f, 0.1f); mod (b, ENV (2), PID::oscAOctave, 0.4f); mod (b, ENV (2), PID::oscAPos, 0.3f);
              env (b, 3, 0.0f, 0.015f, 0.0f, 0.05f); mod (b, ENV (3), PID::flt1Cutoff, 0.3f);
              dist (b, DistMode::Tube, 0.5f, 0.7f); eq (b, 2, 0, 1000, 1, 70, 5000); glue (b, -10, 4.0f, 1.0f);
              M (b, 1, "Punch", PID::oscAOctave, 0.15f); M (b, 2, "Tone", PID::oscAPos, 0.5f);
              M (b, 3, "Click", PID::noiseLevel, 0.4f); M (b, 4, "Drive", PID::fxDistDrive, 0.5f);
              wheel (b, PID::fxDistDrive, 0.3f); vel (b, PID::oscAPos, 0.2f);
              vol (b, -4.0f);
              b.description ("Tight, hard-hitting kick with a folded attack for techno and dance-floor weight.");
          } },

        { "Crack Snare", "Drum", [] (B& b)
          {
              osc (b, 0, "Basic Shapes", 0.5f, 0.1f, 1); tune (b, 0, -1, 0); b.set (PID::oscAKeyTrack, 0); b.set (PID::oscARandPhase, 0);
              noise (b, NoiseType::White, 0.7f, 0.6f); b.set (PID::noiseRoute, (float) FilterRoute::F2);
              b.set (PID::oscARoute, (float) FilterRoute::Direct);
              flt (b, 2, FilterType::BP12, 4500, 0.15f, 0.1f, 0.0f);
              amp (b, 0.0005f, 0.2f, 0.0f, 0.1f); b.set (PID::env1DCurve, 0.3f);
              env (b, 2, 0.0f, 0.04f, 0.0f, 0.05f); mod (b, ENV (2), PID::oscAOctave, 0.15f);
              
              reverb (b, 0.2f, 1.2f, 0.4f); dist (b, DistMode::SoftClip, 0.3f, 0.5f);
              M (b, 1, "Snap", PID::flt2Cutoff, 0.3f); M (b, 2, "Body", PID::oscALevel, 0.4f);
              M (b, 3, "Decay", PID::env1Decay, 0.15f); M (b, 4, "Room", PID::fxReverbMix, 0.4f);
              wheel (b, PID::flt2Cutoff, 0.3f); vel (b, PID::flt2Cutoff, 0.15f);
              vol (b, -4.0f);
              b.description ("Snappy snare made from bandpassed noise and a pitched body, with a short room tail.");
          } },

        { "Tight Hat", "Drum", [] (B& b)
          {
              noise (b, NoiseType::Blue, 0.7f, 0.9f); oscOff (b, 0);
              flt (b, 1, FilterType::HP24, 7000, 0.2f, 0.0f, 0.0f);
              amp (b, 0.0003f, 0.045f, 0.0f, 0.03f);
              env (b, 2, 0.0f, 0.03f, 0.0f, 0.05f); mod (b, ENV (2), PID::flt1Cutoff, 0.06f);
              reverb (b, 0.1f, 0.8f, 0.3f, 0.3f);
              M (b, 1, "Tone", PID::flt1Cutoff, 0.3f); M (b, 2, "Decay", PID::env1Decay, 0.1f);
              M (b, 3, "Colour", PID::noiseColor, 0.5f); M (b, 4, "Room", PID::fxReverbMix, 0.4f);
              wheel (b, PID::env1Decay, 0.1f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -3.5f);
              b.description ("Crisp closed hi-hat from blue noise; the mod wheel stretches it towards a half-open sound.");
          } },

        { "Open Hat", "Drum", [] (B& b)
          {
              noise (b, NoiseType::Blue, 0.6f, 0.9f); oscOff (b, 0);
              flt (b, 1, FilterType::HP24, 6000, 0.25f, 0.0f, 0.0f);
              amp (b, 0.0003f, 0.3f, 0.0f, 0.15f); b.set (PID::env1DCurve, 0.4f);
              env (b, 2, 0.0f, 0.15f, 0.0f, 0.05f); mod (b, ENV (2), PID::flt1Cutoff, -0.05f);
              reverb (b, 0.15f, 1.0f, 0.4f, 0.3f);
              M (b, 1, "Tone", PID::flt1Cutoff, 0.3f); M (b, 2, "Decay", PID::env1Decay, 0.2f);
              M (b, 3, "Colour", PID::noiseColor, 0.5f); M (b, 4, "Room", PID::fxReverbMix, 0.4f);
              wheel (b, PID::env1Decay, 0.15f); vel (b, PID::flt1Cutoff, 0.1f);
              vol (b, -5.0f);
              b.description ("Sizzling open hi-hat with a long, airy decay.");
          } },

        { "Pitched Tom", "Drum", [] (B& b)
          {
              osc (b, 0, "Basic Shapes", 0.75f, 0.0f, 1); tune (b, 0, -2, 0);
              noise (b, NoiseType::Pink, 0.08f, 0.5f);
              flt (b, 1, FilterType::LP24, 3000, 0.1f, 0.0f, 0.3f);
              amp (b, 0.0005f, 0.4f, 0.0f, 0.15f);
              env (b, 2, 0.0f, 0.1f, 0.0f, 0.1f); mod (b, ENV (2), PID::oscAOctave, 0.18f);
              reverb (b, 0.15f, 1.0f, 0.4f); dist (b, DistMode::Tube, 0.2f, 0.5f);
              M (b, 1, "Pitch Drop", PID::oscAOctave, 0.1f); M (b, 2, "Decay", PID::env1Decay, 0.2f);
              M (b, 3, "Skin", PID::noiseLevel, 0.4f); M (b, 4, "Room", PID::fxReverbMix, 0.4f);
              wheel (b, PID::oscAPos, 0.3f); vel (b, PID::flt1Cutoff, 0.2f);
              vol (b, -3.5f);
              b.description ("Melodic synth tom that follows the keyboard, handy for fills and electro percussion.");
          } },
    };
    return presets;
}

} // namespace tessera
