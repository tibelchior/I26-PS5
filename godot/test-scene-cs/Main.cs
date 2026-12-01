// Stage G3: a C# script drives the Forward+ scene on the PS5, compiled ahead of time and linked into the title.
// Checks the parts of C# in Godot that a game leans on (signals, exported values, async, threads), then measures how
// long the garbage collector stops the picture: 15 s quiet, then 20 s making garbage as a busy game would.
// Left stick moves the ball, CROSS beeps, OPTIONS quits; it also quits by itself after 45 s.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Linq;
using System.Threading.Tasks;
using Godot;

public partial class Main : Node3D
{
    private const double QuietUntil = 15, BusyUntil = 35, Limit = 45;

    [Export] public float SpinSpeed { get; set; } // 0.7, set in main.tscn

    [Signal] public delegate void CheckedEventHandler(string name, int value);

    private readonly Node3D _spinner = new();
    private readonly MeshInstance3D _player = new();
    private readonly Label _label = new();
    private readonly AudioStreamPlayer _beeps = new();
    private readonly Stopwatch _frame = Stopwatch.StartNew();
    private readonly List<byte[]> _live = new();
    private readonly List<string> _results = new();
    private double _time;
    private int _second, _passed, _failed, _next;
    private Phase _quiet = new("quiet"), _busy = new("making garbage");
    private bool _finished;

    private sealed class Phase(string name)
    {
        public readonly string Name = name;
        public int Frames, Gen0, Gen1, Gen2, Slow;
        public double Total, Worst;
        private int _start0 = -1, _start1, _start2;
        private TimeSpan _startPause;
        public double PauseMs;

        public void Add(double ms)
        {
            if (_start0 < 0)
            {
                (_start0, _start1, _start2) = (GC.CollectionCount(0), GC.CollectionCount(1), GC.CollectionCount(2));
                _startPause = GC.GetTotalPauseDuration();
                return; // the first frame belongs to what came before
            }
            Frames++;
            Total += ms;
            Worst = Math.Max(Worst, ms);
            if (ms > 25) Slow++;
            (Gen0, Gen1, Gen2) = (GC.CollectionCount(0) - _start0, GC.CollectionCount(1) - _start1, GC.CollectionCount(2) - _start2);
            PauseMs = (GC.GetTotalPauseDuration() - _startPause).TotalMilliseconds;
        }

        public override string ToString() =>
            $"{Name}: {Frames} frames, average {Total / Math.Max(1, Frames):0.0} ms, worst {Worst:0.0} ms, over 25 ms {Slow}; " +
            $"collections {Gen0}/{Gen1}/{Gen2}, collector stopped the game {PauseMs:0} ms in all";
    }

    private void Result(string name, bool ok, string detail)
    {
        if (ok) _passed++; else _failed++;
        _results.Add($"{name}: {(ok ? "ok" : "FAILED")}");
        GD.Print($"cs: {name}: {(ok ? "ok" : "FAILED")}, {detail}");
    }

    private static StandardMaterial3D Material(Color colour, float metallic, float roughness, float glow = 0)
    {
        var m = new StandardMaterial3D { AlbedoColor = colour, Metallic = metallic, Roughness = roughness };
        if (glow > 0) (m.EmissionEnabled, m.Emission, m.EmissionEnergyMultiplier) = (true, colour, glow);
        return m;
    }

    private void Shape(Mesh mesh, Vector3 at, Material material, Node parent, MeshInstance3D node = null)
    {
        node ??= new MeshInstance3D();
        (node.Mesh, node.MaterialOverride, node.Position) = (mesh, material, at);
        parent.AddChild(node);
    }

    private static AudioStreamWav Tone(float hz, float seconds)
    {
        const int rate = 48000;
        int count = (int)(rate * seconds);
        var data = new byte[count * 4];
        for (int i = 0; i < count; i++)
        {
            float fade = Math.Min(1f, Math.Min(i, count - i) / 480f);
            short v = (short)(MathF.Sin(MathF.Tau * hz * i / rate) * 16000 * fade);
            data[i * 4] = data[i * 4 + 2] = (byte)v;
            data[i * 4 + 1] = data[i * 4 + 3] = (byte)(v >> 8);
        }
        return new AudioStreamWav { Format = AudioStreamWav.FormatEnum.Format16Bits, MixRate = rate, Stereo = true, Data = data };
    }

