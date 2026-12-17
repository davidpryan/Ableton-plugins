# Transcribe Lab

A transcription tool for Ableton Live (VST3 on Windows, VST3 and AU on macOS), built with JUCE 8. It is product 77 of wave 2.
Capture a song from the track (or drop an audio file on it), then slow it down without changing pitch, loop the hard part, and read the key, tempo, tuning and chords as it plays.

It is an audio effect: put it on the track that plays the song. While the player is stopped the track sounds as normal.

## Get audio in

- **Record** captures the track's input. With **Record with Live transport** on (the default), it records while Live plays and stops by itself when Live stops; otherwise it records until you press Stop. Up to 6 minutes; silence at both ends is trimmed.
  Captures are saved to `Documents/Transcribe Lab/Captures/` as 24-bit WAV, so they come back when the Live set is reopened.
- **Open audio...** or drag a file onto the plug-in: WAV, AIFF, FLAC, OGG and MP3 (plus M4A on macOS). Up to 20 minutes. The file path is kept in the Live set.

Either way the clip is analysed in the background (a few seconds for a song).

## What it detects

| Readout | How |
| --- | --- |
| **Tempo and beats** | Spectral-flux onset envelope, autocorrelation with a tempo prior, then dynamic-programming beat tracking (Ellis 2007). Bar lines are placed where chords change and the bass hits. **/2** and **x2** fix a half- or double-time guess. |
| **Tuning** | Weighted circular mean of every spectral peak's offset from equal temperament, shown as A = 4xx Hz. **Match A440** shifts playback by that offset so you can play along in standard tuning. |
| **Key** | Krumhansl-Kessler key profiles on the chroma, combined with how well the detected chords fit each key (tonic and dominant weigh more). The key of the current loop is shown too. |
| **Chords** | Peak-picked, tuning-corrected treble and bass chroma per beat, matched against 11 chord types (major, minor, 7, maj7, m7, sus4, sus2, dim, aug, m7b5, 5) with harmonic-aware templates, smoothed with Viterbi. Inversions show as slash chords. Roman numerals are shown in the detected key. |
| **Note** | YIN pitch of what is playing right now, with a cents meter, for picking out melodies and bass lines note by note. |
| **Piano** | An 88-key strip lights up with the energy at each key of what is playing. |

## Playback

- **Speed** 25% to 150% without changing pitch, and **Pitch** -12 to +12 semitones plus **Fine** cents without changing speed. The player is a phase vocoder with identity phase locking, transient phase reset (drums stay sharp at slow speeds), a shared phase rotation for both channels (the stereo image survives) and random access into the clip (loops and seeks are clean). At 100% and no pitch shift the clip plays directly.
- **A-B loop**: drag on the waveform, use **Set A** / **Set B** at the playhead, **1 / 2 / 4 bars** from the bar under the playhead, **Loop /2** and **Loop x2**, or double-click a chord in the chord lane to loop that chord. **Snap** to beats or bars.
- **Speed trainer**: each pass of the loop speeds up by a step (1 to 10%) until the goal (say 60% up to 100%).
- **Focus**: Bass, Low Mids, Vocal and Mids, Highs, Center Only, Remove Center (karaoke), Left or Right only.
- **Click** on the detected beats (higher on the downbeat).
- **Mute input while playing** (on by default) silences the track's live input while the player plays.

## Views

- **Waveform**: whole-song overview (click to jump, drag to move the zoom window), and a zoomed view with the chord lane, bar numbers and beat grid. Mouse wheel zooms, shift + wheel scrolls.
- **Chord chart**: eight bars to a row with chords and Roman numerals; the current bar is highlighted and the chart follows playback. Click a bar to loop it (shift-click extends the loop), double-click to play from it.

Keys: `Space` play/pause, `Left`/`Right` 2 s (with Shift 10 s), `Home` back to start or A, `Up`/`Down` speed 5%, `A`/`B` set loop points, `L` loop on/off, `[`/`]` halve or double the loop, `C` waveform/chart, `R` record.

27 factory presets: slow-downs, guitar retuning (Eb or D tuning to standard, capo), bass an octave up, vocal center, karaoke, drums with click, speed trainers, A440 matching, chord looping and single-channel listening.

## Build

```
cmake -S plugins/transcribe-lab -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target TranscribeLab_VST3
```

The JUCE-free engine test (FFT, theory, player speed/pitch/loops/rate conversion, YIN and key spectrum, and analysis of synthetic songs for tempo, beats, bar lines, tuning, key and chords):

```
cmake -S plugins/transcribe-lab -B build-tests -DTL_BUILD_TESTS=ON -DTL_TESTS_ONLY=ON
cmake --build build-tests && ctest --test-dir build-tests
```

`-DTL_BUILD_SCREENSHOT=ON` builds `TranscribeLabScreenshot`, which loads a synthetic song and renders the editor to PNG.

macOS builds (universal VST3 and AU, auval and pluginval, .pkg and .zip) come from the shared `macos.yml` workflow, which picks this folder up automatically.
