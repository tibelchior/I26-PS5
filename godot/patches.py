#!/usr/bin/env python3
# PS5 changes to the copied Godot sources (argument: the source tree). Safe to run again.
import pathlib
import sys

src = pathlib.Path(sys.argv[1])


def edit(path, old, new, marker):
    p = src / path
    text = p.read_text()
    if marker in text:
        return
    if text.count(old) != 1:
        sys.exit(f"{path}: expected one match of {old!r}, found {text.count(old)}")
    p.write_text(text.replace(old, new))


# There is no Vulkan loader: RADV is linked into the title, and volk gets every function from the driver itself.
V = "drivers/vulkan/rendering_context_driver_vulkan.cpp"
edit(V, """#ifdef USE_VOLK
	if (volkInitialize() != VK_SUCCESS) {
		return FAILED;
	}
#endif
""", """#if defined(PS5_ENABLED)
	volkInitializeCustom(vk_icdGetInstanceProcAddr); // ps5 driver
#elif defined(USE_VOLK)
	if (volkInitialize() != VK_SUCCESS) {
		return FAILED;
	}
#endif
""", "// ps5 driver")
edit(V, """Error RenderingContextDriverVulkan::initialize() {""", """#ifdef PS5_ENABLED
extern "C" VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance instance, const char *pName);
#endif

Error RenderingContextDriverVulkan::initialize() {""", "VKAPI_CALL vk_icdGetInstanceProcAddr")

# No getentropy or /dev/urandom: libps5platform's arc4random_buf.
edit("drivers/unix/os_unix.cpp", """Error OS_Unix::get_entropy(uint8_t *r_buffer, int p_bytes) {
""", """Error OS_Unix::get_entropy(uint8_t *r_buffer, int p_bytes) {
#ifdef PS5_ENABLED
	arc4random_buf(r_buffer, p_bytes); // ps5 entropy
	return OK;
#else
""", "// ps5 entropy")
p = src / "drivers/unix/os_unix.cpp"
text = p.read_text()
if "// ps5 entropy end" not in text:
    start = text.index("// ps5 entropy")
    end = text.index("	return OK;\n}\n", text.index("#else", start) + 1) + len("	return OK;\n")
    p.write_text(text[:end] + "#endif // ps5 entropy end\n" + text[end:])

# A title cannot change its working directory (and getcwd is a fixed answer): DirAccess keeps its own current folder.
edit("drivers/unix/dir_access_unix.cpp", """	bool worked = (chdir(try_dir.utf8().get_data()) == 0); // we can only give this utf8
""", """#ifdef PS5_ENABLED
	{ // ps5 folders
		struct stat status = {};
		const String root = _get_root_path();
		try_dir = try_dir.simplify_path();
		if (stat(try_dir.utf8().get_data(), &status) != 0 || !S_ISDIR(status.st_mode)) {
			return ERR_INVALID_PARAMETER;
		}
		if (root.is_empty() || try_dir.begins_with(root)) {
			current_dir = try_dir;
		}
		return OK;
	}
#endif
	bool worked = (chdir(try_dir.utf8().get_data()) == 0); // we can only give this utf8
""", "// ps5 folders")

# C#: the game is compiled ahead of time and linked into the title, so its entry point is called directly (the engine
# would load it as a separate library file, which a title cannot do).
M = "modules/mono/mono_gd/gd_mono.cpp"
if (src / M).exists():
    edit(M, """void GDMono::initialize() {
	print_verbose(".NET: Initializing module...");
""", """#ifdef PS5_ENABLED
// ps5 aot: exported by the C# compiler from the game's assembly
extern "C" bool godotsharp_game_main_init(void *p_dll_handle, GDMonoCache::ManagedCallbacks *r_callbacks, const void **p_interop, int32_t p_size);
#include <cstdio>
#endif

void GDMono::initialize() {
	print_verbose(".NET: Initializing module...");
""", "// ps5 aot:")
    edit(M, """#if !defined(APPLE_EMBEDDED_ENABLED)
	// Check that the .NET assemblies directory exists""", """#if !defined(APPLE_EMBEDDED_ENABLED) && !defined(PS5_ENABLED) // ps5 no folder
	// Check that the .NET assemblies directory exists""", "// ps5 no folder")
    edit(M, """	if (load_hostfxr(hostfxr_dll_handle)) {
""", """#ifdef PS5_ENABLED // ps5 call
	godot_plugins_initialize = (godot_plugins_initialize_fn)godotsharp_game_main_init;
	runtime_initialized = true;
#else
	if (load_hostfxr(hostfxr_dll_handle)) {
""", "// ps5 call")
    edit(M, """	int32_t interop_funcs_size = 0;
""", """#endif // ps5 call end

	int32_t interop_funcs_size = 0;
""", "// ps5 call end")
    edit(M, """#if defined(UNIX_ENABLED) && !defined(MACOS_ENABLED) && !defined(APPLE_EMBEDDED_ENABLED)
	// Managed code""", """#if defined(UNIX_ENABLED) && !defined(MACOS_ENABLED) && !defined(APPLE_EMBEDDED_ENABLED) && !defined(PS5_ENABLED) // ps5 no dlopen
	// Managed code""", "// ps5 no dlopen")
    edit(M, """	initialized = true;
}
""", """	initialized = true;
#ifdef PS5_ENABLED
	// ps5 ready
#endif
}
""", "// ps5 ready")
