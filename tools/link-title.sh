#!/bin/bash
# In the PS5 build container: links the compiled C# with the PS5 runtime libraries into a signed title.
set -euo pipefail
VK=/build/PS5_Vulkan
SDK=$VK/.deps/native/ps5-payload-sdk
export PS5_PAYLOAD_SDK=$SDK
native=$VK/tooling/native
tool=$VK/build/host/ps5-native-tool
W=/i26/title; rm -rf "$W"; mkdir -p "$W/stubs"
RT=/i26/rt-ps5/obj
OBJ=${OBJ:-/i26/x64/obj/SimTest/release_linux-x64/native/simtest.o}
lib=$VK/crt-x86; d=$(clang --print-resource-dir)/lib/linux; mkdir -p "$d"
cp /build/crt-x86/libclang_rt.builtins-x86_64.a "$d/"
cc() { sh "$VK/tooling/prospero-clang18" "$@"; }
cc -std=c++20 -O2 -fno-exceptions -fno-rtti -c "$native/app_crt.cpp" -o "$W/app_crt.o"
(cd "$W" && "$SDK/bin/llvm-ar" x "$SDK/target/lib/libc.a" _setjmp.o)
objs=()
for f in ps5_main ps5_dotnet ps5_emutls ps5_paths ps5_hash ps5_link_compat ps5_title_compat ps5_stubs; do
    "$SDK/bin/prospero-clang" -O2 -g -Wall -c "/work/ps5/$f.c" -o "$W/$f.o"; objs+=("$W/$f.o")
done
printf '{\n    local:\n' > "$W/compat-local.map"
for name in fnmatch isatty mkstemp readlink link symlink pathconf setsid vfork getresuid getresgid execl execlp fork gethostbyname strcasestr getpwuid strdup strndup vasprintf asprintf __wrap_pthread_mutex_lock \
    __emutls_get_address dl_iterate_phdr mkdtemp getmntinfo setgrent endgrent getgrent getgrgid_r getpwnam_r posix_fadvise pipe2 __cxa_thread_atexit \
    mkfifo mknod setgid waitid statfs fstatfs lchflags gai_strerror __wrap_getcwd __wrap_realpath __wrap_abort; do
    printf '        %s;\n' "$name" >> "$W/compat-local.map"
done
printf '        CryptoNative_*;\n};\n' >> "$W/compat-local.map"

# OpenSSL is not built: ps5_hash.c has the checksums; any other entry point stops with its name
hashes=$("$SDK/bin/llvm-nm" --defined-only "$W/ps5_hash.o" | awk '$3 ~ /^CryptoNative_/ { print $3 }')
{
    echo '#include <stdio.h>'
    echo '#include <stdlib.h>'
    "$SDK/bin/llvm-nm" -u "$OBJ" | awk '$2 ~ /^CryptoNative_/ { print $2 }' | { grep -vxF "$hashes" || true; } | while read -r s; do
        echo "void $s(void) { fputs(\"not built: $s\\n\", stderr); abort(); }"
    done
} > "$W/crypto_stubs.c"
"$SDK/bin/prospero-clang" -O2 -c "$W/crypto_stubs.c" -o "$W/crypto_stubs.o"; objs+=("$W/crypto_stubs.o")

