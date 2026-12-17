# Ableton Live preset pack

One-click Live presets (`.adv`) for every plug-in's factory presets. Click or
drag one in Live's browser and the plug-in loads with that preset dialled in.

## What's in the pack

```
OlAudio Presets/
  Presets/Instruments/OlAudio/<Plug-in>/<Preset>.adv
  Presets/Audio Effects/OlAudio/<Plug-in>/<Preset>.adv
  pack-index.json        every plug-in, its folder and its preset names
  README.txt             install steps for people who download the zip
```

The `Presets/` folder mirrors Live's own User Library layout, so installing it is
a plain copy into the User Library:

| OS      | Default User Library                          |
|---------|-----------------------------------------------|
| macOS   | `~/Music/Ableton/User Library`                |
| Windows | `%USERPROFILE%\Documents\Ableton\User Library` |

Copy `Presets` over the User Library's own `Presets` folder (it merges; nothing of
the user's is replaced unless a file has the same name). The presets then show
under **User Library > Presets** and in the plug-in's entry under **Plug-ins**.
The presets point at the **VST3** versions, so VST3 plug-ins must be enabled in
Live's Plug-ins settings.

The installer should drop `Presets/` into the User Library the same way (it is a
per-user folder, so install it for the logged-in user, not the system).

## How it's built

`.github/workflows/ableton-presets.yml` runs on changes here, by hand, or from
another workflow (`workflow_call`), and uploads the pack as the
**Ableton-Presets** artifact.

1. `dumper/` is a small JUCE host. It loads a built VST3, steps through every
   factory program and records the exact bytes the plug-in returns from
   `IComponent::getState` and `IEditController::getState`. Those are the bytes
   Live stores in a preset, so no plug-in format is guessed or re-encoded.
2. `dump-plugin.sh <folder> <dumper> <out>` builds `plugins/<folder>` as a Linux
   VST3 and runs the dumper on it. VST3 state is the same on every OS.
3. `make_pack.py <dumps> <out>` writes one gzipped `.adv` per preset, with the
   VST3 class ID from the bundle's `moduleinfo.json`, so Live finds the
   installed plug-in on Mac or Windows.
4. `check_pack.py <out>` checks every file is valid and non-empty.

Plug-ins whose factory presets live only in their own preset menu (they report a
single program to the host) are listed as skipped in `pack-index.json`. To add
one, expose its presets as JUCE programs. The simplest way is to copy
`Source/HostPrograms.h` from a plug-in that has it (for example Hat Roller) and
wire its `count`, `name` and `load` callbacks to the plug-in's preset manager.
That also lists the presets in Live's device preset menu and on Push.

Run locally (Linux):

```sh
cmake -S tools/ableton-presets/dumper -B build/dumper -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/dumper
tools/ableton-presets/dump-plugin.sh mod-lab build/dumper/PresetDumper_artefacts/Release/PresetDumper dumps
python3 tools/ableton-presets/make_pack.py dumps "pack/OlAudio Presets"
```
