# Field Recorder

A procedural ambience generator (VST3, AU and Standalone, JUCE 8). It is wave 2 product 38 and gives you location-recording style beds without a sample library: rain, street, room tone and crowd. Every sound is synthesised from noise and simple oscillators, so the beds never loop and the whole plug-in is a few hundred KB.

![Field Recorder](docs/screenshot.png)

## Layers

- **Rain.** A noise bed plus individual raindrops with random pitch, decay and stereo position. Surface (Window, Roof, Leaves, Puddle) changes the colour and the drop character, Intensity runs from a drizzle to a downpour, Distance darkens and pushes it back, and Thunder adds rare low rolling rumbles.
- **Street.** Traffic wash with cars that pass from one side to the other with tyre noise, an engine tone and a doppler drop in pitch. Traffic sets how many cars, Distance moves the street away, Horns adds occasional two-tone horns.
- **Room tone.** Mains hum with harmonics (50 or 60 Hz), breathing air-conditioning, and random creaks and ticks from the building.
- **Crowd.** Up to 24 synthetic voices (formant-filtered, with syllables, vowels, phrases and pauses) forming a babble. Size sets how many people, Voices moves from low to high voices, Distance and Swell shape the distance and the slow rise and fall of a crowd.

## Master section

Movement (slow gusts of overall level), Space (a room around the whole bed), Muffle (hear the outdoor layers through a wall or window while room tone stays inside), Tone tilt, Width, Low Cut, High Cut, Output, and Seed. Each seed is a repeatable take: the same seed always gives the same random events, and **New Take** picks a new one.

## Presets

48 factory presets in Rain, Street, Room, Crowd and Scenes (for example Tin Roof Downpour, Distant Storm, Rush Hour, Fridge Hum 60, Pub Murmur, Stadium Roar, Rainy Window Café). The factory presets are also exposed as host programs. User presets are saved to `Documents/Field Recorder/Presets`.

## Using it in Ableton Live

Put Field Recorder on a MIDI track as an instrument. It plays as soon as the transport runs, and MIDI is ignored. Automate any knob; all 28 parameters are exposed. Use Muffle and a low Distance for a room you are sitting in, and high Distance with Space for background atmosphere. For a bed that is different on every bounce, change the Seed.

## Layout

```
Source/Engine/Params.h        parameter table shared by the engine, host wrapper, presets and tests
Source/Engine/Dsp.h           noise, filters, random generator
Source/Engine/Layers.h        rain, street, room tone and crowd layers
Source/Engine/FieldEngine.*   JUCE-free engine: layer mix, movement, muffle, space, tone, filters, width
Source/Presets.*              factory presets (text specs applied on top of the init patch)
Source/PluginProcessor.*      host wrapper, state, user presets
Source/UI/                    look and feel and editor
Tests/engine_test.cpp         JUCE-free engine tests
installer/FieldRecorder.iss   Inno Setup installer
```

## Build

```
cmake -S plugins/field-recorder -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target FieldRecorder_VST3
```

Engine tests (no JUCE needed): `cmake -S plugins/field-recorder -B build-test -DFIELDREC_BUILD_TESTS=ON -DFIELDREC_TESTS_ONLY=ON && cmake --build build-test && build-test/field_recorder_engine_test`

CI (`.github/workflows/field-recorder.yml`) builds on Windows and Linux, runs the engine tests and pluginval at strictness 8, and builds the Windows installer. The macOS universal VST3 + AU build is handled by the shared macOS workflow (see `docs/macos.md`).
