#include "joypad_ps5.h"

#include "core/os/os.h"

#include <cstddef>
#include <cstdio>

// No SDK header declares these; declarations and sample layout as in the earlier ports.
extern "C" {
int sceUserServiceInitialize(const void *params);
int sceUserServiceGetInitialUser(int32_t *user_id);
int scePadInit(void);
int scePadOpen(int32_t user_id, int32_t port_type, int32_t index, const void *params);
int scePadGetHandle(int32_t user_id, int32_t port_type, int32_t index);
int scePadRead(int32_t handle, void *samples, int32_t capacity);
int scePadSetVibrationMode(int32_t handle, int32_t mode);
int scePadSetVibration(int32_t handle, const void *vibration);
}

namespace {

struct Sample {
	uint32_t buttons;
	uint8_t left_x, left_y, right_x, right_y, l2, r2;
	uint8_t reserved[66];
	int32_t connected;
	uint64_t timestamp_us;
	uint8_t extension[16];
	uint8_t connected_count;
	uint8_t remaining[15];
};
static_assert(sizeof(Sample) == 120, "the console's pad samples are 120 bytes");
static_assert(offsetof(Sample, connected) == 0x4c, "connection state sits at 0x4c");

constexpr uint32_t INTERCEPTED = 0x80000000u; // the system has the controller (PS button menus)
constexpr int RUMBLE_COMPATIBLE = 2; // the two-motor rumble, not the DualSense haptics

// The console's bits and the Godot buttons they stand for (positions, as SDL names them).
const struct {
	uint32_t bit;
	JoyButton button;
} BUTTONS[] = {
	{ 0x4000, JoyButton::A }, // cross
	{ 0x2000, JoyButton::B }, // circle
	{ 0x8000, JoyButton::X }, // square
	{ 0x1000, JoyButton::Y }, // triangle
	{ 0x100000, JoyButton::BACK }, // touch pad click
	{ 0x8, JoyButton::START }, // options
	{ 0x2, JoyButton::LEFT_STICK },
	{ 0x4, JoyButton::RIGHT_STICK },
	{ 0x400, JoyButton::LEFT_SHOULDER },
	{ 0x800, JoyButton::RIGHT_SHOULDER },
	{ 0x10, JoyButton::DPAD_UP },
	{ 0x40, JoyButton::DPAD_DOWN },
	{ 0x80, JoyButton::DPAD_LEFT },
	{ 0x20, JoyButton::DPAD_RIGHT },
};

float stick(uint8_t v) {
	return CLAMP((int(v) - 128) / 127.0f, -1.0f, 1.0f);
}

} // namespace

JoypadPS5::JoypadPS5() {
	(void)sceUserServiceInitialize(nullptr);
	const int result = scePadInit();
	service = result >= 0;
	if (!service) {
		fprintf(stderr, "ps5pad: scePadInit failed: 0x%08x\n", unsigned(result));
	}
}

JoypadPS5::~JoypadPS5() {
	if (handle >= 0) {
		const uint8_t off[2] = { 0, 0 };
		(void)scePadSetVibration(handle, off);
	}
}

// The pad service can publish the controller after the title starts: a failed open is tried again once a second.
void JoypadPS5::open() {
	const uint64_t now = OS::get_singleton()->get_ticks_msec();
	if (!service || now < next_open) {
		return;
	}
	next_open = now + 1000;
	int32_t user = -1;
	if (sceUserServiceGetInitialUser(&user) < 0) {
		return;
	}
	int32_t opened = scePadOpen(user, 0, 0, nullptr);
	if (opened < 0) {
		opened = scePadGetHandle(user, 0, 0); // one this process already holds
	}
	if (opened < 0) {
		return;
	}
	handle = opened;
	const int mode = scePadSetVibrationMode(handle, RUMBLE_COMPATIBLE);
	if (mode < 0) {
		fprintf(stderr, "ps5pad: scePadSetVibrationMode failed: 0x%08x\n", unsigned(mode));
	}
}

void JoypadPS5::set_connected(bool p_connected) {
	if (p_connected == (device >= 0)) {
		return;
	}
	Input *input = Input::get_singleton();
	if (p_connected) {
		device = input->get_unused_joy_id();
		Dictionary info;
		info["mapping_handled"] = true; // the buttons arrive as Godot's own
		input->joy_connection_changed(device, true, "DualSense Wireless Controller", "ps5dualsense", info);
		input->set_joy_features(device, this);
	} else {
		input->joy_connection_changed(device, false, "");
		device = -1;
	}
}

void JoypadPS5::rumble() {
	Input *input = Input::get_singleton();
	const uint64_t now = OS::get_singleton()->get_ticks_msec();
	const uint64_t stamp = input->get_joy_vibration_timestamp(device);
	if (stamp > rumble_stamp) {
		rumble_stamp = stamp;
		const Vector2 strength = input->get_joy_vibration_strength(device); // x weak, y strong
		const float duration = input->get_joy_vibration_duration(device);
		const uint8_t motors[2] = { uint8_t(strength.y * 255.0f), uint8_t(strength.x * 255.0f) }; // large, small
		rumble_end = duration > 0.0f ? now + uint64_t(duration * 1000.0f) : 0;
		const int result = scePadSetVibration(handle, motors);
		if (result < 0) {
			fprintf(stderr, "ps5pad: scePadSetVibration failed: 0x%08x\n", unsigned(result));
		}
	} else if (rumble_end && now >= rumble_end) {
		rumble_end = 0;
		const uint8_t off[2] = { 0, 0 };
		(void)scePadSetVibration(handle, off);
	}
}

void JoypadPS5::process() {
	if (handle < 0) {
		open();
		if (handle < 0) {
			return;
		}
	}
	static Sample samples[16];
	const int count = scePadRead(handle, samples, 16);
	if (count < 0) {
		set_connected(false);
		return;
	}
	Input *input = Input::get_singleton();
	// Every sample since the last frame, so that a short press is not lost.
	for (int i = 0; i < count && i < 16; ++i) {
		const Sample &s = samples[i];
		set_connected(s.connected != 0);
		if (device < 0) {
			continue;
		}
		const bool ours = !(s.buttons & INTERCEPTED);
		const uint32_t buttons = ours ? s.buttons : 0;
		for (const auto &b : BUTTONS) {
			input->joy_button(device, b.button, (buttons & b.bit) != 0);
		}
		input->joy_axis(device, JoyAxis::LEFT_X, ours ? stick(s.left_x) : 0.0f);
		input->joy_axis(device, JoyAxis::LEFT_Y, ours ? stick(s.left_y) : 0.0f);
		input->joy_axis(device, JoyAxis::RIGHT_X, ours ? stick(s.right_x) : 0.0f);
		input->joy_axis(device, JoyAxis::RIGHT_Y, ours ? stick(s.right_y) : 0.0f);
		input->joy_axis(device, JoyAxis::TRIGGER_LEFT, ours ? s.l2 / 255.0f : 0.0f);
		input->joy_axis(device, JoyAxis::TRIGGER_RIGHT, ours ? s.r2 / 255.0f : 0.0f);
	}
	if (device >= 0) {
		rumble();
	}
}
