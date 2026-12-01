#!/usr/bin/env python3
# PS5 changes to the build copy of the game (argument: its folder).
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1])
project = root / "game/I76.Game.csproj"
settings = """
  <!-- PS5: compiled ahead of time and linked into the title. -->
  <PropertyGroup Condition="'$(PublishAot)' == 'true'">
    <StackTraceSupport>false</StackTraceSupport> <!-- method-name lookup ends a PS5 title -->
    <IlcGenerateStackTraceData>false</IlcGenerateStackTraceData>
    <JsonSerializerIsReflectionEnabledByDefault>true</JsonSerializerIsReflectionEnabledByDefault>
  </PropertyGroup>
  <ItemGroup Condition="'$(PublishAot)' == 'true'">
    <IlcArg Include="--noinlinetls" />
    <IlcArg Include="--runtimeknob:System.GC.HeapHardLimit=1073741824" />
    <IlcArg Include="--runtimeopt:GCRegionRange=80000000" />
    <!-- scripts, savestates and JSON are found by reflection: keep the assemblies whole -->
    <TrimmerRootAssembly Include="GodotSharp" />
    <TrimmerRootAssembly Include="$(TargetName)" />
    <TrimmerRootAssembly Include="I76.Formats" />
    <TrimmerRootAssembly Include="I76.Sim" />
    <TrimmerRootAssembly Include="I76.Editor" />
    <TrimmerRootAssembly Include="I76.Net" />
    <TrimmerRootAssembly Include="I76.Server" />
  </ItemGroup>
</Project>
"""
text = project.read_text()
if "PS5: compiled ahead of time" not in text:
    assert text.rstrip().endswith("</Project>")
    project.write_text(text.rstrip()[: -len("</Project>")] + settings)

main = root / "game/Scripts/Boot/Main.cs"

# PS5 features of the game (godot/game/ps5): the statistics overlay and the shader cache builder, and where they hook in.
ps5 = root / "game/Scripts/Ps5"
ps5.mkdir(exist_ok=True)
for source in (pathlib.Path(__file__).parent / "ps5").glob("*.cs"):
    (ps5 / source.name).write_text(source.read_text())


def hook(old, new):
    text = main.read_text()
    if new in text:
        return
    assert text.count(old) == 1, old
    main.write_text(text.replace(old, new))


parse = "        _opt = LaunchOptions.Parse(OS.GetCmdlineUserArgs());\n"
hook(parse, parse + "        Ps5Tour.Apply(_opt);\n        Ps5Overlay.Install(GetTree());\n")
running = "        _loading = false;\n        if (_playtestNote is { } note"
hook(running, "        _loading = false;\n        if (Ps5Tour.Active) { Ps5Stage(); return; }\n        if (_playtestNote is { } note")
# the tour's missions are not won or lost, and one that does not load is passed over
ended = "        if (_ended) return;\n        _ended = true;\n        _checkpoint = null;   // the attempt is over"
hook(ended, "        if (Ps5Tour.Active) return;\n" + ended)
failed = '        _status = $"failed to load: {ex.Message}";\n        GD.PrintErr(ex.ToString());\n'
hook(failed, failed + "        if (Ps5Tour.Active) { Ps5Tour.Next(GetTree()); return true; }\n")

# The trip's saves are JSON. The reflection serializer needs code made while running (for lists of numbers), which an
# ahead-of-time build does not have, so New Trip failed: the serializer is generated at compile time instead.
trip = root / "src/I76.Sim/Trip/TripInventory.cs"
text = trip.read_text()


def swap(text, old, new):
    assert text.count(old) == 1, old
    return text.replace(old, new)


