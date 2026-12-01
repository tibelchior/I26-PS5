#!/bin/bash
# In the .NET container: compiles the C# test scene ahead of time. As in step 1, the publish stops after the object
# file (the linker named here does nothing); tools/link-title.sh links it into the title.
set -euo pipefail
export HOME=/tmp/home; mkdir -p $HOME
rm -rf /build/g3; mkdir -p /build/g3
cp -R /work/godot/test-scene-cs /build/g3/src
cd /build/g3/src
dotnet publish Game.csproj -c ExportRelease -r linux-x64 -p:PublishAot=true -p:NativeLib=Static -p:CppCompilerAndLinker=/bin/true \
    -p:CppLibCreator=/bin/true -p:ObjCopyName=true -p:StripSymbols=false -p:LinkerFlavor= -o /build/g3/out > /build/g3/publish.log 2>&1 || true
obj=$(find /build/g3 -name Game.o -path "*native*" | head -1)
test -n "$obj" || { grep -E " error |error :" /build/g3/publish.log | head -20; tail -5 /build/g3/publish.log; exit 1; }
cp "$obj" /build/g3/Game.o
ls -l /build/g3/Game.o
grep -c "warning" /build/g3/publish.log || true