    public override void _Ready()
    {
        GD.Print($"cs: started on {OS.GetName()}, .NET {System.Environment.Version}, {System.Environment.ProcessorCount} processors, " +
                 $"GPU {RenderingServer.GetVideoAdapterName()}");
        BuildScene();
        RunChecks();
    }

    private void BuildScene()
    {
        var environment = new Godot.Environment
        {
            BackgroundMode = Godot.Environment.BGMode.Sky,
            Sky = new Sky { SkyMaterial = new ProceduralSkyMaterial() },
            SsaoEnabled = true,
            GlowEnabled = true,
            TonemapMode = Godot.Environment.ToneMapper.Filmic,
        };
        AddChild(new WorldEnvironment { Environment = environment });
        AddChild(new DirectionalLight3D { RotationDegrees = new Vector3(-45, 35, 0), ShadowEnabled = true });
        var camera = new Camera3D();
        AddChild(camera);
        camera.LookAtFromPosition(new Vector3(0, 5, 10), new Vector3(0, 0.5f, 0));
        Shape(new PlaneMesh { Size = new Vector2(40, 40) }, Vector3.Zero, Material(new Color(0.55f, 0.42f, 0.28f), 0, 0.9f), this);
        AddChild(_spinner);
        for (int i = 0; i < 8; i++)
        {
            float angle = Mathf.Tau * i / 8;
            Mesh mesh = (i % 4) switch { 0 => new BoxMesh(), 1 => new SphereMesh(), 2 => new TorusMesh(), _ => new CylinderMesh() };
            Shape(mesh, new Vector3(Mathf.Cos(angle) * 4, 1, Mathf.Sin(angle) * 4),
                Material(Color.FromHsv(i / 8f, 0.8f, 0.9f), 0.1f + 0.8f * (i % 2), 0.15f + 0.1f * i), _spinner);
        }
        Shape(new SphereMesh(), new Vector3(0, 1, 0), Material(new Color(1, 0.7f, 0.2f), 0, 0.5f, 4), this, _player);
        var layer = new CanvasLayer();
        AddChild(layer);
        _label.Position = new Vector2(60, 50);
        _label.AddThemeFontSizeOverride("font_size", 30);
        layer.AddChild(_label);
        AddChild(_beeps);
        _beeps.Stream = Tone(880, 0.3f);
    }

    private async void RunChecks()
    {
        try
        {
            Result("exported value", Mathf.IsEqualApprox(SpinSpeed, 0.7f), $"SpinSpeed {SpinSpeed} from the scene file");

            string got = null;
            Checked += (name, value) => got = $"{name} {value}";
            EmitSignal(SignalName.Checked, "signal", 42);
            Result("C# signal", got == "signal 42", $"received '{got}'");

            int caught = 0;
            for (int i = 0; i < 100; i++)
            {
                try { ((string)null)!.ToString(); }
                catch (NullReferenceException) { caught++; }
            }
            Result("exceptions", caught == 100, $"{caught} of 100 caught");

            var dictionary = new Godot.Collections.Dictionary { ["a"] = 1, ["b"] = new Vector3(1, 2, 3) };
            var array = new Godot.Collections.Array<int> { 3, 1, 2 };
            array.Sort();
            Result("engine values", (int)dictionary["a"] == 1 && ((Vector3)dictionary["b"]).Y == 2 && array.SequenceEqual(new[] { 1, 2, 3 }),
                $"dictionary of {dictionary.Count}, array {string.Join(",", array)}");

            int timer = 0;
            var tree = GetTree();
            tree.CreateTimer(0.2).Timeout += () => timer++;
            await ToSignal(tree.CreateTimer(0.5), SceneTreeTimer.SignalName.Timeout);
            Result("timers and await", timer == 1, $"timer fired {timer} time(s) while waiting");

            long sum = await Task.Run(() => Enumerable.Range(0, 1_000_000).AsParallel().Sum(i => (long)i));
            Result("threads", sum == 499999500000, $"sum {sum} from the thread pool");

            await ToSignal(tree, SceneTree.SignalName.ProcessFrame);
            string deferred = null;
            await Task.Run(() => Callable.From(() => deferred = "done").CallDeferred());
            await ToSignal(tree.CreateTimer(0.2), SceneTreeTimer.SignalName.Timeout);
            Result("call from a thread", deferred == "done", $"deferred call: {deferred ?? "never ran"}");

            using var file = FileAccess.Open("res://main.tscn", FileAccess.ModeFlags.Read);
            Result("pack files", file != null && file.GetLength() > 0, $"main.tscn {file?.GetLength()} bytes");
        }
        catch (Exception e)
        {
            Result("checks", false, $"{e.GetType().Name}: {e.Message}");
        }
        GD.Print($"cs: checks done, {_passed} passed, {_failed} failed");
    }

