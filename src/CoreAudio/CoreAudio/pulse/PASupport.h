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

#ifndef PASUPPORT_H
#define PASUPPORT_H
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>

// What the PulseAudio backend needs besides its main loop, without libdispatch or Blocks (Mac OS X 10.5 on PowerPC has
// neither), so the same code serves every architecture.

// A counting semaphore that is released by the party that created it. Unlike a dispatch semaphore it can be waited on
// for a time and then abandoned: PASemaphoreWait() reports whether the semaphore was signalled.
struct PASemaphore
{
	std::mutex mutex;
	std::condition_variable condition;
	long value = 0;
};
typedef PASemaphore* PASemaphoreRef;

inline PASemaphoreRef PASemaphoreCreate()
{
	return new PASemaphore;
}

inline void PASemaphoreSignal(PASemaphoreRef semaphore)
{
	std::lock_guard<std::mutex> lock(semaphore->mutex);
	semaphore->value++;
	semaphore->condition.notify_one();
}

// Returns true when the semaphore was signalled within the time (in seconds)
inline bool PASemaphoreWait(PASemaphoreRef semaphore, unsigned seconds)
{
	std::unique_lock<std::mutex> lock(semaphore->mutex);
	if (!semaphore->condition.wait_for(lock, std::chrono::seconds(seconds), [&] { return semaphore->value > 0; }))
		return false;
	semaphore->value--;
	return true;
}

inline void PASemaphoreRelease(PASemaphoreRef semaphore)
{
	delete semaphore;
}

// Runs the function on another thread, without waiting for it
void PARunDetached(std::function<void()> function);

#endif
