// src/CoreAudio/CoreAudio/pulse/tests/PAOutputQueueTest.cpp
// Build and run on any host: g++ -std=c++17 PAOutputQueueTest.cpp && ./a.out
#include "../PAOutputQueue.h"
#include <cassert>
#include <cstdio>

int main()
{
	// Every block size a client can choose gets at least 60 ms, in whole blocks.
	for (double rate : {8000.0, 44100.0, 48000.0, 96000.0, 192000.0})
	{
		for (uint32_t frames : {128u, 256u, 512u, 1000u, 1024u, 2048u})
		{
			const uint32_t blocks = PAOutputTargetBlocks(frames, rate);
			assert(blocks >= 3);
			assert(blocks * frames >= uint32_t(rate * 0.06));
			// and not a block more than that needs
			assert(blocks == 3 || (blocks - 1) * frames < uint32_t(rate * 0.06));
		}
	}

	// Chromium uses blocks of 256 frames.
	assert(PAOutputTargetBlocks(256, 44100) == 11);
	// The default of 1024 frames and bigger blocks keep the short queue: what is queued is lost when
	// the device stops.
	assert(PAOutputTargetBlocks(1024, 44100) == 3);
	assert(PAOutputTargetBlocks(1024, 48000) == 3);
	assert(PAOutputTargetBlocks(2048, 96000) == 3);
	// The format is not known.
	assert(PAOutputTargetBlocks(0, 44100) == 3);
	assert(PAOutputTargetBlocks(512, 0) == 3);

	printf("PAOutputQueueTest: OK\n");
	return 0;
}
