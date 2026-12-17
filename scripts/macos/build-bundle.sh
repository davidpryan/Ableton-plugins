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
set -euo pipefail
COMP_ROOT="$(cd "${1:?usage: build-bundle.sh <components-root> <version> [out-dir]}" && pwd)"
VERSION="${2:?version}"
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="${3:-$ROOT/dist/bundle}"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

mkdir -p "$OUT" "$WORK/pkgs"
python3 "$ROOT/scripts/macos/make-distribution.py" "$COMP_ROOT" "$ROOT" "$VERSION" "$WORK"
# All component packages in one flat folder for --package-path.
find "$COMP_ROOT" -name '*.pkg' -exec cp {} "$WORK/pkgs/" \;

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
