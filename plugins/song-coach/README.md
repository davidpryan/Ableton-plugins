# Song Coach

A songwriting coach and song sketcher for Ableton Live (VST3, Windows; Linux builds are used for CI and testing).
It listens to what you play, tells you the key, shows the chords that belong in it, explains *why* they work,
suggests what to play next, and writes a full four-part song (chords, melody, bass, drums) you can hear
immediately and drag into Live as MIDI.

Product 17 of the plug-in library (plans: Learning 1, 2, 5, 6 and Style 21 "Song Sketch").

## What it does

**Coach page**
- **Key detection** from the notes you play, from **audio** sent to its input (spectral peaks folded into pitch classes), or from a MIDI file
  (decaying pitch-class histogram + Krumhansl-Schmuckler key profiles) (button, or drop a `.mid` on the plug-in). *Use this key* applies it; *Follow key* does so automatically when the key is clear and stable.
- **Chords of the key** as cards (triads, 7ths, 9ths, 11ths, 13ths, sus, add9, 6ths, power chords) with roman numerals and
  Tonic / Subdominant / Dominant tags. Click to hear one, double-click to add it to the progression.
- **What next?** ranks the most natural next chords with the reason for each (authentic, plagal, half and deceptive
  cadences, root motion).
- **Plain-English explanations** of the selected chord and a report on your progression (borrowed chords, opening, ending,
  loop point, variety, missing dominant).
- **Circle of fifths** showing your key and the path of the progression.
- **Perform mode**: white keys play the chords of your key, black keys play borrowed chords.
- The chord you play is named live (3 or more notes).

**Song page**
- Eight-slot **arrangement** (Intro, Verse, Chorus, Bridge, Outro; 1 to 16 bars each).
- Three **progressions** (verse, chorus, bridge) of up to 8 chords. Edit any chord (in-key, borrowed, secondary dominants,
  any of 32 qualities, length, lock). **Generate** writes a new progression in a genre (Pop, Rock, Jazz, EDM, Lo-Fi, R&B,
  Cinematic, Dark/Trap, Gospel) and keeps locked chords.
- **Piano roll preview** of any section (melody, chords, bass, drums) with a play head.
- **Drag MIDI** for the whole song or for one part (chords, melody, bass, drums).

**Parts page** - four generators, each with a style list, density, variation, octave, velocity, preview level and a re-roll button:
- Chords: Sustain, Pop stabs, Arp up, Offbeat, 8th pulse, Strum, Ballad arp, Piano comp (voice-led).
- Melody: Hook, Flowing 8ths, Sparse, Driving 16ths, Arp-like, Call and response; arch/rise/fall/wave/flat contours,
  chord tones on strong beats, motif repeats in bar 3 of each phrase, resolves on a chord tone.
- Bass: Root sustain, Root 8ths, Root and fifth, Octave pump, Walking (with approach notes), Syncopated, 808 sub.
- Drums: Pop rock, Four on floor, Trap, Boom bap, Lo-fi, Half-time, Breakbeat, Ballad. Fills, crash on choruses, bridges drop to half-time.
- Swing, humanize, voice leading, chord voicing, melody range.

**Learn page** - 14 short lessons (intervals, scales, chords, function, cadences, voice leading, borrowed chords, melody, bass, rhythm, form, tension).

15 factory presets (Indie Heartbreak, Bedroom Folk, Neon Pop, Dream Hop, Late Night Garage, Four on the Floor, Lo-Fi Rain,
Neo-Soul Sunday, Dark Trap Minor, Boom Bap Dusk, Cinematic Rise, Gospel Sunrise, Rock Anthem, Jazz Standard, Ambient Drift),
user presets in `Documents/SongCoach/Presets`, undo/redo.

## Using it in Ableton Live

Live Standard cannot host third-party MIDI effects, so Song Coach is an **instrument with MIDI output**.

1. Put Song Coach on a MIDI track. It makes sound by itself (built-in preview sound) and follows Live's transport (Sync = Host).
2. To play the parts with your own instruments: add a MIDI track with an instrument, set **MIDI From** to *Song Coach*, Monitor **In**.
   The channels are chords 1, melody 2, bass 3, drums 10.
3. Or use **Drag MIDI** on the Song page and drop the MIDI onto any MIDI track (one clip per part).
4. For key detection of what you play, route your keyboard track's MIDI to Song Coach in the same way. To detect the key of audio (a sample, a vocal, a bass), set Song Coach's **Audio From** (its sidechain input) to that track; the audio is only analysed and never passed through.

Sync = Internal runs the song from the PLAY button and the tempo box, which is handy in the standalone app.

## Build

```
cmake -S plugins/song-coach -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target SongCoach_VST3
```
JUCE 8.0.12 is fetched automatically (or set `SONG_JUCE_DIR` to a local checkout).

Tests:
- `-DSONG_BUILD_TESTS=ON -DSONG_TESTS_ONLY=ON` builds `song_engine_test` (no JUCE): key detection, theory, generators, MIDI export.
- `-DSONG_BUILD_PROC_TEST=ON` builds `SongProcTest`, which runs the real processor offline: sample-accurate MIDI output against the
  rendered song, transport wrap/jump/stop with no hanging notes, perform mode, key detection, state round trip, every factory preset.
- CI also runs pluginval at strictness 5 and builds the Windows installer (`installer/SongCoach.iss`).

## Layout

```
Source/Engine/Theory.*   scales, chords, voicing, key detection, genre progressions (shared design with Chord Engine)
Source/Engine/Coach.*    key tracker, harmonic function, explanations, suggestions, progression report, lessons
Source/Engine/Song.*     the four generators, arrangement, MIDI file export
Source/PluginProcessor.* parameters, transport, MIDI/audio output, key tracking
Source/Presets.*         factory and user presets
Source/UI/*              editor pages and widgets (all drawn in code)
```

## Notes

- Audio key detection is tonal-only: it works best on chords, bass lines and melodies, and is less reliable on drums or dense full mixes.
- Part generators are rule-based (no trained models, so there is no training-data licensing question).
- In a minor key, plain upper-case `III`, `VI`, `VII` in the genre tables mean the flattened degrees (b3, b6, b7).
