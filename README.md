# Interstate 76 (I26) for PlayStation 5

A PS5 homebrew port of [I26](https://github.com/vahokif/I26), a rebuild of Interstate '76 in Godot and C#. It runs
Godot 4.7.2 with its Forward+ renderer on RADV, through the
[PS5 Vulkan](https://github.com/mihawk-99/PS5_Vulkan) stack, with the C# compiled ahead of time (NativeAOT). Title ID
`PPSA99798`.

It needs a PS5 that already runs homebrew, and your own copy of Interstate '76 (the GOG "Arsenal" files were used).
**No game data or Sony software is included in this repository.** I26 itself is fetched when building.

## Status

Tested on one console, up to 2026-12-01. "Seen" means it ran there; nothing else is claimed. There is no CI.

| Area | Seen on the console | Not yet verified |
| --- | --- | --- |
| Play | Intro movies, menus, training mission, a full play session at 1080p (58-60 fps in the training mission) | The whole campaign; multiplayer (not expected to work) |
| Controls | The DualSense layout | |
| Resolution | 1080p | Frame rate at 1440p and 4K; 4K has crashed once while loading (see below) |
| Saves | | New Trip after its fix (checked on a computer only) |
| Shader cache builder | | A complete run over all 40 missions |
| Latest changes | | Errors-only log, title name, the HD Textures row without a pack |

**Known crash:** now and then the title ends while a mission loads (the .NET garbage collector meets a damaged object).
The cause is not known. `data/runtime.log` (or `runtime.prev.log` after a restart) has the report.

## Playing

1. Copy the built folder `PPSA99798` to `/data/homebrew/` on the console.
2. It holds your game files in `i76/`. For the original menu fonts, copy `impact.ttf`, `arial.ttf` and `arialbd.ttf`
   from your own computer to `data/user/tex-menu/`.
3. Start "Interstate 76 (I26)".

The controller layout, resolution choice, statistics display (hold L3 and R3 for two seconds) and shader cache builder
(an empty file `data/build-cache`) are described in [godot/README.md](godot/README.md).

## Building

Used on macOS with Docker. These steps are written down from how the working setup was made; they have not been
replayed on a fresh clone.

**1. Toolchain.** The image `dirt2ps5-build` and the volume `dirt2ps5-build-data` (PS5_Vulkan at `7f492b4`) from
[DiRT2-PS5](https://github.com/tibelchior/DiRT2-PS5). Then the .NET image:

    docker build -t i26ps5-dotnet docker

**2. I26 and its art** (CC0 materials and effects, not in its repository):

    git clone https://github.com/vahokif/I26 upstream
    git -C upstream checkout 98f3162
    mkdir -p downloads/game-art/tools && cp upstream/tools/fetch-*.sh downloads/game-art/tools/
    bash downloads/game-art/tools/fetch-ground.sh
    bash downloads/game-art/tools/fetch-vfx.sh

**3. The .NET runtime source:**

    docker run --rm -v i26ps5-build:/build i26ps5-dotnet \
        git clone --depth 1 --branch v8.0.34 https://github.com/dotnet/runtime /build/runtime

**4. Godot.** Download `godot-4.7.2-stable.tar.xz`, `Godot_v4.7.2-stable_mono_linux_arm64.zip` (an Apple silicon
computer's editor) and `SHA512-SUMS.txt` from
[godot-builds](https://github.com/godotengine/godot-builds/releases/tag/4.7.2-stable), check the sums, put the first
in `downloads/src/` and the second in `downloads/editor/`, then:

    docker volume create i26ps5-godot
    docker run --rm -v i26ps5-godot:/godot -v "$PWD/downloads":/dl:ro dirt2ps5-build bash -c '
        mkdir -p /godot/src /godot/editor
        tar -xJf /dl/src/godot-4.7.2-stable.tar.xz -C /godot/src
        unzip -q /dl/editor/Godot_v4.7.2-stable_mono_linux_arm64.zip -d /godot/editor
        python3 -m venv /godot/venv && /godot/venv/bin/pip install scons==4.11.1'

**5. Build:**

    ./build.sh runtime              # the PS5 half of the .NET runtime
    cd godot
    ./build.sh engine               # Godot for the PS5
    ./build.sh game-cs              # a patched copy of upstream/, compiled ahead of time
    ./build.sh game-title           # link and sign dist/PPSA99798
    ./build.sh game-pack            # pack game.pck
    GAME=/path/to/i76 ./build.sh game-data    # copy your game files next to the title

The result is `godot/dist/PPSA99798`.

## Layout

| Path | Is |
| --- | --- |
| `godot/platform/ps5/` | Godot's PS5 platform: system, display, DualSense, sound |
| `godot/game/` | The changes to I26 (`patch.py`, `ps5/*.cs`) and its build scripts |
| `godot/tools/`, `godot/patches.py` | Engine build and link |
| `runtime-ps5/` | Build and patches of the .NET 8 runtime for the PS5 |
| `ps5/` | C glue shared by the titles |
| `art/` | Home-screen icon and background |
| `work/tools/` | Optional: a 4x texture pack of the player's car (`upscale-car.sh`) |
| `simtest/`, `tests/`, `tools/`, `build.sh` | The first test, C# without graphics ([docs](docs/step1-runtime.md)) |
| `godot/test-scene*/` | Small test scenes of the earlier stages |
| `GRAPHICS.md` | The investigation made before the engine work |

## Releases

    tools/package-release.sh 1.0.0    # dist/I26-PS5-v1.0.0.zip, to share: the title and the licences
    tools/package-private.sh 1.0.0    # dist/I26-PS5-v1.0.0-private.zip, for your own consoles: plus caches and fonts

Neither holds the game. The private one wants the shader caches copied back from the console into
`godot/dist/PPSA99798` first, and must not be shared.

## Licence

GPL-3.0, as I26 is: see [LICENSE](LICENSE), and [NOTICE.md](NOTICE.md) for what belongs to whom.
