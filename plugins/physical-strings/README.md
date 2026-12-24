# Physical Strings

Physical Strings is a physical-modelling instrument for Ableton Live (product 37 in the build plan): a music box, a kalimba, a harp, a marimba and a tanpura, with a tanpura-style drone player that works on all of them. Nothing is sampled. Every note is a small simulation of the real object, so the instrument is a few megabytes, every note is different from the last, and the controls change the physics rather than an EQ.

It builds as a VST3 for Windows, macOS and Linux, and as an Audio Unit on macOS. The macOS build is universal (Apple Silicon and Intel). It is an instrument, so put it on a MIDI track.

## Instruments

| Instrument | How it's made | Character knob |
|---|---|---|
| Music Box | Steel comb teeth as clamped-free cantilever modes (1 : 6.27 : 17.5 : 34.4 ...), plucked by a pin whose contact time sets the brightness, in a small wooden box | **Shimmer**: a second, slightly detuned tooth per note, so notes beat like a double comb |
| Kalimba | Tine modes with the bright tine overtone near 6x, thumb contact, resonant box with a sound hole | **Buzz**: a loose buzzer touching the tines that rattles in time with the tine on loud notes |
| Harp | A tuned waveguide per string (fractional-delay tuned, frequency-dependent loss), finger or nail pluck with the plucking-point comb, soundboard | **Wire**: gut to stiff wire strings: brighter, longer ringing, partials stretched sharp by string stiffness |
| Marimba | Rosewood bars tuned 1 : 4 : 10 with free-bar mode shapes, yarn or rubber mallets | **Resonator**: tuned tubes under the bars that sustain and fatten the fundamental |
| Tanpura | Long waveguide strings over a jawari bridge: a lossless delay modulated by the string's own motion, so the sound keeps buzzing through the decay | **Jawari**: how much the string buzzes on the curved bridge |

The modal instruments are built on `Source/Engine/ModalBank.h`, a bank of decaying modes in coupled (rotation) form that stays in tune in single precision. It is shared on purpose: Acoustic Body and the Bloom Verb spring mode will reuse it.

## Controls

**Exciter:** Hardness (named Pin, Thumb, Pluck or Mallet for the instrument: soft is a longer contact and a darker sound), Position (where the tooth, tine, bar or string is struck, which changes which overtones speak), Contact noise (pin click, thumb, finger or mallet sound), Velocity (how much playing harder gets louder and brighter), Release and Voices (8 to 48).

Release at its top setting reads **Ring**: key up leaves the note ringing, like the real instruments. Turn it down to damp notes on key up. The sustain pedal (CC 64) holds notes either way.

**Resonator:** Decay, Damping (how fast the upper overtones die away: low is glassy, high is woody), Character (above), Body (the box, frame, gourd or soundboard resonance), Tune and Drift (slow pitch wobble, like an old music-box motor).

**Drone:** switch Drone on and hold a key. Four strings are plucked in a repeating cycle: the first string, Sa, Sa and low Sa, where Sa is the lowest key you hold. Cycle sets the seconds per round. First String picks Pa (the fifth, most ragas), Ma (the fourth, for ragas without Pa), Ni (the seventh) or Sa an octave up. The two middle strings are tuned a few cents apart, as on a real tanpura. Hold the sustain pedal to keep the drone going after you let go of the key. The drone works on every instrument, so a harp or kalimba drone is one click away.

**Space:** Reverb, Room Size, Width, Spread (low notes left, high notes right, like sitting at the instrument), Tone and Level.

**Playing:** pitch bend is +-2 semitones. Re-striking a ringing note excites the same tooth, bar or string again instead of stacking a new voice, so repeated notes behave like the real thing. The instrument view above the controls lights up each tooth, tine, string or bar as it rings.

## Presets

33 factory presets in Music Box, Kalimba, Harp, Marimba, Tanpura and Drones categories, including Lullaby Box, Haunted Box, Kalimba Buzz, Mbira Box, Celtic Wire Harp, Lyre, Soft Yarn Marimba, Balafon, Tanpura Drone Pa, Slow Tanpura Meditation and Harp Drone. Save and load your own presets with the Save and Load buttons; they are stored in your user application data folder under `OlAudio/Physical Strings/Presets` and show up in the preset menu.

## Install

**Windows:** run `PhysicalStrings-1.0.0-Setup.exe` from the CI artefact `PhysicalStrings-Windows-installer`. It installs to `C:\Program Files\Common Files\VST3`.

**macOS:** open `PhysicalStrings-1.0.0-macOS.pkg` from the CI artefact `PhysicalStrings-macOS-universal`. It installs the VST3 to `/Library/Audio/Plug-Ins/VST3` and the AU to `/Library/Audio/Plug-Ins/Components`. The build is not notarized yet, so the first time, right-click the package and choose Open.

Then rescan plug-ins in Live (Preferences > Plug-ins) and drop Physical Strings on a MIDI track.

## Build

```
cmake -S plugins/physical-strings -B build -DCMAKE_BUILD_TYPE=Release -DPHYSICALSTRINGS_BUILD_TESTS=ON
cmake --build build --config Release --target PhysicalStrings_VST3 physicalstrings_engine_test
```

On macOS add `-G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and build `PhysicalStrings_AU` too. Pass `-DJUCE_DIR=/path/to/JUCE` to use a local JUCE checkout instead of fetching JUCE 8.0.4. `-DPHYSICALSTRINGS_BUILD_SCREENSHOT=ON` builds a tool that renders the editor to PNG files.

The engine (`Source/Engine`) is plain C++ with no JUCE dependency. `Tests/engine_test.cpp` checks that every instrument sounds at 44.1, 48 and 96 kHz with balanced levels, pitch on every instrument (including the tanpura with heavy jawari), tuning and pitch bend, velocity and hardness, decay and damping, ring, release and the sustain pedal, each Character control (music-box beating, kalimba buzz, harp string stiffness, marimba resonator, tanpura jawari), strike position, the drone (string order, tunings, root changes, voice reuse, pedal latch, switching off), polyphony and re-striking, random-parameter stability up to 192 kHz, silence and voice cleanup, every factory preset, and CPU use. CI runs it on Windows, Linux and macOS, then runs pluginval at strictness 8 (and auval on macOS).

## Roadmap

- More instruments on the same engines: vibraphone with motor tremolo, steel tongue drum, koto and santoor.
- Sympathetic strings for the harp and a sitar-style drone with taraf strings.
- Scale lock for the kalimba (tines only on the notes of a chosen scale).
