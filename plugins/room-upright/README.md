# Room Upright

Room Upright is a keys instrument for Ableton Live (product 26 in the build plan): an intimate upright and felt piano, plus tine and reed electric pianos and a clavi. Every instrument is modelled, so it installs in a few megabytes and needs no sample library. When you record your own piano, load the samples into the User Samples slot and play them through the same pedals, mechanics, mics and room.

It builds as a VST3 for Windows, macOS and Linux, and as an Audio Unit on macOS. The macOS build is universal (Apple Silicon and Intel). It is an instrument, so put it on a MIDI track.

## Instruments

| Instrument | How it's made | What the Hammer knob does |
|---|---|---|
| Upright | Up to 64 inharmonic partials per note (stiff, wound bass strings), two detuned strings per partial for the two-stage piano decay and beating, strike-point comb, velocity-dependent hammer spectrum, boxy upright body EQ | Hammer hardness: brighter, harder attack |
| Felt Upright | The upright with a felt strip between hammers and strings: darker hammer spectrum, faster treble decay, more mechanical noise | Hammer hardness under the felt |
| Tine Electric | Tine vibration through a modelled electromagnetic pickup, plus the tine's bending modes for the bell attack | Bark: pickup offset, more growl when you dig in |
| Reed Electric | Reed harmonics through an asymmetric electrostatic pickup, plus the reed clang | Bite: how hard the reed breaks up |
| Clavi | Plucked-string waveguide (fractional-delay tuned), tangent excitation, pickup comb, yarn damper on key up | Pickup position: thin and bright to round |
| User Samples | Plays your multisamples with velocity layers, release samples and the same pedal and mechanics handling | - |

## Controls

**Hammer and strings:** Hammer, Felt (piano models), Dynamics (loudness range between soft and hard playing), Velocity Curve, Sustain length, Release (damper speed).

**Mechanics and tuning:** Mechanics (hammer thumps, key clicks, damper thuds, the clavi key-off thwack), Pedal Noise (damper swoosh and pedal thump when the sustain pedal goes down and up), Resonance (open strings ringing in sympathy while the sustain pedal is down), Unison detune (from a freshly tuned piano to an old honky one), Stretch tuning (bass slightly flat, treble slightly sharp, like a real tuning) and Tune.

**Mics and room:** Mic Blend from close mics to room mics, Room Size (a small wooden room up to a hall), Width, Tone (darker to brighter), Level and Voices (16 to 64).

**Amp and effects:** Drive (anti-aliased amp break-up), Tremolo or Autopan with rate and depth, and a slow four-stage phaser.

## Playing

- **Pedals:** sustain (CC 64), sostenuto (CC 66: holds only the notes down when you press it) and soft pedal (CC 67: una corda, quieter and darker).
- Re-striking a ringing key stops the old vibration, like a real hammer. The top two octaves of the piano have no dampers, so they ring on after key up.
- The on-screen keyboard plays the instrument too (it uses Live's note names, C3 = middle C).

## User samples

Choose **SAMPLES**, click **Load sample folder...** and pick a folder of WAV, AIFF, FLAC or OGG files. Subfolders are included. Files are mapped by name:

- **Note:** a note name such as `C4`, `F#2`, `Db5` or `Cs3` (C4 = MIDI note 60), or a MIDI note number such as `60`.
- **Velocity layer (optional):** `v1`, `v2` ... or `vel1` ..., or dynamics `ppp pp p mp mf f ff fff`. Layers are sorted softest to loudest and split the velocity range evenly.
- **Release samples (optional):** add `rel` to the name, for example `rel_A3.wav`. They play on key up and follow the Mechanics knob.

Examples: `Upright_C4_v3.wav`, `piano-F#2-mf.aif`, `60_pp.wav`, `rel_A3.wav`. Notes between samples are pitched from the nearest sample. The folder is saved with your Live set and with user presets.

## Presets

29 factory presets in Upright, Felt, Electric, Clavi and Samples categories, including Samia Ballad Upright, Felt Intimate, Felt Ambient Wash, Tine Classic, Reed Tremolo and Clavi Funk. Save and load your own presets with the Save and Load buttons; they are stored in your user application data folder under `OlAudio/Room Upright/Presets` and show up in the preset menu.

## Install

**Windows:** run `RoomUpright-1.0.0-Setup.exe` from the CI artefact `RoomUpright-Windows-installer`. It installs to `C:\Program Files\Common Files\VST3`.

**macOS:** open `RoomUpright-1.0.0-macOS.pkg` from the CI artefact `RoomUpright-macOS-universal`. It installs the VST3 to `/Library/Audio/Plug-Ins/VST3` and the AU to `/Library/Audio/Plug-Ins/Components`. The build is not notarized yet, so the first time, right-click the package and choose Open.

Then rescan plug-ins in Live (Preferences > Plug-ins) and drop Room Upright on a MIDI track.

## Build

```
cmake -S plugins/room-upright -B build -DCMAKE_BUILD_TYPE=Release -DROOMUPRIGHT_BUILD_TESTS=ON
cmake --build build --config Release --target RoomUpright_VST3 roomupright_engine_test
```

On macOS add `-G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and build `RoomUpright_AU` too. Pass `-DJUCE_DIR=/path/to/JUCE` to use a local JUCE checkout instead of fetching JUCE 8.0.4.

The engine (`Source/Engine`) is plain C++ with no JUCE dependency; `Tests/engine_test.cpp` checks pitch on every model, velocity response, felt, release, sustain and sostenuto, undamped top notes, polyphony and voice stealing, re-striking, pedal noise and resonance, random-parameter stability at several sample rates, sample-name parsing, key and velocity mapping, sample playback and set swapping, every factory preset, and CPU use. CI runs it on Windows, Linux and macOS, then runs pluginval at strictness 8 (and auval on macOS).

## Roadmap

- Record a real upright (the plan's day with two mic pairs) and ship it as a sample set for the User Samples slot.
- Deeper Keyscape-style per-instrument controls: tine/tone-bar tuning, Wurlitzer and suitcase amp models, clavi pickup switches.
- Half-pedalling.
