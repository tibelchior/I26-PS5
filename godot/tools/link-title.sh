#!/bin/bash
# In the PS5 build container: links Godot, RADV, the .NET runtime, the compiled C# game and the glue into the signed title godot/dist/PPSA99797.
# Argument: "game" for I26 itself (PPSA99798); otherwise the test title (PPSA99797) with the C# test scene.
# /build: PS5 SDK volume (read only), /godot: engine build, /work: this port (the whole I26-PS5 folder), /i26: .NET volume
set -euo pipefail
VK=/build/PS5_Vulkan
SDK=$VK/.deps/native/ps5-payload-sdk
RADV=$VK/.deps/native/radv-release
export PS5_PAYLOAD_SDK=$SDK
native=$VK/tooling/native
tool=$VK/build/host/ps5-native-tool
W=/godot/build/title; rm -rf "$W"; mkdir -p "$W/stubs"
if [ "${1:-}" = game ]; then
    GAME=/i26/g4/Game.o id=PPSA99798 param=ps5-game-param.json watchdog=86400 symbols=game.symbols.elf
else
    GAME=/i26/g3/Game.o id=PPSA99797 param=ps5-param.json watchdog=150 symbols=godot.symbols.elf
fi
S=/godot/src/godot-4.7.2-stable
d=$(clang --print-resource-dir)/lib/linux; mkdir -p "$d"; cp /build/crt-x86/libclang_rt.builtins-x86_64.a "$d/"
cc() { sh "$VK/tooling/prospero-clang18" "$@"; }
cc -std=c++20 -O2 -fno-exceptions -fno-rtti -c "$native/app_crt.cpp" -o "$W/app_crt.o"
(cd "$W" && "$SDK/bin/llvm-ar" x "$SDK/target/lib/libc.a" _setjmp.o)
stub() {
    cc -std=c11 -O2 -fPIC -c "$VK/$2" -o "$W/${1}_stub.o"
    "$SDK/bin/prospero-lld" --shared -soname "${1}.prx" -o "$W/stubs/${1}.so" "$W/${1}_stub.o"
}
stub libSceAgc vendor/ps5/sdk/stubs/agc_canary_link_stub.c
stub libSceAgcDriver vendor/ps5/sdk/stubs/agc_driver_canary_link_stub.c
objs=()
args='"godot","--quiet","--no-header","--main-pack","/app0/game.pck","--display-driver","ps5","--rendering-driver","vulkan"'
"$SDK/bin/prospero-clang" -O2 -g -Wall "-DTITLE_ARGS=$args" "-DWATCHDOG_SECONDS=$watchdog" -c /work/ps5/ps5_main.c -o "$W/ps5_main.o"; objs+=("$W/ps5_main.o")
"$SDK/bin/prospero-clang" -O2 -g -Wall -c /work/godot/ps5/godot_stubs.c -o "$W/godot_stubs.o"; objs+=("$W/godot_stubs.o")
for f in ps5_dotnet ps5_emutls ps5_paths ps5_hash ps5_link_compat ps5_title_compat ps5_stubs; do
    "$SDK/bin/prospero-clang" -O2 -g -Wall -c "/work/ps5/$f.c" -o "$W/$f.o"; objs+=("$W/$f.o")
done
# the C#: its compiled object (build.sh csharp) and the PS5 .NET runtime (step 1's ./build.sh runtime)
RT=/i26/rt-ps5/obj
# OpenSSL is not built: ps5_hash.c has the checksums; any other entry point stops with its name
hashes=$("$SDK/bin/llvm-nm" --defined-only "$W/ps5_hash.o" | awk '$3 ~ /^CryptoNative_/ { print $3 }')
{
    echo '#include <stdio.h>'
    echo '#include <stdlib.h>'
    "$SDK/bin/llvm-nm" -u "$GAME" | awk '$2 ~ /^(CryptoNative|NetSecurityNative)_/ { print $2 }' | { grep -vxF "$hashes" || true; } | while read -r s; do
        echo "void $s(void) { fputs(\"not built: $s\\n\", stderr); abort(); }"
    done
} > "$W/crypto_stubs.c"
"$SDK/bin/prospero-clang" -O2 -c "$W/crypto_stubs.c" -o "$W/crypto_stubs.o"; objs+=("$W/crypto_stubs.o")

