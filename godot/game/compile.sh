#!/bin/bash
# In the .NET container: compiles the game ahead of time. As in the earlier stages the publish stops after the object
# file (the linker named here does nothing); tools/link-title.sh links it into the title.
set -euo pipefail
export HOME=/tmp/home; mkdir -p $HOME
cd /build/g4/src/game
dotnet publish I76.Game.csproj -c ExportRelease -r linux-x64 -p:PublishAot=true -p:NativeLib=Static -p:CppCompilerAndLinker=/bin/true \
    -p:CppLibCreator=/bin/true -p:ObjCopyName=true -p:StripSymbols=false -p:LinkerFlavor= -o /build/g4/out > /build/g4/publish.log 2>&1 || true
obj=$(find /build/g4/src -name "I76.Game.o" -path "*native*" | head -1)
test -n "$obj" || { grep -E "error" /build/g4/publish.log | sort -u | head -30; tail -5 /build/g4/publish.log; exit 1; }
cp "$obj" /build/g4/Game.o
ls -l /build/g4/Game.o
echo "warnings: $(grep -c ' warning ' /build/g4/publish.log || true)"
