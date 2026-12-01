#!/bin/bash
# Packs dist/I26-PS5-v<version>-private.zip: the title, the shader caches and the menu fonts, so that another console of
# yours starts without compiling them again. None of the game's files. No logs, test files, settings, saves or textures.
# FOR YOUR OWN USE: the fonts come from your computer and are not yours to share (the shareable zip is
# tools/package-release.sh).
#   tools/package-private.sh 1.0.0 [title folder with the caches copied back from the console]
set -euo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
VERSION=${1:?usage: tools/package-private.sh <version> [title folder]}
TITLE_ID=PPSA99798
SRC=${2:-$HERE/godot/dist/$TITLE_ID}
[ -f "$SRC/eboot.bin" ] && [ -f "$SRC/game.pck" ] || { echo "error: no title in $SRC: see README.md, Building" >&2; exit 1; }
for d in radv-shader-cache data/user/shader_cache data/user/vulkan data/user/tex-menu/fonts; do
    [ -d "$SRC/$d" ] || { echo "error: $SRC/$d is missing: copy it from the console (fonts: from your computer)" >&2; exit 1; }
done
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
T=$STAGE/$TITLE_ID
mkdir -p "$T/i76" "$T/data/user" "$HERE/dist"
cp "$SRC/eboot.bin" "$SRC/game.pck" "$T/"
cp -R "$SRC/sce_sys" "$SRC/sce_module" "$SRC/radv-shader-cache" "$T/"
cp -R "$SRC/data/user/shader_cache" "$SRC/data/user/vulkan" "$SRC/data/user/tex-menu" "$T/data/user/"
cat > "$T/i76/PUT_THE_GAME_FILES_HERE.txt" <<'TXT'
Copy everything inside the "i76" folder of your own Interstate '76 (GOG "Arsenal") into this folder:
I76.ZFS, I76.ZIX, DATABASE.MW2, i76.exe, miss16, miss8, ADDON and the rest.
TXT
find "$STAGE" -name .DS_Store -delete
OUT=$HERE/dist/I26-PS5-v$VERSION-private.zip
rm -f "$OUT"
(cd "$STAGE" && zip -qr "$OUT" "$TITLE_ID")
echo "wrote $OUT ($(du -h "$OUT" | cut -f1))"
unzip -l "$OUT" | tail -n +4 | awk '{ print $4 }' | cut -d/ -f1-4 | sort | uniq -c
