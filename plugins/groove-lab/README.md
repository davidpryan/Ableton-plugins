# Groove Lab

A humanizer plus generative drum sequencer for Ableton Live (Windows VST3, built with JUCE 8).
Live Standard cannot host third-party MIDI effects, so Groove Lab is an **instrument with MIDI output**,
a built-in preview drum kit and a **Drag MIDI** pad (same approach as Hat Roller).

## What it does

**Generator (Garage Kit / Playbeat / Stochas style)**
- 8 lanes (Kick, Snare, Clap, C-Hat, O-Hat, Rim, Perc, Shaker), up to 32 steps, per-step velocity, probability (5-100%) and ratchet (1-4)
- 6 hand-written style templates: 2-Step, UK Garage, Dubstep half-time, Speed Garage, Grime 140, Broken Beat
- Density, Variation and Seed (same seed = same pattern), Probabilistic generate, Re-roll each loop or fixed dice
- Per-lane mute, solo, lock (survives Generate), length (polymeter), rotate, push/pull, level, decay, MIDI note
- Per-lane dice: Fill, Sparse, Offbeat, Euclid, Mutate. Lane "Follows" chains (if lane X plays, this lane plays with a chance)
- Two pattern slots (A and B) with a Morph control, Copy and Swap; Mutate, Clear, Live generate
- Swing on a selectable grid (1/8, 1/16, 1/32), step rate 1/8, 1/16, 1/16T, 1/32

**Beat school (1.1)**
- A **School** button opens the genre beat school: footwork (160), amapiano (112), dembow (95), Dilla swing (90), baile funk (130) and phonk (135)
- Each genre has its own 16-step template (the generator uses it instead of the Style buttons) and four lessons that build the groove lane by lane: kick, then snare and clap, then hats, then the full groove
- **Set up this groove** applies the genre's swing, step rate, density and per-lane push/pull (for example a late snare for Dilla), then generates
- 10 new "Beat School" presets. The new Genre and Lesson Step parameters are appended, so 1.0 sessions and presets load unchanged (Genre defaults to Off)

**Humanizer (Shuffle Drift / Live Groove Pool style)**
- Works on MIDI sent into the plug-in: Groove grid, Swing, Quantize (0-100%), random Timing (ms), Velocity random, Velocity groove, Ghost notes (chance, velocity, position)
- A short Window holds notes back so quantizing and negative timing can move them earlier (a plug-in cannot send a note before it receives it)
- Optionally humanizes the generated drums too

**Everything else**
- Built-in preview drum synth (3 kits) so it makes sound on its own; MIDI channel, MIDI out, Drag MIDI export (1-16 bars)
- 44 factory presets that include the pattern, user presets in `Documents/GrooveLab/Presets`, A/B compare, undo/redo
- Help text for every control in the status bar, resizable UI

## Using it in Ableton Live
1. Put Groove Lab on a MIDI track. Turn on Preferences > Plug-ins > Use VST3 Plug-in System Folders and rescan.
2. Generator: on a second MIDI track (with a Drum Rack) set **MIDI From** to Groove Lab (post-FX) and **Monitor** to In. Press play, or Audition in the plug-in.
3. Humanizer: set Mode to Humanizer and route a MIDI track into Groove Lab's track (the track's MIDI To). Then use step 2 for the output.
4. Or drag the **Drag MIDI** pad onto any MIDI track or clip slot.

## Build
```
cmake -S plugins/groove-lab -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Engine tests (no JUCE): `cmake -S plugins/groove-lab -B build-tests -DGL_BUILD_TESTS=ON -DGL_TESTS_ONLY=ON`.
A headless processor smoke test is available with `-DGL_PROCESSOR_TEST=ON` (target `GrooveLabProcessorTest`).
Installer: Inno Setup script in `installer/`.

Parameter IDs must never be renamed after release (saved Live sets depend on them).
