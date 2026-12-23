/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef PAOUTPUTQUEUE_H
#define PAOUTPUTQUEUE_H
#include <algorithm>
#include <cstdint>

// The total latency to request from PulseAudio for an output stream, in IOProc blocks. Stopping a
// device discards what is queued, so this is kept small. But a late IOProc is only covered by what is
// queued, and servers keep up to half of the request for themselves, so small blocks need more of them.
inline uint32_t PAOutputTargetBlocks(uint32_t blockFrames, double sampleRate)
{
	const uint32_t kMinBlocks = 3;
	const double kMinSeconds = 0.06;

	if (!blockFrames || !(sampleRate > 0))
		return kMinBlocks;
	const uint32_t minFrames = uint32_t(sampleRate * kMinSeconds);
	return std::max(kMinBlocks, (minFrames + blockFrames - 1) / blockFrames);
}

#endif
