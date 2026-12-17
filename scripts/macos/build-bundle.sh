#!/usr/bin/env bash
# Combine every plug-in into one macOS installer.
#
#   scripts/macos/build-bundle.sh <components-root> <version> [out-dir]
#
# <components-root> has one folder per plug-in holding what
# "EXPORT_COMPONENTS=1 scripts/macos/build-plugin.sh <plugin>" leaves in dist/<plugin>/components
# (meta.env and the VST3/AU component .pkgs). Produces, in out-dir (default dist/bundle):
#   OlAudio-Plugins-<version>-macOS.pkg   one installer with a choice per plug-in and format,
#                                         signed with MACOS_INSTALLER_IDENTITY when set
#   uninstall.command, plugins.txt, INSTALL-macOS.txt
# Notarize afterwards with scripts/macos/notarize.sh.
#
# PRESETS_DIR (optional): the "Ableton-Presets" artifact of .github/workflows/ableton-presets.yml
# (a folder with "OlAudio Presets/Presets/..."). When set, the installer gets an "Ableton presets"
# choice that keeps a copy in /Library/Application Support/OlAudio/Ableton Presets and merges
# the presets into the logged-in user's ~/Music/Ableton/User Library.
set -euo pipefail
COMP_ROOT="$(cd "${1:?usage: build-bundle.sh <components-root> <version> [out-dir]}" && pwd)"
VERSION="${2:?version}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="${3:-$ROOT/dist/bundle}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

mkdir -p "$OUT" "$WORK/pkgs"
# All component packages in one flat folder for --package-path.
find "$COMP_ROOT" -name '*.pkg' -exec cp {} "$WORK/pkgs/" \;

if [ -n "${PRESETS_DIR:-}" ]; then
    PRESETS_SRC="$(find "$PRESETS_DIR" -maxdepth 3 -type d -name Presets | head -n1)"
    [ -n "$PRESETS_SRC" ] || { echo "No Presets folder under $PRESETS_DIR"; exit 1; }
    PACK="$(dirname "$PRESETS_SRC")"
    N="$(find "$PRESETS_SRC" -name '*.adv' | wc -l | tr -d ' ')"
    echo "Ableton presets: $N from $PACK"
    mkdir -p "$WORK/presets-root" "$WORK/presets-scripts"
    ditto "$PACK" "$WORK/presets-root"
    cp "$ROOT/scripts/macos/presets-postinstall.sh" "$WORK/presets-scripts/postinstall"
    chmod 755 "$WORK/presets-scripts/postinstall"
    pkgbuild --root "$WORK/presets-root" --scripts "$WORK/presets-scripts" \
        --identifier com.olaudio.abletonpresets --version "$VERSION" \
        --install-location "/Library/Application Support/OlAudio/Ableton Presets" \
        "$WORK/pkgs/AbletonPresets.pkg"
    export BUNDLE_PRESETS_PKG=AbletonPresets.pkg BUNDLE_PRESETS_COUNT="$N"
fi
python3 "$ROOT/scripts/macos/make-distribution.py" "$COMP_ROOT" "$ROOT" "$VERSION" "$WORK"

PKG="$OUT/OlAudio-Plugins-$VERSION-macOS.pkg"
SIGN=()
if [ -n "${MACOS_INSTALLER_IDENTITY:-}" ]; then
    SIGN=(--sign "$MACOS_INSTALLER_IDENTITY" --timestamp)
else
    if [ -n "${GITHUB_ACTIONS:-}" ]; then echo "::warning::MACOS_INSTALLER_IDENTITY is not set: the installer is unsigned."; fi
fi
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/resources" \
    --package-path "$WORK/pkgs" --identifier com.olaudio.plugins --version "$VERSION" \
    ${SIGN[@]+"${SIGN[@]}"} "$PKG"

cp "$WORK/uninstall.command" "$WORK/plugins.txt" "$OUT/"
cp "$ROOT/scripts/macos/INSTALL-macOS.txt" "$OUT/"
pkgutil --check-signature "$PKG" || true
echo "Built $PKG ($(du -h "$PKG" | cut -f1))"
