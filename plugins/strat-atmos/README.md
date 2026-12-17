# Strat Atmos

Strat Atmos is a guitar amp, pedalboard, cabinet and ambience plug-in for Ableton Live (product 30 in the build plan, style plan 17 and popular plan 49; the 1.1 upgrade is wave 2 product 68). It's built for the clean-to-edge-of-break-up, chorused, washed-out guitar sound in the Oxis style, but covers crunch, modern high gain, fuzz, shoegaze and bass too. Drop it on the audio track your guitar or bass is plugged into.

**New in 1.1:** five high-gain amp models with Depth and Tight controls, a three-pedal board (fuzz, overdrive and chorus, each with three models, in a selectable order) and a shoegaze **Wall** (detuned doubles, glide, reverse, shimmer and swell into a huge wash). 19 new presets. 1.0 sessions, automation and presets load and sound exactly as before.

It builds as a VST3 for Windows, macOS and Linux, as an Audio Unit on macOS, and as a standalone app you can play through without a DAW. The macOS build is universal (Apple Silicon and Intel).

![Strat Atmos](docs/screenshot.png)

| High gain | Pedalboard | Shoegaze wall |
|---|---|---|
| ![High gain](docs/high-gain.png) | ![Pedalboard](docs/pedalboard.png) | ![Shoegaze wall](docs/shoegaze-wall.png) |

## Signal chain

Input and noise gate → drive pedal → pedalboard (fuzz, overdrive, chorus) → preamp → tone stack → power amp → speaker cabinet → tremolo → chorus → delay → shoegaze wall → reverb → output.

The pedals and amp run at 4x oversampling (linear-phase half-band filters) so high gain stays clean of aliasing. The whole chain reports 92 samples of latency to the host (about 2 ms at 48 kHz), so Live's delay compensation keeps it in time.

## Features

### Input
- **Input** gain (±24 dB) and a **noise gate** with threshold, 6 dB of hysteresis and a short hold, placed before the gain stages like a gate pedal.
- **Tuner** in the header, reading the input: note, cents and Hz. **Mute** silences the output while you tune.

### Pedal
Three drive pedals in front of the amp, with Drive, Tone and Level:
- **Overdrive**: mid-hump overdrive that blends the clean signal with clipped mids, then rolls off the treble.
- **Distortion**: op-amp hard clipper whose bandwidth narrows as the gain goes up.
- **Fuzz**: biased fuzz with a level-dependent bias, so it sputters and gates as notes decay.

### Pedalboard (1.1)
Three stomp boxes between the drive pedal and the amp. Each has an on/off switch, a model menu and three knobs, and fades in and out when you stomp it so it never clicks. **Order** picks Fuzz > OD > Chorus, OD > Fuzz > Chorus or Chorus > Fuzz > OD (an overdrive into a fuzz is wilder; a fuzz into an overdrive is smoother).

| Pedal | Models | Knobs |
|---|---|---|
| Fuzz | **Muff**: four-transistor sustainer, two cascaded diode clippers and the scooped low-pass/high-pass tone blend. **Face**: germanium two-transistor fuzz whose bias moves with your playing, so it sputters as notes decay and cleans up when you play softly. **Octave**: full-wave rectifier in front of the fuzz for an octave up. | Sustain, Tone, Volume |
| Overdrive | **Screamer**: mid-hump overdrive, only the mids above 720 Hz hit the soft diodes. **Klone**: transparent overdrive that keeps your clean tone underneath, with a treble shelf. **Tight Boost**: clean boost up to +20 dB whose Tone sweeps a low cut from 60 to 900 Hz, for tightening high-gain amps. | Drive, Tone, Level |
| Chorus | **Chorus**: bucket-brigade style chorus (one voice, triangle LFO). **Vibrato**: the delayed voice alone, for pitch vibrato. Because it sits in front of the amp, the amp distorts the chorus, which sounds different from the stereo chorus after the cabinet. | Rate, Depth, Tone |

### Amp (12 models)
The amp menu lists the seven classic models and, under High Gain, five more.

