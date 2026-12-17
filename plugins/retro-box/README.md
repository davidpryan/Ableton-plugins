# Retro Box

Retro Box is a lo-fi effect plug-in for Ableton Live. It takes a clean signal and makes it sound like it was played back through worn tape, a dusty record, a cheap sampler, a small room or a noisy radio. It is built as a JUCE 8 VST3 for Windows 64-bit.

Every noise bed is generated live, so nothing loops. Every module is latency-compensated against the dry signal, so the Mix control stays phase-aligned.

## Features

### Noise
A generated noise bed, mixed under or over the signal.
- Six beds: **Vinyl**, **Rain**, **Tape Hiss**, **Street**, **Static**, **Hum**.
- **Density** sets how busy the bed is (crackle count, raindrop count, or hiss thickness).
- **Tone** is a tilt EQ, darker to brighter.
- **Width** sets the stereo width, 0 is mono.
- **Follow Input** makes the noise swell with your signal instead of sitting constantly underneath.
- **Duck**, **Duck Threshold**, **Duck Release** and **Duck Source** let the noise dip when a key signal (for example a kick) hits. The key can come from the plug-in input or from Live's sidechain selector.

### Wobble
Pitch instability from tape and turntables.
- **Wow**: slow pitch drift, with **Wow Rate** (0.1 to 3 Hz).
- **Flutter**: fast, shallow pitch ripple, with **Flutter Rate** (3 to 15 Hz).
- **Drift**: random wandering so the wobble never repeats.
- **Stereo**: offsets left and right wobble for a wider, less stable image.

### Distort
Saturation with four characters.
- **Type**: Tape (soft and round), Tube (warm and even), Transistor (hard and edgy), Fold (wraps the wave for metallic grit).
- **Drive** sets the amount, **Tone** is a post-distortion tilt EQ, **Bias** pushes the wave off-centre for even harmonics and a fuzzier feel.

### Digital
Sampler-style degradation.
- **Bit Depth**: 4 to 16 bit.
- **Sample Rate**: 1000 to 48000 Hz. 48000 is off.
- **Rate Mode**: Hold (hard aliasing) or Smooth (softer, duller crush).
- **Jitter**: randomises the sampling clock.
- **Dither**: adds noise before quantising, which turns the crush into hiss.

### Space
Small ambience, four room types.
- **Type**: Room, Hall, Plate, Echo (dark tape slapback).
- **Size**, **Decay**, **Damping**, **Pre-delay**, and **Space Mix**.

### Magnetic
Tape-style processing.
- **Tape Sat**: soft compression of peaks.
- **Head Bump**: low-end bump around 60 Hz.
- **Dullness**: high-frequency loss from worn tape.
- **Dropouts**: random brief level dips and treble loss.
- **Glue**: gentle compression that squeezes everything together.

### Flux
- **Flux** randomly drifts the other modules over time, so the sound is never static.
- **Flux Rate** sets how fast it changes (0.02 to 2 Hz).

### Magnitude
- **Magnitude** is a master macro that scales how hard every module hits at once. Automate it for build-ups and drops.

### Simple view (VHS-style)
- Switch **Simple View** on for five macro knobs layered on the same engine: **Lullaby** (slow wobble, softer highs), **Sleep** (darker and more compressed, like fading out), **Static** (tape hiss and crackle), **Crush** (bit and sample-rate crush), **Glow** (a soft bloom of dark reverb).

### Deck page (1.1): cassette deck and vinyl cut
Click **DECK** in the top bar to swap the six module panels for two new ones. Both are off until you switch on their power button, and when both are off the plug-in renders exactly as 1.0 did. Both sit after Magnetic and before the Glue stage, vinyl first, then cassette, with no added latency.

![Deck page](docs/deck.png)

**Cassette**
- **Tape Type**: Ferric (dark, saturates early), Chrome, Metal (cleanest).
- **Speed**: Normal or Half (duller, hissier, heavier low end).
- **Record Level** drives tape saturation. **Bias** is correct at 50%: under-biased is bright and gritty, over-biased is dull and soft.
- **Azimuth** skews the right channel by up to 0.5 ms and rolls off treble.
- **Tape Hiss** is the deck's own hiss, set by tape type and speed.
- **Wear** adds drifting treble loss and small level dips.
- **Print-through** is a faint dark echo one tape layer (0.36 s) later.

**Vinyl Cut**
- **Speed**: 33, 45 or 78. 78 has less treble and more rumble.
- **Cut Depth** drives an RIAA-style cutter: treble is boosted, overloaded, then restored, so loud highs and sibilants distort the way a hot cut does.
- **Groove** moves the needle toward the inner groove: duller highs and more distortion.
- **Mono Bass** sums everything below the set frequency to mono (0 is off).
- **Rumble** is motor and bearing noise under 40 Hz.
- **Warp** is a pitch sway once per turn of the disc (0.56 Hz at 33).
- **Stylus Wear** dulls the highs and adds tracing distortion.

The Magnitude macro scales Record Level, Hiss, Wear, Print-through, Cut Depth, Groove, Rumble, Warp and Stylus Wear with every other module. Twenty-one new presets sit in the **Cassette Deck** and **Vinyl Cut** categories.

### Presets and workflow
- 70+ factory presets, grouped by category (Burial, Tape, Vinyl, Crush, Ambient, Utility and others).
- User presets saved as XML in `Documents\Retro Box\Presets`.
- A/B compare with two full state slots.
- Undo.

## Build

### Requirements
- Windows 10 or 11, 64-bit
- Visual Studio 2022 with the "Desktop development with C++" workload
- CMake 3.22 or newer
- Git (CMake fetches JUCE 8.0.9 automatically)

### Commands
From the plugin folder, in a Developer PowerShell or a regular terminal with CMake on the path:

```bat
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target RetroBox_VST3
```

The built plug-in is at:

```
build\RetroBox_artefacts\Release\VST3\Retro Box.vst3
```

### Install
Copy `Retro Box.vst3` to:

```
C:\Program Files\Common Files\VST3
```

Or run the Inno Setup installer in `installer\RetroBox.iss` (see below).

## Ableton Live setup

1. Open **Preferences > Plug-ins**.
2. Set **Use VST3 Plug-in System Folders** to on.
3. Click **Rescan**.
4. Retro Box appears under the VST3 plug-ins in the browser. Drag it onto a track.

### Configure mode
Live's Configure mode (and Push) binds the first 8 parameters, in this order:

1. Mix
2. Noise Level
3. Wow
4. Drive
5. Bit Depth
6. Space Mix
7. Glue
8. Output

### Sidechain
To key the noise ducker from another track, set **Duck Source** to **Sidechain**, then choose the key track in Live's sidechain selector on the plug-in's audio input.

## Installer

`installer/RetroBox.iss` is an Inno Setup 6 script. It installs the 64-bit VST3 bundle into `{commoncf64}\VST3` and does not offer a 32-bit build. Compile it with the Inno Setup compiler after building the Release target.

## Licence

Retro Box is built on JUCE. JUCE is available under the AGPLv3 or a commercial licence from its vendor. The AGPLv3 applies unless you hold a JUCE commercial licence. Check the JUCE licence terms before you distribute Retro Box in closed-source or commercial form.
