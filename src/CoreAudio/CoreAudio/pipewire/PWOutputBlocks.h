/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef AUDIOHARDWARE_PW_OUTPUT_BLOCKS_H
#define AUDIOHARDWARE_PW_OUTPUT_BLOCKS_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

// Fills the buffers of the server, of any size, from IOProc blocks of a fixed size, keeping what
// does not fit for the next buffer. All sizes are in bytes and whole frames.
class PWOutputBlocks
{
public:
	// render(dst, bytes, ahead) fills one block that follows `ahead` bytes of this buffer and
	// returns how much of it to play, at most `bytes`; less than the block ends the buffer there.
	// Returns the number of bytes written to `out`.
	template <typename Running, typename BlockBytes, typename Render>
	size_t fill(uint8_t* out, size_t want, Running running, BlockBytes blockBytes, Render render)
	{
		size_t done = std::min(want, m_end - m_begin);
		if (done)
		{
			std::memcpy(out, m_left.data() + m_begin, done);
			m_begin += done;
		}

		while (done < want && running())
		{
			const size_t block = blockBytes();
			const bool split = block > want - done;
			// Only reached with nothing left over, so resizing loses no data.
			if (split)
				m_left.resize(block);
			uint8_t* dst = split ? m_left.data() : out + done;
			// Silence is what gets played when the IOProc does not fill the block.
			std::memset(dst, 0, block);

			const size_t used = render(dst, block, done);
			const size_t copied = std::min(used, want - done);
			if (split)
			{
				std::memcpy(out + done, dst, copied);
				m_begin = copied;
				m_end = used;
			}
			done += copied;
			if (used < block)
				break;
		}

		if (!running())
			m_begin = m_end = 0;
		return done;
	}

private:
	std::vector<uint8_t> m_left;
	size_t m_begin = 0;
	size_t m_end = 0;
};

#endif /* AUDIOHARDWARE_PW_OUTPUT_BLOCKS_H */
