#!/bin/bash
# In the PS5 build container: PS5 SDK volume at /build (read only), this port's volume at /i26.
set -euo pipefail
SDK=/build/PS5_Vulkan/.deps/native/ps5-payload-sdk
W=/i26/rt-ps5
mkdir -p "$W"
rsync -a --delete --exclude src /work/runtime-ps5/ "$W/proj/"
[ -d "$W/proj/src" ] || { mkdir -p "$W/proj/src"; }
rsync -a /i26/runtime/src/coreclr /i26/runtime/src/native "$W/proj/src/"
mkdir -p "$W/proj/artifacts_inc"
cp /i26/runtime/eng/native/version/*.h "$W/proj/artifacts_inc/" 2>/dev/null || true
mkdir -p "$W/proj/cfg/pal/Common" && cp "$W/proj/src/native/libs/Common/pal_config.h.in" "$W/proj/cfg/pal/Common/"
( cd "$W/proj" && for p in patches/*.py; do if [ -e "$p" ]; then python3 "$p" src; fi; done )
cmake -S "$W/proj" -B "$W/obj" -G Ninja -C "$W/proj/cache.cmake" -DRT="$W/proj/src" \
    -DCMAKE_TOOLCHAIN_FILE="$SDK/toolchain/prospero.cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_VERBOSE_MAKEFILE=OFF \
    > "$W/configure.log" 2>&1 || { grep -B3 -A8 "CMake Error" "$W/configure.log" | head -40; exit 1; }
ninja -C "$W/obj" -k 0 > "$W/ninja.log" 2>&1 || { grep -E "error:|FAILED" "$W/ninja.log" | sort | uniq -c | sort -rn | head -40; exit 1; }
ls -la "$W"/obj/*.a "$W"/obj/CMakeFiles/bootstrapper.dir/src/coreclr/nativeaot/Bootstrap/*.o 2>/dev/null || ls "$W/obj"
