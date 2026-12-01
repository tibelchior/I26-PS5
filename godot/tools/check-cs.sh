#!/bin/bash
# In the .NET container: builds the C# test scene normally and runs it in the editor without a screen.
set -euo pipefail
G=/godot/editor/Godot_v4.7.2-stable_mono_linux_arm64/Godot_v4.7.2-stable_mono_linux.arm64
export HOME=/tmp/home; mkdir -p $HOME
rm -rf /tmp/cs; cp -R /work/godot/test-scene-cs /tmp/cs
cd /tmp/cs
dotnet build Game.csproj -c Debug > /tmp/build.log 2>&1 || { grep -E "error|warn" /tmp/build.log | head -20; exit 1; }
timeout 200 $G --headless --path /tmp/cs --fixed-fps 60 2>&1 | grep -vi "fontconfig\|^$" | tail -40
