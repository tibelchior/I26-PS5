#pragma once

#include "drivers/vulkan/rendering_context_driver_vulkan.h"

// The console's screen through VK_KHR_display, as the other ports present (Glide-PS5-GPU's ps5_present.cpp).
class RenderingContextDriverVulkanPS5 : public RenderingContextDriverVulkan {
	virtual const char *_get_platform_surface_extension() const override final;
	virtual bool _use_validation_layers() const override final { return false; } // a loader-only query otherwise

protected:
	SurfaceID surface_create(const void *p_platform_data) override final;

public:
	struct WindowPlatformData {
		uint32_t width;
		uint32_t height;
	};
};
