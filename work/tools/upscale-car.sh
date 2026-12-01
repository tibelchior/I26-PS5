#!/bin/bash
# Makes the 4x HD pack of the player's car again: ./work/tools/upscale-car.sh [OUTPUT_FOLDER] (default work/textures-new,
# which must not exist). Takes about six minutes. Needs Docker (image i26ps5-dotnet), the GOG files (GAME=... the i76
# folder) and Real-ESRGAN in work/realesrgan/x (realesrgan-ncnn-vulkan-20220424-macos.zip, github.com/xinntao/Real-ESRGAN,
# release v0.2.5.0, unpacked there). Which textures: WANTED in pack.py. The result, OUTPUT_FOLDER/tex-world-4x, goes to
# data/user/ on the console. It is made from the game's art: for your own use.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
out=${1:-$root/work/textures-new}
game=$(cd "${GAME:-$root/../../pc-source/Interstate-76/Interstate 76 Arsenal (GOG Files)/i76}" && pwd)
esrgan=$root/work/realesrgan/x
test -x "$esrgan/realesrgan-ncnn-vulkan" || { echo "no Real-ESRGAN in $esrgan"; exit 1; }
test ! -e "$out" || { echo "$out already exists"; exit 1; }
mkdir -p "$out"; out=$(cd "$out" && pwd)

echo "== exporting the game's textures"
docker run --rm -v i26ps5-build:/build -v "$root/upstream":/up:ro -v "$out":/out -v "$game":/install:ro i26ps5-dotnet bash -c '
    set -e; export HOME=/tmp/h NUGET_PACKAGES=/build/nuget; mkdir -p $HOME /build/cli/src; rm -rf /build/cli/src/*
    cd /up; tar --exclude=bin --exclude=obj -cf - Directory.Build.props NuGet.config global.json src tools/I76.Cli | tar -xf - -C /build/cli/src
    cd /build/cli/src/tools/I76.Cli; dotnet publish -c Release -o /build/cli/out > /build/cli/log 2>&1 || { grep error /build/cli/log | head; exit 1; }
    dotnet "$(ls /build/cli/out/*.runtimeconfig.json | sed s/runtimeconfig.json/dll/)" --install /install export-textures /out/all'

echo "== preparing"
python3 -I "$root/work/tools/pack.py" prepare "$out"
mkdir "$out/up-x4" "$out/mask-x4"
echo "== upscaling colour, then outlines"
for pair in car-in:up-x4 car-mask:mask-x4; do
    "$esrgan/realesrgan-ncnn-vulkan" -i "$out/${pair%:*}" -o "$out/${pair#*:}" -m "$esrgan/models" -n realesrgan-x4plus -s 4 -f png \
        > "$out/${pair#*:}.log" 2>&1 || { tail -5 "$out/${pair#*:}.log"; exit 1; }
done
echo "== joining"
python3 -I "$root/work/tools/pack.py" finish "$out"
echo "done: $out/tex-world-4x"
