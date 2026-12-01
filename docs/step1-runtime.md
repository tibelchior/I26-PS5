# Step 1: C# on the console

The first test (title `PPSA99796`, no graphics), kept as a record. Paths are relative to the repository root.
## Step 1: does C# run on the console?

`simtest/` runs checks of the .NET runtime (exceptions, garbage collection, threads, reflection, files) and then
mission `t01` without graphics for 60 seconds, logging a hash of the simulation state every 100 ticks.

Status (2026-12-01): passes on a computer; the title builds and links. **Not yet run on a console.**

### Run it
1. Copy `dist/PPSA99796` to `/data/homebrew/PPSA99796` and start "I26 Runtime Test". It closes by itself.
2. Fetch `data/runtime.log` and `data/simtest.log` from the title folder (or `/data/i26/` if it cannot be written).
3. Compare with `dist/reference.log`: every `tick N: hash` line should match, ending `simtest: ALL PASSED`.

Crash addresses in `runtime.log` are code offsets: `llvm-addr2line -f -e dist/simtest.symbols.elf <address>`.

## How it is built
- The C# is compiled ahead of time (NativeAOT 8.0.34) for **linux-x64**, with `--noinlinetls` and a 512 MB heap limit and 1 GB heap address range.
- The native half of the runtime is built **for the PS5** from dotnet/runtime `v8.0.34` (`runtime-ps5/`).
  The managed libraries reach the system only through it.
- `ps5/` supplies what the console lacks; `tools/link-title.sh` links and signs.

Needs Docker, the shared PS5 toolchain volume `dirt2ps5-build-data` (see the sibling ports) and a clone in the
volume `i26ps5-build`:

    docker run --rm -v i26ps5-build:/build i26ps5-dotnet \
        git clone --depth 1 --branch v8.0.34 https://github.com/dotnet/runtime /build/runtime

Then `./build.sh test`, `./build.sh runtime`, `./build.sh title`, `./build.sh package`.
`upstream/` is a clone of I26 at commit `98f3162`.

## Known shortcuts (fine for the test, not for the game)
- The collector's memory is backed in full when reserved; decommit only clears it.
- OpenSSL is not built: `ps5/ps5_hash.c` provides MD5, SHA-1 and SHA-2 (`tests/hash_test.c`, `tests/hash_check.py`);
  other crypto entry points abort with their name.
- Networking, drive information and a few POSIX calls are stubs.

## Thread cleanup (ps5/ps5_emutls.c)

The console runs pthread key destructors once and in no set order. With compiler-rt's emulated TLS and the linked
libps5platform, a thread's variables could be freed before .NET's "thread ends" destructor ran, so `Thread.Join`
never returned. The title replaces `__emutls_get_address` and `__cxa_thread_atexit`: one key owns both.
Computer check: `clang -femulated-tls tests/emutls_test.c ps5/ps5_emutls.c -lpthread`.

## Result of step 1: passed on the console (2026-12-01)

Every check passes (`dist/ps5-step1-simtest.log`, `dist/ps5-step1-runtime.log`). Mission t01: all 13 state hashes equal
the computer's; 0.50 ms a tick (about 50 ms available), worst 9.7 ms.

Open points:
- Stack traces have no method names (`StackTraceSupport=false`; building the name table ended the title, cause unknown).
  Decode `eboot!<BaseAddress>+0xNNN` with `llvm-addr2line -f -e dist/simtest.symbols.elf 0xNNN` (same build only).
- The collector stress test takes about 0.7 s, against 12 ms on the computer.
- Not covered: input, graphics, sound, movies, saves, other missions.
