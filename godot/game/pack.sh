#!/bin/bash
# In the .NET container: what the game's release script does, on the computer. Bakes the compressed ground materials
# (the console's engine has no texture compressor), imports the art and packs everything as dist/PPSA99798/game.pck.
set -euo pipefail
G=/godot/editor/Godot_v4.7.2-stable_mono_linux_arm64/Godot_v4.7.2-stable_mono_linux.arm64
export HOME=/tmp/home; mkdir -p $HOME
L=/build/g4/pack; rm -rf $L; mkdir -p $L
quiet() { grep -vi "fontconfig" || true; }

echo "== editor build of the game"
cp -R /build/g4/src $L/dev
rm -rf $L/dev/game/.godot
(cd $L/dev/game && dotnet build I76.Game.csproj -c Debug > $L/build.log 2>&1) || { grep -E " error " $L/build.log | head; exit 1; }
echo "== bake ground materials"
timeout 600 $G --headless --path $L/dev/game --import > $L/import-dev.log 2>&1 || true
timeout 900 $G --headless --path $L/dev/game -- --bake-ground-pack $L/dev/game/ground/pack.bin > $L/bake.log 2>&1 || { tail -20 $L/bake.log; }
quiet < $L/bake.log | tail -6
ls -l $L/dev/game/ground/pack.bin

echo "== import and pack"
# without the C# project files the editor packs the scripts as plain files and does not build them
cp -R $L/dev/game $L/release
rm -rf $L/release/.godot $L/release/*.csproj $L/release/*.sln $L/release/bin $L/release/obj
# import desktop texture formats (the computer here is ARM and would pick its own, which the PS5 cannot read)
grep -q '^\[rendering\]' $L/release/project.godot
sed -i '/^\[rendering\]/a textures/vram_compression/import_s3tc_bptc=true\ntextures/vram_compression/import_etc2_astc=false' $L/release/project.godot
cat > $L/release/export_presets.cfg <<'PRESET'
[preset.0]

name="PS5"
platform="Linux"
runnable=true
custom_features=""
export_filter="all_resources"
include_filter="ground/pack.bin"
exclude_filter="*.md,*.txt,export_presets.cfg"
export_path="game.pck"

[preset.0.options]

texture_format/s3tc_bptc=true
texture_format/etc2_astc=false
binary_format/architecture="x86_64"
PRESET
timeout 600 $G --headless --path $L/release --import > $L/import.log 2>&1 || { tail -20 $L/import.log; exit 1; }
mkdir -p /work/godot/dist/PPSA99798
timeout 600 $G --headless --path $L/release --export-pack PS5 /work/godot/dist/PPSA99798/game.pck > $L/export.log 2>&1 || { tail -20 $L/export.log; exit 1; }
quiet < $L/export.log | grep -E "ERROR|WARNING" | grep -v "C# file\|no solution file" | sort | uniq -c | head -10 || true
ls -l /work/godot/dist/PPSA99798/game.pck
echo "== textures in the pack: $(grep -ac "\.bptc\.ctex" /work/godot/dist/PPSA99798/game.pck) lines name a BPTC texture"
