# Hum to MIDI

Hum, sing or whistle a melody and get MIDI notes. Beatbox and get drum notes. It covers the voice-to-MIDI plan (Learning tools 15, Dubler 2 parity): real-time pitch tracking with scale lock, pitch bend and level-to-CC, chord mode, and beatbox triggers you can train to your own voice.

It builds as a VST3 for Windows, macOS and Linux, as an Audio Unit on macOS, and as a standalone app on all three. The macOS build is universal (Apple Silicon and Intel) and unsigned.

![Hum to MIDI](docs/screenshot.png)

## Getting the MIDI into Live

There are three ways, from quickest to most flexible:

1. **Drag MIDI.** Press **Record**, sing, press **Stop**, then drag **Drag MIDI** onto a MIDI track or clip slot. If Live was playing while you recorded, the clip starts on the bar where you started, so it lines up with the song.
2. **Live routing (VST3).** Put Hum to MIDI on an audio track with your mic as the input and Monitor set to In. On a MIDI track with an instrument, set **MIDI From** to that audio track, pick **Hum to MIDI** in the chooser below it, set Monitor to In (or arm it to record). Turn **Preview** off once your own instrument is playing. On a Mac use the VST3 version in Live: Audio Units can't send MIDI out to other tracks in Live.
3. **Standalone app.** Run the Hum to MIDI app with your mic selected (Options > Audio/MIDI Settings). On macOS it creates a virtual MIDI port called **Hum to MIDI**: in Live's Settings > Link, Tempo & MIDI, turn on Track for that input, then arm a MIDI track. On Windows pick a loopMIDI port as the app's MIDI output and record that port in Live.

Close-miked, dry singing works best. Use headphones so the speakers don't feed back into the mic.

## Modes

- **Pitch:** monophonic pitch tracking (YIN, about 5 ms between analysis frames). A new note starts once the pitch has held for **Min note** (45 ms by default), so note-on latency is around 40 to 60 ms.
- **Beatbox:** an onset detector captures about 11 ms of each sound, measures its spectrum (six bands, centroid, zero crossings, flatness) and picks the nearest pad. Kick, Snare and Hat have built-in sounds; **Perc** is off until you train it. Trigger latency is around 12 ms.
- **Pitch + Beatbox:** pitched sounds become notes and noisy sounds become drums in one take. A drum hit waits 40 ms to make sure it isn't the start of a sung note, so drums are a little later in this mode.

### Training the pads

Click **Train** on a pad and make that sound 5 to 10 times, then click it again. Each hit is stored (up to 16 per pad), and a trained pad matches against your own examples, so two different kinds of snare work. **Clear** goes back to the built-in sound. Training is saved with your Live set.

## Controls

| Group | Controls |
|---|---|
| Input | Gain, Gate (shown on the meter), Voice range: Low (50 Hz to 1 kHz), Mid (75 Hz to 1.6 kHz), High / whistle (140 Hz to 3 kHz) |
| Pitch | Key and Scale lock (Chromatic, Major, Minor, Dorian, Mixolydian, Harmonic minor, Major and Minor pentatonic, Blues), Octave, Transpose |
| Feel | Stability (hysteresis so vibrato and scoops don't flip notes), Min note, Release, Velocity (fixed or from your level), Syllables (a new "da" on the same pitch restarts the note) |
| Expression | Pitch bend with range, Level to CC (any CC, 11 by default), Chord (octaves, power chord, or a triad or seventh built from the scale), MIDI channel |
| Beatbox | Sensitivity, Drum note length, the note for each pad |
| Monitor | Preview synth (saw, square, triangle, sine with tone and glide) and drum kit, Preview level, Voice (dry mic), MIDI thru |

There are 12 factory presets (melody, scale-locked melody, bassline, whistle lead, expressive lead, chords, safe pentatonic, fast riffs, synth-pop octaves, two beatbox kits and beatbox plus melody). **Save** stores your own presets in Documents/Hum to MIDI/Presets. Switching presets keeps your input gain, gate, channel and monitor levels.

## Install

**Windows:** run `HumToMidi-1.0.0-Setup.exe` from the CI artefact `HumToMidi-Windows-installer`. It installs the VST3 to `C:\Program Files\Common Files\VST3` and the standalone app to the Start menu.

**macOS:** open `HumToMidi-1.0.0-macOS.pkg` from the CI artefact `HumToMidi-macOS-universal`. It installs the VST3 to `/Library/Audio/Plug-Ins/VST3`, the AU to `/Library/Audio/Plug-Ins/Components` and the app to `/Applications`. The build is not signed or notarized, so the first time right-click the package and choose Open. Live and the app will ask for microphone access.

Then rescan plug-ins in Live (Settings > Plug-ins > Rescan).

## Layout

```
CMakeLists.txt
Source/Engine/Common.h          events, scales, quantizing
Source/Engine/PitchTracker.*    decimated YIN pitch tracker with median smoothing
Source/Engine/NoteTracker.*     note segmentation, scale lock, hysteresis, syllables, bend, CC, chords
Source/Engine/Beatbox.*         onset detector, spectral features, trainable nearest-example classifier
Source/Engine/HumEngine.*       the three modes together, plus the take recorder and MIDI file writer
Source/Presets.*                factory presets
Source/PreviewSynth.*           preview lead synth and drum kit
Source/PluginProcessor.*        plug-in, state (including training), take recording, virtual MIDI port
Source/UI/PluginEditor.*        editor: pitch view, beatbox pads, controls, Drag MIDI
Tests/engine_test.cpp           engine tests (no JUCE)
Tests/Screenshot.cpp            renders the editor to PNG
installer/HumToMidi.iss         Windows installer
```

## Build

```
cmake -S plugins/hum-to-midi -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target HumToMidi_VST3 HumToMidi_Standalone htm_engine_test
```

JUCE 8.0.4 is fetched at configure time; pass `-DJUCE_DIR=/path/to/JUCE` to use a local copy. On macOS add `-G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and build `HumToMidi_AU` too. `-DHTM_TESTS_ONLY=ON` builds just the engine tests without JUCE.

CI (`.github/workflows/hum-to-midi.yml`) builds on Windows, Linux and macOS, runs the engine tests, validates the VST3 with pluginval at strictness 8 on all three, validates the AU with auval and pluginval, and produces the Windows installer and the macOS package.

## Limits

- Pitch mode follows one voice at a time; chords come from Chord mode, not from singing two notes.
- Beatbox classification is only as good as the training. The built-in sounds are a starting point.
- In Pitch + Beatbox mode a very tonal kick (a hummed "boom") can be taken as singing. Train the Kick pad or use Beatbox mode for drum takes.
