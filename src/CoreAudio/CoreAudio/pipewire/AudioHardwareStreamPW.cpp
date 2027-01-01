/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "AudioHardwareStreamPW.h"
#include "AudioHardwareImplPW.h"
#include "PWConfig.h"
#include <CoreAudio/HostTime.h>
#include <algorithm>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
// A pump iteration serves a few buffers before yielding, so no single IOProc
// can starve the other streams of a device.
const int kMaxBuffersPerWake = 8;
const int kIdleWaitMilliseconds = 2;
const uint32_t kMaxBlockFrames = 4096;

void fillTimeStamp(AudioTimeStamp& stamp, uint64_t hostTime, double sampleTime)
{
	std::memset(&stamp, 0, sizeof(stamp));
	stamp.mHostTime = hostTime;
	stamp.mSampleTime = sampleTime;
	stamp.mRateScalar = 1.0;
	stamp.mFlags = AudioTimeStampFlags(kAudioTimeStampHostTimeValid
		| kAudioTimeStampSampleTimeValid | kAudioTimeStampRateScalarValid);
}
}

AudioHardwareStreamPW::AudioHardwareStreamPW(AudioHardwareImplPW* hw,
	AudioDeviceIOProc callback, void* clientData, bool capture, const char* role)
: AudioHardwareStream(hw, false)
, m_hw(hw)
, m_callback(callback)
, m_clientData(clientData)
, m_capture(capture)
, m_frameBytes(hw->asbd().mBytesPerFrame ? hw->asbd().mBytesPerFrame
		: hw->asbd().mChannelsPerFrame * sizeof(float))
, m_channels(hw->asbd().mChannelsPerFrame ? hw->asbd().mChannelsPerFrame : 2)
, m_rate(hw->asbd().mSampleRate > 0 ? hw->asbd().mSampleRate : 44100.0)
{
	darling_pw_stream_config config;
	if (!PWStreamConfigForASBD(hw->asbd(), capture, hw->nodeId(), role, &config))
		return;
	// Only a size below the stock quantum is asked for: a larger one must not slow a faster graph down.
	const uint32_t size = blockFrames();
	config.latency_frames = size < kPWStockFrames ? latencyFrames(size) : 0;
	m_latencySent = config.latency_frames;

	// No callbacks: they would run on PipeWire's thread, which is not one of macOS code (see watchVolumes()).
	if (darling_pw_stream_create(&config, -1, nullptr, nullptr, &m_stream) != 0)
	{
		m_stream = nullptr;
		return;
	}

	// A stream may still be negotiating its format. Waiting here keeps the HAL
	// from reporting a successful AudioDeviceStart() for a stream that cannot
	// produce or consume data yet.
	if (darling_pw_stream_wait(m_stream, 500) < 0)
	{
		darling_pw_stream_destroy(m_stream);
		m_stream = nullptr;
		return;
	}
}

void AudioHardwareStreamPW::start()
{
	m_running.store(true, std::memory_order_relaxed);
	m_thread = std::thread([this] { pump(); });
}

AudioHardwareStreamPW::~AudioHardwareStreamPW()
{
	stop();
	if (m_thread.joinable())
		m_thread.join();
	if (m_stream)
	{
		darling_pw_stream_destroy(m_stream);
		m_stream = nullptr;
	}
}

void AudioHardwareStreamPW::stop()
{
	// The pump looks at this at least every kIdleWaitMilliseconds.
	quit();
	if (m_stream)
		darling_pw_stream_set_active(m_stream, 0);
	// From an IOProc the device defers deletion of the stream to another thread.
	if (onPumpThread())
		return;
	std::unique_lock<std::mutex> lock(m_endMutex);
	m_end.wait(lock, [this] { return m_ended || !m_thread.joinable(); });
}

uint32_t AudioHardwareStreamPW::blockFrames() const
{
	// The device's frames: its byte count follows its format, which need not be this stream's.
	return std::min(std::max(m_hw->bufferFrames(), uint32_t(1)), kMaxBlockFrames);
}

uint32_t AudioHardwareStreamPW::latencyFrames(uint32_t size) const
{
	// The stock quantum lasts 1024 frames at 48 kHz, which is another count at the stream's rate. Rounded up:
	// PipeWire rounds a quantum down to a power of two.
	const uint32_t stock = static_cast<uint32_t>(std::ceil(kPWStockFrames * m_rate / 48000.0));
	return size < kPWStockFrames ? std::min(size, stock) : stock;
}

void AudioHardwareStreamPW::followBufferSize()
{
	const uint32_t size = blockFrames();
	// A stream that never asked for a quantum goes on without one.
	if (!m_latencySent && size >= kPWStockFrames)
		return;
	const uint32_t frames = latencyFrames(size);
	m_latencyRaise = 0;
	if (frames == m_latencySent)
		return;
	// The first longer cycle would find only a buffer of the old size and play silence instead.
	if (!m_capture && m_latencySent && frames > m_latencySent)
		m_latencyRaise = frames;
	else
		sendLatency(frames);
}

void AudioHardwareStreamPW::sendLatency(uint32_t frames)
{
	const int status = darling_pw_stream_set_latency(m_stream, frames);
	if (status == 0)
		m_latencySent = frames;
	else if (!m_latencyFailed)
	{
		// Tried again at the next wake-up; said once.
		m_latencyFailed = true;
		std::fprintf(stderr, "CoreAudio: PipeWire did not take a latency of %u frames (%d)\n", frames, status);
	}
}