# the same link recipe the other titles use, without the Vulkan driver
source "$VK/tools/radv-link.sh"
mkdir -p "$W/vk"; ln -s "$VK/tooling" "$W/vk/tooling"    # the recipe writes under its root
radv_link_recipe "$W/vk" "$SDK" "$VK/.deps/native/radv-release/lib/libvulkan_radeon.ps5.a"
inputs=(-L "$SDK/target/lib" --start-group "$d/libclang_rt.builtins-x86_64.a" "$SDK/target/lib/libps5platform.a" --end-group)    # the runtime has its own unwinder
"$SDK/bin/prospero-lld" -T /work/ps5/link.ld -L "$VK/tooling/psbc" -L "$VK/tooling/native" --eh-frame-hdr "${radv_link_flags[@]}" \
    --wrap=main --wrap=write --wrap=fcntl --wrap=getcwd --wrap=realpath --wrap=abort --wrap=fread --wrap=ftell --wrap=pthread_mutex_lock \
    --version-script "$native/app-symbols.map" --version-script "$W/compat-local.map" --exclude-libs=ALL \
    -e _start -o "$W/llvm-pie.elf" \
    "$W/app_crt.o" "$W/_setjmp.o" "${objs[@]}" \
    "$RT/CMakeFiles/bootstrapper.dir/src/coreclr/nativeaot/Bootstrap/main.cpp.o" "$OBJ" \
    --start-group "$RT/libRuntime.WorkstationGC.a" "$RT/libeventpipe-disabled.a" "$RT/libstdc++compat.a" \
    "$RT/libSystem.Native.a" "$RT/libSystem.IO.Compression.Native.a" --end-group \
    "${inputs[@]}" --as-needed "$SDK"/target/lib/*.so > "$W/link.log" 2>&1 ||
    { grep -E 'undefined|error|duplicate' "$W/link.log" | sort | uniq -c | sort -rn | head -60; exit 1; }

echo "== imports no module exports"
null_imports=$(comm -23 \
    <("$SDK/bin/llvm-nm" -D --undefined-only "$W/llvm-pie.elf" | awk '$1 == "U" { sub(/@.*/, "", $2); print $2 }' | sort -u) \
    <(for library in "$SDK"/target/lib/*.so; do
        case ${library##*/} in libkernel_sys.so | libScePosixForWebKit.so) continue ;; esac
        "$SDK/bin/llvm-nm" -D --defined-only "$library" 2>/dev/null | awk '{ print $NF }'
    done | sort -u))
if [ -n "$null_imports" ]; then echo "null at run time: $(echo $null_imports)"; exit 1; fi
echo "== thread-local segment"; llvm-readelf -lW "$W/llvm-pie.elf" | grep -E "TLS" || echo none

"$tool" link --in "$W/llvm-pie.elf" --out "$W/eboot.elf" --stub-dir "$SDK/target/lib" \
    --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf > "$W/tool-link.log" 2>&1 ||
    { tail -20 "$W/tool-link.log"; exit 1; }
app=/work/dist/PPSA99796
rm -rf "$app/sce_sys" "$app/sce_module" "$app/eboot.bin"; mkdir -p "$app/sce_sys" "$app/sce_module"
"$tool" self --sign --in "$W/eboot.elf" --out "$app/eboot.bin" --magic 0x1D3D154F > "$W/tool-sign.log" 2>&1
"$tool" self --inspect --file "$app/eboot.bin" > /dev/null
cp /work/ps5/param.json "$app/sce_sys/"
mkdir -p "$app/data"    # the logs
if [ -f /work/art/icon.png ] && [ -f /work/art/wallpaper.png ]; then
    (cd "$VK" && bash tools/prepare-assets.sh --icon /work/art/icon.png --background /work/art/wallpaper.png \
        --output-directory "$app/sce_sys") > "$W/art.log" 2>&1 || { tail -20 "$W/art.log"; exit 1; }
    rm -f "$app/sce_sys/background-source.png" "$app/sce_sys/launch-background-source.png"    # tool leftovers
    echo "artwork: art/"
else
    echo "placeholder artwork (add art/icon.png and art/wallpaper.png)"
    cp "$VK/sce_sys/icon0.png" "$VK/sce_sys/pic0.dds" "$VK/sce_sys/pic1.dds" "$app/sce_sys/"
fi
cp "$VK/runtime/libc.prx" "$app/sce_module/libc.prx"
cp "$W/llvm-pie.elf" /work/dist/simtest.symbols.elf
echo "title: dist/PPSA99796 ($(stat -c %s "$app/eboot.bin") bytes)"
