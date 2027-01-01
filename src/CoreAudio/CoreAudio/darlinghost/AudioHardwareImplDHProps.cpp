// SPDX-License-Identifier: GPL-3.0-only
#include <thread>
#include <chrono>
#include "AudioHardwareImplDH.h"
#include <algorithm>
#include <CarbonCore/MacErrors.h>
#include <cstring>

namespace {
AudioHardwareImplDH *g_device;
AudioHardwareImplDHSystem *g_system;
}

AudioHardwareImplDH *DHDevice() { return g_device; }
AudioHardwareImplDHSystem *DHSystem() { return g_system; }

void DHInitObjects(std::unordered_map<AudioObjectID, std::unique_ptr<AudioHardwareImpl>>& objects)
{
	// No dh_ call here: this runs once, under the caller's lock. The provider is asked at the first question.
	g_system = new AudioHardwareImplDHSystem;
	g_device = new AudioHardwareImplDH;
	objects.emplace(kDHSystemObject, std::unique_ptr<AudioHardwareImpl>(g_system));
	objects.emplace(kDHOutputObject, std::unique_ptr<AudioHardwareImpl>(g_device));
}

bool DHIsStreamObject(AudioObjectID objID)
{
	return (objID & 0xffff0000u) == kDHStreamObjectBase;
}

static OSStatus reply(UInt32 *ioDataSize, void *outData, const void *value, UInt32 size)
{
	if (outData)
	{
		if (*ioDataSize < size)
			return kAudioHardwareBadPropertySizeError;
		memcpy(outData, value, size);
	}
	*ioDataSize = size;
	return kAudioHardwareNoError;
}

// A list: what fits is given, as for the other backends.
static OSStatus replyArray(UInt32 *ioDataSize, void *outData, const void *items, UInt32 count, UInt32 itemSize)
{
	if (outData)
		count = std::min<UInt32>(count, *ioDataSize / itemSize);
	return reply(ioDataSize, outData, items, count * itemSize);
}

OSStatus AudioHardwareImplDHSystem::getPropertyData(const AudioObjectPropertyAddress *a, UInt32 qs, const void *q, UInt32 *ioDataSize, void *outData)
{
	DHHandle h;
	const bool have = DHEnsure(&h) == kDHReady;
	if (have && g_device)
		g_device->syncFormat(h); // the system object is asked first after a return of the device: the rate and the return are announced here too
	const AudioObjectID none = kAudioObjectUnknown, dev = kDHOutputObject;
	switch (a->mSelector)
	{
		case kAudioObjectPropertyClass: { const UInt32 v = kAudioSystemObjectClassID; return reply(ioDataSize, outData, &v, sizeof(v)); }
		case kAudioObjectPropertyBaseClass: { const UInt32 v = kAudioObjectClassID; return reply(ioDataSize, outData, &v, sizeof(v)); }
		case kAudioHardwarePropertyDevices:
			return replyArray(ioDataSize, outData, &dev, have ? 1 : 0, sizeof(dev));
		case kAudioHardwarePropertyDefaultOutputDevice:
		case kAudioHardwarePropertyDefaultSystemOutputDevice:
			return reply(ioDataSize, outData, have ? &dev : &none, sizeof(dev));
		case kAudioHardwarePropertyDefaultInputDevice:
			return reply(ioDataSize, outData, &none, sizeof(none));
		case kAudioHardwarePropertyPlugInList:
		case kAudioHardwarePropertyBoxList:
		case kAudioHardwarePropertyClockDeviceList:
		case kAudioHardwarePropertyTransportManagerList:
		case kAudioHardwarePropertyTapList:
			*ioDataSize = 0;
			return kAudioHardwareNoError;
	}
	return AudioHardwareImpl::getPropertyData(a, qs, q, ioDataSize, outData);
}

