// PS5: the shader cache builder. The console compiles a graphics pipeline the first time something is drawn that way
// (freezes of up to a few seconds), and keeps it for later runs. With a file data/build-cache next to the game, the game
// loads every mission in turn, shows each kind of effect in front of the camera and drives and shoots for a while, so
// that those compiles happen now. It goes on where it stopped if it is closed, and removes the file when done.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Godot;
using I76.Game.Sim;

namespace I76.Game.Boot;

internal static class Ps5Tour
{
    private const string Marker = "/app0/data/build-cache", Progress = "/app0/data/build-cache.progress";
    private const double LongestMissionSeconds = 240;

    /// <summary>A mission of the tour is being loaded or shown.</summary>
    public static bool Active { get; private set; }

    private static ulong _deadline;
    private static string _label = "";

    private static List<string> Missions(string install) =>
        Directory.EnumerateFiles(install, "*", new EnumerationOptions { RecurseSubdirectories = true })
            .Where(f => f.EndsWith(".msn", StringComparison.OrdinalIgnoreCase))
            .Select(f => Path.GetFileName(f).ToLowerInvariant()[..^4])
            .Distinct().OrderBy(n => n, StringComparer.Ordinal).ToList();

    /// <summary>At the start of every scene, before the options are acted on: the tour's next mission, if a tour is asked for.</summary>
    public static void Apply(LaunchOptions options)
    {
        Active = false;
        _deadline = 0;
        if (!File.Exists(Marker) || options.Install is not { Length: > 0 } install) return;
        try
        {
            var missions = Missions(install);
            int next = File.Exists(Progress) && int.TryParse(File.ReadAllText(Progress), out int n) ? n : 0;
            if (next >= missions.Count)
            {
                File.Delete(Marker);
                File.Delete(Progress);
                GD.Print($"ps5cache: done, {missions.Count} missions");
                _label = $"The shader cache is built ({missions.Count} missions).";
                return;
            }
            File.WriteAllText(Progress, (next + 1).ToString()); // before it loads: one that ends the game is not tried again
            Active = true;
            Main.NextMission = missions[next];
            options.SkipMovies = true;
            options.HoldThrottle = true;
            options.HoldFire = true;
            _deadline = Time.GetTicksMsec() + (ulong)(LongestMissionSeconds * 1000);
            _label = $"Building the shader cache: mission {next + 1} of {missions.Count} ({missions[next]}).\n" +
                     "Leave it running. If it is closed or stops, start it again: it goes on from the next mission.";
            GD.Print($"ps5cache: mission {next + 1} of {missions.Count}, {missions[next]}");
        }
        catch (Exception e)
        {
            Active = false;
            GD.PrintErr($"ps5cache: not started: {e.Message}");
        }
    }

    /// <summary>On to the next mission.</summary>
    public static void Next(SceneTree tree)
    {
        _deadline = 0;
        tree.Paused = false;
        tree.ReloadCurrentScene();
    }

    private static string _said = "";

    public static void Tick(SceneTree tree)
    {
        if (_label != _said)
        {
            _said = _label;
            Ps5Overlay.Say(_label, Active ? 0 : 20);
        }
        if (Active && _deadline != 0 && Time.GetTicksMsec() > _deadline)
        {
            GD.PrintErr("ps5cache: mission took too long, on to the next");
            Next(tree);
        }
    }
}

public partial class Main
{
    private async System.Threading.Tasks.Task<bool> Ps5Frames(int count)
    {
        for (int i = 0; i < count; i++)
        {
            await ToSignal(GetTree(), SceneTree.SignalName.ProcessFrame);
            if (!IsInstanceValid(this) || !IsInsideTree()) return false;
        }
        return true;
    }

    /// <summary>The tour's mission is running: each kind of effect and car in front of the camera, then driving and shooting.</summary>
    private async void Ps5Stage()
    {
        var tree = GetTree();
        long began = System.Diagnostics.Stopwatch.GetTimestamp();
        try
        {
            if (!await Ps5Frames(120)) return;
            if (GetViewport().GetCamera3D() is { } camera)
            {
                Vector3 Ahead(float distance, float aside = 0) =>
                    camera.GlobalPosition - camera.GlobalTransform.Basis.Z * distance + camera.GlobalTransform.Basis.X * aside + Vector3.Down;
                if (_combatView is { } combat)
                {
                    foreach (var _ in combat.WarmSteps(Ahead(14))) if (!await Ps5Frames(3)) return;
                    combat.WarmImpacts(Ahead(14));
                    combat.WarmExplosions();
                    foreach (var _ in combat.WarmRoundsSteps(Ahead(10))) if (!await Ps5Frames(2)) return;
                }
                // a stand-in of each kind of car, damaged zone by zone, then destroyed (fire and smoke)
                var kinds = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                int shown = 0;
                foreach (var (vehicle, node) in _carNodes.ToArray())
                {
                    if (vehicle.IsHeli || node.Definition is not { } definition || !kinds.Add(definition) || _builder?.CarParts.Get(definition, false) is not { } parts) continue;
                    var stand = new CarNode { Name = "Ps5Stage" + shown, Definition = definition, Modern = !_mode1997 };
                    AddChild(stand);
                    stand.Init(vehicle, parts.Body);
                    stand.GlobalPosition = Ahead(14, (shown % 3 - 1) * 5f);
                    if (_damageView is { } damage)
                    {
                        foreach (var _ in damage.WarmLooksSteps(stand, wreck: false)) if (!await Ps5Frames(5)) return;
                        damage.Warm(stand);
                    }
                    if (!await Ps5Frames(60)) return;
                    if (++shown >= 8) break;
                }
            }
            if (!await Ps5Frames(600)) return;
        }
        catch (Exception e)
        {
            GD.PrintErr($"ps5cache: {_opt.Mission}: {e.GetType().Name}: {e.Message}");
        }
        GD.Print($"ps5cache: {_opt.Mission} shown in {(System.Diagnostics.Stopwatch.GetTimestamp() - began) / (double)System.Diagnostics.Stopwatch.Frequency:0} s");
        if (IsInstanceValid(this) && IsInsideTree()) Ps5Tour.Next(tree);
    }
}
