# Break Sampler

Break slicer and resequencer with 12-bit vintage sampler colour. Load a drum loop, cut it into slices, rearrange the slices on a 16-step pattern, and run the result through a model of an old converter: bit depth, sample-rate hold, aliasing, hiss, drive and a dusty reconstruction filter.

Formats: VST3 (Windows, macOS, Linux CI build), AU and VST3 on macOS (unsigned universal arm64 + x86_64), Standalone. 64-bit. Instrument: MIDI in, stereo out.

## Using it

- **Load** an audio loop (wav, aiff, flac, mp3, ogg), or drop a file on the waveform. A built-in demo break is loaded by default. The sample is saved inside the project.
- **Slicing**: Even (4, 8, 16 or 32 slices), Transient (with a sensitivity control), or Manual. Drag a marker to move it, double-click to add a marker, double-click a marker to remove it. Up to 32 slices.
- **MIDI**: slices play from C1 upward (C3 = 60, as in Live). Turn on *MIDI gate* to cut a slice when its key is released.
- **Sequencer**: 16 steps, 1 to 16 long, step size 1/8, 1/16 or 1/32, swing. *Host Sync* follows the transport, *Free Run* uses its own clock, *Off* leaves only MIDI. Click a step to switch it on or off, drag up or down (or use the wheel) to choose its slice, right-click for probability, ratchet (x2 to x4), reverse, accent and pitch.
- **Pattern tools**: Original (every slice back where it started), Shuffle, Random, Roll (a rising ratchet roll on the last four steps), Clear.
- **Fit tempo** varispeeds the slices so the loop follows the host tempo. *Source BPM* is the tempo at which the loop spans exactly 16 steps; it is guessed when a file is loaded.
- **Choke**: a new slice cuts the previous one, as on a hardware sampler.

## Sampler colour

Bits, Sample Rate, Filter, Drive, Hiss, Aliasing, Colour Mix and a Companded switch (MPC60-style converter where the noise follows the signal). The *Converter model* menu sets the controls to SP-12, SP-1200, MPC60, S950, Mirage or Crushed settings, or back to Clean.

## Presets

21 factory presets in five groups (12-bit, Chops, Lo-Fi, Clean, Utility). User presets are saved in `Documents/Break Sampler/Presets` and hold the sound settings and the pattern. The factory patterns are written for the demo break cut into 16 even slices; with another sample their slice numbers wrap onto the slices that exist.

## Build

```
cmake -S plugins/break-sampler -B build -DCMAKE_BUILD_TYPE=Release -DBSM_BUILD_TESTS=ON
cmake --build build --config Release --target BreakSampler_VST3 bsm_engine_test
```

JUCE 8.0.4 is fetched automatically. The JUCE-free engine tests (`Tests/engine_test.cpp`) cover slicing, transient detection, pattern packing and generators, the slice voice, and the sampler colour stage.

The macOS build is unsigned (ad-hoc signed): on first load macOS may ask you to allow it in System Settings > Privacy & Security.

Windows installer: compile `installer/BreakSampler.iss` with Inno Setup after a Release build (CI does this and uploads the installer).
