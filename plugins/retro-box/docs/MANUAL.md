# Retro Box User Manual

Version 1.1.0

Retro Box is a lo-fi effect for Ableton Live. This manual lists every control, its range and default, and what it does. Descriptions come from the plug-in's own tooltips.

Ranges are shown in the units the plug-in displays. "Choice" controls list their options in order, starting at index 0. Toggles are on or off.

## Signal flow

Retro Box processes audio in this order:

```
Input > Wobble > Distort > Digital > Magnetic > Noise add > Space > Mix > Output
```

- **Input** is the input trim, applied before any processing.
- **Wobble**, **Distort**, **Digital** and **Magnetic** process the signal in that order.
- **Noise add** mixes the noise bed in after the tape stage. Its Follow and Duck controls read the input signal.
- **Space** adds room ambience to the processed signal.
- **Mix** blends the dry input with the processed signal. Retro Box is latency-compensated, so dry and wet stay aligned.
- **Output** is the final level trim.

Magnitude and Flux act on the modules in this chain.

## Master

| Control | ID | Range | Default | What it does |
|---|---|---|---|---|
| Mix | `mix` | 0 to 100 % | 100 % | Dry/wet balance. 100 % is fully processed. Latency-compensated, so dry and wet stay aligned. |
| Input | `inGain` | -24 to +12 dB | 0 dB | Input level trim, before any processing. |
| Output | `outGain` | -24 to +12 dB | 0 dB | Output level trim. |
| Magnitude | `magnitude` | 0 to 100 % | 100 % | Macro that scales how hard every module hits at once. Automate it for build-ups and drops. |
| Simple View | `simple` | Off / On | Off | Switch between the full module view and the five-knob Simple view. |

## Noise

| Control | ID | Range | Default | What it does |
|---|---|---|---|---|
| Noise On | `noiseOn` | Off / On | On | Turns the noise module on or off. |
| Noise Level | `noiseLevel` | -60 to 0 dB | -40 dB | How loud the noise bed is. Fully down (-60) turns it off. |
| Noise Type | `noiseType` | Choice: Vinyl, Rain, Tape Hiss, Street, Static, Hum | Vinyl | Which noise bed to play. All are generated live, so nothing loops. |
| Density | `noiseDensity` | 0 to 100 % | 50 % | How busy the noise is: crackle count, raindrop count, or hiss thickness. |
| Tone | `noiseTone` | -100 to +100 | 0 | Tilt EQ on the noise. Negative is darker, positive is brighter. |
| Width | `noiseWidth` | 0 to 100 % | 70 % | Stereo width of the noise bed. 0 is mono. |
| Follow Input | `noiseFollow` | 0 to 100 % | 0 % | Noise swells with your signal instead of sitting constantly underneath. |
| Duck | `noiseDuck` | 0 to 100 % | 0 % | How far the noise dips when the key signal (kick) hits. |
| Duck Threshold | `noiseDuckThresh` | -60 to 0 dB | -24 dB | Key level that starts the ducking. |
| Duck Release | `noiseDuckRelease` | 20 to 2000 ms | 250 ms | How quickly the noise comes back after a duck. |
| Duck Source | `noiseDuckSrc` | Choice: Input, Sidechain | Input | Keys the ducker from the plug-in input or from Live's sidechain selector. |

## Wobble

| Control | ID | Range | Default | What it does |
|---|---|---|---|---|
| Wobble On | `wobOn` | Off / On | On | Turns the wobble module on or off. |
| Wow | `wobWow` | 0 to 100 % | 25 % | Slow tape/turntable pitch drift. Higher = seasick. |
| Wow Rate | `wobRate` | 0.1 to 3 Hz | 0.6 Hz | Speed of the slow wow drift. |
| Flutter | `wobFlutter` | 0 to 100 % | 20 % | Fast, shallow pitch ripple like a worn capstan. |
| Flutter Rate | `wobFlutterRate` | 3 to 15 Hz | 9 Hz | Speed of the fast flutter. |
| Drift | `wobDrift` | 0 to 100 % | 30 % | Random wandering added to the wobble so it never repeats. |
| Stereo | `wobStereo` | 0 to 100 % | 30 % | Offsets left and right wobble for a wider, more unstable image. |

## Distort

| Control | ID | Range | Default | What it does |
|---|---|---|---|---|
| Distort On | `disOn` | Off / On | On | Turns the distortion module on or off. |
| Drive | `disDrive` | 0 to 100 % | 20 % | Amount of saturation. Low is warmth, high is crunch. |
| Distort Type | `disType` | Choice: Tape, Tube, Transistor, Fold | Tape | Tape is soft and round, Tube is warm and even, Transistor is hard and edgy, Fold wraps the wave for metallic grit. |
| Tone | `disTone` | -100 to +100 | 0 | Tilt EQ after the distortion. Negative is darker, positive is brighter. |
| Bias | `disBias` | 0 to 100 % | 0 % | Pushes the wave off-centre for even harmonics and a fuzzier, gated feel. |

