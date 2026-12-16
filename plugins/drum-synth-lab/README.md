# Drum Synth Lab

A kick designer and analog-style drum synthesizer (VST3 and Standalone on Windows and Linux, VST3 and AU on macOS).
Product 39 in the wave 2 build plan. Everything is synthesized from oscillators, noise and filters, so there are
no samples to install.

## What's in it

- **Eight slots**, each able to run any of twelve voice models:
  - **Kick Designer**: sine body with a pitch sweep (Punch sets how far, Sweep how fast), beater click, noise layer,
    waveshaping and drive.
  - **808 Kick**: long, round bridged-T style boom with a gentle pitch drop. Played on keys it becomes an 808 bass.
  - **909 Kick**: fast, deep sweep into a rounded triangle-ish body with a noisy attack.
  - **808 Snare** and **909 Snare**: two tuned body oscillators plus high-passed noise ("Snappy").
  - **Clap**: band-passed noise in several quick bursts (Claps, Spread) and a tail.
  - **Hi-Hat**: six detuned square oscillators through band-pass and high-pass filters, with a noise blend.
    Long decays make cymbals.
  - **Tom**, **Rim / Click**, **Cowbell** (two squares through a band-pass) and **Clave**.
  - **Log Drum**: the amapiano log drum, a phase-modulated sine with a quick downward bend and a wooden knock.
- **Per slot**: model, note, tune (±24 st), decay, punch, sweep, tone, click, noise, drive, level, pan and choke group.
- **Waveform view** of the selected slot with its start and settled pitch (and the note it sits on), so you can tune
  the kick to the key of the track.
- **Play on keys**: pick a slot and every note from C3 up plays it in tune. Use it for 808 basslines and log drum
  melodies. **Glide** slides between overlapping notes without a new hit (drill-style 808 slides); otherwise each
  note retriggers and gliding comes from the last pitch. The pitch wheel bends that slot ±2 semitones.
- **Choke groups**: slots in the same group cut each other off (closed hat stops the open hat).
- **Randomize** a slot's sound, **copy** a slot to another, and **Drag WAV**: drag the selected slot's hit into Live
  as a sample.
- **Kit bus**: drive, compressor and output.
- **Kits**: 18 factory kits (Init Lab, 808 Classic, 909 Classic, Kick Lab: Techno Rumble, Hard Techno and House Thump,
  Trap 808 Boom, Drill 808 Glide, Amapiano Log Drums, Private School Log, Gqom Tribal, Electro Machine,
  UK Garage Skippy, Minimal Clicks, Lo-Fi Dusty Machine, Hyperpop Blown Out, Afro Percussion, Cinematic Deep Toms)
  plus user kits saved as `.dslkit` files.

## Default notes

| Slot | Default sound | Note (Live name) |
|---|---|---|
| 1 | Kick | 36 (C1) |
| 2 | Snare | 38 (D1) |
| 3 | Clap | 39 (D#1) |
| 4 | Closed hat (choke A) | 42 (F#1) |
| 5 | Open hat (choke A) | 46 (A#1) |
| 6 | Tom | 45 (A1) |
| 7 | Cowbell | 56 (G#2) |
| 8 | Log drum | 47 (B1) |

Every slot's note can be changed. Kits keep to General MIDI where they can, so Live's drum clips play them.

## Using it in Ableton Live

1. Drop Drum Synth Lab on a MIDI track and play it from pads, a keyboard or a clip. Click a pad to hear and edit it.
2. For an 808 bassline or log drum melody, pick the slot under **Play on keys** and play from C3 up.
   Set **Glide** and overlap notes to slide.
3. To make a sample, design the hit and drag **DRAG WAV** onto a track or into a Drum Rack pad.
4. On a Mac, VST3 and AU play the same.

## Building

```
cmake -S plugins/drum-synth-lab -B build -DCMAKE_BUILD_TYPE=Release -DDSL_BUILD_TESTS=ON
cmake --build build --config Release --target DrumSynthLab_VST3 dsl_engine_test
./build/dsl_engine_test            # optional: pass a folder to also write WAV renders
```

`-DDSL_BUILD_SCREENSHOT=ON` builds `DrumSynthLabScreenshot`, which renders the editor to PNG.

CI (`.github/workflows/drum-synth-lab.yml`) builds on Windows and Linux, runs the engine tests and pluginval
(strictness 8), builds the Windows installer, and builds a universal (arm64 + x86_64) VST3 and AU on macOS with
auval, pluginval and an unsigned `.pkg` installer.
