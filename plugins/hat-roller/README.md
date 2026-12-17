# Hat Roller

A hi-hat roll / ratchet generator as a JUCE 8 VST3 for Ableton Live (Windows). Live does not load third-party
MIDI effects, so Hat Roller is built as an **instrument** plug-in that **outputs MIDI** to another track, and it
has a built-in preview hi-hat synth so you can hear what it sends. You can also drag the generated pattern out as a `.mid` clip.

## Install
1. Run `HatRoller-1.1.0-Setup.exe` (installs `Hat Roller.vst3` into `C:\Program Files\Common Files\VST3`),
   or copy the `Hat Roller.vst3` folder there by hand.
2. In Live: Preferences > Plug-ins > enable "Use VST3 Plug-in System Folders", then Rescan.
3. Find it under Plug-ins > Instruments.

## Routing in Live
1. Put **Hat Roller** on a MIDI track (it appears as an instrument).
2. Create (or pick) a second track holding your drum rack / hat sampler / any instrument.
3. On that second track set **MIDI From** to the Hat Roller track, choose "Hat Roller" (not "Pre FX"), and set **Monitor: In**.
4. Play or hold notes on the Hat Roller track (or switch Trigger Mode to Fixed note / Latch). MIDI is sent on the selected channel.
5. Mute the preview synth (Preview Synth off) if you only want the other track to sound.

**Drag MIDI:** drag the Drag MIDI button into a Live MIDI track to drop the generated pattern as a clip
(length from Export Bars, note from Base Note, tempo from the host).

If the host transport is stopped Hat Roller runs on an internal clock (last host tempo, default 120 BPM), so held notes can be previewed.

## Beat school (1.1)
The **School** button in the top bar opens the genre hat lessons: footwork (160 BPM), amapiano (112), dembow (95),
Dilla swing (90), baile funk (130) and phonk (135). Each genre has four lessons that build its hat groove up from
the beat, to 8ths, to 16th ghosts, to the finished pattern with its swing, accent and humanize settings. Every step
loads into the roller as a Custom pattern, so you can hear it straight away. 10 new "Beat School" presets hold the
finished grooves. Pair it with the matching genre in Groove Lab. No parameters were added or renamed, so 1.0 sessions load unchanged.

## Parameters
Pattern, Rate, Feel, Cycle, Velocity Start/End, Swing, Gate (the most important eight come first), Ratchet Count, Gate Ramp,
Velocity Curve, Accent, Humanize Velocity/Timing, Pitch Start/End/Curve/Quantize, Probability, Density, Seed, Base Note,
Trigger Mode (Held notes / Fixed note / Latch), MIDI Channel, Retrigger, MIDI Out, Export Bars, Preview Synth
(on, volume, tone, decay, type: Closed/Open/Shaker/Click), and a 16-step custom grid (on, velocity, ratchet per step).
49 factory presets (Trap, Drill, Rage, Lo-Fi, Airy, Club, Other) plus user presets saved to `Documents\HatRoller\Presets`; A/B compare slots.

## Build
```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
JUCE 8.0.12 is fetched automatically. The VST3 is copied to the system VST3 folder after build on Windows.
Engine unit test without JUCE: `cmake -S . -B build-tests -DHAT_BUILD_TESTS=ON -DHAT_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`.
CI (`.github/workflows/build.yml`) builds on Windows, runs pluginval at strictness 5 and builds the Inno Setup installer.

## Licence
Hat Roller links JUCE, which is dual-licensed: AGPLv3 or a commercial JUCE licence. Distributing a build under the AGPL
requires releasing the source under the AGPL; for closed-source/commercial distribution you must hold a JUCE commercial licence.
VST is a trademark of Steinberg Media Technologies GmbH.