AudioHardwareImplDH::AudioHardwareImplDH() : AudioHardwareImpl(kDHOutputObject)
{
	m_name = CFSTR("Default Output");
	m_uid = CFSTR("DarlingHost:output");
	m_modelUid = CFSTR("DarlingHost:output");
	m_manufacturer = CFSTR("Darling");
	m_asbd.mSampleRate = 48000;
}

bool AudioHardwareImplDH::validateFormat(const AudioStreamBasicDescription *f) const
{
	DH_CHILD_GUARD(false);
	std::lock_guard<std::recursive_mutex> g(m_bsMu);
	// Native float32, interleaved, one or two channels, and the rate of the device: a foreign rate would play at the wrong speed.
	const bool native = (f->mFormatFlags & kAudioFormatFlagIsFloat) && !(f->mFormatFlags & kAudioFormatFlagIsNonInterleaved)
		&& !!(f->mFormatFlags & kAudioFormatFlagIsBigEndian) == (kDHFormat == DH_AFMT_F32BE);
	return native && f->mBitsPerChannel == 32 && (f->mChannelsPerFrame == 1 || f->mChannelsPerFrame == 2)
		&& f->mSampleRate == m_asbd.mSampleRate;
}

void AudioHardwareImplDH::refreshFormat()
{
	if (DHForked()) return; // DH_CHILD_GUARD (void)
	DHHandle h;
	if (DHEnsure(&h) == kDHReady)
		syncFormat(h);
}

// The rate of the device is the one of the object. A change is told to the listeners (rate, then format), and then, if the device had
// been gone, its return (alive, devices, defaults): whoever learns of it first says it, before it uses the new values.
void AudioHardwareImplDH::syncFormat(const DHHandle &h)
{
	bool changed;
	{
		std::lock_guard<std::recursive_mutex> g(m_bsMu);
		changed = m_asbd.mSampleRate != h.fmt.rate;
		if (changed)
			m_asbd.mSampleRate = h.fmt.rate;
#ifdef DH_TEST_HOOKS
		if (changed && DHGetHooks().fmtGapMs) // the write takes its time, with the lock held (a test asks for the rate meanwhile)
			std::this_thread::sleep_for(std::chrono::milliseconds(DHGetHooks().fmtGapMs));
#endif
	}
	if (changed)
	{
		notifyPropertyChanged(kAudioDevicePropertyNominalSampleRate);
		notifyPropertyChanged(kAudioDevicePropertyStreamFormat);
	}
	if (DHTakeReturn())
		DHAnnounceChange();
}

// A device that is not there has one property that can be asked: whether it is alive.
bool AudioHardwareImplDH::hasProperty(const AudioObjectPropertyAddress *a)
{
	DH_CHILD_GUARD(false);
	DHHandle h;
	if (DHEnsure(&h) != kDHReady)
		return a->mSelector == kAudioDevicePropertyDeviceIsAlive;
	return AudioHardwareImpl::hasProperty(a);
}

OSStatus AudioHardwareImplDH::setBufferSize(uint32_t bytes)
{
	DH_CHILD_GUARD(kAudioHardwareBadObjectError);
	std::lock_guard<std::recursive_mutex> g(m_bsMu); // the format is read under it too: syncFormat writes it
	const uint32_t bpf = m_asbd.mBytesPerFrame;
	if (!bpf || bytes % bpf || bytes / bpf < 128 || bytes / bpf > 2048)
		return paramErr;
	return AudioHardwareImpl::setBufferSize(bytes);
}

OSStatus AudioHardwareImplDH::setPropertyData(const AudioObjectPropertyAddress *a, UInt32 qs, const void *q, UInt32 size, const void *data)
{
	DH_CHILD_GUARD(kAudioHardwareBadObjectError);
	if (a->mSelector == kAudioDevicePropertyNominalSampleRate)
	{
		if (!data || size != sizeof(Float64))
			return kAudioHardwareBadPropertySizeError;
		refreshFormat();
		return *static_cast<const Float64*>(data) == nominalSampleRate() ? kAudioHardwareNoError : kAudioHardwareUnsupportedOperationError;
	}
	std::lock_guard<std::recursive_mutex> g(m_bsMu); // the base class reads the rate and the buffer size
	return AudioHardwareImpl::setPropertyData(a, qs, q, size, data);
}

