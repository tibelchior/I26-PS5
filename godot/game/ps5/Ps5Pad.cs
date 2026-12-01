// PS5: what the pad's bindings cannot say, from the original Interstate '76 port's layout (I76-PS5): L1 tapped targets
// what is in front, L1 + Triangle steps through every camera, L3 is the nitrous (with the stick held back: reverse).
// Everything else is in the pad preset (patch.py). These go through the keys the commands have, so the game acts on them
// as it does on a keyboard.
using System.Collections.Generic;
using Godot;
using I76.Formats.Input;

namespace I76.Game.Boot;

internal static class Ps5Pad
{
    private static readonly Key[] Cameras = [Key.F1, Key.F2, Key.F3, Key.F6, Key.F7, Key.F8, Key.F9, Key.F10];
    private static readonly JoyButton[] Layer =
    [
        JoyButton.A, JoyButton.B, JoyButton.X, JoyButton.Y, JoyButton.RightShoulder, JoyButton.Back, JoyButton.Start,
        JoyButton.LeftStick, JoyButton.RightStick, JoyButton.DpadUp, JoyButton.DpadDown, JoyButton.DpadLeft, JoyButton.DpadRight,
    ];

    private static readonly List<(Key Key, ulong At)> Releases = [];
    private static bool _l1, _l1Used, _triangle, _l3;
    private static Key _nitrous = Key.None;
    private static int _camera;

    private static bool Down(JoyButton b) => Godot.Input.IsJoyButtonPressed(0, b);

    private static void Send(Key key, bool pressed)
    {
        if (key != Key.None) Godot.Input.ParseInputEvent(new InputEventKey { Keycode = key, PhysicalKeycode = key, Pressed = pressed });
    }

    private static void Tap(Key key)
    {
        Send(key, true);
        Releases.Add((key, Time.GetTicksMsec() + 100));
    }

    /// <summary>The key a command is on, or none.</summary>
    private static Key KeyFor(string command)
    {
        foreach (var block in Controls.Edit().Of(command))
            if (block.Terms.Length > 0 && !BindingTable.IsPad(block) && Controls.KeyNamed(block.Terms[0].Channel) is { } key) return key;
        return Key.None;
    }

    /// <summary>A press of the command's key, as an event.</summary>
    public static InputEventKey KeyEvent(string command)
    {
        var key = KeyFor(command);
        return new InputEventKey { Keycode = key, PhysicalKeycode = key, Pressed = true };
    }

    public static void Tick(SceneTree tree)
    {
        for (int i = Releases.Count - 1; i >= 0; i--)
            if (Time.GetTicksMsec() >= Releases[i].At) { Send(Releases[i].Key, false); Releases.RemoveAt(i); }

        bool l1 = Down(JoyButton.LeftShoulder), triangle = Down(JoyButton.Y), l3 = Down(JoyButton.LeftStick);
        bool driving = !tree.Paused && tree.CurrentScene is Main { Ps5Driving: true };

        if (l1 && !_l1) _l1Used = !driving;
        if (l1) foreach (var b in Layer) if (Down(b)) _l1Used = true;
        if (driving)
        {
            if (!l1 && _l1 && !_l1Used) Tap(KeyFor("frontal_target"));
            if (l1 && triangle && !_triangle) Tap(Cameras[_camera = (_camera + 1) % Cameras.Length]);
            if (l3 && !_l3 && !l1 && !Down(JoyButton.RightStick))
            {
                if (Godot.Input.GetJoyAxis(0, JoyAxis.LeftY) > 0.5f) Tap(KeyFor("reverse_direction"));
                else Send(_nitrous = KeyFor("special1"), true);
            }
        }
        if (_nitrous != Key.None && (!l3 || !driving))
        {
            Send(_nitrous, false);
            _nitrous = Key.None;
        }
        (_l1, _triangle, _l3) = (l1, triangle, l3);
    }
}

public partial class Main
{
    /// <summary>In a mission with no menu, map or notepad over it.</summary>
    internal bool Ps5Driving => _sim is not null && _menu is null && _picture is null;
}
