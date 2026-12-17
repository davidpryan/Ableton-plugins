# Retro Box Release Testing Checklist

Run this checklist on the Release build before every public release. Record the build hash, Windows version, Live version and the name of the tester for each run.

Build tested: ______________________  Date: ______________  Tester: ______________________

## 1. Build

- [ ] Clean configure: `cmake -B build -G "Visual Studio 17 2022" -A x64`
- [ ] Release build: `cmake --build build --config Release --target RetroBox_VST3`
- [ ] No compiler warnings introduced since the last release
- [ ] Output exists at `build\RetroBox_artefacts\Release\VST3\Retro Box.vst3`

## 2. Validation (pluginval)

- [ ] pluginval at strictness 5 or higher passes with no failures:
  `pluginval --strictness-level 5 --validate-in-process "build\RetroBox_artefacts\Release\VST3\Retro Box.vst3"`
- [ ] pluginval log saved with the release notes

## 3. Sample rates

- [ ] 44.1 kHz: audio runs, no clicks on start or stop, no denormal spikes
- [ ] 48 kHz: audio runs, no clicks on start or stop
- [ ] 96 kHz: audio runs, CPU within budget with all modules on

## 4. Buffer sizes

- [ ] 32 samples
- [ ] 64 samples
- [ ] 128 samples
- [ ] 256 samples
- [ ] 512 samples
- [ ] 1024 samples
- [ ] 2048 samples
- [ ] Latency reported to Live matches the processing delay (Mix at 50 % stays phase-aligned)

## 5. Save and recall

- [ ] Save an Ableton set with Retro Box at non-default settings, reopen it, and confirm every parameter matches
- [ ] Reopen the set on a second machine or after a plug-in rescan
- [ ] User preset saves and reloads with the same values
- [ ] Factory presets load and display the correct name and category
- [ ] A/B: toggle A and B, confirm each slot keeps its own state
- [ ] Undo steps back through recent changes correctly

## 6. Latency and null test

- [ ] Mix at 0 % with all modules off nulls against the dry input (sample-accurate, no offset)
- [ ] Mix at 100 % with all modules off nulls against the dry input after latency compensation
- [ ] Mix at 50 % with all modules off gives a clean 50 % sum, no comb filtering
- [ ] Each module on its own, with its default settings, shows the expected latency and no phase shift in the Mix path

## 7. Automation

- [ ] Automate Mix, Drive, Bit Depth and Magnitude with fast ramps: no zipper noise
- [ ] Automate Output and Noise Level: smooth level change, no stepping
- [ ] Automate a choice parameter (Distort Type, Space Type): switches cleanly, no crash, no pop beyond the expected change
- [ ] Automate Simple View on and off during playback: no dropout

## 8. Freeze and flatten

- [ ] Freeze a track with Retro Box in Live: frozen audio matches the live playback
- [ ] Flatten the frozen track: rendered audio matches the live playback at the same sample rate
- [ ] Unfreeze and re-edit a parameter: the change is audible

## 9. Stability and load

- [ ] 20 instances of Retro Box on separate tracks: no crash, CPU recorded
- [ ] 20 instances with Flux on and Magnitude at 100 %: no crash, no sustained dropouts
- [ ] Close and reopen the set with 20 instances: all reopen with correct state

## 10. Sidechain and ducking

- [ ] Duck Source set to Input: noise ducks on the plug-in's own input
- [ ] Duck Source set to Sidechain: noise ducks on the track chosen in Live's sidechain selector
- [ ] Duck Threshold and Duck Release behave as described in the manual
- [ ] No sidechain input connected: no crash, noise behaves as with no key

## 11. Live integration

- [ ] Configure mode binds the first 8 parameters in the documented order: Mix, Noise Level, Wow, Drive, Bit Depth, Space Mix, Glue, Output
- [ ] Plug-in appears in the browser after Preferences > Plug-ins > Use VST3 Plug-in System Folders and Rescan
- [ ] Plug-in window opens and closes repeatedly without leaking memory

## 12. Installer

- [ ] Inno Setup compiles `installer\RetroBox.iss` with no warnings
- [ ] Install to the 64-bit VST3 folder completes; the bundle is present under `{commoncf64}\VST3`
- [ ] Uninstall removes the bundle and leaves no files behind
- [ ] Reinstall over an earlier version completes without error

## 13. Sign-off

- [ ] All sections above complete, or each open item is logged with an owner
- [ ] Release notes and version number (1.1.0) checked
- [ ] Release artefact archived with its checksum


## 1.1 deck models

- [ ] Both Deck power buttons off: output is identical to 1.0 (the DSP harness plus an offline render against the 1.0 engine were bit-identical at release)
- [ ] DECK page opens and closes without disturbing the other six modules; automation of every Cassette and Vinyl Cut parameter shows in Live
- [ ] Switching either deck on and off during playback does not click
- [ ] Cassette: Tape Type, Speed, Azimuth and Print-through audibly different on a drum loop; Hiss is silent at 0
- [ ] Vinyl Cut: Mono Bass collapses a wide bass; Cut Depth bites on hi-hats and sibilants; Warp sways pitch once per turn
- [ ] Reload a 1.0 set: parameters unchanged and both decks off
