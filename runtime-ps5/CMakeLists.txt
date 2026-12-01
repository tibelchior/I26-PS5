# The native half of .NET 8's NativeAOT runtime, built for the PS5 from dotnet/runtime sources.
# The managed half is the stock linux-x64 one: it reaches the system only through these libraries.
# Source lists follow src/coreclr/nativeaot/Runtime/CMakeLists.txt and src/native/libs/System.Native.
cmake_minimum_required(VERSION 3.20)
project(dotnet_ps5 C CXX ASM)

set(RT ${CMAKE_CURRENT_SOURCE_DIR}/src CACHE PATH "patched dotnet/runtime/src")
set(CLR_SRC_NATIVE_DIR ${RT}/native)
set(CLR ${RT}/coreclr)
set(NAOT ${CLR}/nativeaot/Runtime)
set(GC ${CLR}/gc)
set(CLR_CMAKE_TARGET_FREEBSD 1)
set(CLR_CMAKE_TARGET_UNIX 1)

# ---- configure headers ----
add_subdirectory(cfg/gc)
add_subdirectory(cfg/pal)
add_subdirectory(cfg/minipal)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)
set(CMAKE_CXX_EXTENSIONS ON)
add_compile_options(-O2 -g -mcx16 -fno-omit-frame-pointer)
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions> $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>)
add_compile_options(-Wno-unused-command-line-argument -Wno-invalid-offsetof)
add_compile_definitions(
  TARGET_UNIX TARGET_FREEBSD TARGET_AMD64 TARGET_64BIT
  HOST_UNIX HOST_FREEBSD HOST_AMD64 HOST_64BIT
  UNIX_AMD64_ABI NDEBUG)

# ---- the runtime ----
set(COMMON
  allocheap rhassert CachedInterfaceDispatch Crst DebugHeader MethodTable EHHelpers event FinalizerHelpers
  GCHelpers gctoclreventsink gcheaputilities GCMemoryHelpers gcrhenv gcrhscan GcStressControl HandleTableHelpers
  MathHelpers MiscHelpers TypeManager ObjectLayout portable RestrictedCallouts RhConfig RuntimeInstance
  StackFrameIterator startup stressLog SyncClean thread threadstore UniversalTransitionHelpers
  yieldprocessornormalized AsmOffsetsVerify ThunksMapping
  unix/PalRedhawkUnix unix/PalCreateDump unix/cgroupcpu unix/HardwareExceptions unix/UnixContext unix/UnixSignals
  unix/UnwindHelpers unix/UnixNativeCodeManager)
list(TRANSFORM COMMON PREPEND ${NAOT}/)
list(TRANSFORM COMMON APPEND .cpp)
set(GCSRC gceventstatus gcload gcconfig gchandletable gccommon gceewks gcwks gcscan handletable handletablecache
  handletablecore handletablescan objecthandle softwarewritewatch unix/gcenv.unix unix/numasupport unix/events unix/cgroup)
list(TRANSFORM GCSRC PREPEND ${GC}/)
list(TRANSFORM GCSRC APPEND .cpp)
set(ASMSRC AllocFast ExceptionHandling GcProbe Interlocked MiscStubs PInvoke InteropThunksHelpers StubDispatch
  UniversalTransition WriteBarriers)
list(TRANSFORM ASMSRC PREPEND ${NAOT}/amd64/)
list(TRANSFORM ASMSRC APPEND .S)
set(UNWIND ${CLR_SRC_NATIVE_DIR}/external/llvm-libunwind)
set(UNWINDSRC ${UNWIND}/src/libunwind.cpp ${UNWIND}/src/Unwind-EHABI.cpp
  ${UNWIND}/src/UnwindRegistersRestore.S ${UNWIND}/src/UnwindRegistersSave.S)

add_library(Runtime.WorkstationGC STATIC ${COMMON} ${GCSRC} ${ASMSRC} ${UNWINDSRC}
  ${CLR_SRC_NATIVE_DIR}/minipal/cpufeatures.c ${CMAKE_CURRENT_BINARY_DIR}/AsmOffsets.inc)
set(RUNTIME_DEFS
  PAL_STDCPP_COMPAT _LIBUNWIND_DISABLE_ZERO_COST_APIS=1 _LIBUNWIND_IS_NATIVE_ONLY
  FEATURE_BASICFREEZE FEATURE_CONSERVATIVE_GC FEATURE_USE_SOFTWARE_WRITE_WATCH_FOR_GC_HEAP
  FEATURE_MANUALLY_MANAGED_CARD_BUNDLES FEATURE_CUSTOM_IMPORTS FEATURE_DYNAMIC_CODE FEATURE_NATIVEAOT VERIFY_HEAP
  NATIVEAOT FEATURE_CACHED_INTERFACE_DISPATCH _LIB FEATURE_READONLY_GS_COOKIE NO_UI_ASSERT FEATURE_RX_THUNKS
  FEATURE_EMULATED_TLS FEATURE_PERFTRACING FEATURE_EVENT_TRACE)
