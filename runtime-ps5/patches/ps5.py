#!/usr/bin/env python3
# PS5 changes to the copied runtime sources (argument: the copy of dotnet/runtime/src). Safe to run again.
import pathlib
import sys

src = pathlib.Path(sys.argv[1])


def edit(path, old, new, marker=None):
    p = src / path
    text = p.read_text()
    if (marker or new) in text:
        return
    if text.count(old) != 1:
        sys.exit(f"{path}: expected one match of {old!r}, found {text.count(old)}")
    p.write_text(text.replace(old, new))


GC = "coreclr/gc/unix/gcenv.unix.cpp"

# The collector's memory comes from direct memory (12 GB), not the 448 MB of flexible memory that mmap uses.
# A reservation is backed completely when it is made, so commit has nothing to do and decommit only clears.
# Simple, and bounded by the heap hard limit the title is compiled with.
edit(GC, "// Reserve virtual memory range.\n// Parameters:\n//  size      - size of the virtual memory range\n//  alignment - requested memory alignment, 0 means no specific alignment requested\n//  flags     - flags to control special settings like write watching\n// Return:\n//  Starting virtual address of the reserved range\nstatic void* VirtualReserveInner",
     """extern "C" void* ps5gc_reserve(size_t size, size_t alignment);
extern "C" bool ps5gc_release(void* address, size_t size);

// Reserve virtual memory range.
static void* VirtualReserveInner""", marker="ps5gc_reserve")
p = src / GC
text = p.read_text()


def body(signature, new):
    """Replaces a function's whole body."""
    global text
    if f"/* ps5 */{new}" in text:
        return
    start = text.index(signature)
    open_brace = text.index("{", start)
    depth, i = 0, open_brace
    while True:
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        if depth == 0:
            break
        i += 1
    text = text[:open_brace] + "{ /* ps5 */" + new + "}" + text[i + 1:]


body("static void* VirtualReserveInner(", " return ps5gc_reserve(size, alignment); ")
body("bool GCToOSInterface::VirtualRelease(", " return ps5gc_release(address, size); ")
body("bool GCToOSInterface::VirtualCommit(", " return true; ")
body("bool GCToOSInterface::VirtualDecommit(", " memset(address, 0, size); return true; ")
body("bool GCToOSInterface::VirtualReset(", " return false; ")
body("uint64_t GCToOSInterface::GetPhysicalMemoryLimit(",
     " if (is_restricted) *is_restricted = false; return 4ull << 30; ")
p.write_text(text)

# mlock may be refused to a title; the page is only used to force other cores to synchronise.
edit(GC, """        int status = mlock(g_helperPage, OS_PAGE_SIZE);

        if (status != 0)
        {
            return false;
        }
""", """        mlock(g_helperPage, OS_PAGE_SIZE); /* ps5: not required */
        int status;
""")

# Before a collection, the other cores' pending writes must be visible, or a thread leaving native code can run on
# while the collector believes it stopped. The runtime relies on mprotect interrupting every core; not shown to be so
# on the console, so: report a failing mprotect, and also wait (a core's pending writes drain within microseconds).
# PS5_FLUSH=0 (data/args.txt) leaves the wait out, to compare.
edit(GC, """        status = mprotect(g_helperPage, OS_PAGE_SIZE, PROT_NONE);
""", """        status = mprotect(g_helperPage, OS_PAGE_SIZE, PROT_NONE);
        { static int once; if (status != 0 && !once++) fprintf(stderr, "ps5gc: mprotect failed, errno %d\\n", errno); }
        {
            static int wait = -1;
            if (wait < 0)
            {
                const char* v = getenv("PS5_FLUSH");
                wait = v && v[0] == '0' ? 0 : 200; /* ps5: wait after flush */
            }
            if (wait) usleep(wait);
        }
""", marker="ps5: wait after flush")

# Thread interruption: SIGUSR1 rather than a real-time signal.
PAL = "coreclr/nativeaot/Runtime/unix/PalRedhawkUnix.cpp"
p = src / PAL
text = p.read_text()
if "/* ps5 signal */" not in text:
    at = text.index("static struct sigaction g_previousActivationHandler;")
    text = text[:at] + "#undef INJECT_ACTIVATION_SIGNAL\n#define INJECT_ACTIVATION_SIGNAL SIGUSR1 /* ps5 signal */\nextern \"C\" void ps5_trace(const char*, uint64_t, uint64_t, uint64_t); /* ps5_main.c */\nextern \"C\" int ps5_pause_mode(void);\n" + text[at:]
    p.write_text(text)

# The assembly macro declares a second, never defined "_Name" for every routine. A normal linker ignores it;
# the title converter would turn each into an import that nothing exports.
edit("coreclr/nativeaot/Runtime/unix/unixasmmacrosamd64.inc", "        .global C_FUNC(_\\Name)\n", "        /* ps5: no _Name */\n")

