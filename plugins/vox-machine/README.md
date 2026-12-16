# Vox Machine

A vocoder, talkbox and choir stacker for synth-voice leads in Ableton Live (VST3 on Windows and Linux,
universal VST3 + AU on macOS). Sing or talk into it and it plays your voice on a synth: from a MIDI
keyboard, from a synth that follows your own pitch (no MIDI needed), or from any track in its sidechain.

![Vox Machine editor](docs/screenshot.png)

## Features

| Area | What you get |
|---|---|
| Modes | **Vocoder**: 8 to 40 band channel vocoder with band width, emphasis and envelope speed. **Talkbox**: LPC vocal-tract filter (the carrier "speaks" through your mouth shapes, like a tube talkbox). **Choir**: the talkbox voice blended with A-E-I-O-U choir formants, stacks, vibrato and ensemble |
| Carrier | **MIDI synth**: 8-note poly synth with saw, square, buzz and hybrid waves, 1 to 8 unison voices, detune, octave, glide, attack, release and breath noise. **Follow voice**: tracks your sung pitch (Ghost Voice's tracker), snaps it to a key and scale and builds a chord (single, octave, fifth, triad, seventh, ninth). **Sidechain**: any track routed into the sidechain input |
| Voice | Formant shift ±12 semitones (bigger/darker to smaller/brighter) without changing pitch, Sibilance pass-through for clear consonants, Freeze to hold a vowel |
| Choir + stack | Vowel morph, Vowel Mix, **Hold** (keeps singing a vowel when you stop, so held notes become a choir pad), octave/fifth Stack layers, per-voice vibrato and drift, three-phase Ensemble |
| Output | Stereo Width, Dry Voice, Output level, a transparent safety limiter above 0 dBFS |
| Workflow | 34 factory presets in 5 banks (Vocoder, Talkbox, Choir, Follow, Sidechain), live band / vocal-tract display with note readout, clickable keyboard to audition, help text for every control, resizable UI |

There is no added latency: the talkbox analyses the voice while its filter runs sample by sample.

## Using it in Live

1. Install (below), then in Live turn on **Preferences > Plug-ins > Use VST3 Plug-in System Folders** and press **Rescan**.
2. Drop **Vox Machine** on your vocal (or mic input) track and pick a preset.
3. Choose where the notes come from:
   - **MIDI synth:** make a MIDI track, set its **MIDI To** to the vocal track and choose *Vox Machine* in the lower chooser. Arm it (or set Monitor to *In*), then sing and play. You can also click the keys at the bottom of the plug-in.
   - **Follow voice:** nothing to route. Pick a Key, Scale and Chord in the *Follow + Output* panel and sing.
   - **Sidechain:** open the sidechain section at the top of the device (the triangle next to the title) and choose a synth track as the input. That synth becomes the carrier, so pads and chords from any instrument work.
4. For a choir pad with no singing, load *Choir > Aah Pad (no mic)* and just play notes: Vowel Hold keeps the choir singing.

Tips: Buzz is the most talkbox-like wave; fewer vocoder bands sound more robotic, more bands are clearer;
raise Sibilance if words get mushy, and use Formant to make the voice bigger or smaller.
On macOS, use the VST3 if you want to play it from a MIDI track: Live does not send MIDI to AU effects.

## Install

Download the latest build from the **Actions** tab (workflow *Vox Machine*), artifact:

- Windows: `VoxMachine-Windows-installer` (runs `VoxMachine-1.0.0-Setup.exe`, installs to `C:\Program Files\Common Files\VST3`)
- macOS: `VoxMachine-macOS-universal` (`.pkg` installs the VST3 and AU; it is unsigned, so right-click > Open the first time)
- Linux: `VoxMachine-Linux-vst3` (copy `Vox Machine.vst3` to `~/.vst3`)

## Building

Requirements: CMake 3.22+ and a C++17 compiler (Visual Studio 2022, Xcode 14+, or GCC/Clang). JUCE 8 is downloaded by CMake.

```bash
cmake -S plugins/vox-machine -B build-vm -DCMAKE_BUILD_TYPE=Release -DVOXMACHINE_BUILD_TESTS=ON
cmake --build build-vm --config Release --target VoxMachine_VST3 voxmachine_engine_test
./build-vm/voxmachine_engine_test        # engine tests, no JUCE needed for these
```

`-DVOXMACHINE_TESTS_ONLY=ON` builds just the engine tests without JUCE; `-DVOXMACHINE_BUILD_SCREENSHOT=ON` builds a tool that renders the editor to PNG.

## How it works

- **Carrier whitening:** whatever the carrier is (saw, buzz, a sidechained chord), a 10th-order LPC inverse filter flattens its spectrum and normalises it, so only your voice shapes the tone. The carrier's own envelope is put back afterwards.
- **Vocoder:** log-spaced 4th-order band-passes on voice and carrier, RMS envelope followers, per-band normalisation so the output keeps the voice's band levels; formant shift moves the carrier bands.
- **Talkbox:** order ~24 linear prediction every 4 ms on a pre-emphasised, Hann-windowed 32 ms frame (Levinson-Durbin), imposed on the carrier through an all-pole lattice filter whose reflection coefficients are interpolated per sample (always stable). Formant shift resamples the analysis frame.
- **Choir:** the talkbox voice plus a five-formant vowel bank, crossfaded by Vowel Mix and voice presence (Hold).
- Engine tests (`Tests/engine_test.cpp`) check LPC recovery, silence, level and formant preservation at 44.1/48/96 kHz, formant-shift direction, pitch following and chords, sidechain, choir hold, freeze, NaN recovery, random-parameter fuzzing at 22-192 kHz, every preset, and CPU (about 20x real time worst case).
