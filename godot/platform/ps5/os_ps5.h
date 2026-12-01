#pragma once

#include "audio_driver_ps5.h"
#include "joypad_ps5.h"

#include "drivers/unix/os_unix.h"

// Everything the title writes goes to /app0/data.
class OS_PS5 : public OS_Unix {
	MainLoop *main_loop = nullptr;
	JoypadPS5 *joypad = nullptr;
	AudioDriverPS5 audio_driver;

protected:
	virtual void initialize() override;
	virtual void initialize_joypads() override;
	virtual void set_main_loop(MainLoop *p_main_loop) override { main_loop = p_main_loop; }
	virtual void delete_main_loop() override;
	virtual void finalize() override;

public:
	virtual String get_name() const override { return "PS5"; }
	virtual String get_identifier() const override { return "ps5"; }
	virtual String get_distribution_name() const override { return "PS5"; }
	virtual String get_version() const override { return ""; }
	virtual String get_processor_name() const override { return "AMD Zen 2"; }
	virtual int get_processor_count() const override { return 12; } // sysconf answers 16 where a title runs on 13
	virtual String get_executable_path() const override { return "/app0/eboot.bin"; }
	virtual String get_data_path() const override { return "/app0/data"; }
	virtual String get_config_path() const override { return "/app0/data"; }
	virtual String get_cache_path() const override { return "/app0/data/cache"; }
	virtual String get_user_data_dir(const String &p_user_dir) const override { return "/app0/data/user"; }
	virtual MainLoop *get_main_loop() const override { return main_loop; }
	virtual bool _check_internal_feature_support(const String &p_feature) override { return p_feature == "pc" || p_feature == "ps5" || p_feature == "dotnet"; }
	virtual void alert(const String &p_alert, const String &p_title) override;

	void run();

	OS_PS5();
};
