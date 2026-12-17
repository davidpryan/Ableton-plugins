# Vocal Coach

A singing coach that lives on a track in Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE. It is product 76 of wave 2.
Put it on an audio track with a mic input, press **Start**, and sing along with the guide tone. It scores your pitch, finds your range and warns you about mic-technique problems as you sing.

![Vocal Coach](docs/screenshot.png)

## What it does

| Part | What you get |
| --- | --- |
| **Sing-along trainer** | A guide tone plays the target notes after a 4-beat count-in. A scrolling pitch view shows the target as bars and your voice as a line, green when you are within tolerance, amber when close, red when off. A tuner shows your note and cents flat or sharp. You get an accuracy score, 1 to 3 stars, and one line of coaching (flat, sharp, wobbly, or not picked up). |
| **Warm-ups** | Nine voice warm-ups: lip trill, humming scale, siren slide, triad on "ah", octave jumps, fifth leaps, staccato "ha", long tones and a descending sigh. Each carries a short technique tip. |
| **Sing-alongs** | Major and minor scales, Twinkle Twinkle, Ode to Joy, Row Row Row Your Boat and Happy Birthday, all written relative to a Root note so they fit any voice. |
| **Range finder** | Always listening, in every mode. It keeps the notes you hold for about a third of a second or more (glides and squeaks do not count), then shows your range, your comfortable range and the nearest voice type (bass to soprano). **Fit exercise to my range** moves Root so the current exercise sits in your comfortable notes. |
| **Mic-technique alerts** | Six live alerts with advice: **Clipping**, **Too quiet**, **Plosives** (P and B pops), **Harsh S** (sibilance), **Proximity boom** (too close to the mic) and **Noisy room** (high noise floor, or your voice sits close to it). A level meter shows peak and room noise. |

## Modes

- **Exercise**: pick a warm-up or sing-along, press Start (or Space). Set Tempo, Root and Tolerance. **Loop** repeats it.
- **Follow MIDI**: put a melody on a MIDI track routed to Vocal Coach. The note being held becomes the target, so you can sing along with a piano-roll clip. **New attempt** resets the score.
- **Free Sing**: a tuner (nearest note and cents) plus the range finder, with no target.

## Controls

- **Root**: the key's tonic (or the lowest-note reference for warm-ups). **Tempo** 40 to 160 bpm. **Tolerance** 10 to 100 cents.
- **Octave tolerant** (on by default) counts the right note in any octave as correct, so any voice can follow the guide tone.
- **Guide tone** and **Guide vol**. Turn the guide off for a harder pass where you hear only the count-in clicks.
- **Input trim** and **Gate** set the mic level going into the analysis and the level below which nothing is tracked.
- **Voice range** (Low, Mid, High) tunes the pitch tracker for bass voices or for soprano and whistle.
- **Monitor input** lets your own voice through to the output (off by default, to avoid feedback through speakers; use headphones).
- 19 factory presets: warm-ups, technique drills, sing-alongs, a tight no-guide challenge, Follow MIDI and Free tuner.
- Your best accuracy per exercise and your measured range are saved to `Documents/Vocal Coach/progress.txt` and also stored in the Live set.

## Build

```
cmake -S plugins/vocal-coach -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target VocalCoach_VST3
```

The JUCE-free engine tests (pitch tracking, sequencer timing, scoring for on-pitch, flat, sharp, octave-off and silent singing, range finder, and each mic alert):

```
cmake -S plugins/vocal-coach -B build-tests -DVOCALCOACH_TESTS_ONLY=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests && ctest --test-dir build-tests --output-on-failure
```

Add `-DVOCALCOACH_BUILD_SCREENSHOT=ON` to build `VcScreenshot` (run under `xvfb-run` on Linux), which renders the editor to a PNG.

## How it is built

`Source/Engine/PitchTracker` is Hum to MIDI's YIN tracker, copied into this plug-in so each folder builds on its own.
`CoachEngine.h` holds the exercises, sequencer, scorer, range finder, mic-technique monitor and guide synth. `CoachCore.h` wires them together and is the only thing the audio thread touches; the editor reads its atomics.
