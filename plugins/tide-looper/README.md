# Tide Looper

A five-track, tempo-synced looper (JUCE 8 VST3 + Standalone) for Ableton Live on Windows. Inspired by the BOSS RC-505 and
Live's own Looper, with an input FX bank, per-track FX, a rhythm guide, undo/redo and 21 factory presets.

## Install
1. Run `TideLooper-1.0.0-Setup.exe` (installs `Tide Looper.vst3` to `C:\Program Files\Common Files\VST3`), or copy the folder there by hand.
2. In Live: Preferences > Plug-ins > enable VST3 system folders, then Rescan. It appears under Plug-ins > Audio Effects.

## Using it
Put Tide Looper on an audio track that carries your instrument or microphone. Everything is locked to Live's tempo and transport
(when the transport is stopped it runs on an internal clock so you can sketch loops before pressing play).

* **REC** on an empty track arms a recording. It starts at the next quantize point (Off / Beat / Bar / Loop) and runs for exactly the
  chosen **Loop Length** (1, 2, 4 or 8 bars). Press the button again to end early (the rest stays silent). **Count-In** adds one bar of
  click before the very first recording.
* After recording the track goes to **Overdub** or **Play** (After Rec). The big button cycles Overdub ↔ Play. **Overdub Keep** sets how
  much of the old material survives each overdub pass (100 % stacks forever, lower values fade older layers like tape).
* **STOP** stops a track (a second tap on a pending action cancels it); **CLEAR** empties it. **Undo / Redo** work on the last track you
  recorded or overdubbed. **Stop All / Play All / Clear All** act on every track.
* **REV** plays a track backwards; **Speed** plays it at half or double speed (pitch follows, like a tape machine).
* **Play Mode: Single** lets only one track play at a time (starting one stops the others), **Multi** lets all five play.
* **Input FX** (one slot) colours what you play and what is recorded; each track's **IN FX** button decides whether that track records
  through it. **Track FX** (one slot per track) shapes the playback. Both have *Amount* and *Rate*. FX: Low-pass, High-pass, Band-pass, Lo-Fi, tempo-synced
  ping-pong Delay, Phaser, Flanger, Chorus, Distortion, Ring Mod, beat-synced Tremolo and Auto-Pan, Vowel (formant filter), Pitch (-12..+12 semitones), Reverb and Roll (beat repeat).
* **Input Source** per track: Stereo, Left, Right, Mono, or Resample (records the playback of the other tracks, so you can bounce layers into one track).
* **Rhythm Guide**: 8 built-in patterns (Click, Hats, Four on the floor, Boom bap, Trap, Breakbeat, Dub, Shuffle), off / count-in only / always.
* **Input Monitor** turns the live (FX-processed) input on or off at the output - turn it off if you monitor through the track itself.

Every button and knob is an automatable parameter, so you can map them to a MIDI controller with Live's MIDI map (the 5 Rec/Dub buttons, Undo
and Stop All come first in Configure mode and on Push). The Standalone build also accepts MIDI notes:
C1-E1 (36-40) Rec/Dub tracks 1-5, C2-E2 (48-52) Stop, C3-E3 (60-64) Clear, F1 Undo, F#1 Redo, G1 Stop All, G#1 Play All.

Notes: loops are stored per track at the tempo they were recorded; if you change Live's tempo afterwards the loops stay in time and
change pitch like varispeed. Maximum loop length is 20 seconds, so 8 bars needs a tempo of 96 BPM or faster (slower tempos
automatically use half the length). Recorded loops are saved with the Live set (as 16-bit audio, up to 24 MB in total;
the UI says if one had to be left out) and come back stopped - tracks that were playing start again when Live's transport starts. Presets: 21 factory presets plus user presets saved to `Documents\Tide Looper\Presets`.

## Build
```
cmake -S plugins/tide-looper -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target TideLooper_VST3
```
JUCE 8.0.4 is fetched automatically. Engine unit test without JUCE:
`cmake -S plugins/tide-looper -B build-tests -DTIDE_BUILD_TESTS=ON -DTIDE_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`.
CI (`.github/workflows/tide-looper.yml`) runs the engine tests, builds on Windows and Linux, runs pluginval at strictness 5 and builds the Inno Setup installer.
