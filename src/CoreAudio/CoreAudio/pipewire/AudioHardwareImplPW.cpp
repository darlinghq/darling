/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "AudioHardwareImplPW.h"
#include "AudioHardwareStreamPWInput.h"
#include "AudioHardwareStreamPWOutput.h"
#include "PWConfig.h"
#include "../pulse/AudioHardwareImplPA.h"
#include <CoreAudio/AudioHardwareBase.h>
#include <pipe_client.h>
#include <pipe_volume.h>
#include <CoreAudio/HostTime.h>
#include <CoreFoundation/CFString.h>
#include <CarbonCore/MacErrors.h>
#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <unistd.h>

namespace {
// Process-wide settings have no server-side representation in PipeWire; the
// value is what the process last set, as with the PulseAudio backend.
std::atomic<UInt32> g_processIsMain{0}, g_sleepingIsAllowed{1}, g_unloadingIsAllowed{1},
	g_hogModeIsAllowed{1}, g_processIsAudible{1}, g_powerHint{0}, g_mixStereoToMono{0};

constexpr AudioObjectPropertyAddress kDevicesAddress = {
	kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
constexpr AudioObjectPropertyAddress kDefaultOutputAddress = {
	kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
constexpr AudioObjectPropertyAddress kDefaultInputAddress = {
	kAudioHardwarePropertyDefaultInputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
}

bool AudioHardwareImplPW::uidFromCFString(CFStringRef string, std::string& out)
{
	if (!string)
		return false;
	const CFIndex length = CFStringGetLength(string);
	const CFIndex capacity = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8) + 1;
	out.resize(static_cast<size_t>(capacity));
	if (!CFStringGetCString(string, &out[0], static_cast<CFIndex>(out.size()), kCFStringEncodingUTF8))
	{
		out.clear();
		return false;
	}
	out.resize(std::strlen(out.c_str()));
	return true;
}

OSStatus AudioHardwareImplPW::reply(UInt32* ioDataSize, void* outData,
	const void* value, UInt32 size)
{
	if (outData)
	{
		if (*ioDataSize < size)
			return kAudioHardwareBadPropertySizeError;
		std::memcpy(outData, value, size);
	}
	*ioDataSize = size;
	return kAudioHardwareNoError;
}

OSStatus AudioHardwareImplPW::replyArray(UInt32* ioDataSize, void* outData,
	const void* values, UInt32 count, UInt32 elementSize)
{
	const UInt32 size = count * elementSize;
	if (outData)
	{
		if (*ioDataSize < size)
			return kAudioHardwareBadPropertySizeError;
		std::memcpy(outData, values, size);
	}
	*ioDataSize = size;
	return kAudioHardwareNoError;
}

std::atomic<UInt32>* AudioHardwareImplPW::systemSetting(AudioObjectPropertySelector selector)
{
	switch (selector)
	{
		case kAudioHardwarePropertyProcessIsMaster: return &g_processIsMain;
		case kAudioHardwarePropertySleepingIsAllowed: return &g_sleepingIsAllowed;
		case kAudioHardwarePropertyUnloadingIsAllowed: return &g_unloadingIsAllowed;
		case kAudioHardwarePropertyHogModeIsAllowed: return &g_hogModeIsAllowed;
		case kAudioHardwarePropertyProcessIsAudible: return &g_processIsAudible;
		case kAudioHardwarePropertyPowerHint: return &g_powerHint;
		case kAudioHardwarePropertyMixStereoToMono: return &g_mixStereoToMono;
		default: return nullptr;
	}
}

AudioHardwareImplPW::AudioHardwareImplPW(AudioObjectID myId)
: AudioHardwareImpl(myId), m_system(true), m_input(false), m_role("playback")
{
	m_name = CFSTR("PipeWire");
	m_manufacturer = CFSTR("PipeWire");
	m_uid = CFSTR("PipeWire:SystemObject");
}

AudioHardwareImplPW::AudioHardwareImplPW(AudioObjectID myId, const char* name,
	const char* uid, bool input, const char* role, uint32_t nodeId,
	uint32_t channels, uint32_t rate)
: AudioHardwareImpl(myId), m_system(false), m_input(input), m_role(role ? role : "")
, m_nodeId(nodeId), m_channels{channels}, m_rate{rate}
{
	m_name = CFStringCreateWithCString(nullptr, name ? name : "PipeWire", kCFStringEncodingUTF8);
	m_uid = CFStringCreateWithCString(nullptr, uid ? uid : "PipeWire", kCFStringEncodingUTF8);
	applyNodeFormat(channels, rate);
}

void AudioHardwareImplPW::applyNodeFormat(uint32_t channels, uint32_t rate)
{
	if (m_system)
		return;
	if (channels)
		m_asbd.mChannelsPerFrame = channels;
	if (rate)
	{
		m_asbd.mSampleRate = rate;
		if (m_nominalRate <= 0)
			m_nominalRate = rate;
	}
	m_asbd.mBytesPerFrame = m_asbd.mBytesPerPacket =
		m_asbd.mChannelsPerFrame * m_asbd.mBitsPerChannel / 8;
}

void AudioHardwareImplPW::refreshFormat()
{
	// A device's channel count is a property of the server node, not of the
	// client's stream. Keep it current so applications see the real layout.
	const uint32_t channels = m_channels.load();
	if (channels && m_asbd.mChannelsPerFrame != channels)
	{
		m_asbd.mChannelsPerFrame = channels;
		m_asbd.mBytesPerFrame = m_asbd.mBytesPerPacket =
			m_asbd.mChannelsPerFrame * m_asbd.mBitsPerChannel / 8;
	}
}

AudioHardwareImplPW::~AudioHardwareImplPW()
{
	if (!m_system)
	{
		CFRelease(m_name);
		CFRelease(m_uid);
	}
}

OSStatus AudioHardwareImplPW::translateUID(const AudioObjectPropertyAddress* address,
	UInt32 qualifierDataSize, const void* qualifierData,
	UInt32* ioDataSize, void* outData)
{
	if (address->mSelector == kAudioHardwarePropertyDeviceForUID)
	{
		if (!outData)
			return reply(ioDataSize, nullptr, nullptr, sizeof(AudioValueTranslation));
		if (*ioDataSize < sizeof(AudioValueTranslation))
			return kAudioHardwareBadPropertySizeError;
		auto* translation = static_cast<AudioValueTranslation*>(outData);
		if (!translation->mInputData || translation->mInputDataSize != sizeof(CFStringRef)
			|| !translation->mOutputData || translation->mOutputDataSize < sizeof(AudioDeviceID))
			return kAudioHardwareBadPropertySizeError;

		std::string uid;
		AudioDeviceID found = kAudioObjectUnknown;
		if (uidFromCFString(*static_cast<CFStringRef*>(translation->mInputData), uid))
			found = PWDeviceForUID(uid.c_str());
		*static_cast<AudioDeviceID*>(translation->mOutputData) = found;
		translation->mOutputDataSize = sizeof(found);
		return reply(ioDataSize, nullptr, nullptr, sizeof(AudioValueTranslation));
	}

	if (qualifierDataSize != sizeof(CFStringRef) || !qualifierData)
		return kAudioHardwareBadPropertySizeError;
	std::string uid;
	const AudioObjectID unknown = kAudioObjectUnknown;
	if (!uidFromCFString(*static_cast<const CFStringRef*>(qualifierData), uid))
		return reply(ioDataSize, outData, &unknown, sizeof(unknown));

	const AudioObjectID found = PWDeviceForUID(uid.c_str());
	return reply(ioDataSize, outData, &found, sizeof(found));
}

OSStatus AudioHardwareImplPW::systemPropertyData(const AudioObjectPropertyAddress* address,
	UInt32 qualifierDataSize, const void* qualifierData,
	UInt32* ioDataSize, void* outData)
{
	switch (address->mSelector)
	{
		case kAudioObjectPropertyClass:
		{
			const UInt32 classId = kAudioSystemObjectClassID;
			return reply(ioDataSize, outData, &classId, sizeof(classId));
		}
		case kAudioObjectPropertyBaseClass:
		{
			const UInt32 classId = kAudioObjectClassID;
			return reply(ioDataSize, outData, &classId, sizeof(classId));
		}
		case kAudioHardwarePropertyDevices:
		{
			const auto nodes = PWAudioDevices();
			if (nodes.empty() && PWDefaultOutputDevice() == kPWDefaultOutputObject)
			{
				const AudioObjectID devices[] = {
					kPWDefaultOutputObject, kPWDefaultInputObject, kPWSystemOutputObject };
				return replyArray(ioDataSize, outData, devices, 3, sizeof(devices[0]));
			}
			std::vector<AudioObjectID> devices;
			devices.reserve(nodes.size());
			for (const auto& node : nodes)
				devices.push_back(node.id);
			return replyArray(ioDataSize, outData, devices.data(),
				static_cast<UInt32>(devices.size()), sizeof(devices[0]));
		}
		case kAudioHardwarePropertyDefaultOutputDevice:
		case kAudioHardwarePropertyDefaultInputDevice:
		{
			const AudioObjectID device = address->mSelector == kAudioHardwarePropertyDefaultInputDevice
				? PWDefaultInputDevice() : PWDefaultOutputDevice();
			return reply(ioDataSize, outData, &device, sizeof(device));
		}
		case kAudioHardwarePropertyDefaultSystemOutputDevice:
		{
			const AudioObjectID device = PWSystemOutputDevice();
			return reply(ioDataSize, outData, &device, sizeof(device));
		}
		case kAudioHardwarePropertyPlugInList:
		case kAudioHardwarePropertyBoxList:
		case kAudioHardwarePropertyClockDeviceList:
		case kAudioHardwarePropertyTransportManagerList:
		case kAudioHardwarePropertyTapList:
			*ioDataSize = 0;
			return kAudioHardwareNoError;
		case kAudioHardwarePropertyTranslateUIDToTap:
		{
			if (qualifierDataSize != sizeof(CFStringRef) || !qualifierData)
				return kAudioHardwareBadPropertySizeError;
			const AudioObjectID unknown = kAudioObjectUnknown;
			return reply(ioDataSize, outData, &unknown, sizeof(unknown));
		}
		case kAudioHardwarePropertyDeviceForUID:
		case kAudioHardwarePropertyTranslateUIDToDevice:
			return translateUID(address, qualifierDataSize, qualifierData, ioDataSize, outData);
		case kAudioHardwarePropertyServiceRestarted:
		{
			const UInt32 value = 0;
			return reply(ioDataSize, outData, &value, sizeof(value));
		}
		case kAudioHardwarePropertyUserSessionIsActiveOrHeadless:
		{
			const UInt32 active = 1;
			return reply(ioDataSize, outData, &active, sizeof(active));
		}
		default:
			if (auto* setting = systemSetting(address->mSelector))
			{
				const UInt32 value = setting->load(std::memory_order_relaxed);
				return reply(ioDataSize, outData, &value, sizeof(value));
			}
			return kAudioHardwareUnknownPropertyError;
	}
}

OSStatus AudioHardwareImplPW::devicePropertyData(const AudioObjectPropertyAddress* address,
	UInt32* ioDataSize, void* outData)
{
	switch (address->mSelector)
	{
		case kAudioObjectPropertyClass:
		{
			const UInt32 classId = kAudioDeviceClassID;
			return reply(ioDataSize, outData, &classId, sizeof(classId));
		}
		case kAudioObjectPropertyBaseClass:
		{
			const UInt32 classId = kAudioObjectClassID;
			return reply(ioDataSize, outData, &classId, sizeof(classId));
		}
		case kAudioDevicePropertyStreams:
		{
			const bool matches = address->mScope == kAudioObjectPropertyScopeGlobal
				|| address->mScope == (m_input ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput);
			if (!matches)
			{
				*ioDataSize = 0;
				return kAudioHardwareNoError;
			}
			const AudioStreamID stream = kPWStreamObjectBase | id();
			return reply(ioDataSize, outData, &stream, sizeof(stream));
		}
		case kAudioDevicePropertyStreamConfiguration:
		{
			// The device's one stream on its own side, none on the other.
			const UInt32 buffers = sideOf(address->mScope) ? 1 : 0;
			const UInt32 size = UInt32(offsetof(AudioBufferList, mBuffers) + buffers * sizeof(AudioBuffer));
			if (auto* list = static_cast<AudioBufferList*>(outData))
			{
				if (*ioDataSize < size)
					return kAudioHardwareBadPropertySizeError;
				list->mNumberBuffers = buffers;
				if (buffers)
				{
					list->mBuffers[0].mNumberChannels = m_asbd.mChannelsPerFrame;
					list->mBuffers[0].mDataByteSize = 0;
					list->mBuffers[0].mData = nullptr;
				}
			}
			*ioDataSize = size;
			return kAudioHardwareNoError;
		}
		case kAudioDevicePropertyTransportType:
		{
			const UInt32 transport = kAudioDeviceTransportTypeUnknown;
			return reply(ioDataSize, outData, &transport, sizeof(transport));
		}
		case kAudioDevicePropertyClockDomain:
		{
			const UInt32 domain = 0;
			return reply(ioDataSize, outData, &domain, sizeof(domain));
		}
		case kAudioDevicePropertyRelatedDevices:
		{
			const AudioObjectID self = id();
			return reply(ioDataSize, outData, &self, sizeof(self));
		}
		case kAudioDevicePropertyDeviceCanBeDefaultDevice:
		case kAudioDevicePropertyDeviceCanBeDefaultSystemDevice:
		{
			if (address->mScope != kAudioDevicePropertyScopeInput && address->mScope != kAudioDevicePropertyScopeOutput)
				return kAudioHardwareUnknownPropertyError;
			const bool system = address->mSelector == kAudioDevicePropertyDeviceCanBeDefaultSystemDevice;
			const UInt32 can = sideOf(address->mScope) && !(system && m_input) ? 1 : 0;
			return reply(ioDataSize, outData, &can, sizeof(can));
		}
		case kAudioDevicePropertyLatency:
		{
			const UInt32 frames = m_latencyFrames.load(std::memory_order_relaxed);
			return reply(ioDataSize, outData, &frames, sizeof(frames));
		}
		case kAudioDevicePropertyVolumeScalar:
		{
			// m_volume is what the listeners were last told (or the local value without a
			// server), so a read must not change it.
			float linear;
			int muted;
			Float32 volume = m_volume.load(std::memory_order_relaxed);
			if (auto client = volumeClient(); client && darling_pw_volume_get(client.get(), &linear, &muted) == 0)
				volume = std::cbrt(std::min(std::max(linear, 0.f), 1.f));
			return reply(ioDataSize, outData, &volume, sizeof(volume));
		}
		case kAudioDevicePropertyMute:
		{
			float linear;
			int muted;
			UInt32 muted32 = m_mute.load(std::memory_order_relaxed);
			if (auto client = volumeClient(); client && darling_pw_volume_get(client.get(), &linear, &muted) == 0)
				muted32 = muted ? 1 : 0;
			return reply(ioDataSize, outData, &muted32, sizeof(muted32));
		}
		case kAudioDevicePropertyDeviceIsRunningSomewhere:
		{
			const UInt32 running = hasActiveStreams() ? 1 : 0;
			return reply(ioDataSize, outData, &running, sizeof(running));
		}
		case kAudioDevicePropertyDeviceIsRunning:
		{
			const UInt32 running = hasActiveStreams() ? 1 : 0;
			return reply(ioDataSize, outData, &running, sizeof(running));
		}
		case kAudioDevicePropertyDeviceIsAlive:
		{
			const UInt32 alive = isAlive() ? 1 : 0;
			return reply(ioDataSize, outData, &alive, sizeof(alive));
		}
		case kAudioDevicePropertyVolumeDecibelsToScalar:
		{
			if (!outData)
				return reply(ioDataSize, nullptr, nullptr, sizeof(Float32));
			if (*ioDataSize < sizeof(Float32))
				return kAudioHardwareBadPropertySizeError;
			const Float32 db = *static_cast<Float32*>(outData);
			// 20 * log10(v) inverted. Zero dB is unity gain; -inf dB is silence.
			const Float32 scalar = db <= -80.f ? 0.f : std::pow(10.f, db / 20.f);
			*static_cast<Float32*>(outData) = scalar;
			return kAudioHardwareNoError;
		}
		case kAudioDevicePropertyVolumeScalarToDecibels:
		{
			if (!outData)
				return reply(ioDataSize, nullptr, nullptr, sizeof(Float32));
			if (*ioDataSize < sizeof(Float32))
				return kAudioHardwareBadPropertySizeError;
			const Float32 scalar = std::max(*static_cast<Float32*>(outData), 0.f);
			*static_cast<Float32*>(outData) = scalar > 0.f ? 20.f * std::log10(scalar) : -80.f;
			return kAudioHardwareNoError;
		}
		default:
			return kAudioHardwareUnknownPropertyError;
	}
}

OSStatus AudioHardwareImplPW::getPropertyData(const AudioObjectPropertyAddress* address,
	UInt32 qualifierDataSize, const void* qualifierData,
	UInt32* ioDataSize, void* outData)
{
	if (m_system)
	{
		const OSStatus status = systemPropertyData(address, qualifierDataSize,
			qualifierData, ioDataSize, outData);
		if (status != kAudioHardwareUnknownPropertyError)
			return status;
	}
	else
	{
		const OSStatus status = devicePropertyData(address, ioDataSize, outData);
		if (status != kAudioHardwareUnknownPropertyError)
			return status;
	}
	return AudioHardwareImpl::getPropertyData(address, qualifierDataSize,
		qualifierData, ioDataSize, outData);
}

OSStatus AudioHardwareImplPW::setNominalRate(Float64 rate)
{
	if (rate <= 0 || !PWAvailableSampleRates(rate).size())
		return kAudioDeviceUnsupportedFormatError;
	const AudioValueRange allowed = [&] {
		AudioValueRange range = { 0, 0 };
		for (Float64 candidate : PWAvailableSampleRates(0))
		{
			if (std::abs(candidate - rate) < 1.0)
				range.mMinimum = range.mMaximum = candidate;
		}
		return range;
	}();
	if (allowed.mMinimum == 0 && allowed.mMaximum == 0)
		// A rate the server cannot negotiate is still recorded: the stream
		// asks for the device's rate and reports failure if negotiation fails.
		m_nominalRate = rate;
	else
		m_nominalRate = allowed.mMinimum;
	m_asbd.mSampleRate = m_nominalRate;
	notifyPropertyChanged(kAudioDevicePropertyNominalSampleRate);
	notifyPropertyChanged(kAudioDevicePropertyStreamFormat);
	return kAudioHardwareNoError;
}

OSStatus AudioHardwareImplPW::setPropertyData(const AudioObjectPropertyAddress* address,
	UInt32 qualifierDataSize, const void* qualifierData,
	UInt32 dataSize, const void* inData)
{
	(void) qualifierDataSize;
	(void) qualifierData;

	if (m_system)
	{
		if (auto* setting = systemSetting(address->mSelector))
		{
			if (!inData || dataSize != sizeof(UInt32))
				return kAudioHardwareBadPropertySizeError;
			const UInt32 value = *static_cast<const UInt32*>(inData);
			if (setting->exchange(value, std::memory_order_relaxed) != value)
				notifyPropertyChanged(address->mSelector);
			return kAudioHardwareNoError;
		}
		// The server has one default sink, which also is the system output.
		if (address->mSelector == kAudioHardwarePropertyDefaultOutputDevice
			|| address->mSelector == kAudioHardwarePropertyDefaultSystemOutputDevice
			|| address->mSelector == kAudioHardwarePropertyDefaultInputDevice)
		{
			if (!inData || dataSize != sizeof(AudioDeviceID))
				return kAudioHardwareBadPropertySizeError;
			return setDefaultDevice(*static_cast<const AudioDeviceID*>(inData),
				address->mSelector == kAudioHardwarePropertyDefaultInputDevice);
		}
		return AudioHardwareImpl::setPropertyData(address, qualifierDataSize,
			qualifierData, dataSize, inData);
	}

	switch (address->mSelector)
	{
		case kAudioDevicePropertyVolumeScalar:
			if (!inData || dataSize != sizeof(Float32))
				return kAudioHardwareBadPropertySizeError;
		{
			const Float32 scalar = std::min(std::max(*static_cast<const Float32*>(inData), 0.f), 1.f);
			m_volume.store(scalar, std::memory_order_relaxed);
			// The server stores linear gain; the scalar follows the cubic curve
			// that desktop mixers use, so both show the same percentage.
			if (auto client = volumeClient())
				darling_pw_volume_set_linear(client.get(), scalar * scalar * scalar);
			notifyOwnSection(kAudioDevicePropertyVolumeScalar);
			return kAudioHardwareNoError;
		}
		case kAudioDevicePropertyMute:
			if (!inData || dataSize != sizeof(UInt32))
				return kAudioHardwareBadPropertySizeError;
			m_mute.store(*static_cast<const UInt32*>(inData) ? 1 : 0, std::memory_order_relaxed);
			if (auto client = volumeClient())
				darling_pw_volume_set_mute(client.get(), m_mute.load(std::memory_order_relaxed));
			notifyOwnSection(kAudioDevicePropertyMute);
			return kAudioHardwareNoError;
		case kAudioDevicePropertyNominalSampleRate:
			if (!inData || dataSize != sizeof(Float64))
				return kAudioHardwareBadPropertySizeError;
			return setNominalRate(*static_cast<const Float64*>(inData));
		case kAudioDevicePropertyBufferFrameSize:
		{
			const OSStatus status = AudioHardwareImpl::setPropertyData(address,
				qualifierDataSize, qualifierData, dataSize, inData);
			if (status == kAudioHardwareNoError)
				notifyPropertyChanged(kAudioDevicePropertyBufferFrameSize);
			return status;
		}
		default:
			return AudioHardwareImpl::setPropertyData(address, qualifierDataSize,
				qualifierData, dataSize, inData);
	}
}

std::shared_ptr<darling_pw_volume> AudioHardwareImplPW::volumeClient()
{
	if (m_system)
		return nullptr;
	// Declared before the lock, so closed without it: closing waits for a listener that may be calling into the device.
	std::shared_ptr<darling_pw_volume> dead;
	std::lock_guard<std::mutex> lock(m_volumeMutex);
	if (m_volumeOwner)
	{
		float linear;
		int muted;
		if (darling_pw_volume_get(m_volumeOwner.get(), &linear, &muted) != -EPIPE)
			return m_volumeOwner;
		// The server has gone; perhaps there is a new one.
		dead.swap(m_volumeOwner);
	}
	if (!m_alive.load())
		return nullptr;
	// Without a server the connection attempt fails at once; it is repeated
	// at most once a second so that a server started later is picked up.
	const auto now = std::chrono::steady_clock::now();
	if (m_volumeAttempt.time_since_epoch().count() != 0
		&& now - m_volumeAttempt < std::chrono::seconds(1))
		return nullptr;
	m_volumeAttempt = now;
	darling_pw_volume* client = nullptr;
	const int status = m_nodeId
		? darling_pw_volume_open_node(m_nodeId, m_input ? 1 : 0, &client)
		: darling_pw_volume_open(m_input ? 0 : 1, &client);
	if (status != 0)
		return nullptr;
	// What the listeners are measured against: the values the server has now.
	float linear;
	int muted;
	if (darling_pw_volume_get(client, &linear, &muted) == 0)
	{
		m_volume.store(std::cbrt(std::min(std::max(linear, 0.f), 1.f)), std::memory_order_relaxed);
		m_mute.store(muted ? 1 : 0, std::memory_order_relaxed);
	}
	m_volumeOwner = std::shared_ptr<darling_pw_volume>(client, darling_pw_volume_close);
	return m_volumeOwner;
}

void AudioHardwareImplPW::serverLost()
{
	{
		std::shared_ptr<darling_pw_volume> dead; // closed without the lock, as in volumeClient()
		std::lock_guard<std::mutex> lock(m_volumeMutex);
		dead.swap(m_volumeOwner);
		m_volumeAttempt = {};
	}

	// A copy: a stream stays in m_streams until its callbacks have ended, so that a stop of it waits for them.
	decltype(m_streams) streams;
	{
		std::lock_guard<std::mutex> lock(m_procMutex);
		streams = m_streams;
		for (auto& entry : streams)
		{
			auto* stream = static_cast<AudioHardwareStreamPW*>(entry.second.get());
			stream->m_selfStopped = false;
			stream->quit();
		}
	}
	if (streams.empty())
		return;
	// Stopping waits for the last callback of the IOProc, which may be calling into the device.
	for (auto& entry : streams)
		retire(entry.first, std::static_pointer_cast<AudioHardwareStreamPW>(entry.second));
	streams.clear();
	notifyPropertyChanged(kAudioDevicePropertyIOStoppedAbnormally);
	notifyPropertyChanged(kAudioDevicePropertyDeviceIsRunningSomewhere);
}

void AudioHardwareImplPW::watchVolumeAgain()
{
	if (!m_volumeWatched.load())
		return;
	{
		// The server is there: an attempt that failed a moment ago says nothing about this one.
		std::lock_guard<std::mutex> lock(m_volumeMutex);
		m_volumeAttempt = {};
	}
	volumeChanged();
}

// The thread that tells the listeners about the server's changes. PipeWire's own threads cannot: they are not threads of macOS
// code, which finds its thread data in a register that such a thread has from whichever thread started it, dead or alive.
void AudioHardwareImplPW::watchVolumes()
{
	uint32_t seen = 0;
	for (;;)
	{
		seen = darling_pw_volume_wait(seen);
		std::vector<AudioHardwareImplPW*> objects;
		{
			std::lock_guard<std::mutex> lock(PAGetObjectMapMutex());
			for (auto& object : PAGetObjectMap())
			{
				if (object.first != kAudioObjectSystemObject)
					objects.push_back(static_cast<AudioHardwareImplPW*>(object.second.get()));
			}
		}
		// The objects live for as long as the process.
		for (AudioHardwareImplPW* object : objects)
		{
			if (object->m_volumeWatched.load())
				object->volumeChanged();
		}
	}
}

// Tells the listeners if the server's values differ from the last ones seen.
void AudioHardwareImplPW::volumeChanged()
{
	float linear;
	int muted;
	const std::shared_ptr<darling_pw_volume> client = volumeClient();
	if (!client || darling_pw_volume_get(client.get(), &linear, &muted) != 0)
		return;
	const Float32 scalar = std::cbrt(std::min(std::max(linear, 0.f), 1.f));
	if (std::fabs(m_volume.exchange(scalar, std::memory_order_relaxed) - scalar) > 1e-4f)
		notifyOwnSection(kAudioDevicePropertyVolumeScalar);
	if (m_mute.exchange(muted ? 1 : 0, std::memory_order_relaxed) != (muted ? 1u : 0u))
		notifyOwnSection(kAudioDevicePropertyMute);
}

OSStatus AudioHardwareImplPW::addPropertyListener(const AudioObjectPropertyAddress* address,
	AudioObjectPropertyListenerProc listener, void* clientData)
{
	// Server-side changes can only be reported while the connection is open.
	if (address->mSelector == kAudioDevicePropertyVolumeScalar
		|| address->mSelector == kAudioDevicePropertyMute)
	{
		m_volumeWatched = true;
		volumeClient();
		static std::once_flag once;
		std::call_once(once, []{ std::thread(watchVolumes).detach(); });
	}
	return AudioHardwareImpl::addPropertyListener(address, listener, clientData);
}

OSStatus AudioHardwareImplPW::isPropertySettable(const AudioObjectPropertyAddress* address,
	Boolean* outIsSettable)
{
	if (m_system)
	{
		if (systemSetting(address->mSelector)
			|| address->mSelector == kAudioHardwarePropertyDefaultOutputDevice
			|| address->mSelector == kAudioHardwarePropertyDefaultSystemOutputDevice
			|| address->mSelector == kAudioHardwarePropertyDefaultInputDevice)
		{
			*outIsSettable = true;
			return kAudioHardwareNoError;
		}
	}
	else if (address->mSelector == kAudioDevicePropertyVolumeScalar
		|| address->mSelector == kAudioDevicePropertyMute
		|| address->mSelector == kAudioDevicePropertyNominalSampleRate)
	{
		*outIsSettable = true;
		return kAudioHardwareNoError;
	}
	return AudioHardwareImpl::isPropertySettable(address, outIsSettable);
}

std::vector<Float64> AudioHardwareImplPW::availableSampleRates()
{
	return PWAvailableSampleRates(m_nominalRate > 0 ? m_nominalRate : m_asbd.mSampleRate);
}

Float64 AudioHardwareImplPW::nominalSampleRate()
{
	if (m_nominalRate > 0)
		return m_nominalRate;
	if (m_asbd.mSampleRate > 0)
		return m_asbd.mSampleRate;
	return 48000.0;
}

AudioHardwareStream* AudioHardwareImplPW::createStream(AudioDeviceIOProc callback, void* clientData)
{
	if (m_system)
		return nullptr;

	AudioHardwareStreamPW* stream = m_input
		? static_cast<AudioHardwareStreamPW*>(
			new AudioHardwareStreamPWInput(this, callback, clientData, true, "capture"))
		: static_cast<AudioHardwareStreamPW*>(
			new AudioHardwareStreamPWOutput(this, callback, clientData, false, m_role.c_str()));
	// A failed PipeWire connection or negotiation leaves an inert stream. Do
	// not hand it to AudioHardwareImpl::start(), which would report success.
	if (!stream->valid())
	{
		delete stream;
		return nullptr;
	}
	stream->start();
	return stream;
}

bool AudioHardwareImplPW::validateFormat(const AudioStreamBasicDescription* format) const
{
	// The shared client negotiates interleaved native-endian float32. Other
	// PCM layouts are converted by AudioConverter above the HAL.
	return format && format->mFormatID == kAudioFormatLinearPCM
		&& (format->mFormatFlags & kLinearPCMFormatFlagIsFloat)
		&& !(format->mFormatFlags & kAudioFormatFlagIsNonInterleaved);
}

bool AudioHardwareImplPW::hasActiveStreams()
{
	std::lock_guard<std::mutex> lock(m_procMutex);
	// One that is being stopped does not run.
	return std::any_of(m_streams.begin(), m_streams.end(),
		[](const auto& entry) { return static_cast<AudioHardwareStreamPW*>(entry.second.get())->running(); });
}

// The volume and mute of the server are those of the device as a whole, on its own section.
void AudioHardwareImplPW::notifyOwnSection(AudioObjectPropertySelector selector)
{
	notifyPropertyChanged(selector, m_input ? kAudioDevicePropertyScopeInput : kAudioDevicePropertyScopeOutput,
		kAudioObjectPropertyElementMaster);
}

bool AudioHardwareImplPW::sideOf(UInt32 scope) const
{
	return scope == (m_input ? kAudioDevicePropertyScopeInput : kAudioDevicePropertyScopeOutput);
}

bool AudioHardwareImplPW::ownsScope(UInt32 scope) const
{
	return scope == kAudioObjectPropertyScopeGlobal
		|| scope == (m_input ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput);
}

void AudioHardwareImplPW::retire(AudioDeviceIOProcID procID, const std::shared_ptr<AudioHardwareStreamPW>& stream)
{
	stream->stop();
	std::lock_guard<std::mutex> lock(m_procMutex);
	auto it = m_streams.find(procID);
	if (it != m_streams.end() && it->second == stream)
		m_streams.erase(it);
}

// m_procMutex is not held while a stop waits for the IOProc, which may call into the device meanwhile. The stream
// stays in m_streams until its callbacks have ended, so that every other stop of it waits too.
OSStatus AudioHardwareImplPW::stop(AudioDeviceIOProcID procID)
{
	const bool inIOProc = AudioHardwareStreamPW::onPumpThread();
	std::shared_ptr<AudioHardwareStreamPW> stream;
	{
		std::lock_guard<std::mutex> lock(m_procMutex);
		auto it = m_streams.find(procID);
		if (it == m_streams.end())
			return kAudioHardwareNotRunningError;
		auto* found = static_cast<AudioHardwareStreamPW*>(it->second.get());
		// It is being stopped already. Checked before taking a reference: the last one must never be dropped on a
		// pump thread, which could not join.
		if (inIOProc && !found->running())
			return kAudioHardwareNoError;
		found->m_selfStopped = found->onOwnThread();
		found->quit();
		stream = std::static_pointer_cast<AudioHardwareStreamPW>(it->second);
	}

	// An IOProc does not wait: another thread takes the stream out once its callbacks have ended. The stream is
	// deleted on another thread in both cases, as that waits for the pump and for what it still does.
	if (inIOProc)
		std::thread([this, procID, stream = std::move(stream)]() { retire(procID, stream); }).detach();
	else
	{
		retire(procID, stream);
		std::thread([stream = std::move(stream)]() {}).detach();
	}

	notifyPropertyChanged(kAudioDevicePropertyDeviceIsRunningSomewhere);
	return kAudioHardwareNoError;
}

OSStatus AudioHardwareImplPW::getCurrentTime(AudioTimeStamp* outTime)
{
	if (!outTime)
		return kAudioHardwareBadPropertySizeError;
	std::memset(outTime, 0, sizeof(*outTime));
	const uint64_t frames = m_sampleClock.load(std::memory_order_relaxed);
	const Float64 rate = nominalSampleRate();
	outTime->mSampleTime = rate > 0 ? double(frames) / rate : 0;
	outTime->mHostTime = AudioGetCurrentHostTime();
	outTime->mFlags = AudioTimeStampFlags(kAudioTimeStampSampleTimeValid | kAudioTimeStampHostTimeValid);
	return kAudioHardwareNoError;
}

AudioHardwareImplPWDevice::AudioHardwareImplPWDevice(AudioObjectID myId,
	const PWDeviceInfo& info, const char* role)
: AudioHardwareImplPW(myId, info.name.c_str(), info.uid.c_str(), info.input, role,
	info.nodeId, info.channels, info.rate)
{
}

// The role objects name no node: their streams and volume go to whatever the server's
// default is.
AudioHardwareImplPWOutput::AudioHardwareImplPWOutput(AudioObjectID myId, const char* role)
: AudioHardwareImplPW(myId, "PipeWire Output", PWUIDForDevice(myId).c_str(), false, role, 0, 2, 48000)
{
}

AudioHardwareImplPWInput::AudioHardwareImplPWInput(AudioObjectID myId)
: AudioHardwareImplPW(myId, "PipeWire Input", PWUIDForDevice(myId).c_str(), true, "capture", 0, 2, 48000)
{
}

OSStatus AudioHardwareImplPW::start(AudioDeviceIOProcID procID, AudioTimeStamp* requestedStartTime, UInt32 flags)
{
	if (!isAlive())
		return kAudioHardwareBadDeviceError;
	bool wait = false;
	{
		std::lock_guard<std::mutex> lock(m_procMutex);
		auto it = m_streams.find(procID);
		auto* found = it == m_streams.end() ? nullptr : static_cast<AudioHardwareStreamPW*>(it->second.get());
		if (found && !found->running())
		{
			if (!found->onOwnThread())
				// A thread waits for the stop to end (what macOS does then is not measured). An IOProc of another
				// stream cannot, and is told that this one is still there.
				wait = !AudioHardwareStreamPW::onPumpThread();
			else if (found->m_selfStopped)
				m_streams.erase(it); // stopped and started within one callback: a new stream
			else
				// As on macOS, a start by the IOProc that another thread is stopping does not bring it back.
				return kAudioHardwareNoError;
		}
	}
	if (wait)
		stop(procID);
	return AudioHardwareImpl::start(procID, requestedStartTime, flags);
}

namespace {
struct DefaultDevices
{
	AudioObjectID output, input;
};

DefaultDevices defaultDevices()
{
	return { PWDefaultOutputDevice(), PWDefaultInputDevice() };
}

// Gives the role objects the format of the current default node.
void updateRoleFormats()
{
	for (const AudioObjectID role : { kPWDefaultOutputObject, kPWDefaultInputObject, kPWSystemOutputObject })
	{
		PWDeviceInfo info;
		if (!PWDeviceInfoForID(role, info))
			continue;
		std::lock_guard<std::mutex> lock(PAGetObjectMapMutex());
		auto it = PAGetObjectMap().find(role);
		if (it != PAGetObjectMap().end())
			static_cast<AudioHardwareImplPW*>(it->second.get())->setNodeFormat(info.channels, info.rate);
	}
}

// Held while the list of devices and the objects of the HAL change, not while listeners run.
std::mutex& applyMutex()
{
	static std::mutex* mutex = new std::mutex();
	return *mutex;
}

// Brings the objects of the HAL in line with the server and tells the listeners what changed.
// With `lost` the server is gone, and all its devices with it.
bool applyDeviceChanges(bool lost = false)
{
	AudioHardwareImpl* system = nullptr;
	std::vector<AudioHardwareImplPW*> gone, all;
	bool added = false;
	DefaultDevices oldDefaults, newDefaults;
	{
		std::lock_guard<std::mutex> applyLock(applyMutex());
		const std::vector<PWDeviceInfo> before = PWAudioDevices();
		oldDefaults = defaultDevices();
		if (lost)
			PWForgetAudioDevices();
		else if (!PWRefreshAudioDevices())
			return false;
		const std::vector<PWDeviceInfo> after = PWAudioDevices();
		newDefaults = defaultDevices();

		auto listed = [](const std::vector<PWDeviceInfo>& devices, AudioObjectID id) {
			return std::any_of(devices.begin(), devices.end(), [id](const PWDeviceInfo& d) { return d.id == id; });
		};

		{
			std::lock_guard<std::mutex> lock(PAGetObjectMapMutex());
			auto& objects = PAGetObjectMap();
			system = objects.at(kAudioObjectSystemObject).get();
			for (const auto& device : after)
			{
				auto it = objects.find(device.id);
				if (it == objects.end())
				{
					objects.emplace(device.id, std::make_unique<AudioHardwareImplPWDevice>(device.id, device,
						device.input ? "capture" : "playback"));
					added = true;
				}
				else
					static_cast<AudioHardwareImplPW*>(it->second.get())->setNodeFormat(device.channels, device.rate);
			}
			for (const auto& device : before)
			{
				auto it = objects.find(device.id);
				if (listed(after, device.id) || it == objects.end())
					continue;
				auto* object = static_cast<AudioHardwareImplPW*>(it->second.get());
				object->markDead();
				gone.push_back(object);
			}
			for (auto& object : objects)
			{
				if (object.first != kAudioObjectSystemObject)
					all.push_back(static_cast<AudioHardwareImplPW*>(object.second.get()));
			}
		}
		updateRoleFormats();
	}

	// The objects live for as long as the process, and no lock is held: listeners call back.
	if (lost)
	{
		for (AudioHardwareImplPW* device : all)
			device->serverLost();
	}
	for (AudioHardwareImplPW* device : gone)
		device->notifyPropertyChanged(kAudioDevicePropertyDeviceIsAlive);
	if (added || !gone.empty())
		system->notifyPropertyChanged(kAudioHardwarePropertyDevices);
	if (newDefaults.output != oldDefaults.output)
	{
		system->notifyPropertyChanged(kAudioHardwarePropertyDefaultOutputDevice);
		system->notifyPropertyChanged(kAudioHardwarePropertyDefaultSystemOutputDevice);
	}
	if (newDefaults.input != oldDefaults.input)
		system->notifyPropertyChanged(kAudioHardwarePropertyDefaultInputDevice);
	if (!lost)
	{
		for (AudioHardwareImplPW* device : all)
			device->watchVolumeAgain();
	}
	return true;
}

void notifyServiceRestarted()
{
	AudioHardwareImpl* system;
	{
		std::lock_guard<std::mutex> lock(PAGetObjectMapMutex());
		system = PAGetObjectMap().at(kAudioObjectSystemObject).get();
	}
	system->notifyPropertyChanged(kAudioHardwarePropertyServiceRestarted);
}

void monitorDevices()
{
	bool restarted = false;
	for (;;)
	{
		darling_pw_audio_monitor* monitor = nullptr;
		if (darling_pw_audio_monitor_start(&monitor) == 0)
		{
			const int fd = darling_pw_audio_monitor_fd(monitor);
			char bytes[64];
			int changed;
			// read() is interrupted and resumed by thread_suspend(); a call that blocked in the host library would not be.
			for (;;)
			{
				const ssize_t n = read(fd, bytes, sizeof(bytes));
				if (n < 0 && errno == EINTR)
					continue;
				if (n <= 0)
					break;
				changed = darling_pw_audio_monitor_check(monitor);
				if (changed < 0)
					break;
				if (changed == 0)
					continue;
				// A change comes as several events (the node, then the new default).
				usleep(100000);
				if (applyDeviceChanges() && restarted)
				{
					restarted = false;
					notifyServiceRestarted();
				}
			}
			darling_pw_audio_monitor_stop(monitor);
			// The server is gone. What it has when it is back are new devices.
			applyDeviceChanges(true);
			restarted = true;
		}
		sleep(1);
	}
}
}

OSStatus AudioHardwareImplPW::setDefaultDevice(AudioObjectID device, bool input)
{
	// The objects that stand for the default follow it already.
	if (device == kPWDefaultOutputObject || device == kPWDefaultInputObject || device == kPWSystemOutputObject)
		return kAudioHardwareNoError;

	PWDeviceInfo info;
	if (!PWDeviceInfoForID(device, info))
	{
		std::lock_guard<std::mutex> lock(PAGetObjectMapMutex());
		// The system object and unknown IDs are no devices; a removed device is one.
		const bool removed = device != kAudioObjectSystemObject && PAGetObjectMap().count(device);
		return removed ? kAudioHardwareBadDeviceError : kAudioHardwareBadObjectError;
	}
	if (info.input != input)
		return kAudioHardwareIllegalOperationError;
	if (darling_pw_set_default_audio_node(info.nodeName.c_str(), input ? 1 : 0) != 0)
		return kAudioHardwareUnspecifiedError;

	// The session manager applies the choice a moment later; the new default is in
	// effect when this returns, as the callers of the HAL expect.
	for (int i = 0; i < 40; i++)
	{
		applyDeviceChanges();
		if ((input ? PWDefaultInputDevice() : PWDefaultOutputDevice()) == device)
			break;
		usleep(25000);
	}
	return kAudioHardwareNoError;
}

void PWStartDeviceMonitor()
{
	updateRoleFormats();
	std::thread(monitorDevices).detach();
}