| Model | Character |
|---|---|
| Clean | American clean with lots of headroom and a scooped tone stack |
| Chime | Class A top boost: bright, compresses early in the power stage |
| Blues | Tweed-style edge of break-up, fat mids, lots of sag |
| Crunch | British plexi-style crunch with tight bass and upper-mid bite |
| Lead | Cascaded high-gain lead with smooth sustain |
| Heavy | Modern high gain with a very tight low end |
| Bass | Bass amp: deep, clean low end with grit when pushed |
| **US Modern** | Rectified American high gain: loose, huge low end, scooped mids, tube-rectifier sag |
| **Hot Rod** | Hot-rodded American lead channel: aggressive upper mids, tight, lots of preamp gain |
| **German** | Thick, smooth and saturated, with a deep low end and pushed mids |
| **Djent** | Ultra tight and compressed: lows cut hard before the gain, a clean power amp |
| **Brit Mod** | Modded British master-volume amp with an extra gain stage: raw upper-mid crunch-lead |

The high-gain models cascade four triode stages and add a fixed voicing filter between the preamp and the tone stack.

- Each model has its own triode stages (asymmetric curve, coupling and Miller filters, and grid-current "blocking" that makes a driven amp compress and bloom), its own **passive tone stack** (the interactive bass/middle/treble network, modeled from the circuit after Yeh and Smith), and its own power amp.
- **Gain**, **Bass**, **Middle**, **Treble**, **Presence** (power-amp treble lift), **Master** (how hard the power amp is pushed), **Sag** (power-supply sag: the amp drops headroom and compresses when you dig in) and a **Bright** switch whose effect fades as the gain goes up, as on the real circuit.
- **Depth** (1.1): power-amp resonance, the low-end thump of a closed cabinet. At 5 each model sounds as it did in 1.0.
- **Tight** (1.1): a low cut in front of the preamp, from off up to 420 Hz, so palm mutes stay tight at high gain.
- A **drive glow** shows how hard the power amp is working.

### Cabinet
- Six built-in cabinets: 1x12 Open Back, 2x12 Open Back, 4x12 Closed Back, 1x10 Small Combo, 2x12 Alnico and 4x10 Bass. They're impulse responses generated from a model of the speaker, box and microphone, so no audio files ship with the plug-in.
- **Mic Position** moves the microphone from the centre of the speaker (bright) to the cone edge (dark). **Distance** moves it back: less proximity bass, more floor bounce and room.
- **Load IR** loads your own cabinet impulse response (WAV or AIFF, up to 1 second). It's saved inside your Live set, so the set still sounds right on another computer.
- **Off (DI)** bypasses the cabinet, for using your own cabinet plug-in.
- **Low Cut** and **High Cut** after the cabinet, and a frequency-response display of the current cabinet.
- Cabinet changes crossfade, so switching or automating them doesn't click.

### Ambience
- **Tremolo**: optical-style amplitude tremolo with Rate and Depth.
- **Chorus**: stereo chorus (two modulated voices, 90° apart) with Rate, Depth and Mix.
- **Delay**: stereo delay with Time (20 ms to 2 s) or tempo **Sync** (1/2 to 1/16, dotted and triplet), Feedback, Tone (darkens each repeat), Mod (tape-style wobble), **Ping-Pong** and Mix.
- **Wall** (1.1, the shoegaze wall): between the delay and the reverb.
  - **Detune**: four doubles that drift slightly out of tune with each other, spread across the stereo field.
  - **Glide**: a slow whammy-bar pitch bend on the wash, like glide guitar. Only the wash bends; the dry guitar stays in tune and gets no extra latency.
  - **Decay** (1 to 30 s) and **Tone**: a long, heavily modulated 8-line wash.
  - **Shimmer**: an octave-up pitch shifter in the wash's feedback path, so octaves build up over time.
  - **Reverse**: blends in the wash played backwards in 400 ms windows, so it swells into each note.
  - **Swell**: a volume swell on every new note (up to 1.6 s) that hides the pick attack. 0 is off.
  - **Mix**: the wall thickens the dry guitar rather than replacing it.
