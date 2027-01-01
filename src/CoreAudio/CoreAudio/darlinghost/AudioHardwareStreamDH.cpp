// SPDX-License-Identifier: GPL-3.0-only
#include "AudioHardwareStreamDH.h"
#include <chrono>
#include <system_error>
#include <cstring>
#include <mach/mach_time.h>
#include <vector>
#include "DHClock.h"

using SteadyClock = std::chrono::steady_clock;

static thread_local bool t_ioThread;

AudioHardwareStreamDH::AudioHardwareStreamDH(AudioHardwareImplDH *dev, const DHStreamParams &p)
: AudioHardwareStream(dev, false), m_dev(dev), m_p(p)
{
}

AudioHardwareStreamDH::~AudioHardwareStreamDH()
{
	closeChannel();
}

bool AudioHardwareStreamDH::inIOThread() { return t_ioThread; }

bool AudioHardwareStreamDH::closeChannel()
{
	if (m_closed.exchange(true))
		return false;
	DHCloseBounded(m_p.conn, m_p.ch);
	return true;
}

bool AudioHardwareStreamDH::clock(dhclk_t *c, int64_t *off) const
{
	std::lock_guard<std::mutex> g(m_tmu);
	*c = m_clk; *off = m_off;
	return m_clkOk;
}

// The offset makes this stream's sample time continue the device's: fixed once, at the first block, against the oldest stream that
// has a clock. Every time stamp of the stream carries it, so inNow and the output time are the device's time and the same line as
// getCurrentTime.
void AudioHardwareStreamDH::fixOffset(int64_t off)
{
	std::lock_guard<std::mutex> g(m_tmu);
	m_off = off; m_offSet = true;
}

bool AudioHardwareStreamDH::offsetSet()
{
	std::lock_guard<std::mutex> g(m_tmu);
	return m_offSet;
}

int64_t AudioHardwareStreamDH::offset()
{
	std::lock_guard<std::mutex> g(m_tmu);
	return m_offSet ? m_off : 0;
}

void AudioHardwareStreamDH::publish(const dhclk_t &c)
{
	std::lock_guard<std::mutex> g(m_tmu);
	m_clk = c;
	m_clkOk = true;
}

void AudioHardwareStreamDH::begin()
{
#ifdef DH_TEST_HOOKS
	if (DHGetHooks().failThread)
		throw std::system_error(std::make_error_code(std::errc::resource_unavailable_try_again));
#endif
	m_thread = std::thread([this] { run(); });
	m_tid = m_thread.get_id();
}

void AudioHardwareStreamDH::requestStop()
{
	m_stop = true;
	closeChannel();
}

void AudioHardwareStreamDH::join()
{
	if (m_thread.joinable() && !onOwnThread())
		m_thread.join();
}

void AudioHardwareStreamDH::stop()
{
	requestStop();
	join();
}

static DHEnd endOf(int32_t rc, bool stopping)
{
	switch (rc)
	{
		case DH_E_PROVIDER_GONE: return kDHEndGone;
		case DH_E_DISCONNECTED: return kDHEndDisconnected;
		case DH_E_HANDLE: return stopping ? kDHEndStopped : kDHEndDisconnected; // closed by us, or by the provider
		default: return kDHEndAbnormal;
	}
}

static AudioTimeStamp stamp(int64_t sample, uint64_t host)
{
	AudioTimeStamp t = {};
	t.mSampleTime = Float64(sample);
	t.mHostTime = host;
	t.mRateScalar = 1.0;
	t.mFlags = kAudioTimeStampSampleTimeValid | kAudioTimeStampHostTimeValid | kAudioTimeStampRateScalarValid;
	return t;
}

