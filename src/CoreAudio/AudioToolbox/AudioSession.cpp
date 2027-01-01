/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#include <AudioToolbox/AudioSession.h>
#include <algorithm>
#include <cstring>
#include <mutex>
#include <vector>

namespace {

struct PropertyListenerEntry {
	AudioSessionPropertyID id;
	AudioSessionPropertyListener proc;
	void *clientData;
};

struct AudioSessionState {
	std::mutex mutex;
	bool initialized = false;
	bool active = false;
	UInt32 category = kAudioSessionCategory_SoloAmbientSound;
	UInt32 mode = 'dflt';
	Float64 preferredSampleRate = 44100.0;
	Float64 currentSampleRate = 44100.0;
	Float32 preferredIOBufferDuration = 0.0232f;
	Float32 currentIOBufferDuration = 0.0232f;
	UInt32 outputChannels = 2;
	UInt32 inputChannels = 1;
	Float32 outputVolume = 1.0f;
	Float32 inputLatency = 0.005f;
	Float32 outputLatency = 0.005f;
	Float32 inputGain = 1.0f;
	UInt32 overrideAudioRoute = kAudioSessionOverrideAudioRoute_None;
	UInt32 mixWithOthers = 0;
	UInt32 defaultToSpeaker = 0;
	UInt32 enableBluetoothInput = 0;
	UInt32 duckOthers = 0;
	UInt32 audioInputAvailable = 1;
	UInt32 otherAudioIsPlaying = 0;
	UInt32 inputGainAvailable = 1;
	AudioSessionInterruptionListener interruptionListener = nullptr;
	void *interruptionClientData = nullptr;
	std::vector<PropertyListenerEntry> listeners;
};

AudioSessionState &getState() {
	static AudioSessionState state;
	return state;
}

void notifyPropertyListeners(AudioSessionPropertyID id, UInt32 size, const void *data) {
	std::vector<PropertyListenerEntry> copy;
	{
		auto &st = getState();
		std::lock_guard<std::mutex> lock(st.mutex);
		for (const auto &entry : st.listeners) {
			if (entry.id == id && entry.proc) {
				copy.push_back(entry);
			}
		}
	}
	for (const auto &entry : copy) {
		entry.proc(entry.clientData, id, size, data);
	}
}

template <typename T>
OSStatus writeProp(UInt32 *ioSize, void *outData, T value) {
	if (!ioSize || !outData)
		return kAudioSessionBadPropertySizeError;
	if (*ioSize < sizeof(T)) {
		*ioSize = sizeof(T);
		return kAudioSessionBadPropertySizeError;
	}
	std::memcpy(outData, &value, sizeof(T));
	*ioSize = sizeof(T);
	return kAudioSessionNoError;
}

template <typename T>
OSStatus readProp(UInt32 inSize, const void *inData, T &dest) {
	if (!inData || inSize < sizeof(T))
		return kAudioSessionBadPropertySizeError;
	std::memcpy(&dest, inData, sizeof(T));
	return kAudioSessionNoError;
}

} // namespace