# Thread interruption on the console: accept the signal whatever sender it names (only the title can signal itself).
# Nothing is printed from the handler (it interrupts whatever the thread was doing, stdio and the heap included): it
# only counts, for the title's "alive" lines.
edit(PAL, """    if (g_pHijackCallback != NULL && (siginfo->si_pid == getpid()""",
     """    { extern int ps5_activations; __atomic_add_fetch(&ps5_activations, 1, __ATOMIC_RELAXED); }
    ps5_trace("act-in", ((ucontext_t*)context)->uc_mcontext.mc_rip, ((ucontext_t*)context)->uc_mcontext.mc_rsp, 0);
    if (g_pHijackCallback != NULL && (true || siginfo->si_pid == getpid() /* ps5 */""", marker="&ps5_activations")
edit(PAL, """    pThread->SetActivationPending(true);
""", """    if (ps5_pause_mode() == 2) return; /* ps5 pause off */
    pThread->SetActivationPending(true);
""", marker="ps5 pause off")
edit(PAL, """    int status = pthread_kill(*threadHandle->GetObject(), INJECT_ACTIVATION_SIGNAL);
""", """    int status = pthread_kill(*threadHandle->GetObject(), INJECT_ACTIVATION_SIGNAL);
    ps5_trace("act-sent", (uintptr_t)*threadHandle->GetObject(), (uint64_t)status, 0);
    { static int sent; if (status != 0 && sent++ < 8) fprintf(stderr, "ps5pal: pthread_kill -> %d\\n", status); }
""", marker="ps5pal: pthread_kill")
edit(PAL, """        pStackHighOut = (uint8_t*)pStackLowOut + stackSize;
#endif // __APPLE__""", """        pStackHighOut = (uint8_t*)pStackLowOut + stackSize;
        /* ps5: thread stack */
#endif // __APPLE__""", marker="ps5: thread stack")

# Console.Error fails on the console with "Invalid argument": say which step of the console setup it is.
SIG = "native/libs/System.Native/pal_signal.c"
edit(SIG, """    if (SystemNative_Pipe(g_signalPipe, PAL_O_CLOEXEC) != 0)
    {
""", """    if (SystemNative_Pipe(g_signalPipe, PAL_O_CLOEXEC) != 0)
    {
        { static int once; if (!once++) fprintf(stderr, "ps5signal: pipe failed, errno %d\\n", errno); }
""", marker="ps5signal: pipe")
edit(SIG, """        if (pthread_create(&handlerThread, &attr, SignalHandlerLoop, readFdPtr) == 0)
""", """        int rc = pthread_create(&handlerThread, &attr, SignalHandlerLoop, readFdPtr);
        if (rc != 0) { static int once; if (!once++) fprintf(stderr, "ps5signal: handler thread -> %d, errno %d\\n", rc, errno); }
        if (rc == 0)
""", marker="ps5signal: handler")
edit(SIG, "#include <stdlib.h>\n", "#include <stdlib.h>\n#include <stdio.h> /* ps5 */\n", marker="<stdio.h> /* ps5 */")

# A title has no dladdr (libps5platform's answers "not found"), so the runtime knew neither where its own module starts
# nor its name; making the text of an exception with its stack trace ended the title. One image: answer directly.
edit(PAL, """    Dl_info info;
    int st = dladdr(pointer, &info);
    if (st != 0)
    {
        moduleHandle = info.dli_fbase;
    }
""", """    extern char __ps5_text_start[], __ps5_image_end[]; /* ps5 module */
    if ((char*)pointer >= __ps5_text_start && (char*)pointer < __ps5_image_end)
    {
        moduleHandle = (HANDLE)__ps5_text_start;
    }
""", marker="ps5 module */")
p = src / PAL
text = p.read_text()
if "ps5 name */" not in text:
    start = text.index("    Dl_info dl;\n    if (dladdr(moduleBase, &dl) == 0)")
    end = text.index("#endif // defined(HOST_WASM)", start)
    p.write_text(text[:start] + '    *pModuleNameOut = "eboot.bin"; /* ps5 name */\n    return 9;\n' + text[end:])

# ... and says when the handler is done, so that a title that dies inside it shows in the trace.
edit(PAL, """        errno = savedErrNo;
    }

    Thread* pThread = ThreadStore::GetCurrentThreadIfAvailable();""", """        errno = savedErrNo;
    }
    ps5_trace("act-out", ((ucontext_t*)context)->uc_mcontext.mc_rip, 0, 0);

    Thread* pThread = ThreadStore::GetCurrentThreadIfAvailable();""", marker='ps5_trace("act-out"')

# Breadcrumbs through a collection, for the title's data/trace.log, and other ways to pause threads (ps5_main.c).
RT = "coreclr/nativeaot/Runtime/"
DECLARE = ('extern "C" void ps5_trace(const char*, uint64_t, uint64_t, uint64_t); /* ps5 trace */\n'
           'extern "C" int ps5_pause_mode(void);\n')