printf '{\n    local:\n' > "$W/compat-local.map"
for name in fnmatch isatty mkstemp readlink link symlink pathconf setsid vfork getresuid getresgid execl execlp fork gethostbyname strcasestr getpwuid strdup strndup vasprintf asprintf __wrap_pthread_mutex_lock \
    __emutls_get_address __cxa_thread_atexit __wrap_getcwd __wrap_realpath __wrap_abort __wrap_exit __wrap__exit __wrap_lstat \
    mkdtemp getmntinfo setgrent endgrent getgrent getgrgid_r getpwnam_r posix_fadvise pipe2 \
    mkfifo mknod setgid waitid statfs fstatfs lchflags gai_strerror kvm_openfiles kvm_getswapinfo kvm_close posix_madvise if_nametoindex if_indextoname getnameinfo; do
    printf '        %s;\n' "$name" >> "$W/compat-local.map"
done
printf '        dl_iterate_phdr;\n        CryptoNative_*;\n        NetSecurityNative_*;\n};\n' >> "$W/compat-local.map"

# Godot and the driver each carry zlib 1.3: the driver's definitions are made weak in a copy, so Godot's are used.
cp "$RADV/lib/libvulkan_radeon.ps5.a" "$W/libradv.a"
for o in adler32 compress crc32 deflate inffast inflate inftrees trees uncompr zutil; do
    "$SDK/bin/llvm-ar" p "$S/bin/obj/core/libcore.ps5.template_release.x86_64.a" "$o.ps5.template_release.x86_64.o" > "$W/z-$o.o"
    "$SDK/bin/llvm-nm" --defined-only --extern-only "$W/z-$o.o" | awk '{ print $NF }'
done | sort -u > "$W/zlib-symbols.txt"
"$SDK/bin/llvm-objcopy" --weaken-symbols="$W/zlib-symbols.txt" --redefine-sym fprintf=radv_fprintf --redefine-sym fwrite=radv_fwrite "$W/libradv.a"

source "$VK/tools/radv-link.sh"
mkdir -p "$W/vk"; ln -s "$VK/tooling" "$W/vk/tooling"    # the recipe writes under its root
radv_link_recipe "$W/vk" "$SDK" "$W/libradv.a"
mapfile -t engine < <(grep '\.o$\|\.a$' /godot/build/link-line.txt | sed "s|^|$S/|")
# .NET and the engine define some of the same names (both have a C++ class called Object; each has an unwinder and
# zlib). The .NET side's copies of every such name are renamed, in all of its objects, so the two stay apart.
mkdir -p "$W/dn"
dotnet=("$RT/CMakeFiles/bootstrapperdll.dir/src/coreclr/nativeaot/Bootstrap/main.cpp.o" "$GAME" "$RT/libRuntime.WorkstationGC.a"
    "$RT/libeventpipe-disabled.a" "$RT/libstdc++compat.a" "$RT/libSystem.Native.a" "$RT/libSystem.IO.Compression.Native.a")
defined() { "$SDK/bin/llvm-nm" --defined-only --extern-only --format=posix "$@" 2>/dev/null | awk 'NF > 1 { print $1 }' | sort -u; }
others=("${engine[@]}" "${objs[@]}")
for f in "${radv_link_inputs[@]}"; do case $f in *.a) others+=("$f") ;; esac; done
comm -12 <(defined "${dotnet[@]}") <(defined "${others[@]}") > "$W/dn/shared.txt"
awk '{ print $1, "dotnet_" $1 }' "$W/dn/shared.txt" > "$W/dn/rename.map"
echo "== names .NET shares with the rest, renamed on its side: $(wc -l < "$W/dn/shared.txt")"
renamed=()
for f in "${dotnet[@]}"; do
    out="$W/dn/$(basename "$f")"; [ "$f" = "${dotnet[0]}" ] && out="$W/dn/bootstrap.o"
    "$SDK/bin/llvm-objcopy" --redefine-syms="$W/dn/rename.map" "$f" "$out"; renamed+=("$out")