    public override void _Input(InputEvent @event)
    {
        if (@event is not InputEventJoypadButton { Pressed: true } button) return;
        GD.Print($"cs: button {button.ButtonIndex} down");
        if (button.ButtonIndex == JoyButton.A) _beeps.Play();
        if (button.ButtonIndex == JoyButton.Start) Finish("OPTIONS pressed");
    }

    public override void _Process(double delta)
    {
        double ms = _frame.Elapsed.TotalMilliseconds;
        _frame.Restart();
        _time += delta;
        _spinner.RotateY((float)delta * SpinSpeed);

        var pads = Input.GetConnectedJoypads();
        if (pads.Count > 0)
        {
            var stick = new Vector2(Input.GetJoyAxis(pads[0], JoyAxis.LeftX), Input.GetJoyAxis(pads[0], JoyAxis.LeftY));
            if (stick.Length() > 0.15f)
                _player.Position = (_player.Position + new Vector3(stick.X, 0, stick.Y) * (float)delta * 5)
                    .Clamp(new Vector3(-12, 1, -12), new Vector3(12, 1, 12));
        }

        // Skip the first seconds: shaders and the checks above.
        if (_time > 3 && _time <= QuietUntil) _quiet.Add(ms);
        if (_time > QuietUntil && _time <= BusyUntil)
        {
            // 1 MB of short-lived objects a frame, and a 64 MB set that keeps changing (collections of every age).
            for (int i = 0; i < 4096; i++) GC.KeepAlive(new byte[232]);
            for (int i = 0; i < 4; i++)
            {
                var block = new byte[64 * 1024];
                if (_live.Count < 1024) _live.Add(block); else _live[_next++ % 1024] = block;
            }
            _busy.Add(ms);
        }

        _label.Text = $"C# on {OS.GetName()}: {_passed} checks passed, {_failed} failed\n{string.Join("\n", _results)}\n\n{_quiet}\n{_busy}\n\n" +
                      $"left stick moves the ball, CROSS beeps, OPTIONS quits\n{Engine.GetFramesPerSecond()} fps, closes in {(int)(Limit - _time)} s";

        if ((int)_time > _second)
        {
            _second = (int)_time;
            if (_second % 5 == 0) GD.Print($"cs: {_second} s, {Engine.GetFramesPerSecond()} fps, heap {GC.GetTotalMemory(false) >> 20} MB");
            if (_second == (int)QuietUntil || _second == (int)BusyUntil) GD.Print($"cs: {(_second == (int)QuietUntil ? _quiet : _busy)}");
        }
        if (_time > Limit) Finish("time limit");
    }

    private void Finish(string why)
    {
        if (_finished) return;
        _finished = true;
        GD.Print($"cs: {_quiet}");
        GD.Print($"cs: {_busy}");
        GD.Print($"cs: done ({why}), {_passed} passed, {_failed} failed");
        GetTree().Quit();
    }
}
