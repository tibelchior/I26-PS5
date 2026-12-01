#pragma once

#include "servers/display/display_server_headless.h"

class RenderingContextDriver;
class RenderingDevice;

// One full-screen window drawn by the RenderingDevice renderer. Everything else is the headless server's.
class DisplayServerPS5 : public DisplayServerHeadless {
	GDSOFTCLASS(DisplayServerPS5, DisplayServerHeadless);

	RenderingContextDriver *rendering_context = nullptr;
	RenderingDevice *rendering_device = nullptr;
	Size2i size = Size2i(1920, 1080);
	ObjectID attached;

	static Vector<String> get_rendering_drivers_func();
	static DisplayServer *create_func(const String &p_rendering_driver, DisplayServerEnums::WindowMode p_mode, DisplayServerEnums::VSyncMode p_vsync_mode, uint32_t p_flags, const Vector2i *p_position, const Vector2i &p_resolution, int p_screen, DisplayServerEnums::Context p_context, int64_t p_parent_window, Error &r_error);

public:
	static void register_ps5_driver();

	String get_name() const override { return "ps5"; }
	int get_screen_count() const override { return 1; }
	Size2i screen_get_size(int p_screen) const override { return size; }
	Rect2i screen_get_usable_rect(int p_screen) const override { return Rect2i(Point2i(), size); }
	float screen_get_refresh_rate(int p_screen) const override { return 60.0f; }
	Vector<DisplayServerEnums::WindowID> get_window_list() const override;
	void window_attach_instance_id(ObjectID p_instance, DisplayServerEnums::WindowID p_window) override { attached = p_instance; }
	ObjectID window_get_attached_instance_id(DisplayServerEnums::WindowID p_window) const override { return attached; }
	Size2i window_get_size(DisplayServerEnums::WindowID p_window) const override { return size; }
	Size2i window_get_size_with_decorations(DisplayServerEnums::WindowID p_window) const override { return size; }
	DisplayServerEnums::WindowMode window_get_mode(DisplayServerEnums::WindowID p_window) const override { return DisplayServerEnums::WINDOW_MODE_FULLSCREEN; }
	bool window_is_focused(DisplayServerEnums::WindowID p_window) const override { return true; }
	bool window_can_draw(DisplayServerEnums::WindowID p_window) const override { return true; }
	bool can_any_window_draw() const override { return true; }

	DisplayServerPS5(const String &p_rendering_driver, DisplayServerEnums::VSyncMode p_vsync_mode, Error &r_error);
	~DisplayServerPS5();
};