done

"$SDK/bin/prospero-lld" -T /work/ps5/link.ld -L "$VK/tooling/psbc" -L "$VK/tooling/native" --eh-frame-hdr "${radv_link_flags[@]}" \
    --wrap=main --wrap=write --wrap=fcntl --wrap=getcwd --wrap=realpath --wrap=abort --wrap=exit --wrap=_exit --wrap=lstat --wrap=fread --wrap=ftell --wrap=pthread_mutex_lock \
    --version-script "$native/app-symbols.map" --version-script "$W/compat-local.map" --exclude-libs=ALL \
    -z nodynamic-undefined-weak -e _start -o "$W/llvm-pie.elf" \
    "$W/app_crt.o" "$W/_setjmp.o" "${objs[@]}" \
    "${renamed[0]}" "${renamed[1]}" --start-group "${engine[@]}" "${renamed[@]:2}" --end-group \
    "$W/stubs/libSceAgc.so" "$W/stubs/libSceAgcDriver.so" "${radv_link_inputs[@]}" \
    --as-needed "$SDK"/target/lib/*.so > "$W/link.log" 2>&1 ||
    { grep -E 'undefined|error|duplicate' "$W/link.log" | sort | uniq -c | sort -rn | head -50; exit 1; }

echo "== imports no module exports"
null_imports=$(comm -23 \
    <("$SDK/bin/llvm-nm" -D --undefined-only "$W/llvm-pie.elf" | awk '$1 == "U" { sub(/@.*/, "", $2); print $2 }' | sort -u) \
    <(for library in "$SDK"/target/lib/*.so "$W"/stubs/*.so; do
        case ${library##*/} in libkernel_sys.so | libScePosixForWebKit.so) continue ;; esac
        "$SDK/bin/llvm-nm" -D --defined-only "$library" 2>/dev/null | awk '{ print $NF }'
    done | sort -u))
if [ -n "$null_imports" ]; then echo "null at run time: $(echo $null_imports)"; exit 1; fi
echo "== thread-local segment"; llvm-readelf -lW "$W/llvm-pie.elf" | grep -E "TLS" || echo none

"$tool" link --in "$W/llvm-pie.elf" --out "$W/eboot.elf" --stub-dir "$SDK/target/lib" \
    --stub "$W/stubs/libSceAgc.so" --stub "$W/stubs/libSceAgcDriver.so" \
    --module-sdk 0x02000009 --companion-sdk 0x08050001 --file-name eboot.elf > "$W/tool-link.log" 2>&1 ||
    { tail -20 "$W/tool-link.log"; exit 1; }
app=/work/godot/dist/$id
rm -rf "$app/sce_sys" "$app/sce_module" "$app/eboot.bin"; mkdir -p "$app/sce_sys" "$app/sce_module" "$app/data"
"$tool" self --sign --in "$W/eboot.elf" --out "$app/eboot.bin" --magic 0x1D3D154F > "$W/tool-sign.log" 2>&1
"$tool" self --inspect --file "$app/eboot.bin" > /dev/null
cp "/work/godot/$param" "$app/sce_sys/param.json"
(cd "$VK" && bash tools/prepare-assets.sh --icon /work/art/icon.png --background /work/art/wallpaper.png \
    --output-directory "$app/sce_sys") > "$W/art.log" 2>&1 || { tail -20 "$W/art.log"; exit 1; }
rm -f "$app/sce_sys/background-source.png" "$app/sce_sys/launch-background-source.png"
cp "$VK/runtime/libc.prx" "$app/sce_module/libc.prx"
cp "$W/llvm-pie.elf" "/work/godot/dist/$symbols"
echo "title: godot/dist/$id ($(stat -c %s "$app/eboot.bin") bytes)"