if "Ps5Json" not in text:
    text = swap(text, "public sealed class TripInventory", "public sealed partial class TripInventory")
    marker = "    // ---- keeping it between sessions ----\n"
    text = swap(text, marker, marker + """
    [System.Text.Json.Serialization.JsonSerializable(typeof(Saved))]
    private sealed partial class Ps5Json : System.Text.Json.Serialization.JsonSerializerContext;
""")
    text = swap(text, "Repairs.Select(r => Nodes.IndexOf(r)).ToList(), Slots, MakeModel, VehicleMass));",
                "Repairs.Select(r => Nodes.IndexOf(r)).ToList(), Slots, MakeModel, VehicleMass), Ps5Json.Default.Saved);")
    text = swap(text, "JsonSerializer.Deserialize<Saved>(json)", "JsonSerializer.Deserialize(json, Ps5Json.Default.Saved)")
    trip.write_text(text)

# The DualSense layout, after the original Interstate '76 port's (I76-PS5), with this game's driving on the triggers: the
# commands as input.map chords, L1 (Button5) held for a second layer. What chords cannot say is in ps5/Ps5Pad.cs. A saved
# user://input.map comes first, as upstream.
table = root / "src/I76.Formats/Input/BindingTable.cs"
text = table.read_text()
if "Ps5Layout" not in text:
    start = text.index('        ("weapon_fire", "Button6", false), ("weapon_fire", "Button1", false)')
    end = text.index('("NEXT_TARGET", "HatRight", false),\n', start) + len('("NEXT_TARGET", "HatRight", false),\n')
    text = text[:start] + text[end:]
    text = swap(text, """        foreach (var (cmd, ch, axis) in Pad) all.Add(new InputBlock(cmd, [new InputTerm(!axis || cmd == "track_pitch_delta", "joystick1", ch)]));
""", """        foreach (var (cmd, ch, axis) in Pad) all.Add(new InputBlock(cmd, [new InputTerm(!axis || cmd == "track_pitch_delta", "joystick1", ch)]));
        Ps5Layout(all);
""")
    text = swap(text, "    /// <summary>The preset on top of KEYBOARD.MAP's text (null: the pad's blocks alone).</summary>\n", """    private static void Ps5Layout(List<InputBlock> all)
    {
        static InputTerm Pad(bool plus, string channel) => new(plus, "joystick1", channel);
        const string L1 = "Button5";
        foreach (var (cmd, ch) in new[]
        {
            ("weapon_fire", "Button6"), ("e_brake", "Button1"), ("weapon_cycle", "Button2"), ("NEXT_TARGET", "Button3"),
            ("toggle_cmbt_view", "Button4"), ("pilot_glance_target", "Button10"), ("toggle_lights", "HatUp"), ("start_engine", "HatDown"),
            ("SHOW_NOTEPAD", "HatLeft"), ("SHOW_MAP", "HatRight"), ("SHOW_MAP", "Button7"),
        })
            all.Add(new InputBlock(cmd, [Pad(true, ch), Pad(false, L1)]));
        foreach (var (cmd, ch) in new[]
        {
            ("hardpoint1_fire", "Button6"), ("hardpoint2_fire", "Button10"), ("hardpoint3_fire", "Button1"), ("hardpoint4_fire", "Button2"),
            ("hardpoint5_fire", "Button9"), ("RADAR_RANGE_TOGGLE", "Button3"), ("TOGGLE_BINOCULARS", "HatUp"), ("HONK_HORN", "HatDown"),
            ("shift_down", "HatLeft"), ("shift_up", "HatRight"), ("weapon_link", "Button7"),
        })
            all.Add(new InputBlock(cmd, [Pad(true, ch), Pad(true, L1)]));
    }

    /// <summary>The preset on top of KEYBOARD.MAP's text (null: the pad's blocks alone).</summary>
""")
    table.write_text(text)

# the map's and the notepad's own buttons close them (and swap one for the other), as their keys do
picture = root / "game/Scripts/Ui/MissionPicture.cs"
text = picture.read_text()
if "Ps5Pad" not in text:
    text = swap(text, "        if (k is not { Pressed: true, Echo: false }) return;\n", """        if (k is null && e is InputEventJoypadButton { Pressed: true } own && GodotPads.IsStandard(own.Device))
            foreach (var command in new[] { "SHOW_MAP", "SHOW_NOTEPAD" })
                if (Controls.Pressed(own, command)) k = I76.Game.Boot.Ps5Pad.KeyEvent(command);
        if (k is not { Pressed: true, Echo: false }) return;
""")
    picture.write_text(text)

