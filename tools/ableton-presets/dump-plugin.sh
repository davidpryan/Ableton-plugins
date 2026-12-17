#!/usr/bin/env bash
# dump-plugin.sh <plugin-folder> <dumper-binary> <out-dir>
# Builds plugins/<plugin-folder> as a Release VST3, then writes
#   <out-dir>/<plugin-folder>.json            (every factory program's VST3 state)
#   <out-dir>/<plugin-folder>.moduleinfo.json (the bundle's class IDs)
set -euo pipefail

name="$1"; dumper="$(realpath "$2")"; out="$(realpath -m "$3")"
src="plugins/$name"
build="build/$name"
mkdir -p "$out"

target=$(sed -nE 's/^[[:space:]]*juce_add_plugin[[:space:]]*\([[:space:]]*([A-Za-z0-9_]+).*/\1/p' "$src/CMakeLists.txt" | head -n1)
if [ -z "$target" ]; then echo "No juce_add_plugin in $src/CMakeLists.txt" >&2; exit 1; fi

cmake -S "$src" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$build" --target "${target}_VST3" --parallel

vst3=$(find -H "$build" -type d -name "*.vst3" -path "*VST3*" | head -n1)
if [ -z "$vst3" ]; then echo "No .vst3 bundle built for $name" >&2; exit 1; fi
echo "VST3: $vst3"

info="$vst3/Contents/Resources/moduleinfo.json"
[ -f "$info" ] || info="$vst3/Contents/moduleinfo.json"
cp "$info" "$out/$name.moduleinfo.json"

xvfb-run -a "$dumper" "$vst3" "$out/$name.json"
