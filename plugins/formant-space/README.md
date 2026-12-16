# Formant Space

A VST3 effect for vocals: a formant shifter feeding a lush reverb, controlled mainly by one macro knob (Depth). Built with JUCE 8 and CMake.

## Install (Windows, Ableton Live Standard)

1. Run `FormantSpace-1.0.0-Setup.exe`. It installs `Formant Space.vst3` to `C:\Program Files\Common Files\VST3`. To install by hand, copy the bundle there.
2. In Live, open Preferences > Plug-ins and turn on **Use VST3 System Folders**.
3. Click **Rescan** (hold Alt/Option while clicking for a full rescan if the plugin does not appear).
4. Find it under Plug-ins > VST3 > Formant Space. Put it on a vocal track or a return.

## Build

Requires CMake 3.22+ and a C++17 compiler (MSVC 2022, GCC or Clang). JUCE is fetched by CMake.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target FormantSpace_VST3
```

Output: `build/FormantSpace_artefacts/Release/VST3/Formant Space.vst3`.
Installer: compile `installer/FormantSpace.iss` with Inno Setup after building.
CI (`.github/workflows/build.yml`) builds on Windows and Linux and runs pluginval at strictness level 5.

## Parameters

| ID | Name | Range | Default | Notes |
|---|---|---|---|---|
| `formant` | Formant | -12 to +12 st | 0 | Formant shift without changing pitch |
| `depth` | Depth | 0 to 1 | 1.0 | Macro. With Link on, scales formant and mix |
| `size` | Size | 0 to 1 | 0.5 | Reverb room size |
| `decay` | Decay | 0.2 to 20 s | 2.5 | Reverb time |
| `damping` | Damping | 0 to 1 | 0.4 | High-frequency absorption in the tail |
| `predelay` | Pre-delay | 0 to 250 ms | 20 | Delay before the reverb |
| `lowcut` | Low Cut | 20 to 1000 Hz | 150 | High-pass on the reverb input |
| `mix` | Mix | 0 to 1 | 0.3 | Dry/wet |
| `width` | Width | 0 to 1 | 1.0 | Stereo width of the wet signal |
| `output` | Output | -24 to +12 dB | 0 | Output gain |
| `link` | Link | on/off | on | Depth scales both formant and mix |

40 factory presets are included (Oxis Vocal, Subtle, Gender, Ambient, Creative, Utility).

## Tips for the vocal sound

- Small formant shifts (+2 to +5 st) add a sheen without sounding processed. Beyond about 7 st the voice turns synthetic.
- Keep Low Cut at 150-250 Hz so the reverb does not muddy the low end.
- Use 20-40 ms pre-delay to keep the vocal clear in front of the tail.
- Raise Damping for a darker, warmer tail. Lower it for a brighter, airier one.
- Link on: turn Depth up for more shift and more reverb together. Link off: set them independently.
- Use it as a send on a return track at Mix 100% to share one space across several vocals.

## Licence

JUCE is dual-licensed: AGPLv3 or a commercial licence from Raw Material Software. Distributing this plugin in binary form requires either releasing its source under AGPLv3 or holding a JUCE commercial licence. Check JUCE's current terms before selling or distributing.

## Manual test checklist

- [ ] Loads and scans in Ableton Live Standard with no errors
- [ ] Runs cleanly at 44.1, 48 and 96 kHz
- [ ] Runs cleanly at buffer sizes 32, 64, 128, 256, 512, 1024 and 2048; no clicks or dropouts
- [ ] Latency compensation null test: duplicate a track, put the plugin on one copy at Mix 0 and Formant 0, invert polarity on one copy; the sum should null (silence)
- [ ] State recall: save the set, reload, and confirm all 11 parameters and the selected preset are restored
- [ ] Automation: every parameter records and plays back smoothly with no zipper noise
- [ ] Presets: all 40 load, stay within range and do not clip
- [ ] Freeze and flatten: a frozen track matches live playback
- [ ] Export: rendered audio is identical across repeated exports and matches playback (tail length included)
- [ ] Sample rate change mid-session and transport stop/start leave no stuck tails or noise
- [ ] Extreme settings (Formant +/-12, Decay 20 s, Mix 100%) stay stable, with no runaway feedback
- [ ] Silence in gives silence out (no denormal CPU spikes)
