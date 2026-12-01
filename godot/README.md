# Godot 4.7.2 on the PS5, Forward+ on RADV (stages G1 to G3)

Stages G1 (3D drawing), G2 (controller and sound) and G3 (C# in the engine) of ../GRAPHICS.md.

    ./build.sh engine   # compile Godot (about 2 minutes the first time)
    ./build.sh title    # link and sign dist/PPSA99797
    ./build.sh csharp   # compile test-scene-cs/ ahead of time (before title)
    ./build.sh scene-cs # pack test-scene-cs/ as dist/PPSA99797/game.pck
    ./build.sh scene    # or: pack the G2 GDScript scene in test-scene/ instead

Needs: the PS5_Vulkan toolchain volume (dirt2ps5-build-data); Docker volume `i26ps5-godot` with the Godot 4.7.2
source in `src/`, the Linux arm64 .NET editor in `editor/` (both from godotengine/godot-builds, SHA-512 checked,
copies in ../downloads) and SCons 4.11.1 in `venv/`; the `i26ps5-dotnet` image (the editor needs .NET).

- `platform/ps5/`: OS, a full-screen display on top of the headless one, Vulkan surface (`VK_KHR_display`)
- `platform/ps5/joypad_ps5.*`, `audio_driver_ps5.*`: DualSense (scePad, two-motor rumble) and sound (sceAudioOut,
  48 kHz stereo), carried over from the earlier ports
- C#: compiled ahead of time to an object file and linked into the title; `patches.py` makes the engine call its entry
  point directly. The PS5 .NET runtime is step 1's (`../build.sh runtime`, with `bootstrapperdll`). Names that .NET
  and the engine both define (a C++ class `Object`, the unwinder, zlib) are renamed on the .NET side at link time.
- `tools/check-cs.sh`: runs the C# scene in the editor on the computer (in the `i26ps5-dotnet` image)
- `patches.py`: volk fed from the linked driver; entropy; folders without chdir
- `tools/link-title.sh`: link with RADV (its zlib weakened, Godot's used); glue shared with step 1 (`../ps5/`)

## Running it (G3)

Copy `dist/PPSA99797` to the console. The scene runs until OPTIONS is pressed or 45 s (watchdog: 150 s). It shows
8 C# checks (all should pass), then frame times for 15 s quiet and 20 s while making 1 MB of garbage a frame.
Left stick moves the ball, CROSS beeps. Log: `data/runtime.log` (`ps5cs:` and `cs:` lines).
Crash addresses: `llvm-addr2line -f -e dist/godot.symbols.elf 0xNNN`.

## Results on the console

- G1 passed 2026-12-01: 1080p, 60 fps, shadows and glow; engine running 0.28 s after setup, closes in 62 ms.
- G2 passed 2026-12-01: DualSense (sticks, triggers, face buttons, L1/R1, rumble) and stereo sound as expected, 60 fps,
  no output errors. The log shows no D-pad, stick-click, touch pad or OPTIONS press, so those are unconfirmed.
- G3 passed 2026-12-01, first run: all 8 C# checks, 60 fps; running 345 ms after setup, closed in 39 ms.
  Garbage collection under 1 MB of garbage a frame for 20 s: no frame over 25 ms (worst 21.2 ms, quiet worst 19.2),
  323 ms of pauses in all over 263 collections. D-pad and OPTIONS now seen; L3, R3 and touch pad still unseen.
  Harmless messages: no `project.binary` (the text file is used), no global script cache.

## The game (stage G4): `dist/PPSA99798`, "I26"

    ./build.sh engine       # Godot with its normal modules (raycast, OpenXR, WebRTC, camera, XR left out)
    ./build.sh game-cs      # build copy of ../upstream with game/patch.py, compiled ahead of time
    ./build.sh game-title   # link and sign
    ./build.sh game-pack    # bake the ground materials, import, pack game.pck (on the computer)
    ./build.sh game-data    # copy the GOG i76 folder next to the title (GAME=... to point elsewhere)

- Art the game's own scripts fetch (CC0, not in its repository) is in `../downloads/game-art`.
- Libraries fetched for it from nuget.org: LiteNetLib 2.1.4, Concentus 2.2.2 (YamlDotNet was already there).
- The game finds the files in `/app0/i76`; settings and saves go to `/app0/data/user`.
- `data/args.txt` on the console adds engine arguments without a rebuild; the game's own options follow `--`, e.g.
  `-- --mission t01 --skip-movies` (see upstream/game/Scripts/Boot/InstallLocator.cs).
- Not expected to work: multiplayer and the update check (no OpenSSL; calls into it stop the title with their name),
  system fonts (Godot's built-in font stands in for Arial and Impact), mouse and keyboard.

### Results on the console

- First run (2026-12-01): engine, C# and the game started; died without a word during the first intro movie, right
  after the runtime's second thread interruption. Cause unknown. Next build: no printing from the interruption's signal
  handler, a signal stack on every thread (so faults anywhere are reported), free memory in each "alive" line.

### Finding a silent exit

G4 runs so far ended within a second of "godot: running" with no fault report. The title now also writes
`data/trace.log` (previous one: `trace.prev.log`) with plain `write()` calls: time in ms, thread, event, three values,
all hexadecimal. Events: `code-at` (start and end of the code, to turn addresses into offsets), `handler` (signal
handlers installed or replaced), `tick-MB` (free direct and flexible memory, every 50 ms for 10 s), `act-sent` /
`act-in` / `act-out` (the .NET runtime pausing a thread for a collection), `fault`, `abort`, `exit`, `_exit`.
A word `env:NAME=value` in `data/args.txt` sets an environment variable, for example
`env:DOTNET_GCgen0size=10000000` (256 MB of allocations before the first collection).

Found with it: the game dies during the first collections, while the runtime pauses the two threads that generate the
sky's cloud noise (`CloudNoise`); both enter the SIGUSR1 handler and never leave it, and no fault is reported. Cause
not yet known. `env:PS5_PAUSE=off` pauses without signals (threads stop when they next allocate or call out),
`env:PS5_PAUSE=returns` keeps the signals but never holds a thread inside the handler. More trace events: `hj-*`
(inside the handler), `gc-stopped` / `gc-scan` / `gc-scanned` / `gc-resume`, `segv`, `pause-mode`.

**Cause found (runs with the trace):** the converter gives a title execute-only code, and the runtime's
return-address hijacking reads instructions to detect epilogues. Reading ends the process with no signal. Patched in
`runtime-ps5/patches/ps5.py`: no hijacking (threads are held where the GC information says it is safe, otherwise
they stop when they next allocate or call out), and `RhGetCodeTarget` does not step through stubs. Any NativeAOT
title needs this. With `PS5_PAUSE=off` the mission t01 built, drew and played music for 70 s; it stayed
at the start. The game now prints a `ps5game:` status line every 5 s and the pad driver logs button changes.

**First menu and mission runs:** intro movies and menu work. `lstat` is refused (EPERM) for the title's own files,
which broke `FileInfo.Length` while spawning the car; the title wraps it. Pausing by signal is now off by default
(`env:PS5_PAUSE=signal` turns it on, `env:PS5_TRACE=1` adds the runtime's pause steps to `trace.log`). A mission
started with `--mission` alone is the game's bare viewer (overview camera, no car); start missions from the menu.
Menu fonts: the game takes `fonts/impact.ttf`, `arial.ttf`, `arialbd.ttf` from `data/user/tex-menu/`.

A later mission load from the menu faulted inside a collection (`mark_object_simple1`, a reference pointing nowhere);
cause unknown. Background collection is now off (`DOTNET_gcConcurrent=0`). `env:DOTNET_HeapVerify=1` in
`data/args.txt` checks the whole heap around every collection (slow), to catch damage sooner.

**G4 PASSED on console 2026-12-01:** intro movies, menu and the training mission started from the menu, played for
about 4 minutes at 58-60 fps (1080p) with the controller, then quit cleanly. No crash with background collection off
(one run; the cause of the earlier collection fault is still unknown). Left for G5: freezes of 0.8, 3.5 and 0.8 s in
the first minute of driving (probably shaders compiled on first use, not verified), loading time, saves, more missions
and longer sessions, packaging (the test logging can then go).

## G5: shader cache builder and statistics (`game/ps5/`)

The console keeps compiled shaders (`radv-shader-cache/` next to the game, `data/user/shader_cache`,
`data/user/vulkan`): one mission's effects warm-up went from 18 s to 0.3 s on a second run. Only the first time costs.

- **Build the cache:** create an empty file `data/build-cache` and start the game. It loads all 40 missions in turn, shows
  every car kind being destroyed and each effect in front of the camera, drives and fires, then removes the file. It can
  be closed and goes on from the next mission (`data/build-cache.progress`). Checked on the computer without a display:
  40 of 40, no errors. Not covered: Nitro, multiplayer, camera views other than the default, the 1997 look.
- **Statistics:** hold L3 and R3 together for two seconds: frame rate, frame-time graph (as in the DiRT and UT99 ports), draw calls and
  pipelines compiled. Remembered in `data/show-stats`.

**New Trip failed on the console** (`ArrayConverter ... is missing native code or metadata`, and the menu took no
more input): the trip is saved as JSON by .NET's reflection serializer, which an ahead-of-time build cannot do for
lists of numbers. `game/patch.py` gives `TripInventory` a source-generated serializer. Checked on the computer,
ahead-of-time compiled: all 294 car files save and load, byte for byte as normal .NET writes them (before: all 294
failed). Not yet run on the console. The same serializer use remains in the map editor's object catalogue
(`Catalogue.cs`) and the multiplayer host hand-over (`NetMeleeServer.Migration.cs`): untested, likely to fail.
Look for `IL3050` in the publish log after an upstream update.

**DualSense layout** (map, notepad and other commands were missing). After the original Interstate '76 port
(I76-PS5), keeping this game's driving on the triggers. `game/patch.py` writes it into the pad preset as input.map
chords (L1 = second layer); `game/ps5/Ps5Pad.cs` does L1 tap (front target), L1+Triangle (all cameras) and L3
(nitrous; stick back: reverse) through those commands' keys.

| Button | Alone | With L1 |
|---|---|---|
| R2 / L2 / left stick / right stick | accelerate / brake / steer / camera | |
| R1 | fire | hardpoint 1 |
| Cross | handbrake (was fire) | hardpoint 3 |
| Circle | cycle weapon | hardpoint 4 |
| Square | next target | radar range |
| Triangle | cockpit / outside view | next camera |
| L1 | tap: target in front | |
| L3 | nitrous; stick back: reverse | hardpoint 5 |
| R3 | hold: look at target | hardpoint 2 |
| D-pad up / down | lights / engine | binoculars / horn |
| D-pad left / right | notepad / map | shift down / up |
| Touchpad | map | link weapons |
| Options | game menu | |
| L3+R3 held 2 s | statistics | |

The map and notepad close with Cross, Circle, their own button or Options. Not on the pad: nearest target, clear
target, specials 2 and 3, radar view (Control Configuration can rebind). Bindings were checked on the computer for
every button with and without L1; `Ps5Pad` has not run anywhere yet. A saved `data/user/input.map` overrides the
preset. Network games lose the touchpad's standings (it is in a chord now).

**Resolution** (1080p, 1440p, 4K): Graphic Detail's Resolution row offers the three; choosing one writes
`data/output` (the height, as in the earlier ports), which `display_server_ps5.cpp` reads at start. Applied at the next
start (the surface is not recreated while running). Black screen or crash at a size: delete `data/output`. Only compiled
so far: 1440p and 4K are untested on the console, speed included.

**Collector crash (open).** First 4K run: signal 11 in `mark_through_cards_helper` (the collector met a damaged
object) during a01's mission build, thread-pool threads allocating; the same kind as the G4 training-load fault, which
was at 1080p, so most likely not the resolution. `DOTNET_gcConcurrent=0` did not cure it. Cause unproven. Suspect:
the thread-pause handshake relies on `FlushProcessWriteBuffers` (mprotect making every core serialise); now a failing
mprotect is logged and a 200 us wait follows (`PS5_FLUSH=0` turns the wait off). Test: empty file `data/gc-test`, the
title runs `game/ps5/Ps5GcTest.cs` for 3 min (passes on the computer, 45 s). If it passes on the console, run again
with `env:PS5_FLUSH=0` in `data/args.txt`: a failure there but not with the wait would confirm the cause. If both pass,
the test proves nothing; next try `env:DOTNET_HeapVerify=1`.

**HD pack for the player's car:** tried (4x Real-ESRGAN, 527 textures); no visible gain for the space, so it is not
part of the release (never put it in `dist/`). The HD Textures row stays on Graphic Detail's World page without a pack
("no pack installed"). To redo it by hand: `work/tools/upscale-car.sh` (tested: the same 527 files); its result goes to
`work/textures-new/` (made from the game's art, so not in the repository).

**Release logging and name.** `data/runtime.log` holds errors only, between "title: started, build ..." and "title:
closed normally" (the second missing: it ended without a word). Engine `--quiet`; `game/patch.py` moves failure
messages to the error stream; the driver's three routine lines are filtered (`radv_fprintf`, `godot_stubs.c`). Expected
each start: `ERROR: Parameter "_create" is null` (ip.cpp). No `trace.log` unless `env:PS5_TRACE=1`. Title name:
"Interstate 76 (I26)". Both console stress tests passed, with and without the wait, so the collector crash's cause is
still unknown; the wait stays.

Open in G5: saves and settings check, loading time, whether any freeze remains with a full cache (the smoke layer's
compute shaders are compiled from source on each run), removing the test logging, packaging.

