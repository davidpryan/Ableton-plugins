# Key Keeper

Scale lock and in-key chord builder by OlAudio. VST3 (Windows), with MIDI output and a small preview synth. It is our answer to Reason's Scales & Chords player, with original code, design and presets.

## Using it in Live

1. Put Key Keeper on a MIDI track and play: the preview synth sounds the result.
2. To drive another instrument, add a second MIDI track, set **MIDI From** to the Key Keeper track and pick **Key Keeper** in the box below, set **Monitor** to In, and turn **Preview Synth** off.
3. To record the generated notes, arm that second track.

## What it does

- **Key and scale:** 12 keys, 20 scales and your own custom scale. Click notes on the dial to build one, or hold notes and press **Learn**. Right-click a note on the dial to make it the key. The custom scale is saved with the Live set and follows the key.
- **Wrong notes:** move to the nearest scale note (a tie goes down), move up, move down, or block.
- **Chords:** one key plays 1 to 6 notes stacked from the scale (every other scale note; very sparse or dense scales use the next scale note at least a minor third up).
- **Inversion** picks the lowest note. It does nothing if the chord has fewer notes than that.
- **Voicing:** Close, Open, Drop 2, Wide.
- **Add:** an octave up, an octave down, and a colour note two chord steps above the top (the ninth on a triad).
- **Hold buttons:** *Alter* moves the third a semitone out of the scale, *Sus* moves it up to the next scale note, *More* adds one note. They change chords you are already holding, and can be automated or mapped. With **Key Switches** on, hold C0, D0 or E0 instead (Live's note names).
- **Added note level** sets how loud the extra notes are against the key you played.

Changes to key, scale or chord shape apply from the next note. Held notes are always released as they were sent, so nothing hangs.

## Build

```
cmake -S plugins/key-keeper -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target KeyKeeper_VST3
```

Engine tests without JUCE: add `-DKK_BUILD_TESTS=ON -DKK_TESTS_ONLY=ON`, then run `ctest`.
