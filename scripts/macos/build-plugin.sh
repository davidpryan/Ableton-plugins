#!/usr/bin/env bash
# Build, validate and package one plug-in for macOS.
#
#   scripts/macos/build-plugin.sh <plugin-dir-name> [extra cmake args...]
#   e.g. scripts/macos/build-plugin.sh formant-space
#
# Produces, in dist/<plugin>/:
#   <Product>-<version>-macOS.pkg   installer (VST3 + AU into /Library/Audio/Plug-Ins)
#   <Product>-<version>-macOS.zip   the raw bundles plus INSTALL-macOS.txt
#
# What it does:
#   1. Configures the plug-in as a universal binary (arm64 + x86_64, macOS 11+).
#   2. Builds the <Target>_VST3 and <Target>_AU targets (AU needs "AU" in FORMATS).
#   3. Checks both architectures are present and ad-hoc signs the bundles
#      (Apple Silicon refuses to load unsigned code; ad-hoc is enough for that).
#   4. Runs auval on the AU and pluginval on both formats (skip with SKIP_VALIDATION=1).
#   5. Builds an unsigned .pkg and a .zip.
#
# Env: BUILD_DIR (default build-macos/<plugin>), PLUGINVAL (path to the pluginval binary;
#      downloaded if unset), PLUGINVAL_STRICTNESS (default 5), SKIP_VALIDATION=1.
set -euo pipefail

PLUGIN="${1:?usage: build-plugin.sh <plugin-dir-name> [cmake args...]}"
shift || true
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SRC="$ROOT/plugins/$PLUGIN"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-macos/$PLUGIN}"
DIST="$ROOT/dist/$PLUGIN"
STRICTNESS="${PLUGINVAL_STRICTNESS:-5}"

[ -f "$SRC/CMakeLists.txt" ] || { echo "No CMakeLists.txt in $SRC"; exit 1; }

note() { echo; echo "==> $*"; }
warn() { if [ -n "${GITHUB_ACTIONS:-}" ]; then echo "::warning::$*"; else echo "WARNING: $*"; fi; }

# ---------------------------------------------------------------- plug-in info from CMakeLists.txt
TARGET="$(grep -oE 'juce_add_plugin\([[:space:]]*[A-Za-z0-9_]+' "$SRC/CMakeLists.txt" | head -n1 | sed -E 's/.*\([[:space:]]*//')"
[ -n "$TARGET" ] || { echo "Could not find juce_add_plugin(<Target>) in $SRC/CMakeLists.txt"; exit 1; }
VERSION="$(grep -oE 'project\([^)]*VERSION[[:space:]]+[0-9.]+' "$SRC/CMakeLists.txt" | head -n1 | grep -oE '[0-9]+(\.[0-9]+)*$' || true)"
VERSION="${VERSION:-1.0.0}"
WANT_AU=1
if ! awk '/juce_add_plugin\(/,/\)/' "$SRC/CMakeLists.txt" | grep -E 'FORMATS' | grep -qw AU; then
    WANT_AU=0
    warn "$PLUGIN: FORMATS has no AU, so only the VST3 is built. Add AU to FORMATS in juce_add_plugin (it is ignored on Windows/Linux)."
fi
echo "Plug-in: $PLUGIN  target: $TARGET  version: $VERSION  AU: $WANT_AU"

# ---------------------------------------------------------------- configure + build
note "Configure (universal arm64 + x86_64, macOS 11.0+)"
cmake -S "$SRC" -B "$BUILD_DIR" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
    -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 \
    "$@"

TARGETS=("${TARGET}_VST3")
[ "$WANT_AU" = 1 ] && TARGETS+=("${TARGET}_AU")
note "Build ${TARGETS[*]}"
cmake --build "$BUILD_DIR" --config Release --target "${TARGETS[@]}" --parallel "$(sysctl -n hw.ncpu)"

ART="$BUILD_DIR/${TARGET}_artefacts"
VST3="$(find "$ART" -type d -name '*.vst3' -path '*/VST3/*' -prune | head -n1)"
[ -n "$VST3" ] || { echo "No .vst3 bundle found under $ART"; exit 1; }
PRODUCT="$(basename "$VST3" .vst3)"
AU=""
if [ "$WANT_AU" = 1 ]; then
    AU="$(find "$ART" -type d -name '*.component' -prune | head -n1)"
    [ -n "$AU" ] || { echo "No .component bundle found under $ART"; exit 1; }
fi
echo "VST3: $VST3"
[ -n "$AU" ] && echo "AU:   $AU"

# ---------------------------------------------------------------- architectures + ad-hoc signature
note "Check architectures and ad-hoc sign"
for B in "$VST3" ${AU:+"$AU"}; do
    BIN="$B/Contents/MacOS/$(defaults read "$B/Contents/Info.plist" CFBundleExecutable)"
    ARCHS="$(lipo -archs "$BIN")"
    echo "$(basename "$B"): $ARCHS"
    for A in arm64 x86_64; do
        echo "$ARCHS" | grep -qw "$A" || { echo "$(basename "$B") is missing $A"; exit 1; }
    done
    codesign --force --deep --sign - "$B"
    codesign --verify --deep --strict "$B"
done

