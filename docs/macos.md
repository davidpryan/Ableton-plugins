# macOS builds (read this before adding a plug-in)

Every plug-in in `plugins/<name>` gets a Mac build from one shared workflow,
`.github/workflows/macos.yml`. You don't add a Mac job to your own workflow.

## What a new plug-in needs

1. **Put `AU` in `FORMATS`** in `juce_add_plugin`, e.g. `FORMATS AU VST3 Standalone`.
   JUCE ignores AU on Windows and Linux, so this doesn't touch those builds.
   Without it the Mac job still builds the VST3 but warns.
2. **AU-safe codes.** `PLUGIN_MANUFACTURER_CODE` must start with an upper-case
   letter, and `PLUGIN_CODE` should be four characters with at least one upper-case
   letter (Apple reserves all-lower-case codes). Keep both unique in the repo.
3. **Portable code.** No Windows-only headers or APIs outside `#if JUCE_WINDOWS`,
   no MSVC-only flags outside `if(MSVC)`. Apple Clang treats some things MSVC lets
   through as errors (missing `#include`s, `std::` names that MSVC pulls in transitively).
4. **Keep `juce_add_plugin(<Target>` on one line**, and `project(<Name> VERSION x.y.z)`;
   the build script reads the target name and version from there.
5. Building the plug-in must be the CMake default (test-only switches default OFF).

That's all. On your PR, the "macOS" workflow builds only the plug-ins whose folders
changed, and must pass before merging like the Windows job.

## What the Mac job does

`scripts/macos/build-plugin.sh <name>` (you can run it on any Mac with Xcode and CMake):

- configures with `CMAKE_OSX_ARCHITECTURES="arm64;x86_64"` and a macOS 11.0 minimum
- builds `<Target>_VST3` and `<Target>_AU`, checks both architectures with `lipo`
- ad-hoc signs both bundles (Apple Silicon won't load unsigned code)
- runs `auval -strict` on the AU and pluginval (strictness 5) on the VST3 and AU
- makes `<Product>-<version>-macOS.pkg` (installs into `/Library/Audio/Plug-Ins/VST3`
  and `/Components`) and a `.zip` of the bundles with `INSTALL-macOS.txt`
- uploads them as the `<name>-macOS` workflow artifact

Run it for any set of plug-ins from the Actions tab: macOS > Run workflow, and enter
folder names or `all`.

## Signing

Builds are unsigned (no Apple Developer ID), so Gatekeeper warns on first install;
`scripts/macos/INSTALL-macOS.txt` walks through it. If signing and notarization are
added later, it will be a step in `build-plugin.sh` driven by repository secrets,
so plug-ins won't need changes.

## Ableton notes

- Live can't receive MIDI out of an AU, so MIDI-generating plug-ins (arpeggiators,
  sequencers, chord tools) should be used as VST3 on Mac. They still ship an AU.
- Live scans `/Library/Audio/Plug-Ins/VST3` when "Use VST3 Plug-In System Folders" is on.
