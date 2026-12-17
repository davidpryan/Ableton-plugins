# Sub Swell

A mono sub and 808 synth with a built-in tempo-synced ducker, for Ableton Live (Windows VST3, built with JUCE 8).
It is the "sub and 808" product in the build plan: sine/triangle sub oscillator, pitch envelope for the 808 punch,
glide, saturation, and a Kickstart-style ducker that keeps the sub out of the kick's way without any routing.

![Sub Swell](docs/screenshot.png)

## What it does

**Oscillator and glide**
- Sine, Triangle, Saw, Square (both band-limited) and Warm (a rounded, saturated sine); transpose, fine tune, pitch-wheel range
- Mono voice with last-note priority: releasing the top key returns to the key still held
- Glide: Off, Legato (slide only between overlapping notes, the classic 808 slide) or Always; glide time up to 1 s
- Legato envelope option so slides do not retrigger; phase reset so every hit is identical

**Punch (pitch envelope)**
- Amount up to 48 semitones, time 5-500 ms, curve control; velocity can scale the punch
- Live picture of the pitch curve and of the volume envelope

**Amp envelope and character**
- Attack, Decay, Sustain, Release (sustain 0 = self-decaying 808 boom, sustain up = held sub)
- Click (noise transient), Harmonics (adds 2nd/3rd harmonics so the bass is audible on small speakers)
- Four anti-aliased drive types (Soft, Tube, Fold, Hard) with drive mix, Tone low-pass and Sub cut high-pass
- Soft output limiter so the plug-in cannot clip; velocity to level
- Scope and meter

**Ducker (Kickstart style)**
- Trigger from the **host beat** (pattern of up to 16 steps on 1/16, 1/8, 1/4, 1/2 or 1 bar steps, no routing needed)
  or from **MIDI** (kick notes sent on a trigger channel dip the sub and are never played; optional trigger note)
- Depth, Length (0.1-4 steps), Attack; "Run while stopped" previews the pattern with the transport off
- Six curve shapes (Pump, Linear, Pluck, Swell, Gate, S-Curve) plus a **drawable Custom curve** (drag the dots)
- The ducker position follows the host's beat position, so it stays locked after loops, jumps and tempo changes

**808 glide sequencer (1.1, drill style)**
- Press **GLIDE SEQ** (top bar) for a 16-step pattern page. Switch the sequencer on, hold a key (the **root**), and the
  pattern plays the 808 for you: every step is the root plus a semitone offset (-24 to +24)
- Per step: **on**, **note** (drag in the grid, double-click to reset), **slide** and **accent**
- A **slide** step glides in from the last played note, even across rests (the note is held until then, no retrigger), at
  the **Slide time** (0-1 s): the long swooping 808 slides of drill, UK drill and Brooklyn drill
- Step length 1/32, 1/16, 1/8, 1/16T or 1/8T; 1 to 16 steps; **Gate** sets how long unslid notes ring; **Accent** sets how hard accented steps hit
- Runs from the host transport and stays locked after loops and jumps; **Run while stopped** previews it on its own clock
- Releasing the key silences it; changing the held key transposes the whole pattern
- 11 **Drill** factory presets (Slide Classic, UK Drill Bounce, Chicago Triplet, Brooklyn Double Slide, Minor Crawl, ...)
- Off by default and bit-identical to 1.0 when off; all parameters are new, so saved Live sets load unchanged

![Glide sequencer](docs/glide-seq.png)

**Everything else**
- 55 factory presets (808, Dirty, Slide, Sub, Kick, Swell, Duck, Drill), user presets in `Documents/SubSwell/Presets`
  (they keep a drawn duck curve), A/B compare, undo/redo
- Help text for every control in the status bar, resizable UI
- Sustain pedal, pitch wheel and All Notes Off supported
- The first eight parameters are the ones that matter, so Live's Configure mode and Push pick them up first

## Using it in Ableton Live
1. Put Sub Swell on a MIDI track (turn on Preferences > Plug-ins > Use VST3 Plug-in System Folders and rescan) and play it.
2. Ducking against the kick with no routing: set **Trigger** to Host beat, switch on the steps where your kick plays
   (default: four on the floor) and shape the Depth, Length and Curve.
3. Ducking from the actual kick: set **Trigger** to MIDI, then send your kick track's MIDI to Sub Swell's track
   (kick track's MIDI To = Sub Swell, Monitor = In, channel 10 or change the Channel knob).
4. For 808 slides play two overlapping notes in Legato mode (turn on Legato envelope for a smooth slide).

## Build
```
cmake -S plugins/sub-swell -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Engine tests (no JUCE): `cmake -S plugins/sub-swell -B build-tests -DSS_BUILD_TESTS=ON -DSS_TESTS_ONLY=ON`.
A headless processor smoke test is available with `-DSS_PROCESSOR_TEST=ON` (target `SubSwellProcessorTest`);
set `SS_SCREENSHOT=path.png` (and `SS_SCREENSHOT_SEQ=path.png` for the glide sequencer page) when running it to write pictures of the UI.
Set the environment variable `JUCE_DIR` to use a local JUCE checkout instead of fetching JUCE 8.0.12.
Installer: Inno Setup script in `installer/`.

Parameter IDs must never be renamed after release (saved Live sets depend on them).
