# Keys and Frets Tutor

A music-theory tutor that lives on a MIDI track in Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE 8. It is product 73 of wave 2.
It teaches scales, modes, the circle of fifths, sight-reading and the guitar, bass and ukulele fretboard, and it is driven by MIDI: play the answers on your keyboard, or let a clip play and watch the plug-in read it.

It is an instrument-type device (it receives MIDI and makes a soft piano-like tone so you can hear what you play and the demos). No audio input is used.

## Two modes

- **Explore** (Quiz mode off): pick a key and scale and see it everywhere at once: the notes, the interval pattern, the chords in the key, every position on the fretboard and the piano. Notes you play (or a clip plays) light up on the piano, on every place they live on the neck, on a live grand staff, and are named as a chord with its Roman numeral in the chosen key.
- **Quiz** (Quiz mode on): the plug-in asks, you answer by playing a MIDI note or by clicking the piano, the fretboard or the circle. Answers are scored, the level moves up and down for you, and weak notes are listed.

## Exercises

| Exercise | What you do |
| --- | --- |
| **Circle of Fifths** | Relative minors and majors, dominants (V) and subdominants (IV), and "play the key with 3 flats". Level 1 stays near C; level 5 uses all twelve keys and adds the dominant of a minor key. Explore shows the circle, the key signature and the seven chords of the key. Click a wedge to hear and select it. |
| **Scales and Modes** | Play a named scale, note by note, ascending, descending or up and back down. Fifteen scales: the seven modes of the major scale, harmonic and melodic minor, Phrygian dominant, major and minor pentatonic, blues, whole tone and diminished. Three wrong notes end the question. Explore shows the spelled notes, the whole/half-step formula, what the scale sounds like and which major key a mode shares its notes with. With **Exact octave** on, the notes must keep going up (or down). |
| **Sight-Reading** | A note appears on a treble or bass staff (or both clefs, chosen at random). Play it. Level 1: notes on the staff in C. Level 2 adds ledger lines. Levels 3 to 5 add key signatures (up to 2, 4 and 6 accidentals) and, at level 5, notes that need accidentals. By default any octave counts; **Exact octave** demands the written one. |
| **Fretboard** | "Find F# on string 3" (click the fret or play the note), then "Name the note at string 4, fret 5" (play it). Levels 1 and 2 use natural notes, level 3 all twelve notes, levels 4 and 5 identify a marked position. Tunings: guitar standard, drop D, DADGAD, open G, bass, ukulele. **Left-handed** flips the neck. |

## Progress

- Every answer is scored per exercise: accuracy, attempts, streak, best streak and level.
- **Auto level** moves you up after 7 of your last 8 are right and down after 3 or fewer of 8. Turn it off to set the level by hand.
- **Weak spots** lists the notes you miss most, for the current exercise.
- Progress is saved to `Documents/Keys and Frets Tutor/progress.txt` after each answer, so it follows you between sessions and projects. It is also kept in the Live set.
- **Reset progress** (click twice) clears it.

## Controls

- **Hear it** (or `Space`): plays the question's reference (the key's tonic chord, the tonic of the scale, the staff note, the open string) while you are being asked, and the full answer (the scale, the note) once it is solved or in Explore. **Next question** (or `Enter`) skips. **Next after correct** moves on by itself.
- **Key detected from your playing** works out the likely key from the last notes you played (or that a clip played). In Explore, **Use detected key** copies it into the key and scale.
- **Sound** switches the built-in tone off if you only want to read MIDI. **Demo tempo** sets the speed of the demos.
- 33 factory presets: circle, scales, modes to explore, sight-reading, fretboard and a daily workout per exercise.

## Using it in Live

Put it on a MIDI track and play, or drop a clip on the track to have it read and analyse the clip. Everything is a parameter (exercise, quiz mode, key, scale, level, clef, tuning, direction and more), so it can be automated or mapped in Configure mode.

## Build

```
cmake -S plugins/keys-frets-tutor -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target KeysFretsTutor_VST3
```

The JUCE-free engine test (spelling of every scale, circle of fifths, chord naming and Roman numerals, key finding, question generation, answer judging, progress, tone generator):

```
cmake -S plugins/keys-frets-tutor -B build-tests -DKFT_BUILD_TESTS=ON -DKFT_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests
```

macOS builds (universal VST3 and AU, auval and pluginval, .pkg and .zip) come from the shared `macos.yml` workflow, which picks this folder up automatically.
