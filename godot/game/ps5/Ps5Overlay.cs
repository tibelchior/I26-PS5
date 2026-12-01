// PS5: the statistics overlay and the shader cache builder's label, over every scene of the run.
// Plain Godot nodes driven from the tree's frame signal (no script class of our own, so the game pack needs no change).
using System;
using System.IO;
using Godot;

namespace I76.Game.Boot;

/// <summary>
/// The statistics display of the earlier ports (DiRT's DXVK_HUD, as redone for UT99): at the left edge in the middle of the
/// screen, the frame rate and below it the frame-time graph (420 frames, newest at the right) with its minimum and maximum;
/// the DiRT display's draw call and pipeline counts under it. Holding L3 and R3 together for two seconds switches it, and the choice is kept.
/// </summary>
internal static class Ps5Overlay
{
    private const string Kept = "/app0/data/show-stats";
    private const int Frames = 420;
    private const double HoldSeconds = 2.0;

    private static SceneTree? _tree;
    private static Control? _graph;
    private static Label? _message;
    private static readonly float[] Ms = new float[Frames];
    private static readonly Vector2[] Points = new Vector2[Frames];
    private static int _head, _count, _sampled;
    private static ulong _last, _sampledAt, _heldSince, _messageUntil;
    private static bool _on, _switched;
    private static string _fps = "0.0", _counts = "";

    public static void Install(SceneTree tree)
    {
        if (_tree is not null) return;
        _tree = tree;
        _on = File.Exists(Kept);
        var layer = new CanvasLayer { Layer = 127, Name = "Ps5Overlay", ProcessMode = Node.ProcessModeEnum.Always };
        _graph = new Control { MouseFilter = Control.MouseFilterEnum.Ignore, Visible = _on };
        _graph.Draw += Draw;
        layer.AddChild(_graph);
        _message = new Label { MouseFilter = Control.MouseFilterEnum.Ignore, Position = new Vector2(24, 16), Visible = false };
        _message.AddThemeFontSizeOverride("font_size", 24);
        _message.AddThemeColorOverride("font_outline_color", new Color(0, 0, 0));
        _message.AddThemeConstantOverride("outline_size", 6);
        layer.AddChild(_message);
        tree.Root.CallDeferred(Node.MethodName.AddChild, layer);
        tree.ProcessFrame += Tick;
        Ps5GcTest.StartIfAsked();
    }

    /// <summary>A line at the top of the screen; for <paramref name="seconds"/>, or until another when 0.</summary>
    public static void Say(string text, double seconds = 0)
    {
        if (_message is null) return;
        _message.Text = text;
        float scale = _message.GetViewportRect().Size.Y / 1080f; // the same size on the screen at every resolution
        _message.Scale = new Vector2(scale, scale);
        _message.Position = new Vector2(24, 16) * scale;
        _message.Visible = true;
        _messageUntil = seconds > 0 ? Time.GetTicksMsec() + (ulong)(seconds * 1000) : 0;
    }

    private static void Tick()
    {
        ulong now = Time.GetTicksUsec(), msNow = now / 1000;
        if (_last != 0)
        {
            Ms[_head] = Math.Min((now - _last) / 1000f, 500f);
            _head = (_head + 1) % Frames;
            _count = Math.Min(_count + 1, Frames);
            _sampled++;
        }
        _last = now;
        if (now - _sampledAt >= 500_000)
        {
            _fps = (_sampled * 1_000_000.0 / (now - _sampledAt)).ToString("0.0", System.Globalization.CultureInfo.InvariantCulture);
            _sampled = 0;
            _sampledAt = now;
            if (_on)
            {
                double pipelines = Performance.GetMonitor(Performance.Monitor.PipelineCompilationsCanvas) + Performance.GetMonitor(Performance.Monitor.PipelineCompilationsMesh)
                    + Performance.GetMonitor(Performance.Monitor.PipelineCompilationsSurface) + Performance.GetMonitor(Performance.Monitor.PipelineCompilationsDraw)
                    + Performance.GetMonitor(Performance.Monitor.PipelineCompilationsSpecialization);
                _counts = $"draws {Performance.GetMonitor(Performance.Monitor.RenderTotalDrawCallsInFrame):0}   pipelines {pipelines:0}";
            }
        }

        // L3 and R3 held for two seconds switch the statistics, once per hold
        if (Godot.Input.IsJoyButtonPressed(0, JoyButton.LeftStick) && Godot.Input.IsJoyButtonPressed(0, JoyButton.RightStick))
        {
            if (_heldSince == 0) _heldSince = msNow;
            else if (!_switched && msNow - _heldSince >= HoldSeconds * 1000)
            {
                _switched = true;
                _on = !_on;
                if (_graph is not null) _graph.Visible = _on;
                try { if (_on) File.WriteAllText(Kept, ""); else File.Delete(Kept); }
                catch (Exception e) { GD.Print($"ps5: statistics choice not kept: {e.Message}"); }
                GD.Print($"ps5: statistics {(_on ? "on" : "off")}");
            }
        }
        else (_heldSince, _switched) = (0, false);

        if (_messageUntil != 0 && Time.GetTicksMsec() > _messageUntil && _message is not null) (_message.Visible, _messageUntil) = (false, 0);
        if (_on) _graph?.QueueRedraw();
        if (Ps5GcTest.Status is { } status) { Ps5GcTest.Status = null; Say(status, 8); }
        Ps5Tour.Tick(_tree!);
        Ps5Pad.Tick(_tree!);
    }

    private static void Draw()
    {
        if (_graph is null || _count < 2) return;
        var screen = _graph.GetViewportRect().Size;
        float scale = screen.Y / 1080f;
        var font = ThemeDB.FallbackFont;
        var red = new Color(1f, 0.25f, 0.25f);
        float hb = screen.Y / scale / 2 + 92;
        _graph.DrawSetTransform(Vector2.Zero, 0, new Vector2(scale, scale));
        void Text(float x, float y, string text, int size, Color color) =>
            _graph.DrawString(font, new Vector2(x, y), text, HorizontalAlignment.Left, -1, size, color);

        float sum = 0, min = float.MaxValue, max = 0;
        for (int i = 0; i < _count; i++) { float v = Ms[i]; sum += v; min = Math.Min(min, v); max = Math.Max(max, v); }
        float top = Math.Min(Math.Max(Math.Max(max, sum / _count * 2), 20f), 200f);

        Text(8, hb - 152, "FPS:", 18, red);
        Text(68, hb - 152, _fps, 18, Colors.White);
        Text(12, hb - 128, "min:", 14, red);
        Text(60, hb - 128, $"{min:0.0} ms", 14, Colors.White);
        Text(162, hb - 128, "max:", 14, red);
        Text(210, hb - 128, $"{max:0.0} ms", 14, Colors.White);

        const float gx = 8, gh = 80;
        float gy = hb - 120;
        _graph.DrawRect(new Rect2(gx, gy, Frames, gh), new Color(0, 0, 0, 0.75f));
        for (int column = 0; column < Frames; column++)
        {
            int back = Math.Min(Frames - 1 - column, _count - 1); // column 0 is the oldest
            float v = Ms[(_head - 1 - back + 2 * Frames) % Frames];
            Points[column] = new Vector2(gx + column, gy + gh - Math.Min(v / top, 1f) * gh);
        }
        _graph.DrawPolyline(Points, new Color(198 / 255f, 207 / 255f, 225 / 255f));
        Text(8, gy + gh + 20, _counts, 14, Colors.White);
    }
}
