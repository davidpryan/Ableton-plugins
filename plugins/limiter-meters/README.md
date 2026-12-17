# Limiter and Meters

A true-peak limiter with built-in loudness and mix-check meters, for Ableton Live (VST3, Windows) built with JUCE.
It is product 22 in the build plan (1.1 adds the streaming normalisation preview, wave 2 product 80) and covers the Pro-L 2-class limiter (Popular 17) and the LEVELS-class mix checker (Learning 17) in one plug-in.
Linux builds run in CI for validation.

## Limiter

| Control | What it does |
| --- | --- |
| Gain | Input gain into the limiter, -12 to +36 dB. |
| Ceiling | Output ceiling, -30 to 0 dBTP. |
| Lookahead | 0 to 5 ms. Latency is constant (about 6 ms) whatever the setting, so Live's delay compensation never changes. |
| Attack | How much of the lookahead window is used to fade the gain down (0 to 100%). |
| Release | 1 ms to 5 s. With **Auto Release** the limiter blends a fast and a slow release (program dependent). |
| Style | Eight algorithms: Transparent, Punchy, Dynamic, Allround, Aggressive, Bus, Safe, Modern. Each sets the attack shape, release curve and peak rounding. |
| Oversampling | Off, 2x, 4x, 8x, 16x, 32x peak detection. |
| True Peak Limiting | Forces at least 4x detection so inter-sample peaks never exceed the Ceiling. |
| Link Transients / Link Release | How strongly the two channels share gain reduction (0 to 100%). |
| Mid/Side | Limits mid and side separately. A guard limiter in left/right still holds the Ceiling. |
| Dither | Off or 16, 18, 20, 22, 24 bit, with None, Basic, Optimized or Weighted noise shaping. |
| Unity Gain | Removes the loudness added by Gain, for fair A/B listening. |
| Delta | Plays only what the limiter removes. |
| Limiter On | Turn limiting off and keep the meters (a pure meter plug-in). |
| Bypass | Latency-compensated bypass. |

The limiter works like this: the signal is delayed by the lookahead, a true-peak detector (windowed-sinc interpolation) finds the gain needed for every
sample, a sliding minimum over the lookahead window guarantees the Ceiling is met, then the gain is smoothed by cascaded box-car filters (attack)
and a dual-time-constant release. A second, short guard limiter stage makes sure the Ceiling holds in every mode.
The engine tests measure the output with an independent 16x true-peak meter across all styles, sample rates and oversampling settings.

## Meters and mix check

- **History display**: scrolling input and output levels with the gain reduction hanging from the top, plus input, GR and output meters with peak hold.
- **Loudness**: momentary, short-term, integrated (gated), loudness range and true peak to ITU-R BS.1770-4 / EBU R128, plus PLR. The test suite checks the
  EBU reference behaviours (997 Hz tone levels, absolute and relative gating, loudness range of a 10 LU step).
- **Mix Check page**: five pass / check / fix panels, each with a fix-it tip written in terms of this plug-in's controls:
  true peak, loudness, dynamic range (PLR and LRA), stereo field (correlation and mono-sum loss) and low-end mono (side energy below 120 Hz).
- **Targets**: Spotify, Apple Music, YouTube, Amazon Music, Tidal, Deezer, SoundCloud, Loud master, EBU R128, ATSC A/85, Podcast and Custom.
  **Apply target** sets the Ceiling to the target true peak and nudges Gain so the integrated loudness lands on the target (play the whole track first).
- **History graph**: momentary and short-term loudness for the last 1, 5, 15 or 60 minutes, with the target line and peaks over the limit.
- **Stereo field**: goniometer, correlation bar, width and balance. **Spectrum**: 4096-point analyser with peak hold and optional pink-noise tilt.
- **Meter Source**: measure the limited Output or the unprocessed Input.

- **Streaming page (1.1)**: shows what Spotify, Apple Music, YouTube, Amazon Music, Tidal, Deezer and SoundCloud do to your master. For each service it gives the
  normalisation level, the gain change (turned down, turned up, or peak-limited), the level and true peak after normalisation, and a tip.
  Services that only turn loud tracks down (YouTube, Amazon Music, Tidal) leave quiet masters alone; services that also turn up (Spotify, Apple Music, Deezer)
  stop at the service's peak limit, so a peaky quiet master is only partly lifted. SoundCloud plays the master unchanged.
  **Preview on** plays your master at the level the chosen service would, smoothed over 150 ms and applied after the meters, so you can A/B a loud and a gentle master
  at the same playback level. It needs about 3 seconds of audio to measure, is off by default and is not applied in Bypass. Switch it off before you bounce.
  For the numbers to match the export, keep Meter Source on Output.

Streaming targets are approximate normalisation levels published by the services and may change.

## Presets

46 factory presets (Utility, Mastering, Broadcast, Mix Bus, Drums, Vocals, Instruments, Creative), A/B compare, Undo/Redo and user presets.
User presets are saved as `.lmpreset` files in `Documents/Limiter and Meters/Presets`.
The first eight parameters (Gain, Ceiling, Release, Lookahead, Style, Attack, Oversampling, True Peak) are the ones Live shows first in Configure mode and on Push.

## Build

```
cmake -S plugins/limiter-meters -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target LimiterMeters_VST3
```

Engine tests (no JUCE needed): `cmake -S plugins/limiter-meters -B build-tests -DLM_BUILD_TESTS=ON -DLM_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`.

Install: compile `installer/LimiterMeters.iss` with Inno Setup after a Release build, or copy `Limiter and Meters.vst3` to `C:\Program Files\Common Files\VST3`.
In Live, turn on Preferences > Plug-ins > Use VST3 Plug-in System Folders, then Rescan.
