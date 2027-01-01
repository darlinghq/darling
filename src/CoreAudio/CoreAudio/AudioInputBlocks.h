/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef AUDIO_INPUT_BLOCKS_H
#define AUDIO_INPUT_BLOCKS_H
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

// Cuts what a sound server hands over, in pieces of any size, into IOProc blocks of a fixed size. What does not fill a
// block waits for the next piece. All sizes are in bytes and whole frames.
class AudioInputBlocks
{
public:
	size_t waiting() const { return m_waiting.size(); }
	void clear() { m_waiting.clear(); }

	// deliver(block, bytes, offset) gets each full block; offset is where the block starts from the beginning of `data`,
	// negative when it starts with what was waiting. It returns whether to go on.
	template <typename Deliver>
	void add(const uint8_t* data, size_t bytes, size_t block, Deliver deliver)
	{
		if (!block)
			return;

		size_t used = 0;
		// more than a block waits only when the blocks have become smaller
		while (m_waiting.size() + (bytes - used) >= block)
		{
			const ptrdiff_t offset = ptrdiff_t(used) - ptrdiff_t(m_waiting.size());
			bool more;
			if (m_waiting.empty())
			{
				more = deliver(data + used, block, offset);
				used += block;
			}
			else
			{
				if (m_waiting.size() < block)
				{
					const size_t missing = block - m_waiting.size();
					m_waiting.insert(m_waiting.end(), data + used, data + used + missing);
					used += missing;
				}
				more = deliver(m_waiting.data(), block, offset);
				m_waiting.erase(m_waiting.begin(), m_waiting.begin() + block);
			}
			if (!more)
			{
				m_waiting.clear();
				return;
			}
		}
		m_waiting.insert(m_waiting.end(), data + used, data + bytes);
	}

private:
	std::vector<uint8_t> m_waiting;
};

#endif
