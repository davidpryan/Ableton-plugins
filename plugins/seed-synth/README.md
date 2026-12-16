# Seed Synth

Seed Synth is an evolutionary synthesizer for Ableton Live (product 32 in the build plan). Instead of turning knobs, you grow sounds: a seed (the parent patch) sprouts 8 branches, each a mutated child. Listen, pick the branch you like, plant it, and the next generation grows from there. It can also listen to a recording you drop on it and grow a patch that sounds like it.

It builds as a VST3 for Windows, macOS and Linux, and as an Audio Unit on macOS. The macOS build is universal (Apple Silicon and Intel). It is an instrument, so put it on a MIDI track.

## The garden

- **Click a pod** to hear it (with Audition on, a short note plays; otherwise play your keyboard). The selected pod is what the synth plays.
- **Drag a pod in or out** to change how far that branch grows from the seed. Close to the seed it sounds almost like the parent; at the outer ring it is the most different. Hold a note while you drag to hear the sound morph.
- **Double-click a pod** (or press **Plant**) to make it the new seed. Eight new branches grow from it and the generation counter goes up.
- **New Branches** keeps the seed and grows 8 different branches. **Mutation** sets how wild new branches are.
- **Crossbreed:** select one pod, shift-click another (or the seed) to mark it as the partner, then press Crossbreed. The child takes whole groups or single genes from each parent.
- **Random Seed** plants a completely new random seed.
- **Undo / Redo** step through generations, so nothing you found is lost.

## DNA

Every sound is 39 genes in six groups, shown as bars on the right: **Tone** (two morphing oscillators sine to triangle to saw to square, FM, sub, coloured noise, wavefolder), **Pitch** (oscillator intervals, detune, pitch envelope, vibrato), **Filter** (low/band/high-pass morphing SVF, cutoff, resonance, drive, key tracking, envelope amount), **Envelope** (amp ADSR, modulation envelope, FM envelope), **Motion** (LFO rate and shape to filter, level and FM, stereo spread) and **Space** (chorus, ping-pong delay, reverb).

- Drag a bar to edit a gene (drag across bars to paint several). Double-click resets it to the seed's value. The white tick on each bar is the seed's value, so you can see how far the current sound has moved.
- **Click a group name to lock it.** Locked groups never change when you mutate, crossbreed, plant a random seed or match a sound. For example, lock Envelope and Space to keep a pluck's shape and reverb while you explore timbres.
- **Tonal** (top bar) snaps oscillator pitches to musical intervals (octaves, fifths, fourths, thirds). Turn it off for free, inharmonic tuning: bells, metal, insects, noise.

All 39 genes plus Volume, Tonal and Velocity are automatable in Live.

## Sound match

Drop a short recording onto the plug-in (a WAV, AIFF, FLAC or OGG file, including straight from Live's browser) or press **Load sound...**, then press **Match**. Seed Synth detects the pitch, then runs an evolutionary search: it renders hundreds of candidate patches, compares each one's spectrogram over time, loudness envelope and average spectrum with the recording, and breeds the closest. It takes a few seconds. The best match becomes the new seed and the next-best different patches become its 8 branches, so you can keep growing from there. Locked groups stay as they are during matching. The score ("88% alike") tells you how close it got.

Matching works best on single notes and hits up to 2 seconds long. It does not copy samples; it finds a synth patch, so very complex sounds (a full chord, a voice) come out as an impression rather than a copy.

## Presets

25 factory seeds in Seeds, Pads, Keys and Bells, Plucks, Bass, Leads, Textures, Percussion and Atonal categories (Moss Pad, Dew Bell, Thorn Pluck, Root Bass, Vine Lead, Wind in Reeds, Seed Kick, Metal Spores and more). Choosing a preset plants it as a new seed, so it is undoable too. Save and load your own with Save and Load; they are stored in your user application data folder under `OlAudio/Seed Synth/Presets`. The whole garden (seed, branches, generation, locks and the match sound) is saved with your Live set.

## Playing

8 voices. Sustain pedal (CC 64), mod wheel (adds vibrato) and pitch bend (±2 semitones). The on-screen keyboard uses Live's note names (C3 = middle C).

## Install

**Windows:** run `SeedSynth-1.0.0-Setup.exe` from the CI artefact `SeedSynth-Windows-installer`. It installs to `C:\Program Files\Common Files\VST3`.

**macOS:** open `SeedSynth-1.0.0-macOS.pkg` from the CI artefact `SeedSynth-macOS-universal`. It installs the VST3 to `/Library/Audio/Plug-Ins/VST3` and the AU to `/Library/Audio/Plug-Ins/Components`. The build is not signed or notarized, so the first time, right-click the package and choose Open.

Then rescan plug-ins in Live (Preferences > Plug-ins) and drop Seed Synth on a MIDI track.

## Build

```
cmake -S plugins/seed-synth -B build -DCMAKE_BUILD_TYPE=Release -DSEEDSYNTH_BUILD_TESTS=ON
cmake --build build --config Release --target SeedSynth_VST3 seedsynth_engine_test
```

Engine tests only, without JUCE: add `-DSEEDSYNTH_TESTS_ONLY=ON`. Editor screenshots: `-DSEEDSYNTH_BUILD_SCREENSHOT=ON`, then `SeedSynthScreenshot <output dir> [sound.wav]` (under `xvfb-run` on Linux).

The engine (`Source/Engine`) is plain C++ with no JUCE dependency: `SynthEngine` (the voice and effects), `Garden` (seed, branches, mutation, crossbreeding, undo) and `Matcher` (log-mel features, YIN pitch detection and the evolutionary search).
