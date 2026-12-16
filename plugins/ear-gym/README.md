# Ear Gym

An ear-training gym that lives on a track in Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It is product 45 of wave 2.
It drills five skills, keeps score, and raises or lowers the difficulty for you.

## Exercises

| Exercise | What you do |
| --- | --- |
| **Intervals** | Hear two notes (up, down or together) and name the interval. Level 1 starts with m3, M3, P5 and P8; level 5 uses all twelve. |
| **Chords** | Hear a chord, then its arpeggio, and name the quality: Major, Minor, Dim, Aug, Dom 7, Maj 7, Min 7, Sus4, Sus2. Levels 4 and 5 add inversions. |
| **EQ Frequency** | A loop plays (pink noise, or your own track). **A** is flat, **B** has a hidden peaking boost or cut. Pick the octave band, 63 Hz to 16 kHz. Higher levels use smaller moves (12 dB down to 4 dB), and cuts from level 3. |
| **Compression** | Compare the untouched loop (**A**) with a level-matched compressed version (**B**) and name the amount: None, Light, Medium, Heavy or Squash. Make-up gain keeps both at the same loudness, so you judge dynamics, not volume. |
| **Timing** | A two-bar groove plays with the bar-2 backbeat snare nudged early, late or left on the grid. Offsets shrink from 60 ms (level 1) to 7 ms (level 5). |

## Progress

- Every answer is scored per exercise: accuracy, attempts, streak, best streak and level.
- **Auto level** moves you up after 7 of your last 8 are right and down after 3 or fewer of 8. Turn it off to set the level by hand.
- **Weak spots** lists the answers you miss most, for the current exercise.
- Progress is saved to `Documents/Ear Gym/progress.txt` after each answer, so it follows you between sessions and projects. It is also kept in the Live set.
- **Reset progress** (click twice) clears it.

## Controls

- **Play / B: Question**, **Reference / A: Reference**, **Next**, **Stop**. For intervals, chords and timing, Reference plays the root note or the perfect-timing groove.
- Keys: `Space` play, `R` reference, `Enter` next, `1`-`9` pick an answer.
- **Source** (EQ and Compression): Built-in noise or drum loop, or **Input Audio**, which trains on your own track. Any exercise lets the input through untouched while idle.
- **Direction** (Intervals): ascending, descending, harmonic or random.
- **Autoplay** plays each new question straight away. **Volume** sets the training-sound level.
- 24 factory presets, grouped by exercise, plus one daily-workout preset per exercise.

## Build

```
cmake -S plugins/ear-gym -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target EarGym_VST3
```

The JUCE-free engine test (question logic, scheduling, EQ boost, compression level-matching, timing offsets):

```
cmake -S plugins/ear-gym -B build-tests -DEARGYM_BUILD_TESTS=ON -DEARGYM_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
```

CI (`.github/workflows/ear-gym.yml`) runs the engine test, builds, runs pluginval at strictness 5, and builds the Windows installer (`installer/EarGym.iss`) and an unsigned macOS universal VST3 + AU with `auval`.