# Graphic Detail's Resolution on the console: 1920x1080, 2560x1440 or 3840x2160, written to data/output, which the display
# driver reads when the game starts.
sizes = root / "game/Scripts/Boot/WindowSizes.cs"
text = sizes.read_text()
if "PS5:" not in text:
    start = text.index("    public static List<(int W, int H)> Offered(int desktopW, int desktopH)\n")
    end = text.index("    /// <summary>The shell.cfg [port] resolution text", start)
    text = text[:start] + """    // PS5: the console's modes; the first choice, "", is 1920x1080
    public static List<(int W, int H)> Offered(int desktopW, int desktopH) => [(2560, 1440), (3840, 2160)];

""" + text[end:]
    text = swap(text, 'size is { } s ? Format(s.W, s.H) : "Desktop";', 'size is { } s ? Format(s.W, s.H) : "1920x1080";')
    sizes.write_text(text)

applier = root / "game/Scripts/Boot/WindowApplier.cs"
text = applier.read_text()
if "Ps5Output" not in text:
    start = text.index('        if (DisplayServer.GetName() == "headless"')
    end = text.rindex("    }\n}")
    text = text[:start] + "        if (!atStart) Ps5Output(WindowSizes.Parse(s.Resolution)?.H ?? 1080);\n" + text[end:]
    text = swap(text, "    public static void Apply(I76.Game.Shell.ShellSettings s, bool atStart = false)\n", """    private static void Ps5Output(int height)
    {
        try
        {
            System.IO.File.WriteAllText("/app0/data/output", height.ToString());
            bool running = (int)DisplayServer.ScreenGetSize().Y == height;
            Ps5Overlay.Say(running ? $"{height}p: as the game is running now." : $"{height}p from the next start of the game.", 6);
            GD.Print($"ps5: resolution {height}p chosen");
        }
        catch (System.Exception e)
        {
            Ps5Overlay.Say($"The resolution was not kept: {e.Message}", 8);
        }
    }

    public static void Apply(I76.Game.Shell.ShellSettings s, bool atStart = false)
""")
    applier.write_text(text)

# The console's log holds errors only (the engine runs with --quiet, which drops GD.Print): failures the game prints with
# GD.Print go to the error stream instead.
failure = re.compile(r"catch\b|fail|cannot|could not|refused|does not|not kept", re.I)
moved = 0
for source in (root / "game/Scripts").rglob("*.cs"):
    lines = source.read_text().split("\n")
    for i, line in enumerate(lines):
        if "GD.Print(" in line and failure.search(line):
            lines[i] = line.replace("GD.Print(", "GD.PrintErr(")
            moved += 1
    source.write_text("\n".join(lines))
print(f"ps5: {moved} failure messages to the error stream")

# HD Textures stays on Graphic Detail's World page without a pack too (upstream shows it only with one): the release ships
# no pack, and one can be copied to data/user/tex-world-4x at any time.
overlays = root / "game/Scripts/Shell/Overlays.cs"
text = overlays.read_text()
if "no pack installed" not in text:
    text = swap(text, """                if (!I76.Game.Assets.HdTextures.Installed) return false;
                Row(line, "HD Textures", () => st.HdTextures ? "On" : "Off", () => ApplyTextures(!st.HdTextures));
""", """                Row(line, "HD Textures", () => st.HdTextures ? "On" : "Off", () => ApplyTextures(!st.HdTextures));
                if (!I76.Game.Assets.HdTextures.Installed) Add(318, LineY(line) + 3, () => "no pack installed", null, Small);
""")
    overlays.write_text(text)
