// SPDX-License-Identifier: GPL-3.0-only
// The calls of libdarlinghost that the backend makes, as a table, so that a test can put a scripted provider in their place. The
// real table is in DHApiReal.cpp; a test links its own DHGetApi. Every call may come from any thread (darlinghost.h, "Threads").
#pragma once
#include <atomic>
#include <stdint.h>
#include "darlinghost.h"

#define DH_HIDDEN __attribute__((visibility("hidden")))

// What dh_audio_get_device answers (darlinghost.h, planned; the fields are those of dh_audio_device_info). No device: flags 0.
struct DHApiDeviceInfo { uint32_t flags, rate_hz, period_frames, latency_frames, generation; };
#define DHA_DEVICE_PRESENT 1u

struct DHApi {
	int32_t (*connect)(uint32_t *conn, uint32_t *provider_mode); // flags 0, the API version of the header
	int32_t (*open)(uint32_t conn, dh_audio_desc *d, uint32_t *ch);
	int32_t (*write)(uint32_t conn, uint32_t ch, const void *frames, uint32_t buf_bytes, uint32_t timeout_us, uint32_t *frames_written);
	int32_t (*clock)(uint32_t conn, uint32_t ch, dh_audio_clock_t *out);
	int32_t (*close)(uint32_t conn, uint32_t ch);
	// The cheap question about the default device, without a channel. 0 while libdarlinghost has no such call: the backend then asks with an
	// open and close that it counts itself (DHProbe).
	int32_t (*get_device)(uint32_t conn, DHApiDeviceInfo *out);
};

DH_HIDDEN const DHApi &DHGetApi();

// Times of the backend. Only a test changes them.
struct DHTuning {
	uint32_t writeTimeoutUs = 50000; // pacing: how long one write may wait for space
	uint32_t stallMs = 10000;        // a device that takes no frame for this long, after the first, has stopped
	uint32_t retryMs = 5000;         // no device or no provider: ask again after this long
	uint32_t limitRetryMs = 500;     // a close is asynchronous: an open right after it can be DH_E_LIMIT
	uint32_t startBudgetMs = 3000;   // AudioDeviceStart as a whole (connect, probe, open, thread): after this it returns an error; what still hangs ends on its own
};
DH_HIDDEN DHTuning &DHGetTuning();

// Test hooks: a test sets them while the threads of the backend run, so they are atomics. They exist only in the test build (-DDH_TEST_HOOKS): the product has
// neither the struct nor the branches that read it (no bad_alloc from throwInStart, no sleep of a hook).
#ifdef DH_TEST_HOOKS
struct DHHooks {
	std::atomic<uint32_t> endDelayMs{0};    // the job that ends a stream waits this long first
	std::atomic<uint32_t> destroyGapMs{0};  // a destroy waits this long between the stop and the end of the ID
	std::atomic<uint32_t> preCallMs{0};     // a stream thread waits this long before the gate of each IOProc call
	std::atomic<uint32_t> fmtGapMs{0};      // syncFormat holds the format lock this long after a new rate is written
	std::atomic<uint32_t> wakeGapMs{0};     // a stop that waits for a join runs this long after its wake before it looks (a slow machine)
	std::atomic<uint32_t> timeGapMs{0};     // getCurrentTime waits this long between reading the clock and answering
	std::atomic<bool> failDetach{false};    // DHDetach cannot make a thread
	std::atomic<bool> throwInStart{false};  // a start throws std::bad_alloc after its slot is made
	std::atomic<bool> failThread{false};    // the thread of a stream cannot be made
};
DH_HIDDEN DHHooks &DHGetHooks();
#endif
