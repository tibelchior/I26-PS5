#include "display_server_ps5.h"

#include "rendering_context_driver_vulkan_ps5.h"

#include "servers/rendering/renderer_rd/renderer_compositor_rd.h"
#include "servers/rendering/rendering_device.h"

#include <cstdio>

Vector<String> DisplayServerPS5::get_rendering_drivers_func() {
	Vector<String> drivers;
	drivers.push_back("vulkan");
	return drivers;
}

DisplayServer *DisplayServerPS5::create_func(const String &p_rendering_driver, DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags, const Vector2i *p_position, const Vector2i &p_resolution, int p_screen, DisplayServerEnums::Context p_context, int64_t p_parent_window, Error &r_error) {
	DisplayServer *ds = memnew(DisplayServerPS5(p_rendering_driver, p_vsync_mode, r_error));
	if (r_error != OK) {
		memdelete(ds);
		return nullptr;
	}
	return ds;
}

void DisplayServerPS5::register_ps5_driver() {
	register_create_function("ps5", create_func, get_rendering_drivers_func);
}

Vector<DisplayServerEnums::WindowID> DisplayServerPS5::get_window_list() const {
	Vector<DisplayServerEnums::WindowID> list;
	list.push_back(DisplayServerEnums::MAIN_WINDOW_ID);
	return list;
}

// The output size: data/output may name a height (1080, 1440, 2160), as in the earlier ports; the game's Resolution row
// writes it. 1080 without it. The display's mode of that size is used, so the console does any scaling to the panel.
static Size2i output_size() {
	unsigned height = 0;
	if (FILE *f = fopen("/app0/data/output", "r")) {
		if (fscanf(f, "%u", &height) != 1) {
			height = 0;
		}
		fclose(f);
	}
	return height == 2160 ? Size2i(3840, 2160) : height == 1440 ? Size2i(2560, 1440) : Size2i(1920, 1080);
}

DisplayServerPS5::DisplayServerPS5(const String &p_rendering_driver, DisplayServerEnums::VSyncMode p_vsync_mode, Error &r_error) {
	r_error = ERR_CANT_CREATE;
	size = output_size();
	rendering_context = memnew(RenderingContextDriverVulkanPS5);
	ERR_FAIL_COND(rendering_context->initialize() != OK);

	RenderingContextDriverVulkanPS5::WindowPlatformData data = { uint32_t(size.width), uint32_t(size.height) };
	ERR_FAIL_COND(rendering_context->window_create(DisplayServerEnums::MAIN_WINDOW_ID, &data) != OK);
	rendering_context->window_set_size(DisplayServerEnums::MAIN_WINDOW_ID, size.width, size.height);
	rendering_context->window_set_vsync_mode(DisplayServerEnums::MAIN_WINDOW_ID, p_vsync_mode);

	rendering_device = memnew(RenderingDevice);
	ERR_FAIL_COND(rendering_device->initialize(rendering_context, DisplayServerEnums::MAIN_WINDOW_ID) != OK);
	rendering_device->screen_create(DisplayServerEnums::MAIN_WINDOW_ID);

	RendererCompositorRD::make_current();
	r_error = OK;
}

DisplayServerPS5::~DisplayServerPS5() {
	if (rendering_device) {
		rendering_device->screen_free(DisplayServerEnums::MAIN_WINDOW_ID);
		memdelete(rendering_device);
		rendering_device = nullptr;
	}
	if (rendering_context) {
		rendering_context->window_destroy(DisplayServerEnums::MAIN_WINDOW_ID);
		memdelete(rendering_context);
		rendering_context = nullptr;
	}
}