def before(path, anchor, new, marker):
    edit(path, anchor, new + anchor, marker=marker)


def after(path, anchor, new, marker):
    edit(path, anchor, anchor + new, marker=marker)


T = RT + "thread.cpp"
before(T, "void Thread::Hijack()\n{", DECLARE, "/* ps5 trace */")
before(T, "    if (pThread->m_pTransitionFrame != NULL)\n    {\n        // This thread has already made it",
       '    ps5_trace("hj-enter", (uint64_t)pThread, (uint64_t)pThreadContext->GetIp(), (uint64_t)pThread->m_pTransitionFrame);\n',
       'ps5_trace("hj-enter"')
before(T, "            pThread->InlineSuspend(pThreadContext);\n",
       '            if (ps5_pause_mode() == 1) { ps5_trace("hj-left", 0, 0, 0); return; }\n'
       '            ps5_trace("hj-inline", (uint64_t)pThread, 0, 0);\n', 'ps5_trace("hj-inline"')
before(T, "    pThread->HijackReturnAddress(pThreadContext, &RhpGcProbeHijack);\n}",
       '    ps5_trace("hj-return", (uint64_t)pThread, 0, 0);\n', 'ps5_trace("hj-return"')
after(T, "        *ppvRetAddrLocation = (void*)pfnHijackFunction;\n",
      '        ps5_trace("hj-set", (uint64_t)ppvRetAddrLocation, (uint64_t)pvRetAddr, (uint64_t)retValueKind);\n',
      'ps5_trace("hj-set"')
after(T, "    WaitForGC(INTERRUPTED_THREAD_MARKER);\n",
      '    ps5_trace("hj-resumed", (uint64_t)this, 0, 0);\n', 'ps5_trace("hj-resumed"')

S = RT + "threadstore.cpp"
before(S, "void ThreadStore::SuspendAllThreads(bool waitForGCEvent)\n{", DECLARE, "/* ps5 trace */")
before(S, "#if defined(TARGET_ARM) || defined(TARGET_ARM64)\n    // Flush the store buffers on all CPUs, to ensure that all changes made so far are seen\n    // by the GC threads.",
       '    ps5_trace("gc-stopped", 0, 0, 0);\n', 'ps5_trace("gc-stopped"')
after(S, "void ThreadStore::ResumeAllThreads(bool waitForGCEvent)\n{\n",
      '    ps5_trace("gc-resume", 0, 0, 0);\n', 'ps5_trace("gc-resume"')

G = RT + "gcrhenv.cpp"
line = "    pThread->GcScanRoots(reinterpret_cast<void*>(ScanRootsCallbackWrapper), &sContext);\n"
edit(G, line, '    ps5_trace("gc-scan", (uint64_t)pThread, 0, 0);\n' + line + '    ps5_trace("gc-scanned", (uint64_t)pThread, 0, 0);\n',
     marker='ps5_trace("gc-scan"')
p = src / G
text = p.read_text()
if "/* ps5 trace */" not in text:
    at = text.rindex("\n#include ")
    at = text.index("\n", at + 1) + 1
    p.write_text(text[:at] + DECLARE + text[at:])

H = RT + "unix/HardwareExceptions.cpp"
before(H, "// Handler for the SIGSEGV signal\n", DECLARE, "/* ps5 trace */")
after(H, "void SIGSEGVHandler(int code, siginfo_t *siginfo, void *context)\n{\n",
      '    ps5_trace("segv", ((ucontext_t*)context)->uc_mcontext.mc_rip, ((ucontext_t*)context)->uc_mcontext.mc_rsp, (uint64_t)siginfo->si_addr);\n',
      'ps5_trace("segv"')

# A title's code is execute-only on the console: reading an instruction ends the process without a signal or a
# report. Return-address hijacking looks at the instructions around the paused one to tell whether it is in an
# epilogue; say "cannot tell", so that threads are only held where the GC information alone says it is safe (and
# otherwise stop when they next allocate or call out).
before(RT + "unix/UnixNativeCodeManager.cpp",
       "    //\n    // Everything below is inspired by the code in minkernel",
       "    return -1; /* ps5: code is execute-only */\n\n", "/* ps5: code is execute-only */")
# The other reader of code: stepping through an unboxing or import stub to its target.
M = RT + "MiscHelpers.cpp"
before(M, "// Given a pointer to code, find out if this points to an import stub", DECLARE, "/* ps5 trace */")
after(M, "COOP_PINVOKE_HELPER(uint8_t *, RhGetCodeTarget, (uint8_t * pCodeOrg))\n{\n",
      '    ps5_trace("code-target", (uint64_t)pCodeOrg, 0, 0);\n    return pCodeOrg; /* ps5: code is execute-only */\n',
      'ps5_trace("code-target"')

