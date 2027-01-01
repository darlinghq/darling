// src/CoreAudio/CoreAudio/pulse/tests/PAStreamClockTest.cpp
// Build and run on any host: g++ -std=c++17 PAStreamClockTest.cpp && ./a.out
#include "../PAStreamClock.h"
#include <cassert>
#include <cstdio>
#include <random>

// Runs a stream of 1024-frame blocks at 48 kHz whose clock is off by drift, whose data comes up to 3 ms late, and whose
// reported latency wanders by 6 ms around the real one. Returns by how much the times are off in ms, the first second
// left out: the worst deviation from their mean, and the mean.
struct Result { double wander, mean; };
static Result run(double drift, double latency, double pauseAt = 1e9, double moveAt = 1e9)
{
	PAStreamClock clock;
	std::mt19937 random(7);
	std::uniform_real_distribution<double> late(0, 3e6);
	const double block = 1024 / 48000.0 * 1e9;
	double low = 1e18, high = -1e18, sum = 0, start = 5e12;
	int count = 0;
	for (int i = 0; i < 2000; i++)
	{
		const double position = i * block, seconds = position / 1e9;
		if (seconds > pauseAt)
		{
			start += 3e9;
			pauseAt = 1e9;
		}
		if (seconds > moveAt)
		{
			latency += latency > 0 ? 100e6 : -100e6;
			moveAt = 1e9;
		}
		const double due = start + position * (1 + drift), delay = late(random);
		const double reported = latency - delay + 6e6 * std::sin(seconds * 1.7);
		const double error = clock.hostTime(due + delay, reported, position) - (due + latency);
		if (seconds < 1 || (seconds > 9 && seconds < 13))
			continue;
		low = std::min(low, error);
		high = std::max(high, error);
		sum += error;
		count++;
	}
	return { (high - low) / 2 / 1e6, sum / count / 1e6 };
}

int main()
{
	for (double latency : { 20e6, -15e6 })
		for (double drift : { 0.0, 1e-4, -1e-4 })
		{
			const Result plain = run(drift, latency), paused = run(drift, latency, 10), moved = run(drift, latency, 1e9, 10);
			std::printf("latency %.0f ms, drift %.0f ppm: off by %.2f +- %.2f, after a pause %.2f +- %.2f, after a move %.2f +- %.2f ms\n",
				latency / 1e6, drift * 1e6, plain.mean, plain.wander, paused.mean, paused.wander, moved.mean, moved.wander);
			assert(plain.wander < 2 && std::fabs(plain.mean) < 6);
			assert(paused.wander < 7 && moved.wander < 7);
		}
	std::puts("PASS");
}
