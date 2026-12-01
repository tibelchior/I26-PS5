#include "rendering_context_driver_vulkan_ps5.h"

#include "drivers/vulkan/godot_vulkan.h"

#include <cstdio>

const char *RenderingContextDriverVulkanPS5::_get_platform_surface_extension() const {
	return VK_KHR_DISPLAY_EXTENSION_NAME;
}

RenderingContextDriver::SurfaceID RenderingContextDriverVulkanPS5::surface_create(const void *p_platform_data) {
	const WindowPlatformData *wpd = (const WindowPlatformData *)p_platform_data;

	uint32_t count = 1;
	VkPhysicalDevice physical = VK_NULL_HANDLE;
	VkResult err = vkEnumeratePhysicalDevices(instance_get(), &count, &physical);
	ERR_FAIL_COND_V((err != VK_SUCCESS && err != VK_INCOMPLETE) || count < 1, SurfaceID());

	VkDisplayPropertiesKHR display = {};
	count = 1;
	err = vkGetPhysicalDeviceDisplayPropertiesKHR(physical, &count, &display);
	ERR_FAIL_COND_V((err != VK_SUCCESS && err != VK_INCOMPLETE) || count < 1, SurfaceID());

	VkDisplayModePropertiesKHR modes[16];
	count = 16;
	err = vkGetDisplayModePropertiesKHR(physical, display.display, &count, modes);
	ERR_FAIL_COND_V((err != VK_SUCCESS && err != VK_INCOMPLETE) || count < 1, SurfaceID());

	// the mode of the asked size, else the first
	uint32_t pick = 0;
	for (uint32_t i = 0; i < count; i++) {
		const VkExtent2D &r = modes[i].parameters.visibleRegion;
		if (r.width == wpd->width && r.height == wpd->height) {
			pick = i;
		}
	}

	VkDisplaySurfaceCreateInfoKHR info = {};
	info.sType = VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR;
	info.displayMode = modes[pick].displayMode;
	info.transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
	info.globalAlpha = 1.0f;
	info.alphaMode = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR;
	info.imageExtent = modes[pick].parameters.visibleRegion;

	VkSurfaceKHR vk_surface = VK_NULL_HANDLE;
	err = vkCreateDisplayPlaneSurfaceKHR(instance_get(), &info, get_allocation_callbacks(VK_OBJECT_TYPE_SURFACE_KHR), &vk_surface);
	ERR_FAIL_COND_V(err != VK_SUCCESS, SurfaceID());

	Surface *surface = memnew(Surface);
	surface->vk_surface = vk_surface;
	return SurfaceID(surface);
}
