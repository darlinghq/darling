/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#ifndef AUDIOHARDWARESTREAMPW_H
#define AUDIOHARDWARESTREAMPW_H

#include "../AudioHardwareStream.h"
#include <CoreAudio/AudioHardware.h>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

struct darling_pw_buffer;
struct darling_pw_stream;
class AudioHardwareImplPW;

// One HAL IOProc attached to one PipeWire stream. The shared PipeWire client
// gives us buffer dequeue/queue operations and a process event, so each stream
// owns a pump thread that drains the buffers PipeWire makes available.
class AudioHardwareStreamPW : public AudioHardwareStream
{
public:
	AudioHardwareStreamPW(AudioHardwareImplPW* hw, AudioDeviceIOProc callback,
		void* clientData, bool capture, const char* role);
	~AudioHardwareStreamPW() override;

	// Starts the pump thread. Not done by the constructor: the thread calls
	// processBuffer(), which only the finished object of the derived class has.
	void start();
	// Ends the callbacks. On a thread that serves no stream it waits until the callback has returned and none follows;
	// on one that does (a call from an IOProc) it does not wait, which two IOProcs stopping each other could not. It
	// does not wait for what the pump does after its last callback.
	void stop() override;
	// No further callback is started. Does not wait and takes no lock of PipeWire.
	void quit() { m_running.store(false, std::memory_order_relaxed); }
	bool running() const { return m_running.load(std::memory_order_relaxed); }
	static bool onPumpThread();
	bool onOwnThread() const;
	// Only its own IOProc has stopped it, so a start in that callback makes a new stream. Under the device's lock.
	bool m_selfStopped = false;
	bool valid() const { return m_stream != nullptr; }

protected:
	// Called without the PipeWire stream lock; the derived class renders into or reads from a copy of the
	// server's buffer and gives it back with queueBuffer().
	virtual void processBuffer(const darling_pw_buffer& buffer) = 0;

	struct Timestamps
	{
		AudioTimeStamp now;
		AudioTimeStamp io;
	};

	// queuedFrames: output frames ahead of frameCount that the server does not have yet; for input, the frames of
	// the buffer before frameCount.
	Timestamps timestamps(uint64_t frameCount, bool capture, int64_t queuedFrames = 0);
	// Gives the buffer of processBuffer() back to the server with `bytes` of its data.
	void queueBuffer(const darling_pw_buffer& buffer, size_t bytes);
	uint32_t blockFrames() const;
	uint32_t frameBytes() const { return m_frameBytes; }
	uint32_t channels() const { return m_channels; }
	uint64_t frameCount() const { return m_frames.load(std::memory_order_relaxed); }
	// Returns the frame number that the block starts at.
	uint64_t advanceFrames(uint32_t frames)
	{
		return m_frames.fetch_add(frames, std::memory_order_relaxed);
	}

protected:
	void pump();
	// Asks the graph for a quantum that follows the device's IO size. Called with the stream lock held.
	void followBufferSize();
	void sendLatency(uint32_t frames);
	// What to ask for, in frames at the stream's rate, for an IO size.
	uint32_t latencyFrames(uint32_t size) const;

	AudioHardwareImplPW* m_hw;
	AudioDeviceIOProc m_callback;
	void* m_clientData;
	bool m_capture;
	uint32_t m_frameBytes;
	uint32_t m_channels;
	double m_rate;

	darling_pw_stream* m_stream = nullptr;
	// The node.latency last given to the server in frames, 0 if none; the pump's once it runs.
	uint32_t m_latencySent = 0;
	bool m_latencyFailed = false;
	// A larger latency that is sent once a buffer of that many frames is queued, 0 if none; the pump's.
	uint32_t m_latencyRaise = 0;
	std::atomic<bool> m_running{false};
	std::atomic<uint64_t> m_frames{0};
	uint64_t m_lastInputHost = 0;
	uint64_t m_lastOutputHost = 0;

	// The data of the buffer that is lent to us.
	std::vector<uint8_t> m_scratch;

	std::thread m_thread;
	std::mutex m_endMutex;
	std::condition_variable m_end;
	bool m_ended = false; // no callback follows
};

#endif /* AUDIOHARDWARESTREAMPW_H */
