#!/bin/bash
# ./build.sh test     the test on this computer (.NET in Docker): writes dist/reference.log
# ./build.sh runtime  the PS5 half of the .NET runtime (needs the dotnet/runtime clone, see README.md)
# ./build.sh title    compile the C#, link and sign dist/PPSA99796
# ./build.sh package  copy the game files next to the title
set -euo pipefail
cd "$(dirname "$0")"
GAME=${GAME:-"../../pc-source/Interstate-76/Interstate 76 Arsenal (GOG Files)/i76"}
GAME=$(cd "$GAME" && pwd)
dotnet_run() {
    docker image inspect i26ps5-dotnet > /dev/null 2>&1 || docker build -q -t i26ps5-dotnet docker > /dev/null
    docker run --rm -v i26ps5-build:/build -v "$PWD":/src -v "$GAME":/game:ro i26ps5-dotnet sh -c "$1"
}
case ${1:-} in
test)
    mkdir -p dist
    dotnet_run 'set -e
        dotnet publish /src/simtest/SimTest.csproj -c Release -r linux-$(dpkg --print-architecture | sed s/amd64/x64/) \
            -p:PublishAot=true -p:UseArtifactsOutput=true -p:ArtifactsPath=/build/aot -o /build/aot-out > /build/aot.log
        /build/aot-out/simtest /game /src/dist/reference.log t01 60' ;;
runtime)
    bash runtime-ps5/run.sh ;;
title)
    # compiled for x86-64 only; the linker named here does nothing, so the publish ends in an error after the object
    dotnet_run 'rm -f /build/x64/obj/SimTest/release_linux-x64/native/simtest.o
        dotnet publish /src/simtest/SimTest.csproj -c Release -r linux-x64 -p:PublishAot=true -p:UseArtifactsOutput=true \
            -p:ArtifactsPath=/build/x64 -p:CppCompilerAndLinker=/bin/true -p:ObjCopyName=true -p:StripSymbols=false \
            -p:LinkerFlavor= -o /build/x64-out > /build/x64.log 2>&1
        test -f /build/x64/obj/SimTest/release_linux-x64/native/simtest.o || { grep " error " /build/x64.log; exit 1; }'
    bash tools/link.sh ;;
package)
    mkdir -p dist/PPSA99796/i76
    for f in I76.ZFS I76.ZIX DATABASE.MW2 i76.exe miss16 miss8 ADDON; do cp -R "$GAME/$f" dist/PPSA99796/i76/; done
    du -sh dist/PPSA99796 ;;
*)
    sed -n 2,5p "$0"; exit 1 ;;
esac
