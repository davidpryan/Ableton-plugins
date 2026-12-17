# Acoustic Body

Turns a DI or under-saddle piezo acoustic guitar into a mic'd acoustic, with virtual mic placement.
Wave 2, product 50. VST3 (Windows, macOS, Linux) and AU (macOS).

![Acoustic Body editor](https://raw.githubusercontent.com/davidpryan/ableton-plugins/main/plugins/acoustic-body/docs/editor.png)

## What it does

1. **Pickup**: a low cut, then the **Piezo Tamer** cuts the nasal 1.6 kHz "quack" and the brittle top end of a piezo.
2. **Body**: a modal resonator bank (the same building block as Physical Strings) adds the body a pickup never hears:
   the air (Helmholtz) mode, the main top-plate mode and 20 upper plate modes, plus a short allpass diffusion for the
   dense wood modes above 1 kHz. Seven bodies: Dreadnought, Jumbo, Orchestra (OM), Parlor, Classical (nylon),
   Archtop and Resonator. **Size** moves every mode, **Ring** changes how long they sing.
3. **Mics**: up to two virtual mics, dragged around a drawing of the guitar.
   - *Position* along the guitar (12th fret, neck joint, sound hole, bridge, lower bout) sets how strongly each body
     mode is heard (each mode has its own spatial shape; the air mode is strongest at the sound hole) and the
     string brightness (bright at the neck, warm at the bridge).
   - *Distance* (5 to 100 cm) brings in proximity bass for directional mics, blends the whole body together as you
     back off, and sends more signal to the room.
   - *Type*: small condenser, large condenser, ribbon (figure-8 proximity), dynamic, omni.
   - Every placement is **level-matched** (the plug-in estimates each mic's loudness from its response), so you
     can compare positions by ear without being fooled by volume.
4. **Setup**: single mic, two mics blended to mono (time-aligned), or a stereo pair (mic 1 left, mic 2 right, with
   the real arrival-time difference of the further mic) with a width control.
5. **Room and output**: a small room (early reflections plus a short FDN tail), Air shelf, DI blend (classic mic plus
   DI), dry/wet mix and output.

The display on the right shows the tone at each mic, computed from the same design the audio uses (the engine test
checks the two agree within 0.75 dB). 29 factory presets in five groups (Utility, Mic Positions, Stereo, Bodies,
Spaces); user presets are saved as `.abpreset` files in `Documents/Acoustic Body/Presets`.

## Parameters (first eight are what Push and Live's Configure show first)

Body, Mic 1 Position, Mic 1 Distance, Body Amount, Piezo Tamer, Room, DI Blend, Mix, then Mic 1 Type, Mic 2
Position/Distance/Type, Mic Setup, Mic Blend, Stereo Width, Body Size, Body Ring, Room Size, Low Cut, Air, Output.

## Building

```sh
cmake -S plugins/acoustic-body -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target AcousticBody_VST3
```

Engine tests without JUCE:

```sh
cmake -S plugins/acoustic-body -B build-tests -DAB_BUILD_TESTS=ON -DAB_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
```

Editor screenshots (Linux, under `xvfb-run`): configure with `-DAB_BUILD_SCREENSHOT=ON`, build
`AcousticBodyScreenshot` and run it with an output folder.

Windows installer: `installer/AcousticBody.iss` (Inno Setup), built in CI.

## Real-time notes

`prepare()` allocates every buffer; `process()` never allocates or locks. Parameters are smoothed at a 32-sample
sub-block rate and mode and mic weights are ramped per sample. Retuning the modes keeps their state, so body, size
and mic moves don't click (the automation test sweeps everything while checking for jumps). Non-finite output
resets the DSP and outputs silence for that block.

## Files

- `Source/BodyEngine.h`: the whole DSP (pure C++17, header only)
- `Source/ModalBank.h`: modal resonator bank, shared with Physical Strings
- `Source/FactoryPresets.h`: factory presets
- `Source/PluginProcessor.*`, `Source/PluginEditor.*`: JUCE wrapper and UI
- `Tests/engine_test.cpp`: engine tests (finite output at every rate and body, dry at mix 0, display matches audio,
  placement behaviour, level match, stereo/mono, tail decay, click-free automation)
