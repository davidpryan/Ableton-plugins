# Headphone Room

A monitoring plug-in for mixing on headphones in Ableton Live (VST3 and AU, built with JUCE). It is product 82 in the wave 2 build order
(Popular list 145 and 146): headphone correction curves, crossfeed and a virtual speaker room in one device that goes last on the Master track.

**It is for monitoring only.** Bypass or remove it before you bounce or export, or the correction and room end up in your mix.

## Signal flow

Input, then Swap L/R and Mono, then the spatial stage (Off, Crossfeed or Speaker Room), then headphone correction, then output gain with automatic headroom.
There is no added latency: the speaker room is aligned to the earliest arrival.

## Headphone correction

| Control | What it does |
| --- | --- |
| Headphone | A category curve: Closed-back studio, Open-back reference, Bass-heavy consumer, Bright analytic, In-ear monitors, Earbuds, Gaming headset, or None. Each describes how that *kind* of headphone typically deviates from neutral; the plug-in applies the inverse. They are generic curves, not measurements of a specific model, so use them as a starting point and adjust by ear. |
| Correction | How much of the inverse curve is applied, 0 to 100 %. |
| Target | What "corrected" should sound like: Flat, Warm (+3 dB bass, softer top), Bright, or Speaker-like (the downward tilt a good speaker has in a real room). |
| Bass / Presence / Air | Your own trims: low shelf at 100 Hz, bell at 3 kHz, high shelf at 10 kHz, +/-6 dB each. |
| Auto headroom | Lowers the output by the biggest boost in the curve, so the correction never clips. |

The graph shows the assumed headphone response (dashed amber), the correction (blue) and what you hear, the sum of the two (white).

## Crossfeed

Bauer-style stereo-to-binaural crossfeed. Each ear also hears the opposite channel, low-passed (12 dB/oct at *Cutoff*, 300 to 1200 Hz) and delayed by 0.3 ms like
a sound reaching the far ear. The same-ear path gets a matching low shelf, so centred (mono) material keeps its level. *Amount* is shown as the low-frequency
level of the opposite ear relative to the same ear (-12 dB at the 40 % default, -6 dB at maximum). Hard-panned parts stop sounding like they are inside one ear.

## Virtual speaker room

Two speakers at +/- *Angle* (15 to 45 degrees) and *Distance* (0.6 to 3 m) in a shoebox room, heard through a spherical-head model:

- **Direct sound.** Woodworth's interaural time difference for the speaker angle, a broadband level difference and a head-shadow low-pass on the far ear.
- **Early reflections.** First-order image sources for the four walls, floor and ceiling of the chosen room, each with its own delay, distance loss, wall
  reflection coefficient, direction (so the time and level differences per ear are right) and wall damping.
- **Late tail.** A 4-line feedback delay network sized to the room, with the room's RT60 and high-frequency damping, started after the early reflections.

| Room | Size (m) | RT60 |
| --- | --- | --- |
| Treated studio | 4.2 x 5.5 x 2.8 | 0.22 s |
| Control room | 5.5 x 7.0 x 3.2 | 0.35 s |
| Living room | 4.5 x 5.2 x 2.6 | 0.55 s |
| Large studio | 9 x 12 x 4.5 | 0.85 s |
| Club | 14 x 18 x 6 | 1.4 s |
| Anechoic | no reflections | none |

*Room mix* sets the reflections and tail against the direct sound (loudness is compensated). The diagram shows the room from above with the speakers,
the listener and the reflection paths. Speakers are kept at least 0.3 m from the walls, so in a small room a long distance is shortened ("room limit").
Angle, distance and room changes cross-fade over 30 ms, so automating them does not click.

## Output

| Control | What it does |
| --- | --- |
| Output | -12 to +12 dB. |
| Mono | Sums to mono before everything else (mono compatibility check). |
| Swap L/R | Swaps the channels (check your headphones are on the right way round, or hear the mix mirrored). |
| Bypass | Plain pass-through. |

The first eight parameters (Spatial Mode, Headphone, Correction, Crossfeed, Room, Room Mix, Speaker Angle, Output) are the ones Live and Push show first.

## Build

```
cmake -S plugins/headphone-room -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target HeadphoneRoom_VST3
```

The JUCE-free engine (`Source/HeadphoneRoom.h`) has its own tests: configure with `-DHPROOM_BUILD_TESTS=ON -DHPROOM_TESTS_ONLY=ON`. They check that the
correction exactly inverts every profile, the processed level matches the drawn curve, auto headroom, crossfeed levels and mono flatness, the interaural
delay of the room, loudness compensation for every room, tail decay, click-free automation and stability at 44.1 to 192 kHz.
CI builds the VST3 on Windows and Linux with pluginval; the Mac AU/VST3 comes from the shared `macos.yml`.
`-DHPROOM_BUILD_SCREENSHOT=ON` builds a tool that renders the editor to PNG.
