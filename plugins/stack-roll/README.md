# Stack Roll

A multi-track piano roll sequencer (VST3 + Standalone, JUCE 8). Three or four lanes are stacked on **one shared time axis**, so every bar, beat and grid line runs straight down through all of them and you can check that a bass note, a chord and a melody note line up the way you intend.

| Lane | MIDI channel | Default range | Preview sound |
|---|---|---|---|
| Lead | 1 | C4–C5 | saw |
| Chords | 2 | C3–C4 | square |
| Bass | 3 | C2–C3 | sine |
| Drums | 4 | C2–C3 (36 = kick, 38 = snare, 42 = hat) | kick / noise |

## Editing
- **Click** an empty cell to add a note (length = last note length, at least one grid step). Drag right while holding to set its length.
- **Drag** a note to move it in time and pitch; drag its **right edge** to resize.
- **Right-click** (or Alt-click) deletes a note.
- **Mouse wheel** over a lane scrolls its pitch window (Shift = octave); ▲ ▼ jump an octave.
- Hovering shows a column through every lane; touching a note draws guides at its start and end through all lanes and outlines notes in other lanes that sound at the same time.
- Bars: 1, 2, 4 or 8 (4/4). Grid: 1/4, 1/8, 1/16, 1/32. Tracks: 3 or 4. Per-lane Mute/Solo.
- Shrinking the Bars setting drops notes beyond the new end.

## Playback
Follows the host transport and loops the pattern. Notes are sent as MIDI on channels 1–4 (one per lane); the built-in preview sound can be switched off. In Ableton Live, put Stack Roll on an instrument track and route its MIDI output to other tracks (MIDI To: *Stack Roll* on the destination track, one channel per lane). In the Standalone build, **Play** and **BPM** drive an internal clock.

The pattern, lane pitch windows and settings are saved with the project.

## Build
```
cmake -S plugins/stack-roll -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target StackRoll_VST3
```
JUCE-free engine tests: `cmake -S plugins/stack-roll -B build-tests -DSR_BUILD_TESTS=ON -DSR_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`.
