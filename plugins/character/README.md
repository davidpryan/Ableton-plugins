# Character

Character is an analog-style saturation plug-in for Ableton Live (product 23 in the build plan). It works as a single-band saturator in the spirit of a five-style analog box, or splits the signal into up to four bands and gives each band its own saturation style, drive, tone, feedback and movement, like a multiband distortion.

It builds as a VST3 for Windows, macOS and Linux, and as an Audio Unit on macOS. The macOS build is universal (Apple Silicon and Intel).

## Features

### Saturation styles (16)
Every band picks one style. Each style is a transfer curve plus the filtering and bias around it that gives it its character.

| Style | Character |
|---|---|
| Tape | Soft knee, treble pushed into the curve, gentle top-end loss |
| Hot Tape | Tape driven harder, more bias and head-bump weight, darker |
| Tube Clean | Mild asymmetric tube curve, light sag |
| Tube Warm | Biased tube with more even harmonics and level-dependent sag |
| Triode | Strong even harmonics, heavy sag, rounded top |
| Pentode | Harder knee, brighter, odd and even harmonics |
| Console N | Iron and transistor console, saturates the lows first |
| Console E | Bright console, mild asymmetry, airy |
| Transformer | Low-frequency iron saturation, leaves the top clean |
| Diode | Strongly asymmetric, gritty even harmonics |
| Transistor | Cubic soft clip, punchy odd harmonics |
| Fuzz | Very hard, biased, gated-feeling fuzz with the bass tamed |
| Rectify | Half-wave rectifier blend, adds an octave up |
| Foldback | Wavefolder: the wave folds back on itself as you drive harder |
| Crush | Hard clip plus bit reduction that deepens with drive |
| Smooth | Clean, symmetric soft clip |

### Per band
- **Drive** (0 to 36 dB), **Tone** (tilt EQ after the curve), **Level**, **Mix** (parallel saturation for that band).
- **Feedback**: feeds the saturated signal back through a resonator at the band's centre, for a ringing, vocal emphasis.
- **Dynamics**: positive values drive loud parts harder (expanding grit); negative values drive quiet parts harder (thickens tails, tames peaks).
- **LFO**: how far the global LFO moves the band's drive (plus or minus 18 dB).
- **Stereo**: process the band in stereo, mid only or side only.
- **Mute** and **Solo**.

### Global
- **Bands**: 1 to 4, with three crossovers you can drag in the display. Crossovers are 24 dB/oct Linkwitz-Riley with allpass compensation, so the bands sum flat.
- **Input**, **Output**, **Mix** (the dry signal goes through the same allpasses, so parallel blends don't comb).
- **Punish**: adds 20 dB of drive to every band.
- **Auto Gain**: matches output loudness to input loudness as you drive harder.
- **Low Cut** before the saturation, with **Thump** (a resonant bump at the cut-off), and **High Cut** after it.
- **Oversampling**: 1x, 2x, 4x (default) or 8x, using linear-phase half-band filters. Latency is reported to the host (0, 23, 31 or 35 samples).
- **LFO**: rate in Hz or synced to the host tempo (4 bars to 1/16, triplets and dotted), five shapes (sine, triangle, saw, square, random). Synced LFOs lock to the song position.

### Display
- Live spectrum of the output with the band regions, their styles and a drive meter per band.
- Transfer curve of the selected band, updated with modulation.
- Input and output peak meters, and the current auto-gain amount.

### Presets
26 factory presets across bus, vocal, bass, drums, synth, lo-fi, mastering and style categories (including Burial Grit and Grimes Synth Crunch). Save and load your own presets with the Save and Load buttons; user presets are stored in your user application data folder under `OlAudio/Character/Presets` and show up in the preset menu.

## Install

**Windows:** run `Character-1.0.0-Setup.exe` from the CI artefact `Character-Windows-installer`. It installs to `C:\Program Files\Common Files\VST3`.

**macOS:** open `Character-1.0.0-macOS.pkg` from the CI artefact `Character-macOS-universal`. It installs the VST3 to `/Library/Audio/Plug-Ins/VST3` and the AU to `/Library/Audio/Plug-Ins/Components`. The build is not notarized yet, so the first time, right-click the package and choose Open.

Then rescan plug-ins in Live (Settings > Plug-ins > Rescan) and drop Character on an audio track, a return or the master.

## Layout

```
CMakeLists.txt
Source/Engine/Dsp.h               biquads, half-band oversampler, Linkwitz-Riley crossover
Source/Engine/Params.h            parameter table shared by the plug-in, presets and tests
Source/Engine/CharacterEngine.*   styles and the processing chain (no JUCE)
Source/Presets.*                  factory presets
Source/PluginProcessor.*          JUCE processor, state, user presets, analyser feed
Source/UI/*                       editor, look and feel
Tests/engine_test.cpp             engine tests
Tests/Screenshot.cpp              renders the editor to PNG
installer/Character.iss           Windows installer (Inno Setup)
```

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Character_VST3
cmake --build build --config Release --target character_engine_test && ./build/character_engine_test
```

On macOS add `-G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and build `Character_AU` too.

CI (`.github/workflows/character.yml`) builds on Windows, Linux and macOS, runs the engine tests, validates the VST3 with pluginval at strictness 8 on all three, validates the AU with auval and pluginval, and produces the Windows installer and the macOS package.

## Signal flow

```
in -> oversample -> input gain -> low cut/thump -> crossover -> per band:
      [emphasis -> drive (+ punish, LFO, dynamics) -> sag/bias -> curve (+ feedback) -> de-emphasis
       -> tone -> band mix -> level] -> sum -> high cut -> DC block -> auto gain
      -> mix with allpassed dry -> output gain -> downsample -> out
```