## Digital

| Control | ID | Range | Default | What it does |
|---|---|---|---|---|
| Digital On | `digOn` | Off / On | On | Turns the digital degrade module on or off. |
| Bit Depth | `digBits` | 4 to 16 bit | 12 bit | Quantisation depth. 16 is clean, 8 is crunchy, 4 is destroyed. |
| Sample Rate | `digRate` | 1000 to 48000 Hz | 48000 Hz | Sample-rate reduction. Lower values add aliasing, like a cheap sampler. 48000 is off. |
| Rate Mode | `digMode` | Choice: Hold, Smooth | Hold | Hold gives hard aliasing. Smooth interpolates for a softer, dull crush. |
| Jitter | `digJitter` | 0 to 100 % | 0 % | Randomises the sampling clock for a gritty, unstable digital sound. |
| Dither | `digDither` | 0 to 100 % | 0 % | Adds noise before quantising, which smooths the crush into hiss. |

## Space

| Control | ID | Range | Default | What it does |
|---|---|---|---|---|
| Space On | `spcOn` | Off / On | On | Turns the space module on or off. |
| Space Type | `spcType` | Choice: Room, Hall, Plate, Echo | Room | Room is small and close, Hall is large and slow, Plate is bright and dense, Echo is a dark tape slapback. |
| Space Mix | `spcMix` | 0 to 100 % | 15 % | How much small-room ambience is blended in. |
| Size | `spcSize` | 0 to 100 % | 50 % | Physical size of the space. |
| Decay | `spcDecay` | 0 to 100 % | 40 % | How long the tail rings. |
| Damping | `spcDamp` | 0 to 100 % | 50 % | Darkens the tail over time. Higher = duller, more lo-fi. |
| Pre-delay | `spcPreDelay` | 0 to 200 ms | 10 ms | Gap before the space starts. |

## Magnetic

| Control | ID | Range | Default | What it does |
|---|---|---|---|---|
| Magnetic On | `magOn` | Off / On | On | Turns the magnetic tape module on or off. |
| Tape Sat | `magSat` | 0 to 100 % | 20 % | Soft tape-style compression of peaks. |
| Head Bump | `magBump` | 0 to 100 % | 30 % | Low-end bump around 60 Hz like a tape head. |
| Dullness | `magDull` | 0 to 100 % | 20 % | High-frequency loss from worn tape. Higher = darker. |
| Dropouts | `magDropout` | 0 to 100 % | 0 % | Random brief level dips and treble loss, like damaged tape. |
| Glue | `magGlue` | 0 to 100 % | 30 % | Gentle tape-style compression that squeezes everything together. |

## Flux

| Control | ID | Range | Default | What it does |
|---|---|---|---|---|
| Flux | `fluxAmount` | 0 to 100 % | 0 % | Randomly drifts the other modules over time so the sound is never static. |
| Flux Rate | `fluxRate` | 0.02 to 2 Hz | 0.2 Hz | How fast Flux changes. |

## Simple view (VHS)

When **Simple View** is on, these five macro knobs are layered on the same engine as the full module view.

| Control | ID | Range | Default | What it does |
|---|---|---|---|---|
| Lullaby | `vhsLullaby` | 0 to 100 % | 0 % | Adds slow wobble and softens the highs. |
| Sleep | `vhsSleep` | 0 to 100 % | 0 % | Darkens and compresses everything, like fading out. |
| Static | `vhsStatic` | 0 to 100 % | 0 % | Adds tape hiss and crackle. |
| Crush | `vhsCrush` | 0 to 100 % | 0 % | Bit and sample-rate crush. |
| Glow | `vhsGlow` | 0 to 100 % | 0 % | A soft bloom of dark reverb. |

## First eight parameters

Live's Configure mode and Push bind these first:

1. Mix
2. Noise Level
3. Wow
4. Drive
5. Bit Depth
6. Space Mix
7. Glue
8. Output

## Working with presets

- **Factory presets**: 50+ presets grouped by category. Choose one from the preset browser to load it.
- **User presets**: save the current state with a name and category. They are stored as XML in `Documents\Retro Box\Presets`.
- **A/B**: two full state slots. Toggle between them to compare. Copy the live state into the other slot to start a variation from the current sound.
- **Undo**: step back through recent parameter and preset changes.


## Deck page: cassette deck and vinyl cut (1.1)

Click **DECK** in the top bar to show the Cassette and Vinyl Cut panels in place of the six modules. Each has its own power button, off by default. With both off, Retro Box sounds exactly as it did in 1.0, and existing sessions, automation and presets load unchanged.

Cassette: Tape Type (Ferric, Chrome, Metal), Speed (Normal, Half), Record Level, Bias, Azimuth, Tape Hiss, Wear, Print-through. Vinyl Cut: Speed (33, 45, 78), Cut Depth, Groove, Mono Bass, Rumble, Warp, Stylus Wear. See the README for what each does. Vinyl Cut is processed first, so a vinyl-to-cassette dub is just both switched on. Neither adds latency.