target_compile_definitions(Runtime.WorkstationGC PRIVATE ${RUNTIME_DEFS})
set(RUNTIME_INCLUDES
  ${CMAKE_CURRENT_BINARY_DIR} ${CMAKE_CURRENT_BINARY_DIR}/cfg/gc ${CMAKE_CURRENT_BINARY_DIR}/cfg/pal
  ${CMAKE_CURRENT_BINARY_DIR}/cfg/minipal
  ${NAOT} ${NAOT}/inc ${NAOT}/unix ${NAOT}/amd64 ${GC} ${GC}/env ${CLR}/pal/inc/rt ${CLR_SRC_NATIVE_DIR}
  ${CLR}/inc ${CLR}/pal/prebuilt/inc ${CLR_SRC_NATIVE_DIR}/inc ${CMAKE_CURRENT_SOURCE_DIR}/include ${UNWIND}/include ${RT}/../artifacts_inc)
target_include_directories(Runtime.WorkstationGC PRIVATE ${RUNTIME_INCLUDES})

# the offsets the assembly files use, taken from the C++ headers
get_target_property(defs Runtime.WorkstationGC COMPILE_DEFINITIONS)
get_directory_property(dirdefs COMPILE_DEFINITIONS)
set(ASM_DEFS ${defs} ${dirdefs})
list(TRANSFORM ASM_DEFS PREPEND -D)
add_custom_command(OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/AsmOffsets.inc
  COMMAND ${CMAKE_CXX_COMPILER} -x c++ -E -P ${ASM_DEFS} -I${NAOT} -I${NAOT}/amd64 ${NAOT}/unix/AsmOffsets.cpp
          > ${CMAKE_CURRENT_BINARY_DIR}/AsmOffsets.inc
  DEPENDS ${NAOT}/unix/AsmOffsets.cpp ${NAOT}/AsmOffsets.h)

add_library(eventpipe-disabled STATIC
  ${NAOT}/DisabledEventPipeInterface.cpp ${NAOT}/disabledeventpipeinternal.cpp ${NAOT}/disabledeventtrace.cpp
  ${NAOT}/disabledruntimeeventinternal.cpp ${NAOT}/eventpipe/disabledclretwallmain.cpp)
target_compile_definitions(eventpipe-disabled PRIVATE ${RUNTIME_DEFS})
target_include_directories(eventpipe-disabled PRIVATE ${RUNTIME_INCLUDES} ${NAOT}/eventpipe)

add_library(bootstrapper OBJECT ${CLR}/nativeaot/Bootstrap/main.cpp)
target_compile_definitions(bootstrapper PRIVATE ${RUNTIME_DEFS})
target_include_directories(bootstrapper PRIVATE ${RUNTIME_INCLUDES})
# for a title whose main program is native (the Godot one): the runtime starts at the first call into C#
add_library(bootstrapperdll OBJECT ${CLR}/nativeaot/Bootstrap/main.cpp)
target_compile_definitions(bootstrapperdll PRIVATE ${RUNTIME_DEFS} NATIVEAOT_DLL)
target_include_directories(bootstrapperdll PRIVATE ${RUNTIME_INCLUDES})
add_library(stdc++compat STATIC ${CLR}/nativeaot/Bootstrap/stdcppshim.cpp)

# ---- the system libraries the managed code calls ----
set(PAL pal_errno pal_interfaceaddresses pal_io pal_maphardwaretype pal_memory pal_random
  pal_runtimeinformation pal_string pal_tcpstate pal_time pal_datetime pal_sysctl pal_dynamicload pal_mount
  pal_networking pal_process pal_signal pal_threading pal_uid pal_autoreleasepool pal_environment pal_searchpath
  pal_log pal_iossupportversion pal_console pal_networkchange)
list(TRANSFORM PAL PREPEND ${CLR_SRC_NATIVE_DIR}/libs/System.Native/)
list(TRANSFORM PAL APPEND .c)
add_library(System.Native STATIC ${PAL} ${CLR_SRC_NATIVE_DIR}/minipal/random.c)
target_compile_definitions(System.Native PRIVATE _FILE_OFFSET_BITS=64 HAS_CONSOLE_SIGNALS)
set_source_files_properties(${CLR_SRC_NATIVE_DIR}/libs/System.Native/pal_signal.c PROPERTIES COMPILE_OPTIONS "-includepthread_np.h;-Dpthread_setname_np=pthread_set_name_np")
target_include_directories(System.Native PRIVATE
  ${CMAKE_CURRENT_BINARY_DIR}/cfg/pal ${CMAKE_CURRENT_BINARY_DIR}/cfg/pal/Common ${CMAKE_CURRENT_BINARY_DIR}/cfg/minipal
  ${CLR_SRC_NATIVE_DIR}/libs/System.Native ${CLR_SRC_NATIVE_DIR}/libs/Common ${CLR_SRC_NATIVE_DIR}
  ${RT}/../artifacts_inc)

# zlib and the compression entry points, from the runtime's own copy
file(GLOB ZLIB ${CLR_SRC_NATIVE_DIR}/external/zlib/*.c)
add_library(System.IO.Compression.Native STATIC ${ZLIB}
  ${CLR_SRC_NATIVE_DIR}/libs/System.IO.Compression.Native/pal_zlib.c
  ${CLR_SRC_NATIVE_DIR}/libs/System.IO.Compression.Native/zlib_allocator_unix.c)
target_include_directories(System.IO.Compression.Native PRIVATE
  ${CLR_SRC_NATIVE_DIR}/external/zlib ${CLR_SRC_NATIVE_DIR}/libs/System.IO.Compression.Native
  ${CLR_SRC_NATIVE_DIR}/libs/Common ${CMAKE_CURRENT_BINARY_DIR}/cfg/pal/Common ${CLR_SRC_NATIVE_DIR})
target_compile_options(System.IO.Compression.Native PRIVATE -includeunistd.h)
