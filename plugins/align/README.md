# Align

Phase and timing alignment for Ableton Live (VST3 and AU, built with JUCE). It is product 81 in the wave 2 build order (Popular-list needs 142 and 143):

- **Phase (multi-mic).** Line up a second mic on the same source (room mic, overheads, bottom snare, a bass DI against its amp mic) with the reference mic: sub-sample delay, polarity and an optional allpass for the frequency-dependent phase that a delay alone cannot fix.
- **Timing (doubles).** Pull a double-tracked vocal (or any doubled part) into time with the lead in real time, with a strength control so it keeps some natural looseness.

## Routing in Live

Put Align on the track you want to move. In the device title bar, open the **Sidechain** section (or *Audio From* in Live 12) and choose the reference track: the close mic in Phase mode, the lead vocal in Timing mode. Align never changes the reference; it only moves the track it is on.

## Phase mode

1. Play a loud passage where both mics hear the source and press **Analyze**. Align records 1.5 s of both signals.
2. A GCC-PHAT cross-correlation finds the delay between them to a fraction of a sample, and the sign of its peak gives the polarity. A grid search then tries a second-order allpass (30 Hz to 3 kHz, three widths) on the aligned track and keeps it if it raises the correlation noticeably.
3. Align sets **Shift**, **Polarity invert** and **Allpass** for you. Tweak them by ear if you like, with *Listen: Sum with ref* to hear the two mics together.

| Panel | What it shows |
| --- | --- |
| Cross-correlation | The correlation across -25 to +25 ms, the peak Align found (amber) and where the Shift control is now (dashed). |
| Waveforms | The reference, this track as recorded and this track aligned, around the loudest hit of the capture. |
| Live correlation | The running correlation with the reference, as recorded and with Align, and what that means for the level when the two are summed. |
| Analysis | Delay in ms and samples, the mic-distance equivalent (34.3 cm per ms), polarity, allpass, correlation before and after, and a confidence figure. |

Shifts reach +/-25 ms (about 8.5 m of mic distance) in either direction. To move a track earlier, Align runs with 25 ms of latency, which Live compensates.

## Timing mode

Align compares six-band energy envelopes of the double and the lead every 5 ms, over a 100 ms window, and picks the offset that matches best (with a penalty for jumping around). The double is then read through a variable delay that glides towards that offset. Where the double is silent the delay can jump straight there; elsewhere it moves at most 3% faster or slower than real time, which keeps the momentary pitch change under half a semitone. Timing mode adds 200 ms of latency (Live compensates).

| Control | What it does |
| --- | --- |
| Strength | How much of the detected offset to correct (100% = fully tight). |
| Max shift | The largest offset Align looks for, 10 to 100 ms. |
| Response | How quickly the correction follows a change in offset. |
| Tail Trim | Ducks the double wherever the lead is silent (opening 5 ms ahead of the lead), so breaths and late word endings stop poking out. 0 dB = off. |

The Timing page shows the detected and applied offset over the last 6 s, the lead, the double as sung and the double aligned as envelopes, and the average timing error before and after.

## Common controls

| Control | What it does |
| --- | --- |
| Mode | Phase (multi-mic) or Timing (doubles). |
| Listen | Aligned (normal), Sum with Reference (this track plus the reference, to judge the match), or Reference alone. |
| Bypass | Latency-compensated pass-through. |

## Build

```
cmake -S plugins/align -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Align_VST3
```

The JUCE-free engine (`Source/AlignEngine.h`) has its own tests: configure with `-DALIGN_BUILD_TESTS=ON -DALIGN_TESTS_ONLY=ON`.
CI builds the VST3 on Windows and Linux with pluginval; the Mac AU/VST3 comes from the shared `macos.yml`.
`-DALIGN_BUILD_SCREENSHOT=ON` builds a tool that renders both editor pages to PNG.