AudioHardwareStreamPW::Timestamps AudioHardwareStreamPW::timestamps(uint64_t frameCount,
	bool capture, int64_t queuedFrames)
{
	Timestamps result;
	darling_pw_time time{};
	long double delayNs = 0;
	// Reads what PipeWire's thread writes.
	darling_pw_stream_lock(m_stream);
	const int got = darling_pw_stream_get_time(m_stream, &time);
	darling_pw_stream_unlock(m_stream);
	if (got == 0 && time.rate_num > 0
		&& time.rate_denom > 0 && time.delay_ticks > 0)
	{
		// The ticks are in units of rate.num / rate.denom seconds (1/sample rate).
		delayNs = static_cast<long double>(time.delay_ticks) * 1000000000.0L
			* time.rate_num / time.rate_denom;
	}
	delayNs = std::min(std::max(delayNs, 0.0L), 60000000000.0L);

	const uint64_t nowHost = AudioGetCurrentHostTime();
	const uint64_t delayHost = AudioConvertNanosToHostTime(static_cast<UInt64>(delayNs));
	const double delayFrames = m_rate > 0 ? double(delayNs) * m_rate / 1e9 : 0;
	if (!capture)
		m_hw->setLatencyFrames(delayFrames < 0xffffffff ? uint32_t(delayFrames) : 0xffffffffu);

	if (!capture)
	{
		const double playing = std::max(0.0, double(frameCount) - delayFrames - queuedFrames);
		const uint64_t queuedHost = m_rate > 0
			? AudioConvertNanosToHostTime(static_cast<UInt64>(queuedFrames * 1e9 / m_rate))
			: 0;
		fillTimeStamp(result.now, nowHost, playing);
		// The measured delay jumps when the server starts or runs dry; the host time must not go back.
		m_lastOutputHost = std::max(m_lastOutputHost + 1, nowHost + delayHost + queuedHost);
		fillTimeStamp(result.io, m_lastOutputHost, double(frameCount));
		return result;
	}

	// The buffer's first frame was taken `delayNs` ago and the current block starts queuedFrames after it, or before it
	// when it starts with frames of an earlier buffer.
	// The host time is kept monotonic across buffers.
	const uint64_t offsetHost = m_rate > 0
		? AudioConvertNanosToHostTime(static_cast<UInt64>(std::abs(queuedFrames) * 1e9 / m_rate))
		: 0;
	const uint64_t takenHost = nowHost - std::min(nowHost, delayHost);
	uint64_t inputHost = queuedFrames < 0 ? takenHost - std::min(takenHost, offsetHost)
		: std::min(nowHost, takenHost + offsetHost);
	if (inputHost <= m_lastInputHost)
		inputHost = m_lastInputHost + 1;
	m_lastInputHost = inputHost;

	const uint64_t nowHostForCallback = std::max(nowHost, inputHost);
	const double elapsedFrames = m_rate > 0
		? double(AudioConvertHostTimeToNanos(nowHostForCallback - inputHost)) * m_rate / 1e9
		: 0;
	fillTimeStamp(result.io, inputHost, double(frameCount));
	fillTimeStamp(result.now, nowHostForCallback, double(frameCount) + elapsedFrames);
	return result;
}

// The stream whose pump the thread is.
static thread_local const AudioHardwareStreamPW* s_pumped = nullptr;

bool AudioHardwareStreamPW::onPumpThread()
{
	return s_pumped != nullptr;
}

bool AudioHardwareStreamPW::onOwnThread() const
{
	return s_pumped == this;
}

void AudioHardwareStreamPW::pump()
{
	s_pumped = this;
	// The IOProc runs here, and the sound breaks when it waits for a processor.
	darling_pw_stream_raise_thread(m_stream);
	while (m_running.load(std::memory_order_relaxed))
	{
		// Serve whatever PipeWire has ready each time it asks for or has data, and at
		// least every few milliseconds.
		darling_pw_stream_wait_event(m_stream, kIdleWaitMilliseconds);

		for (int i = 0; i < kMaxBuffersPerWake; ++i)
		{
			// The lock is held only to take and to give back a buffer. PipeWire's thread needs it every cycle, and
			// would wait for an IOProc that runs or that lost the CPU.
			darling_pw_lent_buffer lent{};
			if (darling_pw_stream_lock(m_stream) != 0)
				break;
			if (i == 0)
				followBufferSize();
			const bool have = running() && darling_pw_stream_state(m_stream) == DARLING_PW_STATE_STREAMING
				&& darling_pw_stream_lend(m_stream, &lent) > 0;
			if (have)
			{
				m_scratch.resize(lent.capacity);
				if (m_capture && lent.filled)
					darling_pw_stream_lent_read(m_stream, m_scratch.data(), lent.filled);
			}
			darling_pw_stream_unlock(m_stream);
			if (!have)
				break;
			darling_pw_buffer buffer{};
			buffer.data = m_scratch.data();
			buffer.capacity = lent.capacity;
			buffer.filled = lent.filled;
			buffer.requested_frames = lent.requested_frames;
			processBuffer(buffer);
			if (m_latencyRaise)
			{
				sendLatency(m_latencyRaise);
				m_latencyRaise = 0;
			}
		}
	}
	{
		std::lock_guard<std::mutex> lock(m_endMutex);
		m_ended = true;
	}
	m_end.notify_all();
	// Waits for rtkit, which no stop does.
	darling_pw_stream_release_thread(m_stream);
}

void AudioHardwareStreamPW::queueBuffer(const darling_pw_buffer& buffer, size_t bytes)
{
	// Refused for a buffer that the stream removed while it was filled.
	darling_pw_stream_lock(m_stream);
	darling_pw_stream_lent_queue(m_stream, buffer.data, m_capture ? 0 : static_cast<uint32_t>(bytes));
	darling_pw_stream_unlock(m_stream);
}
