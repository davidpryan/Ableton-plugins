#pragma once
// Factory presets with explainers: each one says why it sounds the way it does and points at the knobs responsible.
// Values are real units; choices are indices (see Params.h). Only values that differ from the defaults are listed.
#include "Params.h"
#include <utility>

namespace ss
{
struct PresetNote { const char* id; const char* text; };

struct FactoryPreset
{
    const char* name;
    const char* category;
    Overrides values;
    const char* explain;
    std::vector<PresetNote> notes;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        { "Init", "Utility", {}, "A single saw wave with everything open. This is the blank page every patch starts from.",
          { { "o1wave", "A saw has every harmonic, which makes it the richest raw material." }, { "cutoff", "Fully open, so nothing is filtered yet." } } },

        // Bass
        { "Sub Bass", "Bass", { { "o1wave", 0 }, { "o1oct", -1 }, { "mono", 1 }, { "ampr", 90 }, { "volume", -6 } },
          "A pure sine two octaves below the key. It has no harmonics so it fills the lowest octave without clashing with anything above it.",
          { { "o1wave", "Sine: no harmonics, only the fundamental." }, { "o1oct", "Down an octave to sit in the sub range." }, { "mono", "Bass lines are monophonic so low notes never pile up." } } },
        { "Fat Saw Bass", "Bass", { { "o1oct", -1 }, { "mix", 0.8f }, { "o2detune", 9 }, { "sub", 0.5f }, { "cutoff", 700 }, { "res", 0.2f }, { "envamt", 2.f }, { "fltd", 220 }, { "flts", 0.25f }, { "mono", 1 } },
          "Two detuned saws plus a sub, closed down by a low-pass that pops open on each note. The detune gives it width, the sub gives it weight, the filter envelope gives it bite.",
          { { "o2detune", "A few cents of detune makes the two saws beat slowly against each other." }, { "sub", "A sine an octave below adds weight." }, { "envamt", "The filter jumps up by two octaves on every note." }, { "cutoff", "Starts dark so the pop of the envelope stands out." } } },
        { "Acid Squelch", "Bass", { { "o1oct", -1 }, { "cutoff", 300 }, { "res", 0.75f }, { "envamt", 4.f }, { "fltd", 160 }, { "flts", 0 }, { "ampd", 200 }, { "amps", 0.8f }, { "mono", 1 }, { "glide", 70 } },
          "The classic acid line. High resonance and a big, fast filter sweep make the squelch, and glide slurs one note into the next.",
          { { "res", "High resonance peaks the filter and makes it sing." }, { "envamt", "A four-octave sweep on each note." }, { "fltd", "A short decay snaps the sweep shut." }, { "glide", "Notes slide into each other." } } },
        { "Wobble Bass", "Bass", { { "o1oct", -1 }, { "sub", 0.5f }, { "cutoff", 450 }, { "res", 0.5f }, { "lfodest", 1 }, { "lfodepth", 0.85f }, { "lforate", 3 }, { "mono", 1 } },
          "A low saw whose filter is swung by the LFO. Try changing the LFO rate to match your tempo.",
          { { "lfodest", "The LFO is sent to the cutoff." }, { "lforate", "Three wobbles a second." }, { "lfodepth", "Deep, so it passes from dark to bright." }, { "res", "Resonance sharpens each wobble." } } },
        { "Reese Growl", "Bass", { { "o1oct", -1 }, { "mix", 1 }, { "o2detune", 18 }, { "o2oct", 0 }, { "cutoff", 900 }, { "res", 0.25f }, { "mono", 1 }, { "volume", -12 } },
          "Two saws detuned by 18 cents. They drift in and out of phase, which makes the moving, growling beat of a Reese bass.",
          { { "o2detune", "18 cents is wide enough to growl but not out of tune." }, { "mix", "Both saws at full level so the beating is deepest." } } },

