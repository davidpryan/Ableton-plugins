# Width Kit

A VST3 / AU stereo-width toolkit: micro-pitch widener, Haas widener, mid/side gains, a three-band stereo imager, mono-below and a mono-check switch, with a goniometer and correlation meter so you can see what you are doing. Built with JUCE 8 and CMake.

## Signal flow

Input > Widener (Off / Micro-Pitch / Haas) > Mid/Side gains > 3-band imager > Mono below > Mono check > Output

| Section | What it does |
|---|---|
| Micro-Pitch | Left goes up, right goes down by a few cents using a two-head crossfading delay shifter. Turns a mono source into a wide one without comb filtering the mono sum as hard as a delay does |
| Haas | Delays one channel by 1 to 30 ms (left or right) and blends it in with Amount |
| Mid / Side | Separate gain for the centre and the sides, -24 to +12 dB |
| Imager | Linkwitz-Riley 4th-order split into low / mid / high (adjustable crossovers), each band with its own width from 0% (mono) to 200% |
| Mono below | Sums everything under 20 to 400 Hz to mono (Linkwitz-Riley split), for solid club and vinyl bass |
| Mono check | Sums the output to mono so you can hear phase problems |

The goniometer shows the mid/side picture of the output, and the correlation bar goes red when the signal would cancel in mono.

## Install (Windows, Ableton Live Standard)

1. Run `WidthKit-1.0.0-Setup.exe`. It installs `Width Kit.vst3` to `C:\Program Files\Common Files\VST3`.
2. In Live, open Preferences > Plug-ins and turn on **Use VST3 System Folders**, then **Rescan**.
3. Find it under Plug-ins > VST3 > Width Kit.

macOS (unsigned universal VST3 and AU) is built by the `macos` job in `.github/workflows/width-kit.yml` and uploaded as the `WidthKit-macOS-universal` artifact. Unsigned means you may need to right-click > Open, or clear the quarantine flag with `xattr -dr com.apple.quarantine`.

## Build

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target WidthKit_VST3
```

Output: `build/WidthKit_artefacts/Release/VST3/Width Kit.vst3`. Installer: compile `installer/WidthKit.iss` with Inno Setup.

Engine tests (no JUCE needed): `cmake -S . -B build-tests -DWK_BUILD_TESTS=ON -DWK_TESTS_ONLY=ON && cmake --build build-tests && ctest --test-dir build-tests`.

CI builds on Windows and Linux, runs the engine tests and pluginval at strictness 5, and builds the macOS universal bundles.

## Parameters

| ID | Name | Range | Default |
|---|---|---|---|
| `widener` | Widener | Off, Micro-Pitch, Haas | Micro-Pitch |
| `amount` | Amount | 0 to 1 | 0.5 |
| `detune` | Detune | 0 to 30 cents | 8 |
| `haas` | Haas Time | 1 to 30 ms | 12 |
| `haasside` | Haas Side | Left, Right | Right |
| `mid` / `side` | Mid / Side Gain | -24 to +12 dB | 0 |
| `widthlo` / `width` / `widthhi` | Width Low / Mid / High | 0 to 2 | 1 |
| `xlo` / `xhi` | Crossovers | 60 to 1000 Hz / 1 to 10 kHz | 200 / 3000 |
| `monobelow` | Mono Below | 0 (off) to 400 Hz | Off |
| `mono` | Mono Check | on / off | off |
| `output` | Output | -24 to +12 dB | 0 |

30 factory presets in eight categories; user presets are saved as `.wkpreset` files in `Documents/Width Kit/Presets`.
