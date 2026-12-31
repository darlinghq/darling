/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#ifndef PASTREAMCLOCK_H
#define PASTREAMCLOCK_H
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// The host time of a stream's frames. PulseAudio's latency is an estimate that wanders by up to a server's buffer, while
// what a real device records or plays keeps a steady rate. So the rate is taken from when the stream's data comes or is
// asked for, which can be late but not early, and the latency only says how far the sound is from there.
class PAStreamClock
{
public:
	// now: host time in ns; latency: ns from now until the frame is heard, negative for how long ago it was recorded;
	// position: the stream's frames before this one, in ns. Returns the frame's host time in ns.
	double hostTime(double now, double latency, double position)
	{
		const double arrival = now - position;
		// The stream was paused or lost frames.
		if (m_count && std::fabs(arrival - m_arrivals[(m_count - 1) % m_arrivals.size()]) > 200e6)
			m_count = 0;

		m_arrivals[m_count % m_arrivals.size()] = arrival;
		m_measured[m_count % m_measured.size()] = arrival + latency;
		m_count++;
		const auto used = std::min<uint64_t>(m_count, m_arrivals.size());
		const double earliest = *std::min_element(m_arrivals.begin(), m_arrivals.begin() + used);

		auto sorted = m_measured;
		std::nth_element(sorted.begin(), sorted.begin() + used / 2, sorted.begin() + used);
		const double distance = sorted[used / 2] - earliest;
		// Another latency (the stream was moved to another device), not a wandering one
		if (m_count < 16 || std::fabs(distance - m_distance) > 50e6)
			m_distance = distance;
		else
			m_distance += (distance - m_distance) * std::min(1.0, std::max(0.0, position - m_position) / 300e9);
		m_position = position;
		return position + earliest + m_distance;
	}

private:
	// Of the last buffers: host time minus position, when their data came and when it is heard or was recorded
	std::array<double, 64> m_arrivals{}, m_measured{};
	uint64_t m_count = 0;
	double m_distance = 0;
	double m_position = 0;
};

#endif
