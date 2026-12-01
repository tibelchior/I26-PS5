// Sound on the console's main output: 48 kHz 16-bit stereo, 256 frames a block, as in the earlier ports.
#pragma once

#include "core/os/mutex.h"
#include "core/os/thread.h"
#include "core/templates/safe_refcount.h"
#include "servers/audio/audio_server.h"

class AudioDriverPS5 : public AudioDriver {
	static constexpr int RATE = 48000;
	static constexpr int GRAIN = 256;

	Thread thread;
	Mutex mutex;
	SafeFlag active;
	SafeFlag exit_thread;
	int32_t port = -1;

	static void thread_func(void *p_driver);

public:
	virtual const char *get_name() const override { return "PS5"; }
	virtual Error init() override;
	virtual void start() override { active.set(); }
	virtual int get_mix_rate() const override { return RATE; }
	virtual SpeakerMode get_speaker_mode() const override { return SPEAKER_MODE_STEREO; }
	virtual float get_latency() override { return 2.0f * GRAIN / RATE; }
	virtual void lock() override { mutex.lock(); }
	virtual void unlock() override { mutex.unlock(); }
	virtual void finish() override;
};