# ---------------------------------------------------------------- validation
if [ "${SKIP_VALIDATION:-0}" != 1 ]; then
    if [ -z "${PLUGINVAL:-}" ]; then
        note "Download pluginval"
        PV_DIR="$ROOT/build-macos/pluginval"
        if [ ! -x "$PV_DIR/pluginval.app/Contents/MacOS/pluginval" ]; then
            mkdir -p "$PV_DIR"
            curl -fsSL https://github.com/Tracktion/pluginval/releases/latest/download/pluginval_macOS.zip -o "$PV_DIR/pluginval.zip"
            ditto -x -k "$PV_DIR/pluginval.zip" "$PV_DIR"
        fi
        PLUGINVAL="$PV_DIR/pluginval.app/Contents/MacOS/pluginval"
    fi

    note "pluginval VST3 (strictness $STRICTNESS)"
    "$PLUGINVAL" --strictness-level "$STRICTNESS" --validate-in-process --timeout-ms 300000 "$VST3"

    if [ -n "$AU" ]; then
        # AUs are found through the system registry, so install into the user's Components folder.
        COMP_DIR="$HOME/Library/Audio/Plug-Ins/Components"
        mkdir -p "$COMP_DIR"
        rm -rf "$COMP_DIR/$(basename "$AU")"
        cp -R "$AU" "$COMP_DIR/"
        INSTALLED_AU="$COMP_DIR/$(basename "$AU")"
        killall -9 AudioComponentRegistrar 2>/dev/null || true
        sleep 2

        PL="$INSTALLED_AU/Contents/Info.plist"
        TYPE="$(plutil -extract AudioComponents.0.type raw -o - "$PL")"
        SUBT="$(plutil -extract AudioComponents.0.subtype raw -o - "$PL")"
        MANU="$(plutil -extract AudioComponents.0.manufacturer raw -o - "$PL")"

        note "auval -strict $TYPE $SUBT $MANU"
        ok=0
        for i in 1 2 3; do
            if auval -strict -v "$TYPE" "$SUBT" "$MANU"; then ok=1; break; fi
            echo "auval attempt $i failed; re-registering and retrying"
            killall -9 AudioComponentRegistrar 2>/dev/null || true
            sleep 5
        done
        [ "$ok" = 1 ] || { echo "auval failed"; exit 1; }

        note "pluginval AU (strictness $STRICTNESS)"
        "$PLUGINVAL" --strictness-level "$STRICTNESS" --validate-in-process --timeout-ms 300000 "$INSTALLED_AU"
    fi
else
    warn "SKIP_VALIDATION=1: auval and pluginval were not run"
fi

# ---------------------------------------------------------------- package
note "Package"
rm -rf "$DIST" "$BUILD_DIR/pkg"
mkdir -p "$DIST" "$BUILD_DIR/pkg"
SLUG="$(echo "$PRODUCT" | tr -cd '[:alnum:]')"
ID_BASE="com.olaudio.$(echo "$SLUG" | tr '[:upper:]' '[:lower:]')"

make_component_pkg() {   # <bundle> <install-location> <id> <out.pkg>
    local bundle="$1" loc="$2" id="$3" out="$4"
    local stage="$BUILD_DIR/pkg/stage-$(basename "$out" .pkg)"
    mkdir -p "$stage"
    ditto "$bundle" "$stage/$(basename "$bundle")"
    # Without this, Installer "relocates" the bundle to any other copy it finds on disk.
    pkgbuild --analyze --root "$stage" "$stage.plist" >/dev/null
    plutil -replace 0.BundleIsRelocatable -bool NO "$stage.plist"
    pkgbuild --root "$stage" --component-plist "$stage.plist" --identifier "$id" \
        --version "$VERSION" --install-location "$loc" "$out"
}

PKGS=()
make_component_pkg "$VST3" /Library/Audio/Plug-Ins/VST3 "$ID_BASE.vst3" "$BUILD_DIR/pkg/vst3.pkg"
PKGS+=(--package "$BUILD_DIR/pkg/vst3.pkg")
if [ -n "$AU" ]; then
    make_component_pkg "$AU" /Library/Audio/Plug-Ins/Components "$ID_BASE.au" "$BUILD_DIR/pkg/au.pkg"
    PKGS+=(--package "$BUILD_DIR/pkg/au.pkg")
fi

productbuild --synthesize "${PKGS[@]}" "$BUILD_DIR/pkg/dist.xml"
# Title shown in Installer.
sed -i '' "s#<installer-gui-script minSpecVersion=\"[0-9]*\">#&<title>$PRODUCT $VERSION</title>#" "$BUILD_DIR/pkg/dist.xml"
productbuild --distribution "$BUILD_DIR/pkg/dist.xml" --package-path "$BUILD_DIR/pkg" \
    "$DIST/$SLUG-$VERSION-macOS.pkg"

ZIPSTAGE="$BUILD_DIR/pkg/zip/$PRODUCT"
mkdir -p "$ZIPSTAGE"
ditto "$VST3" "$ZIPSTAGE/$(basename "$VST3")"
[ -n "$AU" ] && ditto "$AU" "$ZIPSTAGE/$(basename "$AU")"
cp "$ROOT/scripts/macos/INSTALL-macOS.txt" "$ZIPSTAGE/"
cp "$ROOT/scripts/macos/INSTALL-macOS.txt" "$DIST/"
(cd "$BUILD_DIR/pkg/zip" && ditto -c -k --keepParent "$PRODUCT" "$DIST/$SLUG-$VERSION-macOS.zip")

note "Done"
ls -la "$DIST"