void AudioHardwareStreamDH::run()
{
	t_ioThread = true;
	const DHApi &api = DHGetApi();
	const uint32_t bpf = m_p.channels * 4, blockBytes = m_p.block * bpf;
	mach_timebase_info_data_t tb = {1, 1};
	mach_timebase_info(&tb);
	std::vector<uint8_t> buf(blockBytes);
	struct { UInt32 n; AudioBuffer b; } out = { 1, { m_p.channels, blockBytes, buf.data() } };
	AudioBufferList none = {};
	AudioTimeStamp noTime = {};
	uint64_t written = 0, hostLast = 0, nowLast = 0;
	int64_t nowSampleLast = INT64_MIN, outSampleLast = INT64_MIN;
	auto progress = SteadyClock::now();
	bool armed = false; // the stall timer runs from the first frame the device took
	DHEnd end = kDHEndStopped;

	while (!m_stop && end == kDHEndStopped)
	{
		dh_audio_clock_t raw;
		int32_t rc = api.clock(m_p.conn, m_p.ch, &raw);
		if (rc != DH_OK) { end = endOf(rc, m_stop); break; }
		if (raw.rate_hz != m_p.rate) { end = kDHEndAbnormal; break; } // the device is not the one we made the audio for

		// An offscreen clock is virtual (nanoseconds, only moving with reads): "now" is its own, never extrapolated.
		const uint64_t now = m_p.offscreen ? dh_u64(raw.ticks_lo, raw.ticks_hi) : mach_absolute_time();
		dhclk_t c;
		const int started = dhclk_read(&c, raw.ticks_lo, raw.ticks_hi, raw.frames_lo, raw.frames_hi, raw.consumed_lo, raw.consumed_hi, raw.rate_hz,
				raw.timebase_numer, raw.timebase_denom, tb.numer, tb.denom, m_p.offscreen, now);
		if (started < 0)
		{ end = kDHEndDisconnected; break; }
		int64_t next = 0, nowSample = 0;
		if (dhclk_next_sample(&c, written, &next)) { end = kDHEndDisconnected; break; }
		// A saturated answer is not fed to the monotonic helpers: it would pin the time for good.
		uint64_t hostNext = 0;
		if (dhclk_host_of(&c, next, &hostNext) == 0) hostNext = dhclk_mono(&hostLast, hostNext); else hostNext = hostLast;
		if (dhclk_sample_at(&c, now, &nowSample) != 0) nowSample = 0;
		// One time line for the device (deviceTimeAt). This stream's own offset to it is fixed with its FIRST PUBLISHED clock, not at its start:
		// before that its clock says nothing about when its frames will play, and it gets the device's time as it is.
		// The offset is fixed at this stream's own first clock, and only then is the clock published (the line follows published clocks).
		if (started == 0 && !m_offSet)
			fixOffset(m_dev->offsetAtFirstClock(now, c, nowSample, m_p.offscreen));
		if (started == 0) publish(c);
		double devNow = 0;
		const bool real = m_dev->lineIsReal();
		const bool first = m_dev->isReference(this) && !real; // nothing older and no line yet: this stream's own samples are the time
		const bool haveDev = !first && m_dev->deviceTimeAt(now, &devNow, nullptr, false) && devNow > -9e18 && devNow < 9e18;
		const bool own = offsetSet();
		int64_t tNowS = nowSample, tOutS = next;
		if (own) { const int64_t off = offset(); tNowS = nowSample + off; tOutS = next + off; }
		else if (haveDev) { tNowS = int64_t(devNow); tOutS = tNowS + int64_t(written); }
		tNowS = dhclk_mono_s(&nowSampleLast, tNowS);
		tOutS = dhclk_mono_s(&outSampleLast, tOutS);
		const AudioTimeStamp tNow = stamp(tNowS, dhclk_mono(&nowLast, now)), tOut = stamp(tOutS, hostNext);

		memset(buf.data(), 0, blockBytes);
#ifdef DH_TEST_HOOKS
		if (DHGetHooks().preCallMs)
			std::this_thread::sleep_for(std::chrono::milliseconds(DHGetHooks().preCallMs));
#endif
		{
			// The call gate: a stop sets the flag first, so no call begins after it, and a stop that joins waits for the call to end.
			std::lock_guard<std::mutex> gate(m_callMu);
			if (m_stop) break; // the flag, under the gate
			m_p.proc(m_dev->id(), &tNow, &none, &noTime, reinterpret_cast<AudioBufferList*>(&out), &tOut, m_p.clientData);
		}
		if (m_stop)
			break;

		const uint8_t *p = buf.data();
		uint32_t left = m_p.block;
		while (left && !m_stop)
		{
			uint32_t n = 0;
			rc = api.write(m_p.conn, m_p.ch, p, left * bpf, DHGetTuning().writeTimeoutUs, &n);
			if (rc != DH_OK && rc != DH_E_TIMEOUT) { end = endOf(rc, m_stop); break; }
			if (n > left) { end = kDHEndDisconnected; break; } // more than was offered: the provider is broken
			if (n)
			{
				// Frames taken count also after a timeout; the rest is sent again.
				written += n; p += n * bpf; left -= n;
				progress = SteadyClock::now(); armed = true;
			}
			else if (!m_p.offscreen && armed && SteadyClock::now() - progress > std::chrono::milliseconds(DHGetTuning().stallMs))
			{ end = kDHEndStalled; break; }
			else if (rc == DH_OK && left)
				std::this_thread::sleep_for(std::chrono::milliseconds(1)); // taken nothing and no wait: do not spin
		}
	}
	if (end != kDHEndStopped && !m_stop)
		m_dev->streamEnded(m_p.seq, end); // the last thing: the stream may be joined and freed at any moment after
}
