#!/bin/bash
# In the .NET container (the editor is the C# edition): runs the test scene's script without a screen, then packs it with the Godot editor.
set -euo pipefail
G=/godot/editor/Godot_v4.7.2-stable_mono_linux_arm64/Godot_v4.7.2-stable_mono_linux.arm64
export HOME=/tmp/home; mkdir -p $HOME
rm -rf /tmp/scene; cp -R /work/godot/test-scene /tmp/scene
echo "== script check (no renderer)"
timeout 60 $G --headless --path /tmp/scene --quit-after 90 2>&1 | grep -v "^$" | head -20
echo "== pack"
mkdir -p /work/godot/dist/PPSA99797
timeout 120 $G --headless --path /tmp/scene --export-pack pck /work/godot/dist/PPSA99797/game.pck 2>&1 | grep -iE "error|warn" | head -10 || true
ls -l /work/godot/dist/PPSA99797/game.pck