extern "C" {

OSStatus AudioSessionInitialize(
	CFRunLoopRef inRunLoop,
	CFStringRef inRunLoopMode,
	AudioSessionInterruptionListener inInterruptionListener,
	void *inClientData)
{
	(void)inRunLoop;
	(void)inRunLoopMode;
	auto &st = getState();
	std::lock_guard<std::mutex> lock(st.mutex);
	st.interruptionListener = inInterruptionListener;
	st.interruptionClientData = inClientData;
	if (st.initialized)
		return kAudioSessionAlreadyInitialized;
	st.initialized = true;
	return kAudioSessionNoError;
}

OSStatus AudioSessionSetActive(Boolean active)
{
	return AudioSessionSetActiveWithFlags(active, 0);
}

OSStatus AudioSessionSetActiveWithFlags(Boolean active, UInt32 inFlags)
{
	(void)inFlags;
	auto &st = getState();
	std::lock_guard<std::mutex> lock(st.mutex);
	st.initialized = true;
	st.active = (active != 0);
	return kAudioSessionNoError;
}

OSStatus AudioSessionGetPropertySize(AudioSessionPropertyID inID, UInt32 *outDataSize)
{
	if (!outDataSize)
		return kAudioSessionBadPropertySizeError;
	switch (inID) {
	case kAudioSessionProperty_PreferredHardwareSampleRate:
	case kAudioSessionProperty_CurrentHardwareSampleRate:
		*outDataSize = sizeof(Float64);
		return kAudioSessionNoError;
	case kAudioSessionProperty_PreferredHardwareIOBufferDuration:
	case kAudioSessionProperty_CurrentHardwareIOBufferDuration:
	case kAudioSessionProperty_CurrentHardwareOutputVolume:
	case kAudioSessionProperty_CurrentHardwareInputLatency:
	case kAudioSessionProperty_CurrentHardwareOutputLatency:
	case kAudioSessionProperty_InputGainScalar:
		*outDataSize = sizeof(Float32);
		return kAudioSessionNoError;
	case kAudioSessionProperty_AudioCategory:
	case kAudioSessionProperty_CurrentHardwareInputNumberChannels:
	case kAudioSessionProperty_CurrentHardwareOutputNumberChannels:
	case kAudioSessionProperty_OtherAudioIsPlaying:
	case kAudioSessionProperty_OverrideAudioRoute:
	case kAudioSessionProperty_AudioInputAvailable:
	case kAudioSessionProperty_OtherMixableAudioShouldDuck:
	case kAudioSessionProperty_OverrideCategoryMixWithOthers:
	case kAudioSessionProperty_OverrideCategoryDefaultToSpeaker:
	case kAudioSessionProperty_OverrideCategoryEnableBluetoothInput:
	case kAudioSessionProperty_Mode:
	case kAudioSessionProperty_InputGainAvailable:
		*outDataSize = sizeof(UInt32);
		return kAudioSessionNoError;
	case kAudioSessionProperty_AudioRoute:
		*outDataSize = sizeof(CFStringRef);
		return kAudioSessionNoError;
	case kAudioSessionProperty_AudioRouteDescription:
		*outDataSize = sizeof(CFDictionaryRef);
		return kAudioSessionNoError;
	default:
		return kAudioSessionUnsupportedPropertyError;
	}
}

OSStatus AudioSessionGetProperty(AudioSessionPropertyID inID, UInt32 *ioDataSize, void *outData)
{
	if (!ioDataSize || !outData)
		return kAudioSessionBadPropertySizeError;

	auto &st = getState();
	std::lock_guard<std::mutex> lock(st.mutex);

	switch (inID) {
	case kAudioSessionProperty_PreferredHardwareSampleRate:
		return writeProp(ioDataSize, outData, st.preferredSampleRate);
	case kAudioSessionProperty_CurrentHardwareSampleRate:
		return writeProp(ioDataSize, outData, st.currentSampleRate);
	case kAudioSessionProperty_PreferredHardwareIOBufferDuration:
		return writeProp(ioDataSize, outData, st.preferredIOBufferDuration);
	case kAudioSessionProperty_CurrentHardwareIOBufferDuration:
		return writeProp(ioDataSize, outData, st.currentIOBufferDuration);
	case kAudioSessionProperty_AudioCategory:
		return writeProp(ioDataSize, outData, st.category);
	case kAudioSessionProperty_CurrentHardwareInputNumberChannels:
		return writeProp(ioDataSize, outData, st.inputChannels);
	case kAudioSessionProperty_CurrentHardwareOutputNumberChannels:
		return writeProp(ioDataSize, outData, st.outputChannels);
	case kAudioSessionProperty_CurrentHardwareOutputVolume:
		return writeProp(ioDataSize, outData, st.outputVolume);
	case kAudioSessionProperty_CurrentHardwareInputLatency:
		return writeProp(ioDataSize, outData, st.inputLatency);
	case kAudioSessionProperty_CurrentHardwareOutputLatency:
		return writeProp(ioDataSize, outData, st.outputLatency);
	case kAudioSessionProperty_OtherAudioIsPlaying:
		return writeProp(ioDataSize, outData, st.otherAudioIsPlaying);
	case kAudioSessionProperty_OverrideAudioRoute:
		return writeProp(ioDataSize, outData, st.overrideAudioRoute);
	case kAudioSessionProperty_AudioInputAvailable:
		return writeProp(ioDataSize, outData, st.audioInputAvailable);
	case kAudioSessionProperty_OtherMixableAudioShouldDuck:
		return writeProp(ioDataSize, outData, st.duckOthers);
	case kAudioSessionProperty_OverrideCategoryMixWithOthers:
		return writeProp(ioDataSize, outData, st.mixWithOthers);
	case kAudioSessionProperty_OverrideCategoryDefaultToSpeaker:
		return writeProp(ioDataSize, outData, st.defaultToSpeaker);
	case kAudioSessionProperty_OverrideCategoryEnableBluetoothInput:
		return writeProp(ioDataSize, outData, st.enableBluetoothInput);
	case kAudioSessionProperty_Mode:
		return writeProp(ioDataSize, outData, st.mode);
	case kAudioSessionProperty_InputGainAvailable:
		return writeProp(ioDataSize, outData, st.inputGainAvailable);
	case kAudioSessionProperty_InputGainScalar:
		return writeProp(ioDataSize, outData, st.inputGain);
	case kAudioSessionProperty_AudioRoute: {
		CFStringRef route = CFSTR("Speaker");
		CFRetain(route);
		return writeProp(ioDataSize, outData, route);
	}
	case kAudioSessionProperty_AudioRouteDescription: {
		CFDictionaryRef empty = CFDictionaryCreate(
			kCFAllocatorDefault, nullptr, nullptr, 0,
			&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
		return writeProp(ioDataSize, outData, empty);
	}
	default:
		return kAudioSessionUnsupportedPropertyError;
	}
}

OSStatus AudioSessionSetProperty(AudioSessionPropertyID inID, UInt32 inDataSize, const void *inData)
{
	if (!inData)
		return kAudioSessionBadPropertySizeError;

	OSStatus status = kAudioSessionNoError;
	{
		auto &st = getState();
		std::lock_guard<std::mutex> lock(st.mutex);
		switch (inID) {
		case kAudioSessionProperty_PreferredHardwareSampleRate:
			status = readProp(inDataSize, inData, st.preferredSampleRate);
			if (status == kAudioSessionNoError && st.preferredSampleRate > 0.0)
				st.currentSampleRate = st.preferredSampleRate;
			break;
		case kAudioSessionProperty_PreferredHardwareIOBufferDuration:
			status = readProp(inDataSize, inData, st.preferredIOBufferDuration);
			if (status == kAudioSessionNoError && st.preferredIOBufferDuration > 0.0f)
				st.currentIOBufferDuration = st.preferredIOBufferDuration;
			break;
		case kAudioSessionProperty_AudioCategory:
			status = readProp(inDataSize, inData, st.category);
			break;
		case kAudioSessionProperty_OverrideAudioRoute:
			status = readProp(inDataSize, inData, st.overrideAudioRoute);
			break;
		case kAudioSessionProperty_OtherMixableAudioShouldDuck:
			status = readProp(inDataSize, inData, st.duckOthers);
			break;
		case kAudioSessionProperty_OverrideCategoryMixWithOthers:
			status = readProp(inDataSize, inData, st.mixWithOthers);
			break;
		case kAudioSessionProperty_OverrideCategoryDefaultToSpeaker:
			status = readProp(inDataSize, inData, st.defaultToSpeaker);
			break;
		case kAudioSessionProperty_OverrideCategoryEnableBluetoothInput:
			status = readProp(inDataSize, inData, st.enableBluetoothInput);
			break;
		case kAudioSessionProperty_Mode:
			status = readProp(inDataSize, inData, st.mode);
			break;
		case kAudioSessionProperty_InputGainScalar:
			status = readProp(inDataSize, inData, st.inputGain);
			break;
		default:
			return kAudioSessionUnsupportedPropertyError;
		}
	}

	if (status == kAudioSessionNoError) {
		notifyPropertyListeners(inID, inDataSize, inData);
	}
	return status;
}

OSStatus AudioSessionAddPropertyListener(
	AudioSessionPropertyID inID,
	AudioSessionPropertyListener inProc,
	void *inClientData)
{
	if (!inProc)
		return kAudioSessionUnspecifiedError;
	auto &st = getState();
	std::lock_guard<std::mutex> lock(st.mutex);
	st.listeners.push_back(PropertyListenerEntry{inID, inProc, inClientData});
	return kAudioSessionNoError;
}

OSStatus AudioSessionRemovePropertyListener(AudioSessionPropertyID inID)
{
	auto &st = getState();
	std::lock_guard<std::mutex> lock(st.mutex);
	st.listeners.erase(
		std::remove_if(st.listeners.begin(), st.listeners.end(),
			[inID](const PropertyListenerEntry &e) { return e.id == inID; }),
		st.listeners.end());
	return kAudioSessionNoError;
}

OSStatus AudioSessionRemovePropertyListenerWithUserData(
	AudioSessionPropertyID inID,
	AudioSessionPropertyListener inProc,
	void *inClientData)
{
	auto &st = getState();
	std::lock_guard<std::mutex> lock(st.mutex);
	st.listeners.erase(
		std::remove_if(st.listeners.begin(), st.listeners.end(),
			[inID, inProc, inClientData](const PropertyListenerEntry &e) {
				return e.id == inID && e.proc == inProc && e.clientData == inClientData;
			}),
		st.listeners.end());
	return kAudioSessionNoError;
}

} // extern "C"
