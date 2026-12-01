# I26 on PS5: what graphics would take (investigation, 2026-12-01)

## Recommendation

Go ahead, but only as far as a first test with a clear stop point. Use **Godot's Vulkan renderer (Forward+)** on the
Vulkan driver the other ports already use, not the OpenGL route of the community Godot port.

Not proven: nobody has been found running Godot 3D on a PS5, with either renderer.

## What I26 needs

| | |
|---|---|
| Engine | Godot 4.7.2, .NET (C#), Jolt physics |
| Renderer | made for Forward+ (Vulkan 1.2 or newer); a Compatibility (OpenGL 3.3 / ES 3) fallback exists |
| Code | about 70,000 lines of C# in `game/`; 54 `.gdshader` files, about 5,000 shader lines with includes |
| Heavier features | depth and screen textures, MultiMesh, GPU particles, decals, SubViewports, a few compute effects |

Its own `docs/compatibility-renderer.md` says the fallback has no SSAO, handles decals and colour by hand, and differs
from Forward+ by 2-8% in the modern look. Movies and most effects were not checked there.

## Two routes

| | A: Forward+ on RADV | B: Compatibility on OpenGL |
|---|---|---|
| Graphics driver | [PS5_Vulkan](https://github.com/mihawk-99/PS5_Vulkan) RADV: reports Vulkan 1.4, runs the Khronos test suite on the console (not certified); already in our toolchain and ports | [ps5-opengl](https://github.com/blackbearreloaded/ps5-opengl), third party, not used by any of our ports; its code was not read |
| Godot support | none found; the engine's Vulkan driver is generic and needs a small surface class | [PS5_Godot](https://github.com/Yahballon/PS5_Godot): Godot 4.7.2, hardware tested for 2D only, 3D "not established", no C#; last commit 2026-10-25 |
| Look | the intended one | close, with the differences above |

A is recommended: its driver is the part we know works, and it gives the look the port was meant to improve.

## What has to be built (route A)

1. **A PS5 platform for Godot 4.7.2**: system, window, input, audio and files. PS5_Godot's platform folder (23 files;
   check each file's licence before copying) is a starting point; input and audio can follow our earlier ports.
2. **Vulkan hookup**: a surface class (the Linux X11 one is about 30 lines of code) using `VK_KHR_display`, as
   `Glide-PS5-GPU/src/ps5_present.cpp` already does; build with `use_volk=no` and link RADV into the title.
3. **C#**: Godot 4.7 can load a game compiled ahead of time (`try_load_native_aot_library` in `gd_mono.cpp`), which is
   what step 1 proved on the console. It opens a library file; here it must call `godotsharp_game_main_init` directly,
   linked into the title, and pass or patch the check for the .NET data folder. The C# side of that call was not read.
4. **The game**: export its data (`.pck`), find the install in `/app0/i76`, user data and shader cache in `/app0/data`.

## Stages (each ends in a console test)

The run counts are guesses; step 1 took about nine.

| Stage | Done when | Guess, console runs |
|---|---|---|
| G1 engine and Vulkan | a small 3D test scene (no C#) renders with Forward+ | 8-20 |
| G2 input and audio | DualSense moves the scene, sound plays | 2-5 |
| G3 C# in Godot | a C# script drives the scene | 3-8 |
| G4 I26 boots | menu, then mission t01 drawn and drivable | 5-15 |
| G5 playable | frame rate, stutter, movies, saves, packaging | open |

**Stop point:** if G1 cannot render a 3D scene, stop and decide between route B and staying with the original
game's port.

## Risks

- **G1 itself**: Godot's renderer may use something this driver or platform does not do. Largest unknown.
- **Memory cleanup speed**: step 1's stress test took 0.7 s on the console against 12 ms on the computer. With Godot's
  C# allocating every frame this could cause stutter. Worth measuring and fixing before G4.
- **Shader compiling on the console**: likely pauses the first time something appears.
- **Frame rate**: unknown for Forward+ on this driver. The game logic is not the problem (0.5 ms a step).
- **Savestate and reflection** needed nothing extra in step 1; the Godot layer has not been compiled ahead of time here.

## To start G1

Downloads needed (not yet made): Godot 4.7.2 source, and the Godot 4.7.2 .NET editor for the computer to export test
projects. Roughly a few hundred MB; exact sizes to be confirmed before downloading.

## Limits of this investigation

Read: I26's project and docs, our toolchain and ports, parts of Godot 4.7.2's source, and the project pages above
(through a web-reading helper). Not done: nothing was built or run; Godot's C# export documentation page could not be
fetched; the search for other Godot-on-PS5 work was two GitHub queries and one author's repositories.
