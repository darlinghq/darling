/*
This file is part of Darling.

Copyright (C) 2015-2020 Lubos Dolezel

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

#include <CoreAudio/AudioHardware.h>
#include "AudioHardwareImpl.h"
#include "pulse/AudioHardwareImplPA.h"
#include "pulse/AudioHardwareImplPAOutput.h"
#include "pulse/AudioHardwareImplPAInput.h"
#ifdef DARLING_COREAUDIO_PPC_PIPEWIRE
#define HAVE_PIPEWIRE 1
#endif

#if HAVE_PIPEWIRE
#include "pipewire/AudioHardwareImplPW.h"
#include "pipewire/PWConfig.h"
#include <pipe_client.h>
extern "C" int darling_pwclient_available(void);
#include <pulse/pulseaudio.h>
#endif
#include <CarbonCore/MacErrors.h>
#include <algorithm>
#include <cstring>
#include <memory>
#include <cstdlib>
#include <mutex>
#include <unordered_map>
#include <vector>
#include "stub.h"

// Exposed (declared in AudioHardwareImplPA.h) so AudioHardwareImplPA can add/remove
// dynamically-discovered PulseAudio devices from the same map used by this file.
std::unordered_map<AudioObjectID, std::unique_ptr<AudioHardwareImpl>>& PAGetObjectMap()
{
	// Never destroyed: PulseAudio callbacks can still run while the process exits.
	static auto* objects = new std::unordered_map<AudioObjectID, std::unique_ptr<AudioHardwareImpl>>();
	return *objects;
}

std::mutex& PAGetObjectMapMutex()
{
	static std::mutex* mutex = new std::mutex();
	return *mutex;
}

#if HAVE_PIPEWIRE
static bool pulseServerReachable()
{
	pa_mainloop* loop = pa_mainloop_new();
	if (!loop)
		return false;
	bool ready = false;
	pa_context* context = pa_context_new(pa_mainloop_get_api(loop), "Darling");
	if (context && pa_context_connect(context, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr) >= 0)
	{
		// At most two seconds, in slices of 100 ms.
		for (int i = 0; i < 100 && !ready; i++)
		{
			const pa_context_state_t state = pa_context_get_state(context);
			ready = state == PA_CONTEXT_READY;
			if (ready || !PA_CONTEXT_IS_GOOD(state))
				break;
			if (pa_mainloop_prepare(loop, 20000) < 0 || pa_mainloop_poll(loop) < 0 || pa_mainloop_dispatch(loop) < 0)
				break;
		}
		pa_context_disconnect(context);
	}
	if (context)
		pa_context_unref(context);
	pa_mainloop_free(loop);
	return ready;
}
#endif

// One backend per process. PipeWire is preferred when it has audio devices: it supplies
// the actual default sink/source, while the PulseAudio path remains the
// fallback for hosts without a PipeWire server, and for hosts whose PipeWire server
// lists no audio node while a PulseAudio server answers (PipeWire used for video only,
// or without a session manager). A user who names a PulseAudio server (PULSE_SERVER) and
// no PipeWire one (PIPEWIRE_REMOTE) gets that server if it answers. Both backends expose the same
// three default-device object IDs, so the choice is invisible to callers.
static bool usePipeWire()
{
#if HAVE_PIPEWIRE
	static std::once_flag once;
	static bool available = false;
	std::call_once(once, [&]{
		const char* server = getenv("PULSE_SERVER");
		if (server && *server && !getenv("PIPEWIRE_REMOTE") && pulseServerReachable())
			return;
		// false too on a host without libpipewire
		available = darling_pwclient_available() && darling_pw_can_connect() != 0;
		if (available && PWRefreshAudioDevices() && PWAudioDevices().empty())
			available = !pulseServerReachable();
	});
	return available;
#else
	return false;
#endif
}

static void initObjects()
{
	static std::once_flag once;
	std::call_once(once, []{
		auto& g_objects = PAGetObjectMap();

#if HAVE_PIPEWIRE
		if (usePipeWire())
		{
			g_objects.insert(std::make_pair(kAudioObjectSystemObject, std::make_unique<AudioHardwareImplPW>(kAudioObjectSystemObject)));
			// Expose every sink and source the server publishes, with the node's
			// real channel count (listed by usePipeWire()). The role placeholders stay
			// available for clients that remember them and follow the default node.
			for (const auto& device : PWAudioDevices())
			{
				g_objects.insert(std::make_pair(device.id,
					std::make_unique<AudioHardwareImplPWDevice>(device.id, device,
						device.input ? "capture" : "playback")));
			}
			g_objects.insert(std::make_pair(kPWDefaultOutputObject, std::make_unique<AudioHardwareImplPWOutput>(kPWDefaultOutputObject)));
			g_objects.insert(std::make_pair(kPWDefaultInputObject, std::make_unique<AudioHardwareImplPWInput>(kPWDefaultInputObject)));
			g_objects.insert(std::make_pair(kPWSystemOutputObject, std::make_unique<AudioHardwareImplPWOutput>(kPWSystemOutputObject, "event")));
			PWStartDeviceMonitor();
			return;
		}
#endif
		g_objects.insert(std::make_pair(kAudioObjectSystemObject, std::make_unique<AudioHardwareImplPA>(kAudioObjectSystemObject)));
		g_objects.insert(std::make_pair(kAudioObjectSystemObject + 1, std::make_unique<AudioHardwareImplPAOutput>(kAudioObjectSystemObject + 1)));
		g_objects.insert(std::make_pair(kAudioObjectSystemObject + 2, std::make_unique<AudioHardwareImplPAInput>(kAudioObjectSystemObject + 2)));
		g_objects.insert(std::make_pair(kAudioObjectSystemObject + 3, std::make_unique<AudioHardwareImplPAOutput>(kAudioObjectSystemObject + 3, "event")));
	});
}

AudioHardwareImpl* GetObject(AudioObjectID objID)
{
	initObjects();

	std::lock_guard<std::mutex> lock(PAGetObjectMapMutex());
	auto& g_objects = PAGetObjectMap();
	auto it = g_objects.find(objID);
	if (it == g_objects.end())
		return nullptr;

	return it->second.get();
}

static AudioHardwareImpl* GetSystemObject()
{
	return GetObject(kAudioObjectSystemObject);
}

static bool IsStreamObject(AudioObjectID objID)
{
#if HAVE_PIPEWIRE
	if (usePipeWire())
		return PWIsStreamObject(objID, nullptr);
#endif
	return (objID & 0xffff0000u) == kPAStreamObjectBase;
}

// Answers the properties of a device's stream object. The device owns the format and direction.
static OSStatus GetStreamPropertyData(AudioObjectID objID, const AudioObjectPropertyAddress* inAddress,
		UInt32* ioDataSize, void* outData)
{
	AudioHardwareImpl* device = GetObject(objID & 0xffffu);
	if (!device)
		return kAudioHardwareBadObjectError;

	device->refreshFormat();

	UInt32 value = 0;
	std::vector<AudioStreamRangedDescription> ranged;
	std::vector<AudioStreamBasicDescription> formats;
	const void* source = &value;
	UInt32 required = sizeof(value);

	switch (inAddress->mSelector)
	{
		case kAudioObjectPropertyClass:
			value = kAudioStreamClassID;
			break;
		case kAudioObjectPropertyBaseClass:
			value = kAudioObjectClassID;
			break;
		case kAudioStreamPropertyDirection:
			value = device->isInputDevice() ? 1 : 0;
			break;
		case kAudioStreamPropertyTerminalType:
			break;
		case kAudioStreamPropertyStartingChannel:
			value = 1;
			break;
		case kAudioStreamPropertyIsActive:
			value = 1;
			break;
		case kAudioStreamPropertyLatency:
			// The stream adds no latency of its own; the device's is kAudioDevicePropertyLatency.
			break;
		case kAudioStreamPropertyVirtualFormat:
		case kAudioStreamPropertyPhysicalFormat:
			source = &device->asbd();
			required = sizeof(AudioStreamBasicDescription);
			break;
		case kAudioStreamPropertyAvailableVirtualFormats:
		case kAudioStreamPropertyAvailablePhysicalFormats:
		case kAudioStreamPropertyPhysicalFormats:
		case kAudioDevicePropertyStreamFormats:
		{
			// The format of the device at each of the sample rates it offers. The current format is one of them
			// even when it has a rate that the device does not list.
			std::vector<Float64> rates = device->availableSampleRates();
			const Float64 current = device->asbd().mSampleRate;
			if (std::find(rates.begin(), rates.end(), current) == rates.end())
			{
				rates.push_back(current);
				std::sort(rates.begin(), rates.end());
			}
			for (Float64 rate : rates)
			{
				AudioStreamRangedDescription entry = {};
				entry.mFormat = device->asbd();
				entry.mFormat.mSampleRate = rate;
				entry.mSampleRateRange.mMinimum = entry.mSampleRateRange.mMaximum = rate;
				ranged.push_back(entry);
			}
			source = ranged.data();
			required = UInt32(ranged.size() * sizeof(AudioStreamRangedDescription));
			if (inAddress->mSelector == kAudioStreamPropertyPhysicalFormats || inAddress->mSelector == kAudioDevicePropertyStreamFormats)
			{
				for (const AudioStreamRangedDescription& entry : ranged)
					formats.push_back(entry.mFormat);
				source = formats.data();
				required = UInt32(formats.size() * sizeof(AudioStreamBasicDescription));
			}
			break;
		}
		default:
			return kAudioHardwareUnknownPropertyError;
	}

	if (outData)
	{
		if (*ioDataSize < required)
			return kAudioHardwareBadPropertySizeError;
		memcpy(outData, source, required);
	}
	*ioDataSize = required;
	return kAudioHardwareNoError;
}

// Choosing the format of a stream chooses the format of the device that the stream belongs to.
static OSStatus SetStreamPropertyData(AudioObjectID objID, const AudioObjectPropertyAddress* inAddress,
		UInt32 inDataSize, const void* inData)
{
	AudioHardwareImpl* device = GetObject(objID & 0xffffu);
	if (!device)
		return kAudioHardwareBadObjectError;

	if (inAddress->mSelector != kAudioStreamPropertyVirtualFormat && inAddress->mSelector != kAudioStreamPropertyPhysicalFormat)
	{
		UInt32 size = 0;
		return GetStreamPropertyData(objID, inAddress, &size, nullptr) == kAudioHardwareNoError
			? kAudioHardwareUnsupportedOperationError : kAudioHardwareUnknownPropertyError;
	}
	if (inDataSize != sizeof(AudioStreamBasicDescription) || !inData)
		return kAudioHardwareBadPropertySizeError;

	const AudioStreamBasicDescription* format = static_cast<const AudioStreamBasicDescription*>(inData);
	AudioObjectPropertyAddress deviceAddress = { kAudioDevicePropertyStreamFormat, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	OSStatus status = device->setPropertyData(&deviceAddress, 0, nullptr, inDataSize, inData);
	if (status != kAudioHardwareNoError)
		return status;

	// The device clock follows the rate of the stream.
	deviceAddress.mSelector = kAudioDevicePropertyNominalSampleRate;
	if (device->nominalSampleRate() != format->mSampleRate)
		return device->setPropertyData(&deviceAddress, 0, nullptr, sizeof(Float64), &format->mSampleRate);
	return kAudioHardwareNoError;
}

// Listeners on a stream object are accepted for as long as its device exists. A stream has the
// format of its device and the device's format never changes, so no stream property ever
// changes and there is nothing to notify; keeping the listener would only hold on to it.
static OSStatus CheckStreamListenerTarget(AudioObjectID streamID)
{
	return GetObject(streamID & 0xffffu) != nullptr ? kAudioHardwareNoError : kAudioHardwareBadObjectError;
}

void AudioObjectShow(AudioObjectID inObjectID)
{
	AudioHardwareImpl* obj = GetObject(inObjectID);
	if (obj)
		obj->show();
}

Boolean AudioObjectHasProperty(AudioObjectID inObjectID,
		const AudioObjectPropertyAddress* inAddress)
{
	if (IsStreamObject(inObjectID))
	{
		UInt32 size = 0;
		return GetStreamPropertyData(inObjectID, inAddress, &size, nullptr) == kAudioHardwareNoError;
	}

	AudioHardwareImpl* obj = GetObject(inObjectID);
	if (!obj)
		return 0;
	
	return obj->hasProperty(inAddress);
}

OSStatus AudioObjectIsPropertySettable(AudioObjectID inObjectID,
		const AudioObjectPropertyAddress* inAddress, Boolean* outIsSettable)
{
	if (IsStreamObject(inObjectID))
	{
		UInt32 size = 0;
		*outIsSettable = false;
		OSStatus status = GetStreamPropertyData(inObjectID, inAddress, &size, nullptr);
		*outIsSettable = status == kAudioHardwareNoError && (inAddress->mSelector == kAudioStreamPropertyVirtualFormat
			|| inAddress->mSelector == kAudioStreamPropertyPhysicalFormat);
		return status;
	}

	AudioHardwareImpl* obj = GetObject(inObjectID);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->isPropertySettable(inAddress, outIsSettable);
}

OSStatus AudioObjectGetPropertyDataSize(AudioObjectID inObjectID,
		const AudioObjectPropertyAddress* inAddress, UInt32 inQualifierDataSize,
		const void* inQualifierData, UInt32* outDataSize)
{
	if (IsStreamObject(inObjectID))
		return GetStreamPropertyData(inObjectID, inAddress, outDataSize, nullptr);

	AudioHardwareImpl* obj = GetObject(inObjectID);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->getPropertyDataSize(inAddress, inQualifierDataSize,
			inQualifierData, outDataSize);
}

OSStatus AudioObjectGetPropertyData(AudioObjectID inObjectID,
		const AudioObjectPropertyAddress* inAddress, UInt32 inQualifierDataSize,
		const void* inQualifierData, UInt32* ioDataSize, void* outData)
{
	if (IsStreamObject(inObjectID))
		return GetStreamPropertyData(inObjectID, inAddress, ioDataSize, outData);

	AudioHardwareImpl* obj = GetObject(inObjectID);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->getPropertyData(inAddress, inQualifierDataSize, inQualifierData,
			ioDataSize, outData);
}

OSStatus AudioObjectSetPropertyData(AudioObjectID inObjectID,
		const AudioObjectPropertyAddress* inAddress, UInt32 inQualifierDataSize,
		const void* inQualifierData, UInt32 inDataSize, const void* inData)
{
	if (IsStreamObject(inObjectID))
		return SetStreamPropertyData(inObjectID, inAddress, inDataSize, inData);
	AudioHardwareImpl* obj = GetObject(inObjectID);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->setPropertyData(inAddress, inQualifierDataSize, inQualifierData,
			inDataSize, inData);
}

OSStatus AudioObjectAddPropertyListener(AudioObjectID inObjectID,
		const AudioObjectPropertyAddress* inAddress,
		AudioObjectPropertyListenerProc inListener, void* inClientData)
{
	if (IsStreamObject(inObjectID))
		return CheckStreamListenerTarget(inObjectID);

	AudioHardwareImpl* obj = GetObject(inObjectID);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->addPropertyListener(inAddress, inListener, inClientData);
}

OSStatus AudioObjectRemovePropertyListener(AudioObjectID inObjectID,
		const AudioObjectPropertyAddress* inAddress,
		AudioObjectPropertyListenerProc inListener, void* inClientData)
{
	if (IsStreamObject(inObjectID))
		return CheckStreamListenerTarget(inObjectID);

	AudioHardwareImpl* obj = GetObject(inObjectID);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->removePropertyListener(inAddress, inListener, inClientData);
}

// The deprecated AudioHardware listeners are registered as AudioObject listeners on the
// system object. Each registration owns a record that is the client data of the AudioObject
// listener, and that remembers the AudioHardware proc and its client data.
namespace {
struct HardwareListener
{
	AudioHardwarePropertyID propertyID;
	AudioHardwarePropertyListenerProc proc;
	void* clientData;
};

std::mutex g_hardwareListenersMutex;
std::vector<HardwareListener*> g_hardwareListeners;

OSStatus deliverToHardwareListener(AudioObjectID, UInt32 inNumberAddresses,
		const AudioObjectPropertyAddress* inAddresses, void* inClientData)
{
	// The record outlives the AudioObject registration, which is removed before it is freed.
	const HardwareListener* listener = static_cast<const HardwareListener*>(inClientData);
	for (UInt32 i = 0; i < inNumberAddresses; i++)
		listener->proc(inAddresses[i].mSelector, listener->clientData);
	return kAudioHardwareNoError;
}
}

OSStatus AudioHardwareAddPropertyListener(AudioHardwarePropertyID inPropertyID,
		AudioHardwarePropertyListenerProc inProc, void* inClientData)
{
	if (!inProc)
		return kAudioHardwareIllegalOperationError;

	AudioObjectPropertyAddress address = {
		inPropertyID, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster
	};

	std::lock_guard<std::mutex> lock(g_hardwareListenersMutex);

	// QUIRK: registering a proc again for the same property fails with
	// kAudioHardwareIllegalOperationError, as does a NULL proc. Not documented; the pair is
	// the only key AudioHardwareRemovePropertyListener has. Evidence: black-box observation on
	// macOS 26.7 (tier 2). Test: coreaudio audio_hardware_property_listener
	// (duplicate and NULL registrations).
	for (const HardwareListener* existing : g_hardwareListeners)
	{
		if (existing->propertyID == inPropertyID && existing->proc == inProc)
			return kAudioHardwareIllegalOperationError;
	}

	HardwareListener* listener = new HardwareListener{ inPropertyID, inProc, inClientData };
	OSStatus status = AudioObjectAddPropertyListener(kAudioObjectSystemObject, &address,
			deliverToHardwareListener, listener);
	if (status != kAudioHardwareNoError)
	{
		delete listener;
		return status;
	}

	g_hardwareListeners.push_back(listener);
	return kAudioHardwareNoError;
}

OSStatus AudioHardwareRemovePropertyListener(AudioHardwarePropertyID inPropertyID,
		AudioHardwarePropertyListenerProc inProc)
{
	if (!inProc)
		return kAudioHardwareIllegalOperationError;

	AudioObjectPropertyAddress address = {
		inPropertyID, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster
	};

	std::lock_guard<std::mutex> lock(g_hardwareListenersMutex);
	for (auto it = g_hardwareListeners.begin(); it != g_hardwareListeners.end(); ++it)
	{
		HardwareListener* listener = *it;
		if (listener->propertyID != inPropertyID || listener->proc != inProc)
			continue;

		OSStatus status = AudioObjectRemovePropertyListener(kAudioObjectSystemObject, &address,
				deliverToHardwareListener, listener);
		g_hardwareListeners.erase(it);
		// The record is deliberately not freed: a delivery already under way on another thread may
		// still read it, and it is only a few words per removed registration.
		(void) status;
		return kAudioHardwareNoError;
	}

	// Removing a proc that is not registered is not an error.
	return kAudioHardwareNoError;
}

OSStatus AudioHardwareUnload(void)
{
	return noErr;
}

OSStatus AudioHardwareCreateAggregateDevice(CFDictionaryRef, AudioObjectID* outDeviceID)
{
	STUB();
	if (outDeviceID)
		*outDeviceID = 0;
	
	return unimpErr;
}

OSStatus AudioHardwareDestroyAggregateDevice(AudioObjectID inDeviceID)
{
	STUB();
	return unimpErr;
}

OSStatus AudioHardwareGetProperty(AudioHardwarePropertyID inPropId, UInt32* ioPropertyDataSize, void* outPropertyData)
{
	if (!ioPropertyDataSize)
		return paramErr;

	return AudioDeviceGetProperty(kAudioObjectSystemObject, 0, false, inPropId, ioPropertyDataSize, outPropertyData);
}

OSStatus AudioDeviceGetProperty(AudioDeviceID inDevice, UInt32 inChannel, Boolean isInput, AudioDevicePropertyID inPropertyID, UInt32* ioPropertyDataSize, void* outPropertyData)
{
	AudioObjectPropertyAddress aopa = {
		inPropertyID,
		isInput ? kAudioDevicePropertyScopeInput : kAudioDevicePropertyScopeOutput, // kAudioObjectPropertyScopeGlobal
		kAudioObjectPropertyElementMaster
	};

	return AudioObjectGetPropertyData(inDevice, &aopa, 0, nullptr, ioPropertyDataSize, outPropertyData);
}

OSStatus AudioDeviceGetPropertyInfo(AudioDeviceID inDevice, UInt32 inChannel, Boolean isInput, AudioDevicePropertyID inPropertyID, UInt32* outSize, Boolean* outWritable)
{
	AudioObjectPropertyAddress aopa = {
		inPropertyID,
		isInput ? kAudioDevicePropertyScopeInput : kAudioDevicePropertyScopeOutput, // kAudioObjectPropertyScopeGlobal
		kAudioObjectPropertyElementMaster
	};

	OSStatus status;
	if (outSize)
	{
		status = AudioObjectGetPropertyDataSize(inDevice, &aopa, 0, nullptr, outSize);
		if (status != noErr)
			return status;
	}

	if (outWritable)
	{
		status = AudioObjectIsPropertySettable(inDevice, &aopa, outWritable);
	}
	return status;
}

OSStatus AudioDeviceSetProperty(AudioDeviceID inDevice, const AudioTimeStamp *inWhen, UInt32 inChannel,
	Boolean isInput, AudioDevicePropertyID inPropertyID, UInt32 inPropertyDataSize, const void *inPropertyData)
{
	AudioObjectPropertyAddress aopa = {
		inPropertyID,
		kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMaster
	};

	return AudioObjectSetPropertyData(inDevice, &aopa, 0, nullptr, inPropertyDataSize, inPropertyData);
}

OSStatus AudioHardwareGetPropertyInfo(AudioHardwarePropertyID inPropertyID, UInt32 *outSize, Boolean *outWritable)
{
	return AudioDeviceGetPropertyInfo(kAudioObjectSystemObject, 0, false, inPropertyID, outSize, outWritable);
}

OSStatus AudioStreamGetProperty(AudioStreamID inStream, UInt32 inChannel, AudioDevicePropertyID inPropertyID,
		UInt32* ioPropertyDataSize, void* outPropertyData)
{
	AudioObjectPropertyAddress address = { inPropertyID, kAudioObjectPropertyScopeGlobal, inChannel };

	if (!ioPropertyDataSize)
		return paramErr;
	return AudioObjectGetPropertyData(inStream, &address, 0, nullptr, ioPropertyDataSize, outPropertyData);
}

OSStatus AudioStreamGetPropertyInfo(AudioStreamID inStream, UInt32 inChannel, AudioDevicePropertyID inPropertyID,
		UInt32* outSize, Boolean* outWritable)
{
	AudioObjectPropertyAddress address = { inPropertyID, kAudioObjectPropertyScopeGlobal, inChannel };
	OSStatus status = kAudioHardwareNoError;

	if (outSize)
		status = AudioObjectGetPropertyDataSize(inStream, &address, 0, nullptr, outSize);
	if (status == kAudioHardwareNoError && outWritable)
		status = AudioObjectIsPropertySettable(inStream, &address, outWritable);
	return status;
}

OSStatus AudioStreamSetProperty(AudioStreamID inStream, const AudioTimeStamp* inWhen, UInt32 inChannel,
		AudioDevicePropertyID inPropertyID, UInt32 inPropertyDataSize, const void* inPropertyData)
{
	AudioObjectPropertyAddress address = { inPropertyID, kAudioObjectPropertyScopeGlobal, inChannel };

	return AudioObjectSetPropertyData(inStream, &address, 0, nullptr, inPropertyDataSize, inPropertyData);
}

// As with AudioObject listeners on a stream, no stream property ever changes: a listener is accepted and never called.
OSStatus AudioStreamAddPropertyListener(AudioStreamID inStream, UInt32 inChannel, AudioDevicePropertyID inPropertyID,
		AudioStreamPropertyListenerProc inProc, void* inClientData)
{
	if (!inProc)
		return paramErr;
	return IsStreamObject(inStream) ? CheckStreamListenerTarget(inStream) : kAudioHardwareBadObjectError;
}

OSStatus AudioStreamRemovePropertyListener(AudioStreamID inStream, UInt32 inChannel, AudioDevicePropertyID inPropertyID,
		AudioStreamPropertyListenerProc inProc)
{
	return IsStreamObject(inStream) ? CheckStreamListenerTarget(inStream) : kAudioHardwareBadObjectError;
}

OSStatus AudioDeviceCreateIOProcID(AudioObjectID inDevice,
		AudioDeviceIOProc inProc, void* inClientData,
		AudioDeviceIOProcID* outIOProcID)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->createIOProcID(inProc, inClientData, outIOProcID);
}

OSStatus AudioDeviceAddIOProc(AudioDeviceID inDevice, AudioDeviceIOProc inProc, void *inClientData)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	return obj->createIOProcID(inProc, inClientData, nullptr);
}

OSStatus AudioDeviceDestroyIOProcID(AudioObjectID inDevice,
		AudioDeviceIOProcID inIOProcID)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->destroyIOProcID(inIOProcID);
}

OSStatus AudioDeviceRemoveIOProc(AudioDeviceID inDevice, AudioDeviceIOProc inProc)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->destroyIOProcID(AudioDeviceIOProcID(inProc));
}

OSStatus AudioDeviceStart(AudioObjectID inDevice, AudioDeviceIOProcID inProcID)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->start(inProcID, nullptr, 0);
}

OSStatus AudioDeviceStartAtTime(AudioObjectID inDevice, AudioDeviceIOProcID inProcID,
		AudioTimeStamp* ioRequestedStartTime, UInt32 inFlags)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->start(inProcID, ioRequestedStartTime, inFlags);
}

OSStatus AudioDeviceStop(AudioObjectID inDevice, AudioDeviceIOProcID inProcID)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->stop(inProcID);
}

OSStatus AudioDeviceGetCurrentTime(AudioObjectID inDevice, AudioTimeStamp* outTime)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->getCurrentTime(outTime);
}

OSStatus AudioDeviceTranslateTime(AudioObjectID inDevice, const AudioTimeStamp* inTime,
		AudioTimeStamp* outTime)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->translateTime(inTime, outTime);
}

OSStatus AudioDeviceGetNearestStartTime(AudioObjectID inDevice,
		AudioTimeStamp* ioRequestedStartTime, UInt32 inFlags)
{
	AudioHardwareImpl* obj = GetObject(inDevice);
	if (!obj)
		return kAudioHardwareBadObjectError;
	
	return obj->getNearestStartTime(ioRequestedStartTime, inFlags);
}

OSStatus AudioDeviceDuck(AudioDeviceID inDevice, Float32 inDuckedLevel,
		const AudioTimeStamp* inStartTime, Float32 inRampDuration)
{
	(void)inDuckedLevel;
	(void)inStartTime;
	(void)inRampDuration;

	if (inDevice == kAudioObjectUnknown || inDevice == kAudioObjectSystemObject || !GetObject(inDevice))
		return kAudioHardwareBadDeviceError;

	// System-wide output ducking across processes is not implemented.
	return kAudioHardwareUnsupportedOperationError;
}

namespace {

struct LegacyDeviceListenerKey {
	AudioDeviceID device;
	UInt32 channel;
	Boolean isInput;
	AudioDevicePropertyID prop;
	AudioDevicePropertyListenerProc proc;
	bool operator==(const LegacyDeviceListenerKey& o) const {
		return device == o.device && channel == o.channel && isInput == o.isInput && prop == o.prop && proc == o.proc;
	}
};

struct LegacyDeviceListenerEntry {
	LegacyDeviceListenerKey key;
	void* clientData;
	AudioObjectPropertyAddress addr;
};

static std::mutex gLegacyDeviceListenerMutex;
static std::vector<std::unique_ptr<LegacyDeviceListenerEntry>> gLegacyDeviceListeners;

static OSStatus legacyDevicePropertyBridge(AudioObjectID inObjectID, UInt32 inNumberAddresses,
		const AudioObjectPropertyAddress* inAddresses, void* inClientData)
{
	auto* entry = static_cast<LegacyDeviceListenerEntry*>(inClientData);
	if (!entry || !entry->key.proc)
		return noErr;
	for (UInt32 i = 0; i < inNumberAddresses; i++) {
		entry->key.proc(inObjectID, inAddresses[i].mElement,
			inAddresses[i].mScope == kAudioDevicePropertyScopeInput,
			inAddresses[i].mSelector, entry->clientData);
	}
	return noErr;
}

} // namespace

OSStatus AudioDeviceAddPropertyListener(AudioDeviceID inDevice, UInt32 inChannel, Boolean isInput,
		AudioDevicePropertyID inPropertyID, AudioDevicePropertyListenerProc inProc, void* inClientData)
{
	if (!inProc)
		return kAudioHardwareIllegalOperationError;
	if (!GetObject(inDevice))
		return kAudioHardwareBadDeviceError;

	AudioObjectPropertyAddress addr = {
		inPropertyID,
		isInput ? kAudioDevicePropertyScopeInput : kAudioDevicePropertyScopeOutput,
		inChannel
	};
	auto entry = std::make_unique<LegacyDeviceListenerEntry>();
	entry->key = LegacyDeviceListenerKey{inDevice, inChannel, isInput, inPropertyID, inProc};
	entry->clientData = inClientData;
	entry->addr = addr;
	LegacyDeviceListenerEntry* raw = entry.get();

	OSStatus err = AudioObjectAddPropertyListener(inDevice, &addr, legacyDevicePropertyBridge, raw);
	if (err == noErr) {
		std::lock_guard<std::mutex> lock(gLegacyDeviceListenerMutex);
		gLegacyDeviceListeners.push_back(std::move(entry));
	}
	return err;
}

OSStatus AudioDeviceRemovePropertyListener(AudioDeviceID inDevice, UInt32 inChannel, Boolean isInput,
		AudioDevicePropertyID inPropertyID, AudioDevicePropertyListenerProc inProc)
{
	if (!inProc)
		return kAudioHardwareIllegalOperationError;
	LegacyDeviceListenerKey key{inDevice, inChannel, isInput, inPropertyID, inProc};
	std::unique_ptr<LegacyDeviceListenerEntry> removed;
	{
		std::lock_guard<std::mutex> lock(gLegacyDeviceListenerMutex);
		for (auto it = gLegacyDeviceListeners.begin(); it != gLegacyDeviceListeners.end(); ++it) {
			if ((*it)->key == key) {
				removed = std::move(*it);
				gLegacyDeviceListeners.erase(it);
				break;
			}
		}
	}
	if (!removed)
		return noErr;
	return AudioObjectRemovePropertyListener(inDevice, &removed->addr, legacyDevicePropertyBridge, removed.get());
}

OSStatus AudioStreamGetPropertyInfo(AudioStreamID inStream, UInt32 inChannel,
		AudioDevicePropertyID inPropertyID, UInt32* outSize, Boolean* outWritable)
{
	AudioObjectPropertyAddress addr = { inPropertyID, kAudioObjectPropertyScopeGlobal, inChannel };
	OSStatus err = noErr;
	if (outSize) {
		err = AudioObjectGetPropertyDataSize(inStream, &addr, 0, nullptr, outSize);
		if (err != noErr)
			return err;
	}
	if (outWritable) {
		err = AudioObjectIsPropertySettable(inStream, &addr, outWritable);
	}
	return err;
}

OSStatus AudioStreamGetProperty(AudioStreamID inStream, UInt32 inChannel,
		AudioDevicePropertyID inPropertyID, UInt32* ioPropertyDataSize, void* outPropertyData)
{
	AudioObjectPropertyAddress addr = { inPropertyID, kAudioObjectPropertyScopeGlobal, inChannel };
	return AudioObjectGetPropertyData(inStream, &addr, 0, nullptr, ioPropertyDataSize, outPropertyData);
}

extern "C" const char* GetMacOSStatusErrorString(OSStatus err)
{
	static __thread char str[32];
	char fourcc[5];
	*(uint32_t*)fourcc = htonl((uint32_t)err);
	fourcc[4] = '\0';
	if (isprint((unsigned char)fourcc[0]) && isprint((unsigned char)fourcc[1]) && isprint((unsigned char)fourcc[2]) && isprint((unsigned char)fourcc[3])) {
		snprintf(str, sizeof(str), "'%s'", fourcc);
	} else {
		snprintf(str, sizeof(str), "%d", (int)err);
	}
	return str;
}

extern "C" const char* GetMacOSStatusCommentString(OSStatus err)
{
	return "";
}
