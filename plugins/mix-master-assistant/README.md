# Mix and Master Assistant

Mix and Master Assistant is a mastering chain and mix helper for Ableton Live (product 31 in the build plan). It combines four kinds of tool in one plug-in: an assistant that listens to your track and suggests settings, a dynamic resonance suppressor, a moment-to-moment auto-EQ, and a full mastering chain (EQ, four-band compression with per-band width, and a true-peak limiter with loudness metering). It covers the jobs of a mastering suite, a mix assistant, an auto-EQ and a resonance suppressor.

It builds as a VST3 for Windows, macOS and Linux, and as an Audio Unit on macOS. The macOS build is universal (Apple Silicon and Intel).

## How to use the assistant

1. Put the plug-in last on your Main track to master, or on any track or bus to mix.
2. Set **Mode** to Master or Mix.
3. Play the fullest part of the song and press **Learn**. After 10 to 30 seconds press **Stop** (it stops by itself after two minutes).
4. Pick a **Target**: a genre (Neutral, Pop, Rock, Hip-Hop, Electronic, Acoustic, Ambient, Lo-Fi), or Reference after loading a reference track with **Reference...** (WAV, AIFF, FLAC, MP3 where the OS supports it, 3 seconds to 6 minutes).
5. Press **Apply**. The assistant sets the EQ, auto-EQ, resonance suppressor, compression, width and limiter, and writes a plain-English note for every change. **Amount** scales how far it moves things. **Undo** puts every parameter back.

In Master mode the assistant measures loudness (LUFS, true peak, loudness range, peak-to-loudness ratio), tonal balance in 31 third-octave bands, stereo width per band and low-end mono compatibility, then matches them to the target curve and loudness. In Mix mode it first guesses what the track is (vocal, bass, kick, drums, electric or acoustic guitar, keys, synth, pad or a full mix) and applies a starting point for that instrument: cleanup filters, the usual problem areas, gentle control, and no limiter gain.

## Modules

Signal flow: input gain, resonance suppressor, auto-EQ, EQ, multiband compression and width, limiter, output gain.

### Resonance suppressor
Finds narrow, ringing peaks in the spectrum as they happen and pulls them down only while they ring (STFT, 75 % overlap).
- **Depth** (how far peaks are pulled down), **Sharpness** (narrow notches or wider dips), **Selectivity** (how far a peak must stick out before it is touched).
- **Attack**, **Release**, **Low** and **High** limits, **Mix**.
- **Process**: Stereo, Mid, Side, or Mid and Side separately.
- **Delta**: hear only what is being removed.
- The display shows the live cut in red under the spectrum.

### Auto EQ
Splits the spectrum into 19 half-octave bands, fits a smooth balance line through them, and gently moves each band back toward that line, all the time.
- **Recover** lifts bands that are missing, **Tame** pulls down bands that stick out.
- **Bias** tilts the balance darker or brighter, **Brighten** adds a top-end lift.
- **Low** and **High** limits, **Speed**.

### EQ
Six bands (low shelf, four peaks, high shelf) plus 24 dB/oct high-pass and low-pass. Drag the numbered points in the display, scroll on a point to change its width, double-click to reset.

### Dynamics and width
Four bands split by 24 dB/oct Linkwitz-Riley crossovers (they sum flat when nothing is happening).
- Per band: **Threshold**, **Ratio**, **Gain**, **Width** (0 % is mono, 200 % is extra wide).
- **Attack**, **Release** and **Mix** shared by all bands; **Imager** turns the per-band width on and off independently of compression.

### Limiter
True-peak lookahead limiter with eight styles (Transparent, Punchy, Dynamic, Allround, Aggressive, Bus, Safe, Modern), **Gain**, **Ceiling** (dBTP), **Release**, and dither to 16 or 24 bits for export.

### Meters
Short-term, momentary and integrated loudness (ITU BS.1770 / EBU R128), the difference from your target, true peak, loudness range, input loudness, stereo correlation, limiter and per-band gain reduction. **Reset** restarts the integrated reading.

The total latency (resonance suppressor plus limiter lookahead) is fixed for a given sample rate and is reported to the host, so Live compensates for it.

## Presets
24 factory presets: Streaming, Pop, Rock, Hip-Hop, Electronic Club, Acoustic, Ambient and Lo-Fi masters, Gentle Glue, Loud and Clean, Auto EQ Polish, Tame Harsh Mix, Mono-Safe Low End and 16-bit CD Export, plus mix presets for vocals (smoother and de-harsh), bass, drum bus, guitar, pads, piano and synth leads. Save and load your own with the Save and Load buttons; user presets are stored in your user application data folder under `OlAudio/Mix and Master Assistant/Presets`.

## Install

**Windows:** run `MixMasterAssistant-1.0.0-Setup.exe` from the CI artefact `MixMasterAssistant-Windows-installer`. It installs to `C:\Program Files\Common Files\VST3`.

**macOS:** open `MixMasterAssistant-1.0.0-macOS.pkg` from the CI artefact `MixMasterAssistant-macOS-universal`. It installs the VST3 to `/Library/Audio/Plug-Ins/VST3` and the AU to `/Library/Audio/Plug-Ins/Components`. The build is not notarized yet, so the first time, right-click the package and choose Open.

Then rescan plug-ins in Live (Settings > Plug-ins > Rescan).

## Layout

```
CMakeLists.txt
Source/Engine/Dsp.h              biquads, crossovers, FFT, helpers
Source/Engine/Params.h           parameter table shared by the plug-in, presets and tests
Source/Engine/Modules.*          resonance suppressor, auto-EQ, EQ, multiband compressor and imager
Source/Engine/Limiter.h          true-peak limiter and dither
Source/Engine/Meters.h           BS.1770 loudness meter
Source/Engine/Analysis.*         learn analyser (spectrum, loudness, width, dynamics)
Source/Engine/Assistant.*        genre, reference and instrument targets; suggestions and notes
Source/Engine/MasterEngine.*     the whole chain (no JUCE)
Source/Presets.*                 factory presets
Source/PluginProcessor.*         JUCE processor, state, learn, reference loading, user presets
Source/UI/*                      editor, look and feel
Tests/engine_test.cpp            engine tests
Tests/Screenshot.cpp             renders each editor tab to PNG
installer/MixMasterAssistant.iss Windows installer (Inno Setup)
```

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target MixMasterAssistant_VST3
cmake --build build --config Release --target mma_engine_test && ./build/mma_engine_test
```

On macOS add `-G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and build `MixMasterAssistant_AU` too.

CI (`.github/workflows/mix-master-assistant.yml`) builds on Windows, Linux and macOS, runs the engine tests, validates the VST3 with pluginval at strictness 8 on all three, validates the AU with auval and pluginval, and produces the Windows installer and the macOS package.
