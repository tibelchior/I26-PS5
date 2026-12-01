#!/bin/bash
# In the .NET container: a build copy of the game in /build/g4/src (upstream stays as cloned), with the fetched art and
# the PS5 compile settings.
set -euo pipefail
rm -rf /build/g4/src /build/g4/out; mkdir -p /build/g4/src
cd /work/upstream
tar --exclude=.git --exclude=bin --exclude=obj --exclude=.godot -cf - . | tar -xf - -C /build/g4/src
cp -R /work/downloads/game-art/game/ground /work/downloads/game-art/game/vfx /build/g4/src/game/