- **Reverb**: 8-line feedback delay network with input diffusion and modulated lines; Decay (0.3 to 20 s), Size, Pre-delay, Tone and Mix.

### Presets
44 factory presets in Ambient (Glass Cathedral, Oxis Haze, Underwater Arpeggio, Infinite Pad, Shoegaze Wall, Slow Swell Tremolo), Clean, Crunch, Lead, Bass, Synth and Vocal categories, a muted tuner preset, and, new in 1.1:
- **High Gain**: Rectified Chug, Hot Rod Rhythm, German Lead, Djent Tight, Brit Mod Solo.
- **Pedalboard**: Muff Lead, Klone Blues, Screamer Into Plexi, Octave Fuzz Riff, Germanium Face, Fuzz Stack, Watery Vibrato, Chorus Into Crunch.
- **Shoegaze**: Glide Wall, Reverse Bloom, Shimmer Wall, Bowed Swells, Fuzz Wall Max, Dream Pop Haze.

The 1.1 presets come after the 1.0 ones, so host program numbers don't change. Save and load your own with the Save and Load buttons; they're stored in your user application data folder under `OlAudio/Strat Atmos/Presets` and show up in the preset menu.

## Using it in Ableton Live
1. Plug your guitar into your audio interface and create an audio track with that input.
2. Drop Strat Atmos on the track and set Monitor to **In** (or arm the track with Auto monitoring).
3. Turn Live's buffer size down (Preferences > Audio > Buffer Size, 128 samples or less) so playing feels immediate.
4. Set **Input** so the IN meter peaks around the yellow area on your hardest strums.

Strat Atmos also works on recorded DI guitar, synths, drums and vocals.

## Install

**Windows:** run `StratAtmos-1.1.0-Setup.exe` from the CI artefact `StratAtmos-Windows-installer`. It installs the VST3 to `C:\Program Files\Common Files\VST3` and, optionally, the standalone app.

**macOS:** open `StratAtmos-1.1.0-macOS.pkg` from the CI artefact `strat-atmos-macOS` (built by the shared macOS workflow). It installs the VST3 to `/Library/Audio/Plug-Ins/VST3`, the AU to `/Library/Audio/Plug-Ins/Components` and the app to `/Applications`. The build isn't signed with an Apple Developer ID yet, so the first time, right-click the package and choose Open. In Live, the VST3 and the AU both work.

## Build

```
cmake -S plugins/strat-atmos -B build -DCMAKE_BUILD_TYPE=Release -DSTRATATMOS_BUILD_TESTS=ON
cmake --build build --config Release --target StratAtmos_VST3 StratAtmos_Standalone strat_atmos_engine_test
```

Pass `-DJUCE_DIR=/path/to/JUCE` to use a local JUCE checkout; otherwise JUCE 8.0.4 is fetched. `-DSTRATATMOS_BUILD_SCREENSHOT=ON` builds a tool that renders the editor to PNG.

## Tests

`strat_atmos_engine_test` runs without JUCE and checks the parameter table and presets, the tone stacks (each knob does what it says, every setting is stable), the oversampler's gain and latency, the convolution against direct convolution, the cabinets (mic position and distance behave like a real mic), each amp model's distortion rising with gain and staying bounded, the pedals, every preset rendering at a sensible level, cabinet crossfades without clicks at 44.1 to 192 kHz, the gate, the tuner on all six open strings, delay timing and reverb decay. The 1.1 tests cover the high-gain models (more harmonics with gain, bounded with a hot input, Djent tighter than US Modern, Tight and Depth), every pedal model (the Octave's octave, the Face cleaning up, the Screamer's mid hump, the Klone's clean blend, the boost's gain and low cut, vibrato), pedal order, click-free stomping, the wall (tail and Decay, Reverse swelling in, Shimmer's octave, Swell hiding the attack, Detune and Glide, stability with everything maxed), and random settings and model switching through the whole engine. CI runs pluginval at strictness 8 on Windows and Linux; the shared macOS workflow builds the universal VST3 and AU and runs auval and pluginval.
