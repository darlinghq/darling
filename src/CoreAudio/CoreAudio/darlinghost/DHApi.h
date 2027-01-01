// SPDX-License-Identifier: GPL-3.0-only
// The calls of libdarlinghost that the backend makes, as a table, so that a test can put a scripted provider in their place. The
// real table is in DHApiReal.cpp; a test links its own DHGetApi. Every call may come from any thread (darlinghost.h, "Threads").
#pragma once
#include <stdint.h>
#include "darlinghost.h"

#define DH_HIDDEN __attribute__((visibility("hidden")))

struct DHApi {
	int32_t (*connect)(uint32_t *conn, uint32_t *provider_mode); // flags 0, the API version of the header
	int32_t (*open)(uint32_t conn, dh_audio_desc *d, uint32_t *ch);
	int32_t (*write)(uint32_t conn, uint32_t ch, const void *frames, uint32_t buf_bytes, uint32_t timeout_us, uint32_t *frames_written);
	int32_t (*clock)(uint32_t conn, uint32_t ch, dh_audio_clock_t *out);
	int32_t (*close)(uint32_t conn, uint32_t ch);
};

DH_HIDDEN const DHApi &DHGetApi();

// Times of the backend. Only a test changes them.
struct DHTuning {
	uint32_t writeTimeoutUs = 50000; // pacing: how long one write may wait for space
	uint32_t stallMs = 10000;        // a device that takes no frame for this long, after the first, has stopped
	uint32_t retryMs = 5000;         // no device or no provider: ask again after this long
	uint32_t limitRetryMs = 500;     // a close is asynchronous: an open right after it can be DH_E_LIMIT
	uint32_t timeGapMs = 0;          // test only: getCurrentTime waits this long between reading the clock and answering
	bool failThread = false;         // test only: the thread of a stream cannot be made
	uint32_t preCallMs = 0;          // test only: a stream thread waits this long before the gate of each IOProc call
	uint32_t destroyGapMs = 0;       // test only: a destroy waits this long between the stop and the end of the ID
	uint32_t endDelayMs = 0;         // test only: the job that ends a stream waits this long first
};
DH_HIDDEN DHTuning &DHGetTuning();
