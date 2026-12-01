# Notice

This repository is a PS5 port of [I26](https://github.com/vahokif/I26). Its code and scripts are distributed under the
GNU General Public License version 3 ([LICENSE](LICENSE)), the licence of I26, whose code the changes in
`godot/game/` quote and extend. Everything below belongs to its owners and stays under their terms.

| Part | Project | Licence |
| --- | --- | --- |
| The game rebuild (fetched into `upstream/`) | [I26](https://github.com/vahokif/I26) | GPL-3.0 |
| Engine | [Godot](https://godotengine.org) 4.7.2 | MIT |
| .NET runtime and libraries (`runtime-ps5/` patches and builds them) | [dotnet/runtime](https://github.com/dotnet/runtime) 8.0.34 | MIT |
| Vulkan driver | RADV from [PS5_Mesa](https://github.com/mihawk-99/PS5_Mesa), linked by [PS5_Vulkan](https://github.com/mihawk-99/PS5_Vulkan) | MIT (Mesa); the stack's tools GPL-3.0 |
| Platform layer and SDK | [PS5_PayloadSDK](https://github.com/mihawk-99/PS5_PayloadSDK) | GPL-3.0 |
| Libraries fetched from nuget.org | LiteNetLib, Concentus, YamlDotNet | their own (permissive) |
| Ground materials (fetched) | [ambientCG](https://ambientcg.com) | CC0 |
| Explosion and smoke flipbooks (fetched) | Unity Labs' VFX image sequences | CC0 |
| Optional upscaler (not included) | [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) | BSD-3-Clause |

- **No game files** are in this repository or in a release. You need your own legal copy of Interstate '76.
- **`art/`**, and the icon and background of a built title, show Interstate '76's logo and artwork. These belong to the
  game's rights holders and are not covered by the licence above.
- A built title links the GPL-3.0 code above: share one only together with its source.
- Textures made with `work/tools/upscale-car.sh` derive from the game's art: for your own use.
- Interstate '76 is the property of its rights holders. This project is not affiliated with or endorsed by them or by
  Sony.
