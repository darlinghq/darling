// SPDX-License-Identifier: GPL-3.0-only
// Start, stop and the end of a stream. The base class cannot do these: its stop takes no lock, and its start holds one across a
// dh_audio_open that can take seconds. Here an open runs with no lock and the stream is published under m_mu. Joining, freeing and
// every notification happen on the caller's thread or on one of their own (DHDetach): never with a lock held, never on an IOProc thread.
#include "AudioHardwareStreamDH.h"
#include <CarbonCore/MacErrors.h>
#include <algorithm>
#include <cstring>

static uint32_t ringFor(uint32_t block, uint32_t period)
{
	// The writer adds whole blocks and the device takes a period at a time: anything below 2 * period + block underruns all the time.
	uint32_t need = std::max(2 * block, 2 * period + block), ring = 256;
	while (ring < need && ring < (1u << 20))
		ring <<= 1;
	return ring;
}

static void announceDeath()
{
	if (AudioHardwareImplDH *d = DHDevice())
		d->notifyPropertyChanged(kAudioDevicePropertyDeviceIsAlive);
	if (AudioHardwareImplDHSystem *s = DHSystem())
	{
		s->notifyPropertyChanged(kAudioHardwarePropertyDevices);
		s->notifyPropertyChanged(kAudioHardwarePropertyDefaultOutputDevice);
		s->notifyPropertyChanged(kAudioHardwarePropertyDefaultSystemOutputDevice);
	}
}

// The error of an open: the provider may have gone or lost its device.
static OSStatus openFailed(int32_t rc)
{
	if (rc == DH_E_PROVIDER_GONE)
	{
		if (DHMarkGone())
			DHDetach(announceDeath);
	}
	else if (rc == DH_E_PROVIDER)
	{
		if (DHMarkDead())
			DHDetach(announceDeath);
	}
	return DHStatus(rc);
}

OSStatus AudioHardwareImplDH::start(AudioDeviceIOProcID id, AudioTimeStamp*, UInt32)
{
	DHHandle h;
	if (DHEnsure(&h) != kDHReady)
		return kAudioHardwareBadDeviceError;
	AudioDeviceIOProc proc;
	void *clientData;
	{
		std::lock_guard<std::mutex> g(m_procMutex);
		auto it = m_proc.find(id);
		if (it == m_proc.end())
			return paramErr;
		proc = it->second.first;
		clientData = it->second.second;
	}
	{
		std::lock_guard<std::mutex> g(m_mu);
		if (m_run.count(id) || m_starting.count(id))
			return paramErr;
		m_starting.insert(id);
	}
	auto done = [&](OSStatus status) {
		std::lock_guard<std::mutex> g(m_mu);
		m_starting.erase(id);
		return status;
	};

	// Block and channels are fixed for the run; a new buffer size takes effect at the next start.
	const uint32_t bpf = m_asbd.mBytesPerFrame, channels = m_asbd.mChannelsPerFrame;
	if (!bpf || (channels != 1 && channels != 2))
		return done(kAudioDeviceUnsupportedFormatError);
	const uint32_t rate = uint32_t(m_asbd.mSampleRate), block = std::min<uint32_t>(2048, std::max<uint32_t>(128, m_bufferSize / bpf));

	dh_audio_desc d = {};
	d.channels = channels;
	d.format = kDHFormat;
	d.latency_us = uint32_t(uint64_t(2 * block) * 1000000u / rate);
	d.ring_frames = ringFor(block, h.fmt.period);
	uint32_t ch = 0;
	int32_t rc = DHOpen(h.conn, &d, &ch);
	if (rc != DH_OK)
		return done(openFailed(rc));
	auto fail = [&](OSStatus status) { DHGetApi().close(h.conn, ch); return done(status); };

	if (d.rate_hz < 8000 || d.rate_hz > 384000)
		return fail(kAudioHardwareBadDeviceError);
	if (d.rate_hz != rate)
	{
		// The default device changed since the probe: audio made for the old rate would play at the wrong speed. Fail this start.
		DHGetApi().close(h.conn, ch);
		DHFormat f; f.rate = d.rate_hz; f.period = d.period_frames; f.latencyUs = d.latency_us;
		DHSetFormat(f);
		m_asbd.mSampleRate = d.rate_hz;
		done(noErr);
		notifyPropertyChanged(kAudioDevicePropertyNominalSampleRate);
		notifyPropertyChanged(kAudioDevicePropertyStreamFormat);
		return kAudioDeviceUnsupportedFormatError;
	}
	if (d.period_frames != h.fmt.period && d.ring_frames < ringFor(block, d.period_frames))
	{
		// This open's period is bigger than the probe's: the ring is too small now. Open again, once.
		DHGetApi().close(h.conn, ch);
		dh_audio_desc again = d;
		again.ring_frames = ringFor(block, d.period_frames);
		rc = DHOpen(h.conn, &again, &ch);
		if (rc != DH_OK)
			return done(openFailed(rc));
		d = again;
		if (d.rate_hz != rate)
			return fail(kAudioDeviceUnsupportedFormatError);
	}

	DHStreamParams p = { id, proc, clientData, h.conn, ch, rate, channels, block, d.ring_frames, d.latency_us, h.offscreen };
	auto stream = std::make_shared<AudioHardwareStreamDH>(this, p);
	std::lock_guard<std::mutex> g(m_mu);
	try { stream->begin(); }
	catch (...) { DHGetApi().close(h.conn, ch); m_starting.erase(id); return kAudioHardwareUnspecifiedError; }
	m_starting.erase(id);
	m_run[id] = stream;
	return noErr;
}

