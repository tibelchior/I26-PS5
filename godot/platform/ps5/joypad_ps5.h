// The DualSense as Godot's joypad. Carried over from the earlier ports (DiRT2-PS5's ps5_console.cpp): the pad of the
// user who started the title, two-motor rumble, and nothing while the system has the controller.
#pragma once

#include "core/input/input.h"

class JoypadPS5 : public Input::JoypadFeatures {
	int32_t handle = -1;
	int device = -1; // Godot's number for the pad while it is connected
	bool service = false;
	uint64_t next_open = 0;
	uint64_t rumble_stamp = 0;
	uint64_t rumble_end = 0; // 0: until stopped

	void open();
	void set_connected(bool p_connected);
	void rumble();

public:
	virtual bool has_joy_vibration() const override { return true; }

	// Once a frame, on the main thread.
	void process();

	JoypadPS5();
	~JoypadPS5();
};
