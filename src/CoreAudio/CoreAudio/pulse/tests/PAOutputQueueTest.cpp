// src/CoreAudio/CoreAudio/pulse/tests/PAOutputQueueTest.cpp
// Build and run on any host: g++ -std=c++17 PAOutputQueueTest.cpp && ./a.out
#include "../PAOutputQueue.h"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <limits>

int main()
{
	// Every block size a client can choose gets at least 60 ms, in whole blocks.
	for (double rate : {8000.0, 11025.0, 44100.0, 48000.0, 96000.0, 192000.0, 384000.0})
	{
		const uint64_t minFrames = uint64_t(std::ceil(rate * 0.06));
		for (uint32_t frames : {1u, 128u, 256u, 512u, 1000u, 1024u, 2048u, UINT32_MAX})
		{
			const uint32_t blocks = PAOutputTargetBlocks(frames, rate);
			assert(blocks >= 3);
			assert(uint64_t(blocks) * frames >= minFrames);
			// and not a block more than that needs
			assert(blocks == 3 || uint64_t(blocks - 1) * frames < minFrames);
		}
	}

	// 11025 * 0.06 = 661.5 rounds up so 1-frame blocks still cover at least 60 ms.
	assert(PAOutputTargetBlocks(1, 11025.0) == 662);
	// Chromium uses blocks of 256 frames.
	assert(PAOutputTargetBlocks(256, 44100) == 11);
	// The default of 1024 frames and bigger blocks keep the short queue: what is queued is lost when
	// the device stops.
	assert(PAOutputTargetBlocks(1024, 44100) == 3);
	assert(PAOutputTargetBlocks(1024, 48000) == 3);
	assert(PAOutputTargetBlocks(2048, 96000) == 3);
	// Invalid, non-finite, or out-of-range inputs fall back to the 3-block floor.
	assert(PAOutputTargetBlocks(0, 44100) == 3);
	assert(PAOutputTargetBlocks(512, 0) == 3);
	assert(PAOutputTargetBlocks(512, -44100) == 3);
	assert(PAOutputTargetBlocks(512, std::numeric_limits<double>::quiet_NaN()) == 3);
	assert(PAOutputTargetBlocks(512, std::numeric_limits<double>::infinity()) == 3);
	assert(PAOutputTargetBlocks(512, -std::numeric_limits<double>::infinity()) == 3);
	assert(PAOutputTargetBlocks(512, double(UINT32_MAX) + 1.0) == 3);
	assert(PAOutputTargetBlocks(0x0A3D6565u, 68719524736.0) == 3);

	printf("PAOutputQueueTest: OK\n");
	return 0;
}
