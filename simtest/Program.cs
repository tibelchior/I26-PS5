// Step 1 of the I26 PS5 port: does the C# runtime and I26's simulation work on the console?
// Runs a few runtime checks (GC, threads, exceptions, reflection, files), then a mission headless,
// printing the simulation's state hash so a console run can be compared with a computer run.
//
//   simtest [INSTALL_DIR [LOG_FILE [MISSION [SECONDS]]]]
//
// With no arguments (the PS5 title): /app0/i76, /app0/simtest.log, t01, 60.
using System.Diagnostics;
using System.Globalization;
using System.Reflection;
using I76.Formats.Assembly;
using I76.Formats.Vfs;
using I76.Sim.Missions;
using I76.Sim.Session;

string installDir = args.Length > 0 ? args[0] : "/app0/i76";
string logPath = args.Length > 1 ? args[1] : "/app0/simtest.log";
string mission = args.Length > 2 ? args[2] : "t01";
float seconds = args.Length > 3 ? float.Parse(args[3], CultureInfo.InvariantCulture) : 60;

// On the console (/app0 exists) the test writes only the log file: .NET's console is tried once, in its own check at
// the end, so that trouble there cannot stop the checks before it.
bool onConsole = Directory.Exists("/app0");
StreamWriter? file = null;
try { file = new StreamWriter(logPath) { AutoFlush = true }; }
catch (Exception ex) { Console.Error.WriteLine($"no log file {logPath}: {ex.Message}"); }

void Log(string line)
{
    file?.WriteLine(line);   // the file first: whether the console works is one of the questions
    if (!onConsole) Console.Error.WriteLine(line);
}

int failures = 0;
void Check(string name, Func<string> test)
{
    var sw = Stopwatch.StartNew();
    Log($"{name}: ...");   // written first, so a crash shows which test it was
    try { var r = test(); Log($"{name}: ok, {r} ({sw.ElapsedMilliseconds} ms)"); }
    catch (Exception ex)
    {
        failures++;
        Log($"{name}: FAILED {ex.GetType().Name}: {ex.Message}");   // first: the stack trace is one of the questions
        Log(ex.ToString());
    }
}

Log($"simtest: {Environment.ProcessorCount} processors, 64-bit {Environment.Is64BitProcess}");

// what the collector was configured with (the console build bounds both: its memory is backed when reserved)
var gc = GC.GetConfigurationVariables();
Log("gc settings: " + string.Join(", ", new[] { "GCHeapHardLimit", "GCRegionRange" }
    .Select(k => $"{k}={(gc.TryGetValue(k, out var v) ? v : "?")}")));

if (File.Exists("/proc/self/maps"))   // computer only: the largest reservations show what the settings did
{
    var sizes = File.ReadAllLines("/proc/self/maps").Select(l => l.Split(' ')[0].Split('-'))
        .Select(p => (long)(Convert.ToUInt64(p[1], 16) - Convert.ToUInt64(p[0], 16))).ToList();
    // neighbouring mappings with different protections are one reservation, so add up the big total too
    Log($"largest mapping {sizes.Max() >> 20} MB, all mappings {sizes.Sum() >> 20} MB");
}

Check("exceptions", () =>
{
    int caught = 0, finallies = 0;
    for (int i = 0; i < 1000; i++)
    {
        try { try { Deep(8); } finally { finallies++; } }
        catch (InvalidOperationException) { caught++; }
    }
    // a hardware fault becomes a managed exception through a signal handler
    string nullRef = "not raised";
    try { string? s = Null(); _ = s!.Length; }
    catch (NullReferenceException) { nullRef = "raised"; }
    if (caught != 1000 || finallies != 1000) throw new Exception($"caught {caught}, finally {finallies}");
    return $"1000 thrown and caught, null reference {nullRef}";
});

Check("gc", () =>
{
    var keep = new byte[64][];
    long sum = 0;
    for (int i = 0; i < 200_000; i++)
    {
        var a = new byte[1024 + i % 4096];
        a[0] = (byte)i;
        keep[i % keep.Length] = a;
        sum += a[0];
    }
    GC.Collect();
    GC.WaitForPendingFinalizers();
    return $"collections {GC.CollectionCount(0)}/{GC.CollectionCount(1)}/{GC.CollectionCount(2)}, heap {GC.GetTotalMemory(true) >> 10} KB, sum {sum}";
});

// threads in steps of rising difficulty, so a stop shows which one
Check("one thread", () =>
{
    int n = 0;
    var t = new Thread(() => n = 41 + 1);
    t.Start();
    t.Join();
    return n == 42 ? "started and joined" : throw new Exception($"{n}");
});

long AllocateOnSixThreads(int collections)
{
    long total = 0;
    var threads = Enumerable.Range(0, 6).Select(_ => new Thread(() =>
    {
        long n = 0;
        var kept = new int[8][];   // kept, so the compiler cannot drop the allocations
        for (int i = 0; i < 100_000; i++) n += (kept[i & 7] = new int[64]).Length;
        GC.KeepAlive(kept);
        Interlocked.Add(ref total, n);
    })).ToList();
    threads.ForEach(t => t.Start());
    for (int i = 0; i < collections; i++) GC.Collect();
    threads.ForEach(t => t.Join());
    if (total != 6 * 100_000 * 64) throw new Exception($"{total}");
    return total;
}

Check("six allocating threads", () => $"{AllocateOnSixThreads(0)} ints");
// the collector has to suspend running threads
Check("collect while threads run", () => $"{AllocateOnSixThreads(20)} ints, collections {GC.CollectionCount(0)}");
Check("parallel for", () =>
{
    long parallel = 0;
    Parallel.For(0, 10_000, i => Interlocked.Add(ref parallel, i));
    return parallel == 49_995_000 ? "thread pool" : throw new Exception($"{parallel}");
});
Check("timer", () =>
{
    var task = Task.Run(async () => { await Task.Delay(50); return 42; });
    return task.Wait(5000) && task.Result == 42 ? "Task.Delay" : throw new TimeoutException("Task.Delay did not finish");
});

