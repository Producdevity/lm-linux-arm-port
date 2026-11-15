#!/bin/bash
# Builds the PortMaster port folder and an installable luigismansion.zip from an aarch64 build
# directory (the translating `luigi` target).
# The committed packaging/ports/luigismansion/luigismansion/programs.list ships as
# luigismansion/programs.list; the first launch builds those shaders behind a progress bar.
# PROGRAM_LIST replaces it with another list.
# GC_RECOMP_VERSION names gc-recomp in VERSION when its source is not a git checkout.
# Usage: [PROGRAM_LIST=FILE] tools/package-portmaster.sh BUILD_DIR OUTPUT_DIR
set -euo pipefail

if [ $# -ne 2 ]; then
    echo "usage: [PROGRAM_LIST=FILE] $0 BUILD_DIR OUTPUT_DIR" >&2
    exit 2
fi
if [ -n "${PROGRAM_LIST:-}" ] && ! head -1 "$PROGRAM_LIST" | grep -qx '# starlet program list 1'; then
    echo "PROGRAM_LIST is not a Starlet program list: $PROGRAM_LIST" >&2
    exit 1
fi
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(cd "$1" && pwd)
mkdir -p "$2"
out=$(cd "$2" && pwd)
[ -f "$build/luigi" ] || { echo "missing $build/luigi; build the luigi target" >&2; exit 1; }
strip=$(sed -n 's/^CMAKE_STRIP:FILEPATH=//p' "$build/CMakeCache.txt")
recomp=$(sed -n 's/^GC_RECOMP_DIR:PATH=//p' "$build/CMakeCache.txt")
port="$out/luigismansion"

rm -rf "$port" "$out/luigismansion.zip"
# The catalogue images are device captures of the game, kept out of the repository.
for image in screenshot.jpg cover.jpg; do
    [ -f "$root/packaging/ports/luigismansion/$image" ] || { echo "missing packaging/ports/luigismansion/$image (640x480 JPEG from a device capture)" >&2; exit 1; }
done
cp -R "$root/packaging/ports/luigismansion" "$port"
mkdir -p "$port/luigismansion/gamefiles"
"$strip" -o "$port/luigismansion/luigi.aarch64" "$build/luigi"
mkdir "$port/luigismansion/licenses"
starlet=$(sed -n 's/^GC_STARLET_DIR:PATH=//p' "$build/CMakeCache.txt")
cp "$root/LICENSE" "$port/luigismansion/licenses/LICENSE.luigismansion.txt"
cp "$recomp/LICENSE" "$port/luigismansion/licenses/LICENSE.gc-recomp.txt"
cp "$starlet/LICENSE" "$port/luigismansion/licenses/LICENSE.starlet.txt"
cp "$starlet/third_party/zstd/LICENSE" "$port/luigismansion/licenses/LICENSE.zstd.txt"
cp "$root/config/LICENSE.yasiki.txt" "$port/luigismansion/licenses/LICENSE.yasiki.txt"
[ -z "${PROGRAM_LIST:-}" ] || cp "$PROGRAM_LIST" "$port/luigismansion/programs.list"
cp "$root/config/GLME01.symbols.txt" "$root/config/GLME01.cfg" "$port/luigismansion/"
echo "Place your disc image (.iso, .gcm or .rvz) in this folder." > "$port/luigismansion/gamefiles/README.txt"
# The commits the package was built from, so a log names it.
echo "luigismansion $(git -C "$root" rev-parse --short HEAD)$(git -C "$root" diff --quiet HEAD || echo +), gc-recomp ${GC_RECOMP_VERSION:-$(git -C "$recomp" rev-parse --short HEAD)$(git -C "$recomp" diff --quiet HEAD || echo +)}" > "$port/luigismansion/VERSION"

# PortMaster's release zips keep the launcher at the root and move the catalogue
# files and images into the port folder, with the README renamed after the port.
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
cp "$port/Luigis Mansion.sh" "$stage/"
cp -R "$port/luigismansion" "$stage/luigismansion"
cp "$port/port.json" "$port/gameinfo.xml" "$port/screenshot.jpg" "$port/cover.jpg" "$stage/luigismansion/"
cp "$port/README.md" "$stage/luigismansion/luigismansion.md"
(cd "$stage" && COPYFILE_DISABLE=1 zip -qrX9 "$out/luigismansion.zip" "Luigis Mansion.sh" luigismansion)
echo "$port"
echo "$out/luigismansion.zip"