OSStatus AudioHardwareImplDH::stop(AudioDeviceIOProcID id)
{
	std::shared_ptr<AudioHardwareStreamDH> s;
	{
		std::lock_guard<std::mutex> g(m_mu);
		auto it = m_run.find(id);
		if (it == m_run.end())
			return kAudioHardwareNotRunningError;
		s = it->second;
		m_run.erase(it);
	}
	if (DHForked())
	{
		// A copy of the parent's stream: its thread does not exist here and its channel is not ours. Leak it, call nothing.
		new std::shared_ptr<AudioHardwareStreamDH>(s);
		return noErr;
	}
	s->requestStop();
	if (s->onOwnThread() || AudioHardwareStreamDH::inIOThread())
	{
		// From an IOProc: joining could wait for the thread that is waiting for us. Another thread does it.
		DHDetach([s] { s->join(); });
		return noErr;
	}
	s->join();
	return noErr;
}

OSStatus AudioHardwareImplDH::destroyIOProcID(AudioDeviceIOProcID id)
{
	stop(id); // a running ID is stopped first; "not running" is the normal answer
	return AudioHardwareImpl::destroyIOProcID(id);
}

bool AudioHardwareImplDH::running()
{
	std::lock_guard<std::mutex> g(m_mu);
	return !m_run.empty();
}

// The thread of a stream gave up. Everything after that happens here, on a thread of its own.
void AudioHardwareImplDH::streamEnded(AudioHardwareStreamDH *who, int end)
{
	DHDetach([this, who, end] {
		std::shared_ptr<AudioHardwareStreamDH> s;
		{
			std::lock_guard<std::mutex> g(m_mu);
			for (auto it = m_run.begin(); it != m_run.end(); ++it)
				if (it->second.get() == who) { s = it->second; m_run.erase(it); break; }
		}
		if (!s)
			return; // a stop got there first and joins
		s->requestStop();
		s->join();
		bool dead = false;
		if (end == kDHEndGone)
			dead = DHMarkGone();
		else if (end == kDHEndDisconnected || end == kDHEndStalled)
		{
			// One more open before the device is called dead; too many channels or a slow provider say nothing about it.
			DHHandle h;
			if (DHEnsure(&h) == kDHReady)
			{
				dh_audio_desc d = {};
				d.channels = 2; d.format = kDHFormat; d.ring_frames = 256;
				uint32_t ch = 0;
				int32_t rc = DHOpen(h.conn, &d, &ch);
				if (rc == DH_OK)
					DHGetApi().close(h.conn, ch);
				else if (rc == DH_E_PROVIDER_GONE)
					dead = DHMarkGone();
				else if (rc != DH_E_LIMIT && rc != DH_E_TIMEOUT)
					dead = DHMarkDead();
			}
		}
		notifyPropertyChanged(kAudioDevicePropertyIOStoppedAbnormally);
		if (dead)
			announceDeath();
	});
}
