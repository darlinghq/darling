/*
This file is part of Darling.

Copyright (C) 2015-2016 Lubos Dolezel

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

#ifndef AUDIOHARDWAREIMPL_H
#define AUDIOHARDWAREIMPL_H
#include <CoreAudio/AudioHardware.h>
#include <CoreFoundation/CFString.h>
#include <map>
#include <memory>
#include <mutex>
#include <vector>
#include "AudioHardwareStream.h"
#include "AudioHardwareListenerRegistry.h"

class AudioHardwareImpl
{
public:
	AudioHardwareImpl(AudioObjectID myId);
	virtual ~AudioHardwareImpl();
	
	virtual void show();
	virtual bool hasProperty(const AudioObjectPropertyAddress* address);
	virtual OSStatus getPropertyDataSize(const AudioObjectPropertyAddress* inAddress, UInt32 inQualifierDataSize,
		const void* inQualifierData, UInt32* outDataSize);
	
	virtual OSStatus isPropertySettable(const AudioObjectPropertyAddress* inAddress, Boolean* outIsSettable);
	
	virtual OSStatus getPropertyData(const AudioObjectPropertyAddress* inAddress, UInt32 inQualifierDataSize,
		const void* inQualifierData, UInt32* ioDataSize, void* outData);
	
	virtual OSStatus setPropertyData(const AudioObjectPropertyAddress* inAddress, UInt32 inQualifierDataSize,
		const void* inQualifierData, UInt32 inDataSize, const void* inData);
	
	virtual OSStatus addPropertyListener(const AudioObjectPropertyAddress* inAddress,
		AudioObjectPropertyListenerProc inListener, void* inClientData);
	
	virtual OSStatus removePropertyListener(const AudioObjectPropertyAddress* inAddress,
		AudioObjectPropertyListenerProc inListener, void* inClientData);
	
	// owner, if any, is released when the ID is destroyed and the last stream that uses it is gone.
	OSStatus createIOProcID(AudioDeviceIOProc inProc, void* inClientData,
		AudioDeviceIOProcID* outIOProcID, std::shared_ptr<void> owner = nullptr);
	OSStatus destroyIOProcID(AudioDeviceIOProcID inIOProcID);
	
	virtual OSStatus start(AudioDeviceIOProcID inProcID,
		AudioTimeStamp* ioRequestedStartTime, UInt32 inFlags);
	virtual OSStatus stop(AudioDeviceIOProcID inProcID);
	
	virtual OSStatus getCurrentTime(AudioTimeStamp* outTime);
	
	virtual OSStatus translateTime(const AudioTimeStamp* inTime,
		AudioTimeStamp* outTime);
	
	virtual OSStatus getNearestStartTime(AudioTimeStamp* ioRequestedStartTime,
		UInt32 inFlags);
	// The IO size is a number of frames; the bytes follow from the device's current format.
	uint32_t bufferFrames() const { return m_bufferFrames; }
	uint32_t bufferSize() const { return m_bufferFrames * m_asbd.mBytesPerFrame; }

	AudioObjectID id() const { return m_myId; }
	virtual bool isInputDevice() const { return false; }
	const AudioStreamBasicDescription& asbd() const { return m_asbd; }

	// Fires every listener registered (via addPropertyListener) on `selector`
	// for this object, with a single-element address array matching real
	// AudioObjectPropertyListenerProc semantics.
	void notifyPropertyChanged(AudioObjectPropertySelector selector);
	// The same for a property of one scope and element: only listeners on that address (or on a wildcard) are told.
	void notifyPropertyChanged(AudioObjectPropertySelector selector, AudioObjectPropertyScope scope, AudioObjectPropertyElement element);
	// Brings the stream format up to date with the device behind the object. Called before the format is read
	// or a stream is made.
	virtual void refreshFormat() {}
	// The sample rates a stream of the device can be asked for, in ascending order.
	virtual std::vector<Float64> availableSampleRates() { return { m_asbd.mSampleRate }; }
	// The rate of the device clock (kAudioDevicePropertyNominalSampleRate).
	virtual Float64 nominalSampleRate() { return m_asbd.mSampleRate; }
private:
	static OSStatus getPropertyCFString(CFStringRef str, UInt32* ioDataSize, void* outData);
	static OSStatus getPropertyString(CFStringRef str, UInt32* ioDataSize, void* outData);
protected:
	virtual AudioHardwareStream* createStream(AudioDeviceIOProc callback, void* clientData) = 0;
	virtual bool validateFormat(const AudioStreamBasicDescription* absd) const { return true; }
protected:
	AudioObjectID m_myId;
	std::mutex m_procMutex;
	struct IOProc
	{
		AudioDeviceIOProc proc;
		void* clientData;
		std::shared_ptr<void> owner;
	};
	std::map<AudioDeviceIOProcID, IOProc> m_proc;
	int m_nextProcId = 1;
	
	// Shared: a stop that waits for its IOProc holds the stream without holding m_procMutex.
	std::map<AudioDeviceIOProcID, std::shared_ptr<AudioHardwareStream>> m_streams;
	uint32_t m_bufferFrames = 1024;

	CFStringRef m_name = CFSTR("unknown"), m_uid = CFSTR("unknown"), m_manufacturer = CFSTR("unknown"), m_modelUid = CFSTR("unknown");
	AudioStreamBasicDescription m_asbd = {};
	AudioHardwareListenerRegistry m_listeners;
};

// The object with the ID, or null. A stream has no object of its own.
__attribute__((visibility("hidden"))) AudioHardwareImpl* GetObject(AudioObjectID objID);

#endif /* AUDIOHARDWAREIMPL_H */

