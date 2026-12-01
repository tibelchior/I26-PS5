#!/bin/bash
# ./build.sh engine   compile Godot for the PS5 (stage G1); extra arguments go to SCons
# ./build.sh title    link and sign godot/dist/PPSA99797
# ./build.sh scene    pack the G2 GDScript test scene as dist/PPSA99797/game.pck
# ./build.sh csharp   compile the C# test scene ahead of time (needed by title)
# ./build.sh scene-cs pack the C# test scene as dist/PPSA99797/game.pck
# I26 itself: engine, game-cs, game-title, game-pack, game-data (GAME=... the i76 folder), giving dist/PPSA99798
set -euo pipefail
cd "$(dirname "$0")"
case ${1:-} in
engine)
    shift
    docker run --rm -v dirt2ps5-build-data:/build:ro -v i26ps5-godot:/godot -v "$PWD":/work:ro dirt2ps5-build:latest \
        bash /work/tools/build-engine.sh "$@" ;;
title)
    docker run --rm -v dirt2ps5-build-data:/build:ro -v i26ps5-godot:/godot -v i26ps5-build:/i26:ro -v "$PWD/..":/work dirt2ps5-build:latest \
        bash /work/godot/tools/link-title.sh ;;
game-title)
    docker run --rm -v dirt2ps5-build-data:/build:ro -v i26ps5-godot:/godot -v i26ps5-build:/i26:ro -v "$PWD/..":/work dirt2ps5-build:latest bash /work/godot/tools/link-title.sh game ;;
game-cs)
    run() { docker run --rm -v i26ps5-godot:/godot -v i26ps5-build:/build -v "$PWD/..":/work:ro "$@"; }
    run i26ps5-dotnet bash /work/godot/game/prepare.sh
    run dirt2ps5-build:latest python3 -I /work/godot/game/patch.py /build/g4/src
    run i26ps5-dotnet bash /work/godot/game/compile.sh ;;
scene)
    docker run --rm -v i26ps5-godot:/godot -v "$PWD/..":/work i26ps5-dotnet bash /work/godot/tools/export-scene.sh ;;
csharp)
    docker run --rm -v i26ps5-godot:/godot -v i26ps5-build:/build -v "$PWD/..":/work:ro i26ps5-dotnet bash /work/godot/tools/build-cs.sh ;;
scene-cs)
    docker run --rm -v i26ps5-godot:/godot -v "$PWD/..":/work i26ps5-dotnet bash /work/godot/tools/export-cs.sh ;;
game-pack)
    docker run --rm -v i26ps5-godot:/godot -v i26ps5-build:/build -v "$PWD/..":/work i26ps5-dotnet bash /work/godot/game/pack.sh ;;
game-data)
    from=${GAME:-"../../../pc-source/Interstate-76/Interstate 76 Arsenal (GOG Files)/i76"}
    mkdir -p dist/PPSA99798/data
    rm -rf dist/PPSA99798/i76
    cp -R "$from" dist/PPSA99798/i76
    du -sh dist/PPSA99798/i76 dist/PPSA99798 ;;
*)
    sed -n 2,7p "$0"; exit 1 ;;
esac
