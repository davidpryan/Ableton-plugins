#pragma once
// The lesson course. A step is met when every condition holds on the live parameter values, so students are
// taught by turning the real knobs and the course checks them off as they go.
#include "Params.h"

namespace ss
{
struct Cond { const char* id; float lo, hi; };

constexpr float kInf = 1e9f;
inline Cond eq (const char* id, float v) { return { id, v, v }; }
inline Cond ge (const char* id, float v) { return { id, v, kInf }; }
inline Cond le (const char* id, float v) { return { id, -kInf, v }; }
inline Cond between (const char* id, float lo, float hi) { return { id, lo, hi }; }

struct Step
{
    const char* task;          // what to do
    const char* why;           // what you are hearing and why
    std::vector<Cond> conds;
};

struct Lesson
{
    const char* title;
    const char* blurb;
    Overrides start;           // lesson starting patch (on top of the defaults)
    std::vector<Step> steps;
};

inline bool condMet (const Cond& c, const float* values)
{
    const int k = findParam (c.id);
    if (k < 0) return false;
    const float v = values[k];
    return v >= c.lo - 1e-4f && v <= c.hi + 1e-4f;
}
inline bool stepMet (const Step& s, const float* values)
{
    for (auto& c : s.conds) if (! condMet (c, values)) return false;
    return true;
}

inline const std::vector<Lesson>& getLessons()
{
    static const std::vector<Lesson> L = {
        { "1. Oscillators", "The oscillator makes the raw sound. Its waveform decides how many harmonics, and so how bright or hollow, the note is.",
          { { "cutoff", 20000 } },
          {
              { "Play a note, then set Osc 1 Wave to Square.", "A square wave holds only odd harmonics, which gives the hollow, woody buzz of old video games.", { eq ("o1wave", 3) } },
              { "Keep the Square and turn Pulse Width below 25 %.", "Narrowing the pulse thins the sound and brings the even harmonics back, so it turns nasal and reedy.", { eq ("o1wave", 3), between ("o1pw", 0.05f, 0.25f) } },
              { "Choose Sine for Osc 1 Wave.", "A sine has no harmonics at all. It is the purest tone and the usual choice for sub bass.", { eq ("o1wave", 0) } },
              { "Go back to Saw and drop Osc 1 Octave to -1.", "A saw holds every harmonic, so it is the richest starting point for filtering. One octave down doubles the wavelength.", { eq ("o1wave", 2), eq ("o1oct", -1) } },
          } },
        { "2. The filter", "The filter removes frequencies. A low-pass keeps the lows and takes away the highs, so it is the main way to make a bright wave warm.",
          { { "cutoff", 20000 }, { "o1wave", 2 } },
          {
              { "Pull Cutoff down below 1.2 kHz.", "Everything above the cutoff fades out, so the buzzy saw softens into a mellow tone.", { le ("cutoff", 1200) } },
              { "Raise Resonance above 60 % with Cutoff between 300 Hz and 2.5 kHz.", "Resonance boosts the frequencies right at the cutoff, giving the whistling peak you hear on acid and sweeps.", { ge ("res", 0.6f), between ("cutoff", 300, 2500) } },
              { "Switch the filter to High-pass with Cutoff above 800 Hz.", "A high-pass does the reverse of a low-pass. It thins the sound by removing the lows.", { eq ("ftype", 1), ge ("cutoff", 800) } },
              { "Switch to Band-pass with Cutoff between 600 Hz and 2.5 kHz.", "A band-pass keeps only a slice of the spectrum. It sounds like a telephone or a small radio.", { eq ("ftype", 2), between ("cutoff", 600, 2500) } },
          } },
        { "3. Amp envelope", "The amp envelope shapes loudness over time: Attack, Decay, Sustain, Release. It is the difference between a pluck, a pad and an organ.",
          { { "cutoff", 4000 } },
          {
              { "Make a pluck: Sustain at 0, Decay between 80 and 400 ms, Attack under 10 ms.", "With no sustain the note dies away on its own, like a plucked string, however long you hold the key.", { le ("amps", 0.05f), between ("ampd", 80, 400), le ("ampa", 10) } },
              { "Make a pad: Attack over 400 ms and Release over 800 ms.", "A slow attack swells in and a long release lets it fade after you let go. Pads blur notes together.", { ge ("ampa", 400), ge ("ampr", 800) } },
              { "Make an organ: Sustain full, Attack under 10 ms, Release under 80 ms.", "The note starts at once, stays at full level and stops the moment you release, as on a drawbar organ.", { ge ("amps", 0.95f), le ("ampa", 10), le ("ampr", 80) } },
          } },
        { "4. Filter envelope", "A second envelope moves the filter cutoff on every note. This is where the 'wow' of a synth bass or a pluck comes from.",
          { { "cutoff", 400 } },
          {
              { "Turn Filter Env Amt above +3 octaves.", "On each note the cutoff jumps up by that many octaves, then falls back. You hear the filter opening.", { ge ("envamt", 3) } },
              { "Set Filter Decay between 60 and 500 ms and Filter Sustain under 20 %.", "A short decay makes the sweep quick and snappy. Longer decays sound slower and softer.", { between ("fltd", 60, 500), le ("flts", 0.2f) } },
              { "Raise Resonance above 40 %.", "With resonance the moving cutoff makes a vocal 'yow' as it sweeps. It is the heart of a classic bass.", { ge ("res", 0.4f) } },
              { "Set Filter Env Amt below -2 octaves.", "A negative amount closes the filter on each note instead, so the note starts bright and gets darker.", { le ("envamt", -2) } },
          } },
        { "5. Layers and detune", "Two oscillators are fatter than one. Detuning them slightly makes the beating, chorus-like width that defines supersaws and pads.",
          { { "cutoff", 6000 } },
          {
              { "Bring Osc 2 Level above 70 %.", "Now both oscillators sound together. In unison they only get louder.", { ge ("mix", 0.7f) } },
              { "Set Osc 2 Detune between +5 and +30 cents.", "The two pitches drift in and out of phase, which you hear as a slow shimmer.", { ge ("mix", 0.5f), between ("o2detune", 5, 30) } },
              { "Add Sub Osc above 50 %.", "The sub is a sine one octave under Osc 1. It adds weight without muddying the tone above.", { ge ("sub", 0.5f) } },
              { "Set Osc 2 Octave to +1 with Osc 2 Level at 40 % or more.", "An octave up adds air and edge on top of the body, like a doubled organ stop.", { eq ("o2oct", 1), ge ("mix", 0.4f) } },
          } },
        { "6. LFO", "A low-frequency oscillator moves a setting automatically, from vibrato to wobble, tremolo and sample-and-hold computer chatter.",
          { { "cutoff", 1500 }, { "lfodepth", 0 } },
          {
              { "Vibrato: LFO Target Pitch, depth 20-60 %, Rate 4-8 Hz.", "A slow, shallow pitch wobble is what a singer or violinist does on a held note.", { eq ("lfodest", 0), between ("lfodepth", 0.2f, 0.6f), between ("lforate", 4, 8) } },
              { "Wobble: LFO Target Cutoff, depth over 50 %, Rate 0.2-3 Hz.", "The filter swings open and shut in time, the basis of wobble bass and slow sweeps.", { eq ("lfodest", 1), ge ("lfodepth", 0.5f), between ("lforate", 0.2f, 3) } },
              { "Tremolo: LFO Target Amp, depth over 60 %, Rate over 5 Hz.", "The volume pulses quickly, like a vintage electric piano or a guitar amp.", { eq ("lfodest", 2), ge ("lfodepth", 0.6f), ge ("lforate", 5) } },
              { "PWM: Osc 1 Square, LFO Target Pulse Width, depth over 40 %.", "A moving pulse width gives a lush, chorused texture from a single oscillator.", { eq ("o1wave", 3), eq ("lfodest", 3), ge ("lfodepth", 0.4f) } },
              { "Sample & Hold on the Cutoff, depth over 40 %.", "Sample & Hold picks a new random level each cycle. It makes the bubbling, robotic patterns of sci-fi synths.", { eq ("lfoshape", 4), eq ("lfodest", 1), ge ("lfodepth", 0.4f) } },
          } },
        { "7. Mono, glide and bass", "A mono synth plays one note at a time and can slide between notes. Combined with a sub and a punchy filter that makes the classic synth bass.",
          { { "cutoff", 2000 } },
          {
              { "Switch Mono on.", "Only the last key you press sounds. Play two keys together and the lower one drops out.", { eq ("mono", 1) } },
              { "Set Glide above 60 ms and play legato.", "The pitch slides from one note to the next. Hold one key while you press the next to hear it.", { eq ("mono", 1), ge ("glide", 60) } },
              { "Set Sub Osc above 40 % and Osc 1 Octave to -1 or lower.", "Dropping the pitch and adding the sub lays down low-end weight.", { ge ("sub", 0.4f), le ("o1oct", -1) } },
              { "Acid bass: Cutoff 200-900 Hz, Resonance above 30 %, Filter Env Amt above +1.5.", "A low cutoff, some resonance and a filter sweep on every note is the sound of acid basslines.", { between ("cutoff", 200, 900), ge ("res", 0.3f), ge ("envamt", 1.5f) } },
          } },
        { "8. Final project: a pad", "Put it together. A pad uses slow envelopes, two detuned oscillators and a gently moving filter.",
          { { "cutoff", 20000 } },
          {
              { "Set a slow envelope: Amp Attack over 300 ms and Release over 600 ms.", "The pad now swells in and fades out slowly.", { ge ("ampa", 300), ge ("ampr", 600) } },
              { "Layer Osc 2 at 50 % or more and detune it by 6-25 cents.", "Detuned layers give the width that makes a pad sound big.", { ge ("mix", 0.5f), between ("o2detune", 6, 25) } },
              { "Warm it up: low-pass with Cutoff between 500 Hz and 4 kHz.", "Taking off the top end stops it fighting with vocals and leads.", { eq ("ftype", 0), between ("cutoff", 500, 4000) } },
              { "Add slow movement: LFO Target Cutoff, depth 10-50 %, Rate under 1 Hz.", "A very slow filter sweep keeps a held chord alive. Congratulations, you have built a pad.", { eq ("lfodest", 1), between ("lfodepth", 0.1f, 0.5f), le ("lforate", 1) } },
          } },
    };
    return L;
}
} // namespace ss
