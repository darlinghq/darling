// src/CoreAudio/CoreAudio/pipewire/tests/PWOutputBlocksTest.cpp
// Build and run on any host: g++ -std=c++17 PWOutputBlocksTest.cpp && ./a.out
#include "../PWOutputBlocks.h"
#undef NDEBUG
#include <cassert>
#include <cstdio>

namespace {
// One byte per frame. The IOProc writes a running count, so lost, repeated or reordered frames show.
struct Stream
{
	PWOutputBlocks blocks;
	size_t block = 441;
	size_t deliver = SIZE_MAX;
	bool running = true;
	bool stopInCallback = false;
	bool write = true;
	uint8_t next = 1;
	std::vector<size_t> sizes, aheads;
	uint8_t expected = 1;

	std::vector<uint8_t> fill(size_t want)
	{
		// Exactly sized, so that the sanitizer catches a write past it.
		std::vector<uint8_t> out(want, 0xff);
		const size_t done = blocks.fill(out.data(), want,
			[this] { return running; },
			[this] { return block; },
			[this](uint8_t* dst, size_t bytes, size_t ahead) {
				sizes.push_back(bytes);
				aheads.push_back(ahead);
				const size_t used = std::min(deliver, bytes);
				for (size_t i = 0; write && i < used; ++i)
					dst[i] = next++;
				if (stopInCallback)
					running = false;
				return used;
			});
		assert(done <= want);
		out.resize(done);
		return out;
	}

	void expect(const std::vector<uint8_t>& out)
	{
		for (uint8_t value : out)
			assert(value == expected++);
	}
};
}

int main()
{
	// A server cycle of more than one block is filled, and the rest goes first into the next.
	{
		Stream s;
		auto out = s.fill(1882);
		assert(out.size() == 1882);
		s.expect(out);
		assert((s.sizes == std::vector<size_t>(5, 441)));
		assert((s.aheads == std::vector<size_t>{0, 441, 882, 1323, 1764}));
		s.aheads.clear();
		out = s.fill(1882);
		assert(out.size() == 1882);
		s.expect(out);
		// 323 frames were left over.
		assert(s.aheads.front() == 323);
		for (size_t size : s.sizes)
			assert(size == 441);
	}

	// Cycles smaller than a block: the IOProc still gets whole blocks.
	{
		Stream s;
		for (int i = 0; i < 441; ++i)
		{
			auto out = s.fill(235);
			assert(out.size() == 235);
			s.expect(out);
		}
		assert(s.sizes.size() == 235);
		for (size_t size : s.sizes)
			assert(size == 441);
	}

	// Nothing to fill (no capacity).
	{
		Stream s;
		assert(s.fill(0).empty());
		assert(s.sizes.empty());
	}

	// A buffer smaller than the block takes several turns to drain it.
	{
		Stream s;
		for (int i = 0; i < 5; ++i)
			s.expect(s.fill(100));
		assert(s.sizes.size() == 2);
		assert(s.expected == uint8_t(501));
	}

	// The client changes the block size while frames are left over.
	{
		Stream s;
		s.expect(s.fill(100));
		s.block = 64;
		auto out = s.fill(500);
		assert(out.size() == 500);
		s.expect(out);
		s.block = 1024;
		for (int i = 0; i < 4; ++i)
			s.expect(s.fill(700));
		assert(s.sizes.back() == 1024);
	}

	// A short delivery ends the buffer; a failed block is a whole one (of silence) and does not.
	{
		Stream s;
		s.deliver = 100;
		auto out = s.fill(1882);
		assert(out.size() == 100 && s.sizes.size() == 1);
		s.expect(out);
		s.deliver = SIZE_MAX;
		out = s.fill(500);
		assert(out.size() == 500);
		s.expect(out);
		// Short, but more than fits: the remainder of what was delivered is kept, and no more.
		Stream t;
		t.deliver = 300;
		t.expect(t.fill(200));
		t.deliver = SIZE_MAX;
		out = t.fill(200);
		assert(out.size() == 200 && t.sizes.size() == 2);
		t.expect(out);
		// Nothing delivered, after rounding down to whole frames: the loop ends.
		Stream u;
		u.deliver = 0;
		assert(u.fill(1882).empty() && u.sizes.size() == 1);
	}

	// Stopping from the IOProc: no further call, and nothing stale afterwards.
	for (size_t want : {size_t(1882), size_t(100)})
	{
		Stream s;
		s.stopInCallback = true;
		auto out = s.fill(want);
		assert(out.size() == std::min(want, size_t(441)) && s.sizes.size() == 1);
		assert(s.fill(want).empty() && s.sizes.size() == 1);
		s.running = true;
		s.stopInCallback = false;
		s.expected = s.next;
		s.expect(s.fill(want));
	}

	// What the IOProc does not write is silence, over an old buffer and old left-over frames.
	{
		Stream s;
		s.fill(100);
		s.fill(341);
		s.write = false;
		assert(s.fill(500) == std::vector<uint8_t>(500));
		assert(s.fill(382) == std::vector<uint8_t>(382));
	}

	printf("PWOutputBlocksTest: OK\n");
	return 0;
}