OSStatus AudioHardwareImplDH::getPropertyData(const AudioObjectPropertyAddress *a, UInt32 qs, const void *q, UInt32 *ioDataSize, void *outData)
{
	DH_CHILD_GUARD(kAudioHardwareBadObjectError);
	DHHandle h;
	if (DHEnsure(&h) != kDHReady && !DHLastKnown(&h))
	{
		if (a->mSelector != kAudioDevicePropertyDeviceIsAlive)
			return kAudioHardwareBadObjectError;
		const UInt32 dead = 0;
		return reply(ioDataSize, outData, &dead, sizeof(dead));
	}
	syncFormat(h);
	const bool out = a->mScope == kAudioObjectPropertyScopeGlobal || a->mScope == kAudioObjectPropertyScopeOutput;
	switch (a->mSelector)
	{
		case kAudioObjectPropertyClass: { const UInt32 v = kAudioDeviceClassID; return reply(ioDataSize, outData, &v, sizeof(v)); }
		case kAudioObjectPropertyBaseClass: { const UInt32 v = kAudioObjectClassID; return reply(ioDataSize, outData, &v, sizeof(v)); }
		case kAudioDevicePropertyStreams:
		{
			const AudioStreamID stream = kDHStreamObjectBase | kDHOutputObject;
			return replyArray(ioDataSize, outData, &stream, out ? 1 : 0, sizeof(stream));
		}
		case kAudioDevicePropertyStreamConfiguration:
		{
			const UInt32 buffers = out && a->mScope != kAudioObjectPropertyScopeGlobal ? 1 : 0;
			const UInt32 size = UInt32(offsetof(AudioBufferList, mBuffers) + buffers * sizeof(AudioBuffer));
			if (auto *list = static_cast<AudioBufferList*>(outData))
			{
				if (*ioDataSize < size)
					return kAudioHardwareBadPropertySizeError;
				list->mNumberBuffers = buffers;
				if (buffers)
				{ std::lock_guard<std::recursive_mutex> g(m_bsMu); list->mBuffers[0] = { m_asbd.mChannelsPerFrame, 0, nullptr }; }
			}
			*ioDataSize = size;
			return kAudioHardwareNoError;
		}
		case kAudioDevicePropertyLatency:
		{
			// The time stamps do not include it (plan, decision 2); the frame is heard this many frames later.
			const UInt32 frames = h.fmt.latencyFrames;
			return reply(ioDataSize, outData, &frames, sizeof(frames));
		}
		case kAudioDevicePropertyDeviceIsAlive: { const UInt32 v = 1; return reply(ioDataSize, outData, &v, sizeof(v)); }
		case kAudioDevicePropertyDeviceIsRunning: { const UInt32 v = running() ? 1 : 0; return reply(ioDataSize, outData, &v, sizeof(v)); }
		case kAudioDevicePropertyTransportType: { const UInt32 v = kAudioDeviceTransportTypeUnknown; return reply(ioDataSize, outData, &v, sizeof(v)); }
		case kAudioDevicePropertyDeviceCanBeDefaultDevice:
		case kAudioDevicePropertyDeviceCanBeDefaultSystemDevice:
		{
			const UInt32 v = out ? 1 : 0;
			return reply(ioDataSize, outData, &v, sizeof(v));
		}
		case kAudioDevicePropertyRelatedDevices: { const AudioObjectID v = id(); return reply(ioDataSize, outData, &v, sizeof(v)); }
	}
	std::lock_guard<std::recursive_mutex> g(m_bsMu); // the base class reads the rate and the buffer size
	return AudioHardwareImpl::getPropertyData(a, qs, q, ioDataSize, outData);
}
