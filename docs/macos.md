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
5. **`COMPANY_NAME "OlAudio"`** exactly. Live's Plug-Ins browser groups plug-ins by
   maker, so any other name puts the plug-in in its own folder. The Mac build fails otherwise.
6. Building the plug-in must be the CMake default (test-only switches default OFF).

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

## All plug-ins in one installer

`.github/workflows/macos-bundle.yml` builds every plug-in and combines them into
`OlAudio-Plugins-<version>-macOS.pkg`: one installer where Customize lists each
plug-in with its VST3 and AU, so people can leave some out. It comes with
`uninstall.command` (removes them all) and `plugins.txt`.

- **Get it:** Actions > "macOS installer (all plug-ins)" > Run workflow, then download
  the `OlAudio-Plugins-macOS` artifact. Leave "plugins" as `all`, or list folder names.
- **Release it:** push a tag such as `v1.0.0`; the installer is attached to a GitHub
  release of that name and its version is `1.0.0`. Otherwise the version is the date.
- It also runs on a push to main that changes `scripts/macos/` or the workflow, and on
  pull requests that do (only three plug-ins there, to test the packaging).
- A plug-in that fails to build is left out with a warning, and the run summary lists it.
- **Ableton presets:** the run builds the preset pack itself (it calls `ableton-presets.yml`),
  so new plug-ins' factory presets are always in it, and it becomes an "Ableton presets" choice.
  If that fails it uses the latest `Ableton-Presets` artifact from main. It installs to
  `/Library/Application Support/OlAudio/Ableton Presets`, and a postinstall script merges
  it into the logged-in user's `~/Music/Ableton/User Library/Presets` (nothing there is
  replaced). With no presets at all, the installer just leaves the choice out.
- New plug-ins are picked up with no changes, as long as they follow the rules above.

Locally: `EXPORT_COMPONENTS=1 scripts/macos/build-plugin.sh <name>` for each plug-in,
copy each `dist/<name>/components` to `components/<name>`, then
`scripts/macos/build-bundle.sh components 1.0.0`.

## Signing and notarization

Without an Apple Developer ID the bundles are ad-hoc signed and the installers unsigned,
so Gatekeeper warns on first install (`scripts/macos/INSTALL-macOS.txt` walks through it).
To sign and notarize, add these repository secrets (Settings > Secrets and variables >
Actions). Nothing else changes; both workflows pick them up.

| Secret | What it is |
|---|---|
| `MACOS_CERTIFICATES_P12` | base64 of one `.p12` holding both the **Developer ID Application** and **Developer ID Installer** certificates with their private keys |
| `MACOS_CERTIFICATES_PASSWORD` | the password you gave that `.p12` when exporting it |
| `APPLE_ID` | the Apple Account email of your developer team |
| `APPLE_APP_PASSWORD` | an app-specific password for that account (account.apple.com > Sign-In and Security > App-Specific Passwords) |
| `APPLE_TEAM_ID` | your 10-character Team ID (developer.apple.com > Account > Membership details) |

How to get the `.p12` (needs a paid Apple Developer Program membership):

1. In Xcode > Settings > Accounts > Manage Certificates, click + and add a
   **Developer ID Application** and a **Developer ID Installer** certificate
   (or create them at developer.apple.com > Certificates).
2. In Keychain Access > My Certificates, select both (expand them to check each has
   a private key), right-click > Export 2 items, save as `.p12` with a password.
3. `base64 -i certs.p12 | pbcopy` and paste that as `MACOS_CERTIFICATES_P12`.

With the secrets set, `import-certs.sh` puts the certificates in a temporary keychain,
`build-plugin.sh` signs each VST3 and AU with the hardened runtime and a secure timestamp,
`build-bundle.sh` signs the installer, and `notarize.sh` sends it to Apple, waits, and
staples the ticket. The per-plug-in `macos` workflow stays ad-hoc signed.

## Ableton notes

- Live can't receive MIDI out of an AU, so MIDI-generating plug-ins (arpeggiators,
  sequencers, chord tools) should be used as VST3 on Mac. They still ship an AU.
- Live scans `/Library/Audio/Plug-Ins/VST3` when "Use VST3 Plug-In System Folders" is on.