Check("suspend a busy thread", () =>
{
    // a loop with no calls and no allocations can only be stopped by a signal
    bool stop = false;
    long spins = 0;
    var t = new Thread(() => { while (!Volatile.Read(ref stop)) spins++; });
    t.Start();
    Thread.Sleep(20);
    for (int i = 0; i < 10; i++) GC.Collect();
    Volatile.Write(ref stop, true);
    t.Join();
    return $"{spins} spins";
});

Check("reflection", () =>
{
    // what the simulation's savestate copy does
    var clone = typeof(object).GetMethod("MemberwiseClone", BindingFlags.Instance | BindingFlags.NonPublic)!
        .CreateDelegate<Func<object, object>>();
    var source = new Probe { A = 7, B = "x" };
    var copy = (Probe)clone(source);
    int fields = typeof(Probe).GetFields(BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic).Length;
    if (copy.A != 7 || fields != 2) throw new Exception($"{copy.A}, {fields} fields");
    return "clone and field list";
});

Check("files", () =>
{
    Log($"  current directory {Environment.CurrentDirectory}, folder {(Directory.Exists(installDir) ? "found" : "MISSING")}");
    var found = Directory.EnumerateFiles(installDir).Count();
    Log($"  {found} files listed");
    using var f = File.OpenRead(Directory.EnumerateFiles(installDir).First(p => p.EndsWith(".ZFS", StringComparison.OrdinalIgnoreCase)));
    var head = new byte[16];
    f.ReadExactly(head);
    return $"{found} files in {installDir}, archive starts {Convert.ToHexString(head, 0, 4)}";
});

Check("checksums", () =>
{
    // the game hashes map files, palettes and its mesh cache: the same digests on the console as on the computer
    var data = Enumerable.Range(0, 100_000).Select(i => (byte)(i * 31 + (i >> 8))).ToArray();
    string Short(byte[] d) => Convert.ToHexString(d, 0, 8).ToLowerInvariant();
    using var running = System.Security.Cryptography.IncrementalHash.CreateHash(System.Security.Cryptography.HashAlgorithmName.SHA256);
    running.AppendData(data, 0, 12345);
    running.AppendData(data, 12345, data.Length - 12345);
    var sha256 = System.Security.Cryptography.SHA256.HashData(data);
    if (!running.GetHashAndReset().AsSpan().SequenceEqual(sha256)) throw new Exception("incremental SHA-256 differs");
    return $"md5 {Short(System.Security.Cryptography.MD5.HashData(data))} sha1 {Short(System.Security.Cryptography.SHA1.HashData(data))} sha256 {Short(sha256)}";
});

Check($"mission {mission}", () =>
{
    var install = new GameInstall(installDir);
    var vfs = new AssetVfs(install);
    var asm = new ModelAssembler(vfs);
    var msnPath = install.FindMission(mission) ?? throw new FileNotFoundException(mission);
    var w = new MissionWorld(vfs, asm, msnPath);
    var setup = MissionSetup.Build(vfs, w, asm, null, melee: null, rand: new I76.Sim.Rng.CrtRand(1));
    if (setup.Script is null) throw new Exception("no script");
    var session = new SimSession(setup);
    if (setup.World.Player is { } driven) session.AddDriver(driven);
    int ticks = (int)(seconds / session.TickSeconds);
    Log($"  {setup.Cars.Count} cars, {setup.Entities.Count} entities, {ticks} ticks");
    var inputs = new List<CarInput>();
    var sw = Stopwatch.StartNew();
    double worst = 0;
    long hashTicks = 0;
    for (int i = 1; i <= ticks; i++)
    {
        long before = Stopwatch.GetTimestamp();
        session.Tick(inputs);
        worst = Math.Max(worst, Stopwatch.GetElapsedTime(before).TotalMilliseconds);
        if (i % 100 == 0 || i == ticks)
        {
            before = Stopwatch.GetTimestamp();
            Log($"  tick {i}: hash {session.StateHash():x16}");
            hashTicks += Stopwatch.GetTimestamp() - before;
        }
    }
    double simMs = sw.Elapsed.TotalMilliseconds - hashTicks * 1000.0 / Stopwatch.Frequency;
    return $"{ticks} ticks, {simMs / ticks:0.000} ms a tick, worst {worst:0.0} ms, GC gen2 {GC.CollectionCount(2)}";
});

// not needed by the simulation, wanted by the game later: kept last
Check("console", () =>
{
    Console.Error.WriteLine("simtest: a line through Console.Error");
    Console.WriteLine("simtest: a line through Console.Out");
    return "written (both lines belong in runtime.log)";
});
Check("error text", () =>
{
    try { Deep(3); }
    catch (InvalidOperationException ex)
    {
        // a line before each step, so a stop shows which one
        Log($"  message: {ex.Message}");
        Log("  frames ...");
        Log($"  {new StackTrace(ex).FrameCount} frames");
        Log("  stack trace ...");
        Log(ex.StackTrace ?? "(none)");
        Log("  full text ...");
        Log(ex.ToString());
        return "stack trace made";
    }
    throw new Exception("not thrown");
});

Log(failures == 0 ? "simtest: ALL PASSED" : $"simtest: {failures} FAILED");
file?.Dispose();
return failures;

static void Deep(int n)
{
    if (n == 0) throw new InvalidOperationException("deep");
    Deep(n - 1);
}

[System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]
static string? Null() => null;

internal sealed class Probe
{
    public int A;
    public string B = "";
}
