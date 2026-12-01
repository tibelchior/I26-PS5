#!/bin/bash
# Packs the built title into dist/I26-PS5-v<version>.zip: the title and the licences, with none of the game's files,
# no saves, fonts, textures or caches.
#   tools/package-release.sh 1.0.0 [built title folder, default godot/dist/PPSA99798]
# Needs Docker and the build volumes (the licence texts are copied from the sources the title was built from).
set -euo pipefail
HERE=$(cd "$(dirname "$0")/.." && pwd)
VERSION=${1:?usage: tools/package-release.sh <version> [title folder]}
TITLE_ID=PPSA99798
SRC=${2:-$HERE/godot/dist/$TITLE_ID}
[ -f "$SRC/eboot.bin" ] && [ -f "$SRC/game.pck" ] || { echo "error: no title in $SRC: see README.md, Building" >&2; exit 1; }
STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
T=$STAGE/$TITLE_ID
mkdir -p "$T/i76" "$T/data/user/tex-menu/fonts" "$T/licenses" "$HERE/dist"
cp "$SRC/eboot.bin" "$SRC/game.pck" "$T/"
cp -R "$SRC/sce_sys" "$SRC/sce_module" "$T/"
cat > "$T/i76/PUT_THE_GAME_FILES_HERE.txt" <<'TXT'
Copy everything inside the "i76" folder of your own Interstate '76 (GOG "Arsenal") into this folder:
I76.ZFS, I76.ZIX, DATABASE.MW2, i76.exe, miss16, miss8, ADDON and the rest.
TXT
cat > "$T/data/user/tex-menu/fonts/OPTIONAL_FONTS.txt" <<'TXT'
Optional, for the original menu lettering: copy impact.ttf, arial.ttf and arialbd.ttf from your own computer here.
Without them the engine's built-in font is used.
TXT
cp "$HERE/LICENSE" "$T/licenses/GPL-3.0.txt"
cp "$HERE/NOTICE.md" "$T/licenses/NOTICE.md"
docker run --rm -v i26ps5-godot:/godot:ro -v i26ps5-build:/build:ro -v dirt2ps5-build-data:/vk:ro -v "$T/licenses":/out \
    i26ps5-dotnet sh -c 'set -e
    G=/godot/src/godot-4.7.2-stable
    cp $G/LICENSE.txt /out/Godot-LICENSE.txt
    cp $G/COPYRIGHT.txt /out/Godot-COPYRIGHT.txt
    cp /build/runtime/LICENSE.TXT /out/dotnet-LICENSE.txt
    cp /build/runtime/THIRD-PARTY-NOTICES.TXT /out/dotnet-THIRD-PARTY-NOTICES.txt
    cp /vk/PS5_Vulkan/.deps/work/radv-src/licenses/MIT /out/Mesa-MIT.txt
    cp /vk/PS5_Vulkan/.deps/work/radv-src/docs/license.rst /out/Mesa-license.rst
    cp /build/nuget/concentus/*/LICENSE /out/Concentus-LICENSE.txt
    cat /build/nuget/litenetlib/*/*.nuspec > /out/LiteNetLib-MIT.nuspec.xml
    cat /build/nuget/yamldotnet/*/*.nuspec > /out/YamlDotNet-MIT.nuspec.xml'
find "$STAGE" -name .DS_Store -delete
# nothing of the game, of this computer's user or from a run may ship
bad=$(cd "$T" && find . -type f \( -iname '*.zfs' -o -iname '*.zix' -o -iname '*.ttf' -o -iname '*.log' -o -iname '*.exe' \
    -o -path './data/*' ! -name OPTIONAL_FONTS.txt -o -path './i76/*' ! -name PUT_THE_GAME_FILES_HERE.txt \
    -o -path './radv-shader-cache/*' \))
[ -z "$bad" ] || { echo "error: files that must not ship:" >&2; echo "$bad" >&2; exit 1; }
OUT=$HERE/dist/I26-PS5-v$VERSION.zip
rm -f "$OUT"
(cd "$STAGE" && zip -qr "$OUT" "$TITLE_ID")
echo "wrote $OUT ($(du -h "$OUT" | cut -f1))"
unzip -l "$OUT" | tail -n +4