        // Leads
        { "Square Lead", "Lead", { { "o1wave", 3 }, { "cutoff", 4000 }, { "res", 0.15f }, { "mono", 1 }, { "glide", 40 }, { "lfodepth", 0.25f }, { "lforate", 5.5f }, { "ampr", 200 } },
          "A hollow square wave, rounded by a low-pass, with a little vibrato. The odd harmonics give that woody, clarinet-like tone.",
          { { "o1wave", "Square: odd harmonics only, hollow." }, { "lfodepth", "Gentle pitch vibrato from the LFO." }, { "glide", "A touch of glide between notes." } } },
        { "PWM Lead", "Lead", { { "o1wave", 3 }, { "lfodest", 3 }, { "lfodepth", 0.6f }, { "lforate", 1.2f }, { "cutoff", 5000 }, { "mono", 1 }, { "ampr", 220 } },
          "One square wave whose pulse width is swung slowly by the LFO. The harmonics keep changing, so it sounds like two oscillators chorusing.",
          { { "lfodest", "The LFO targets Pulse Width." }, { "lforate", "A slow sweep, just over once a second." } } },
        { "Detuned Saw Lead", "Lead", { { "mix", 0.9f }, { "o2detune", 14 }, { "o2oct", 0 }, { "cutoff", 6000 }, { "res", 0.1f }, { "mono", 1 }, { "glide", 30 }, { "ampr", 250 } },
          "Two saws, detuned by 14 cents for a thick sound that cuts through a mix.",
          { { "o2detune", "The detune is the width." }, { "cutoff", "Rolled off a little so it is bright but not painful." } } },
        { "Sync Flute", "Lead", { { "o1wave", 1 }, { "o1oct", 1 }, { "noise", 0.08f }, { "ampa", 60 }, { "ampr", 260 }, { "cutoff", 5000 }, { "lfodepth", 0.3f }, { "lforate", 5 }, { "mono", 1 } },
          "A triangle wave has weak harmonics, like a flute. A trace of noise adds the breath and a slow attack softens the start of the note.",
          { { "o1wave", "Triangle: soft and mellow." }, { "noise", "A trace of noise is the breath." }, { "ampa", "A 60 ms attack rounds off the front." } } },

        // Pads and keys
        { "Warm Pad", "Pad", { { "mix", 0.8f }, { "o2detune", 12 }, { "cutoff", 1800 }, { "ampa", 700 }, { "ampr", 1400 }, { "lfodest", 1 }, { "lfodepth", 0.2f }, { "lforate", 0.3f }, { "volume", -12 } },
          "Detuned saws, a slow envelope and a low-pass that drifts gently. This is the recipe from Lesson 8.",
          { { "ampa", "Seven tenths of a second to swell in." }, { "ampr", "Long fade-out after you let go." }, { "lforate", "A very slow filter drift keeps held chords alive." }, { "cutoff", "Dark, so the pad sits behind other parts." } } },
        { "String Machine", "Pad", { { "mix", 0.9f }, { "o2detune", 8 }, { "ampa", 250 }, { "ampr", 500 }, { "cutoff", 3500 }, { "lfodest", 2 }, { "lfodepth", 0.25f }, { "lforate", 5.5f }, { "volume", -12 } },
          "A saw ensemble with a moderate swell and a little tremolo. The tremolo makes it sound played.",
          { { "lfodest", "The LFO is sent to Amp as tremolo." }, { "o2detune", "Light detune for ensemble width." } } },
        { "Soft Organ", "Keys", { { "o1wave", 0 }, { "o2wave", 0 }, { "o2oct", 1 }, { "mix", 0.6f }, { "sub", 0.35f }, { "ampr", 60 }, { "volume", -8 } },
          "Sines stacked at octaves, the way drawbars stack on a tonewheel organ. The note is on at full level and stops when you let go.",
          { { "mix", "A second sine an octave up is the next drawbar." }, { "sub", "The sub is the lowest drawbar." }, { "amps", "Full sustain: an organ never decays." } } },
        { "Electric Keys", "Keys", { { "o1wave", 1 }, { "o2wave", 0 }, { "o2oct", 2 }, { "mix", 0.35f }, { "ampd", 900 }, { "amps", 0.25f }, { "ampr", 250 }, { "cutoff", 5000 }, { "envamt", 1.5f }, { "fltd", 400 }, { "flts", 0.2f } },
          "A triangle body with a high sine on top for the chime. The decay lets the note settle, like a tine piano.",
          { { "o2oct", "A sine two octaves up is the bell-like overtone." }, { "ampd", "A long decay to a low sustain." }, { "envamt", "A small filter sweep warms the attack." } } },
        { "Brass Stab", "Keys", { { "mix", 0.7f }, { "o2detune", 6 }, { "cutoff", 600 }, { "envamt", 3.f }, { "fltd", 260 }, { "flts", 0.6f }, { "ampa", 25 }, { "ampd", 400 }, { "amps", 0.7f }, { "ampr", 180 }, { "res", 0.1f } },
          "Brass is bright when blown hard. The filter opens quickly on the attack, then settles, and the quick amp attack gives the stab its shape.",
          { { "envamt", "The cutoff opens by three octaves, then eases back." }, { "flts", "The filter settles part-way, not fully closed." }, { "ampa", "25 ms is the front of the note." } } },

