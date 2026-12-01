// PS5: a stress test of the collector, for a crash seen twice while a mission loads (a damaged object met by the
// collector). With a file data/gc-test the title runs it for three minutes: threads that keep changing references in
// long-lived objects and call out to native code, with collections in between, and every object's contents checked.
// The file is removed at the start, so a crash does not repeat at the next start.
using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;

namespace I76.Game.Boot;

internal static class Ps5GcTest
{
    private const string Marker = "/app0/data/gc-test";

    /// <summary>A line for the screen, set by the test's thread and shown by the overlay.</summary>
    public static volatile string? Status;

    public static void StartIfAsked()
    {
        if (!File.Exists(Marker)) return;
        File.Delete(Marker);
        new Thread(() => Run(180, text => { Status = text; if (text.EndsWith("FAILED")) Godot.GD.PrintErr(text); })) { IsBackground = true }.Start();
    }

    private sealed class Node
    {
        public int Tag;
        public int[] Data = [];
        public Node? Left, Right;
        public string Name = "";
    }

    private static Node Build(int tag, int depth, Random random)
    {
        var node = new Node { Tag = tag, Data = new int[1 + random.Next(24)], Name = tag.ToString() };
        Array.Fill(node.Data, tag);
        if (depth > 0) (node.Left, node.Right) = (Build(tag, depth - 1, random), Build(tag, depth - 1, random));
        return node;
    }

    private static bool Sound(Node node, int tag) =>
        node.Tag == tag && node.Name == tag.ToString() && node.Data.All(v => v == tag)
        && (node.Left is null || Sound(node.Left, tag)) && (node.Right is null || Sound(node.Right, tag));

    public static long Run(int seconds, Action<string> report)
    {
        long checks = 0, errors = 0;
        bool stop = false;
        var workers = Enumerable.Range(0, 6).Select(w => new Thread(() =>
        {
            var random = new Random(w);
            var kept = new Node?[2048]; // old after a few collections: what is stored in it afterwards is young
            for (int i = 0; !Volatile.Read(ref stop); i++)
            {
                int slot = random.Next(kept.Length), tag = random.Next();
                if (kept[slot] is { } old && random.Next(4) == 0)
                {
                    if (!Sound(old, old.Tag)) Interlocked.Increment(ref errors);
                    old.Left = Build(old.Tag, 1, random); // a young object under an old one
                    Interlocked.Increment(ref checks);
                }
                else kept[slot] = Build(tag, 2, random);
                Thread.Yield(); // out to native code and back
                if ((i & 1023) == 0) _ = File.Exists(Marker);
            }
        }) { IsBackground = true }).ToList();
        workers.ForEach(t => t.Start());
        var clock = Stopwatch.StartNew();
        long next = 0;
        for (int round = 0; clock.Elapsed.TotalSeconds < seconds; round++)
        {
            GC.Collect(round % 50 == 49 ? 2 : round % 10 == 9 ? 1 : 0);
            Thread.Sleep(2);
            if (clock.ElapsedMilliseconds >= next)
            {
                next += 5000;
                report($"ps5gc-test: {clock.Elapsed.TotalSeconds:0} of {seconds} s, {round + 1} forced collections, "
                       + $"{Interlocked.Read(ref checks)} checks, {Interlocked.Read(ref errors)} damaged");
            }
        }
        Volatile.Write(ref stop, true);
        workers.ForEach(t => t.Join());
        report($"ps5gc-test: finished, {GC.CollectionCount(0)} collections, {checks} checks, {errors} damaged: {(errors == 0 ? "PASSED" : "FAILED")}");
        return errors;
    }
}
