#!/bin/bash
# In the PS5 build container: SDK volume at /build (read only), Godot volume at /godot, this folder at /work.
set -euo pipefail
S=/godot/src/godot-4.7.2-stable
W=/godot/build
mkdir -p "$W"
rm -rf "$S/platform/ps5"; cp -R /work/platform/ps5 "$S/platform/ps5"
python3 /work/patches.py "$S"
export PS5_PAYLOAD_SDK=/build/PS5_Vulkan/.deps/native/ps5-payload-sdk
export PS5_LINK_RECORDER=/work/tools/record-link.sh PS5_LINK_LINE=$W/link-line.txt
cd "$S"
/godot/venv/bin/scons -j"$(nproc)" platform=ps5 target=template_release arch=x86_64 optimize=speed lto=none disable_path_overrides=no \
    debug_symbols=no progress=no import_env_vars=PS5_PAYLOAD_SDK,PS5_LINK_LINE \
    module_mono_enabled=yes module_openxr_enabled=no module_raycast_enabled=no module_webrtc_enabled=no module_camera_enabled=no \
    module_mobile_vr_enabled=no module_webxr_enabled=no "$@"
