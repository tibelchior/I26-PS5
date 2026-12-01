#include "os_ps5.h"

#include "display_server_ps5.h"

#include "core/os/main_loop.h"
#include "main/main.h"
#include "servers/display/display_server.h"

#include <cstdio>

void OS_PS5::initialize() {
	OS_Unix::initialize_core();
}

void OS_PS5::initialize_joypads() {
	joypad = memnew(JoypadPS5);
}

void OS_PS5::delete_main_loop() {
	if (main_loop) {
		memdelete(main_loop);
	}
	main_loop = nullptr;
}

void OS_PS5::finalize() {
	delete_main_loop();
	if (joypad) {
		memdelete(joypad);
		joypad = nullptr;
	}
}

void OS_PS5::alert(const String &p_alert, const String &p_title) {
	fprintf(stderr, "ALERT %s: %s\n", p_title.utf8().get_data(), p_alert.utf8().get_data());
}

void OS_PS5::run() {
	if (!main_loop) {
		return;
	}
	main_loop->initialize();
	while (true) {
		DisplayServer::get_singleton()->process_events();
		if (joypad) {
			joypad->process();
		}
		if (Main::iteration()) {
			break;
		}
	}
	main_loop->finalize();
}

OS_PS5::OS_PS5() {
	AudioDriverManager::add_driver(&audio_driver);
	DisplayServerPS5::register_ps5_driver();
}
