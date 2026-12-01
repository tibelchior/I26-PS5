#include "audio_driver_ps5.h"

#include <cstdio>
#include <cstring>

extern "C" {
int sceAudioOutInit(void);
int sceAudioOutOpen(int32_t user, int32_t type, int32_t index, uint32_t grain, uint32_t rate, uint32_t format);
int sceAudioOutOutput(int32_t port, const void *samples);
int sceAudioOutClose(int32_t port);
int sceKernelUsleep(uint32_t microseconds);
}

Error AudioDriverPS5::init() {
	const int already_initialised = int(0x8026000e);
	const int result = sceAudioOutInit();
	if (result < 0 && result != already_initialised) {
		fprintf(stderr, "ps5audio: sceAudioOutInit failed: 0x%08x\n", unsigned(result));
		return ERR_CANT_OPEN;
	}
	// The system user's main port, format 1: 16-bit stereo.
	port = sceAudioOutOpen(0xff, 0, 0, GRAIN, RATE, 1);
	if (port < 0) {
		fprintf(stderr, "ps5audio: sceAudioOutOpen failed: 0x%08x\n", unsigned(port));
		return ERR_CANT_OPEN;
	}
	exit_thread.clear();
	thread.start(thread_func, this);
	return OK;
}

// sceAudioOutOutput returns when the console has taken the block, which paces this thread.
void AudioDriverPS5::thread_func(void *p_driver) {
	AudioDriverPS5 *driver = static_cast<AudioDriverPS5 *>(p_driver);
	static int32_t mixed[GRAIN * 2];
	alignas(64) static int16_t block[GRAIN * 2];
	uint64_t blocks = 0;
	int errors = 0, peak = 0;
	while (!driver->exit_thread.is_set()) {
		driver->lock();
		driver->start_counting_ticks();
		if (driver->active.is_set()) {
			driver->audio_server_process(GRAIN, mixed);
		} else {
			memset(mixed, 0, sizeof mixed);
		}
		driver->stop_counting_ticks();
		driver->unlock();
		for (int i = 0; i < GRAIN * 2; ++i) {
			block[i] = int16_t(mixed[i] >> 16);
			peak = MAX(peak, Math::abs(int(block[i])));
		}
		const int result = sceAudioOutOutput(driver->port, block);
		if (result < 0) {
			if (errors++ == 0) {
				fprintf(stderr, "ps5audio: sceAudioOutOutput failed: 0x%08x\n", unsigned(result));
			}
			sceKernelUsleep(5000);
		}
		++blocks;
	}
	if (errors) {
		fprintf(stderr, "ps5audio: %llu blocks, loudest sample %d of 32767, %d errors\n", (unsigned long long)blocks, peak,
			errors);
	}
}

void AudioDriverPS5::finish() {
	exit_thread.set();
	if (thread.is_started()) {
		thread.wait_to_finish();
	}
	if (port >= 0) {
		(void)sceAudioOutClose(port);
		port = -1;
	}
}