        // Plucks and effects
        { "Pluck", "Pluck", { { "cutoff", 1200 }, { "envamt", 3.f }, { "fltd", 180 }, { "flts", 0 }, { "amps", 0 }, { "ampd", 260 }, { "ampr", 120 } },
          "A saw with a quick filter sweep and no sustain. It is bright at the start, dark by the end, and gone in a quarter of a second.",
          { { "amps", "Sustain at zero makes the note die away by itself." }, { "fltd", "A short filter decay makes the 'pluck'." }, { "envamt", "Starts three octaves higher." } } },
        { "Thin Pulse Stab", "Pluck", { { "o1wave", 3 }, { "o1pw", 0.15f }, { "cutoff", 6000 }, { "amps", 0 }, { "ampd", 180 } },
          "A narrow pulse is thin and nasal, and with no sustain it makes a sharp, bright stab.",
          { { "o1pw", "15 % pulse width is nasal and thin." }, { "amps", "No sustain, so every note is a stab." } } },
        { "Telephone", "FX", { { "ftype", 2 }, { "cutoff", 1200 }, { "res", 0.5f }, { "noise", 0.15f }, { "volume", -8 } },
          "A band-pass keeps a narrow slice around 1.2 kHz, with a trace of noise like line hiss. Lows and highs are both gone.",
          { { "ftype", "Band-pass, not low-pass." }, { "res", "Resonance narrows the slice." }, { "noise", "A little hiss for realism." } } },
        { "Sci-Fi Chatter", "FX", { { "o1wave", 3 }, { "cutoff", 900 }, { "res", 0.6f }, { "lfoshape", 4 }, { "lfodest", 1 }, { "lfodepth", 0.7f }, { "lforate", 8 }, { "mono", 1 } },
          "Sample & Hold moves the cutoff to a new random level eight times a second. It is the sound of an old computer thinking.",
          { { "lfoshape", "Sample & Hold: a random step each cycle." }, { "lforate", "Eight steps a second." }, { "res", "Resonance makes each step clearly pitched." } } },
        { "Resonant Zap", "FX", { { "cutoff", 400 }, { "res", 0.8f }, { "envamt", 5 }, { "fltd", 120 }, { "flts", 0 }, { "amps", 0 }, { "ampd", 300 } },
          "A fast five-octave filter sweep with a lot of resonance. It makes a laser zap.",
          { { "envamt", "Five octaves of sweep." }, { "res", "Very resonant: the peak is what you hear whistling." } } },
        { "Tremolo Strings", "Pad", { { "mix", 0.9f }, { "o2detune", 8 }, { "ampa", 250 }, { "cutoff", 3500 }, { "lfodest", 2 }, { "lfodepth", 0.7f }, { "lforate", 6 }, { "volume", -12 } },
          "Detuned saws with a quick, deep tremolo from the LFO on the amp.",
          { { "lfodepth", "Deep, so the volume pulses clearly." }, { "lforate", "Six pulses a second." } } },
    };
    return p;
}
} // namespace ss
