#!/bin/bash
# In the .NET container: packs the C# test scene as dist/PPSA99797/game.pck.
set -euo pipefail
G=/godot/editor/Godot_v4.7.2-stable_mono_linux_arm64/Godot_v4.7.2-stable_mono_linux.arm64
export HOME=/tmp/home; mkdir -p $HOME /tmp/empty /work/godot/dist/PPSA99797
echo "config_version=5" > /tmp/empty/project.godot
timeout 120 $G --headless --path /tmp/empty --script /work/godot/tools/pack-cs.gd -- \
    /work/godot/dist/PPSA99797/game.pck /work/godot/test-scene-cs 2>&1 | grep "^pack:"
ls -l /work/godot/dist/PPSA99797/game.pck
