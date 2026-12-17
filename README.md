# Ableton plug-ins

A JUCE monorepo of VST3 plug-ins for Ableton Live; each plug-in lives in plugins/<name>.

## macOS

Every plug-in also builds for macOS (universal VST3 + AU, with a .pkg installer) through
the shared `macos` workflow. See [docs/macos.md](docs/macos.md) before adding a plug-in,
and [scripts/macos/INSTALL-macOS.txt](scripts/macos/INSTALL-macOS.txt) for installing.

All plug-ins also come as one Mac installer from the `macOS installer (all plug-ins)`
workflow; see [docs/macos.md](docs/macos.md#all-plug-ins-in-one-installer).
