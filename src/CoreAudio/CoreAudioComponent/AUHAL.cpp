/*
This file is part of Darling.

Copyright (C) 2020 Lubos Dolezel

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

#include "AUHAL.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <mach/mach_time.h>
#include <map>
#include <mutex>
#include <vector>

// Whether id is a device of the HAL's device list
static bool isAudioDevice(AudioDeviceID id)
{
	AudioObjectPropertyAddress address = { kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	UInt32 size = 0;
	if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &address, 0, nullptr, &size) != noErr)
		return false;

	std::vector<AudioDeviceID> devices(size / sizeof(AudioDeviceID));
	if (devices.empty() || AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, devices.data()) != noErr)
		return false;
	devices.resize(size / sizeof(AudioDeviceID));
	return std::find(devices.begin(), devices.end(), id) != devices.end();
}

#pragma GCC visibility push(default)
AUDIOCOMPONENT_ENTRY(AUOutputBaseFactory, AUHAL);
#pragma GCC visibility pop

enum {
	kOutputBus = 0,
	kInputBus
};

// Element 0 is the output (app -> device) side and element 1 the input (device -> app)
// side, on both scopes. The app's recording format and AudioUnitRender(bus 1) use output element 1.
AUHAL::AUHAL(AudioComponentInstance inInstance, bool supportRecording)
: AUBase(inInstance, supportRecording ? 2 : 1, supportRecording ? 2 : 1)
{
	UInt32 propSize = sizeof(AudioDeviceID);
	AudioHardwareGetProperty(kAudioHardwarePropertyDefaultOutputDevice, &propSize, &m_outputDevice);
	AudioHardwareGetProperty(kAudioHardwarePropertyDefaultInputDevice, &propSize, &m_inputDevice);
}

AUHAL::~AUHAL()
{
	Stop();
}

// The units that watch their devices, by run. A notification can still be on its way when a unit
// stops, so it names the run and finds the unit here.
static std::recursive_mutex& watchMutex()
{
	static std::recursive_mutex* mutex = new std::recursive_mutex();
	return *mutex;
}

static std::map<uintptr_t, AUHAL*>& watchingUnits()
{
	static auto* units = new std::map<uintptr_t, AUHAL*>();
	return *units;
}

static const AudioObjectPropertyAddress kStoppedAbnormallyAddress = { kAudioDevicePropertyIOStoppedAbnormally,
	kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };

OSStatus AUHAL::deviceStopped(AudioObjectID inObjectID, UInt32 inNumberAddresses,
	const AudioObjectPropertyAddress* inAddresses, void* inClientData)
{
	std::lock_guard<std::recursive_mutex> lock(watchMutex());
	auto it = watchingUnits().find(reinterpret_cast<uintptr_t>(inClientData));
	if (it == watchingUnits().end())
		return noErr;

	AUHAL* unit = it->second;
	unit->m_lost = true;
	if (unit->m_running.exchange(false))
		unit->PropertyChanged(kAudioOutputUnitProperty_IsRunning, kAudioUnitScope_Global, 0);
	return noErr;
}

void AUHAL::watchDevices(bool watch)
{
	static uintptr_t lastToken = 0;
	{
		std::lock_guard<std::recursive_mutex> lock(watchMutex());
		if (watch)
		{
			m_watchToken = ++lastToken;
			watchingUnits()[m_watchToken] = this;
		}
		else if (!m_watchToken)
			return;
		else
			watchingUnits().erase(m_watchToken);
	}

	void* token = reinterpret_cast<void*>(m_watchToken);
	auto listen = watch ? AudioObjectAddPropertyListener : AudioObjectRemovePropertyListener;
	if (watch)
	{
		m_outputProcDevice = m_enableOutput ? m_outputDevice : kAudioObjectUnknown;
		m_inputProcDevice = m_enableInput ? m_inputDevice : kAudioObjectUnknown;
	}
	if (m_outputProcDevice != kAudioObjectUnknown)
		listen(m_outputProcDevice, &kStoppedAbnormallyAddress, deviceStopped, token);
	if (m_inputProcDevice != kAudioObjectUnknown)
		listen(m_inputProcDevice, &kStoppedAbnormallyAddress, deviceStopped, token);
	if (!watch)
		m_watchToken = 0;
}

void AUHAL::followDefaultDevice(AudioDeviceID& device, bool chosen, AudioHardwarePropertyID defaultSelector)
{
	if (chosen)
		return;

	const AudioObjectPropertyAddress alive = { kAudioDevicePropertyDeviceIsAlive, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	UInt32 value = 0, size = sizeof(value);
	if (AudioObjectGetPropertyData(device, &alive, 0, nullptr, &size, &value) == noErr && value)
		return;

	size = sizeof(device);
	AudioHardwareGetProperty(defaultSelector, &size, &device);
}

UInt32 AUHAL::GetChannelLayoutTags(AudioUnitScope scope, AudioUnitElement element, AudioChannelLayoutTag* tags)
{
	if (element != kOutputBus || (scope != kAudioUnitScope_Input && scope != kAudioUnitScope_Output))
		return 0;

	const UInt32 channels = GetStreamFormat(scope, element).mChannelsPerFrame;
	if (tags)
		*tags = channels == 1 ? kAudioChannelLayoutTag_Mono : channels == 2 ? kAudioChannelLayoutTag_Stereo : (kAudioChannelLayoutTag_DiscreteInOrder | channels);
	return 1;
}

UInt32 AUHAL::GetAudioChannelLayout(AudioUnitScope scope, AudioUnitElement element, AudioChannelLayout* layout, Boolean& writable)
{
	AudioChannelLayoutTag tag;
	if (!GetChannelLayoutTags(scope, element, &tag))
		return 0;

	writable = !m_running;
	if (layout)
	{
		layout->mChannelLayoutTag = tag;
		layout->mChannelBitmap = 0;
		layout->mNumberChannelDescriptions = 0;
	}
	return offsetof(AudioChannelLayout, mChannelDescriptions);
}

OSStatus AUHAL::SetAudioChannelLayout(AudioUnitScope scope, AudioUnitElement element, const AudioChannelLayout* layout)
{
	AudioChannelLayoutTag tag;
	if (!layout || !GetChannelLayoutTags(scope, element, &tag))
		return kAudioUnitErr_InvalidElement;
	if (layout->mChannelLayoutTag == tag)
		return noErr;

	// A layout is acceptable when it describes the stream's number of channels, whichever
	// way it is written: channel descriptions, a channel bitmap or another tag with that count.
	UInt32 channels;
	if (layout->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelDescriptions)
		channels = layout->mNumberChannelDescriptions;
	else if (layout->mChannelLayoutTag == kAudioChannelLayoutTag_UseChannelBitmap)
		channels = __builtin_popcount(layout->mChannelBitmap);
	else
		channels = layout->mChannelLayoutTag & 0xffff;

	return channels == GetStreamFormat(scope, element).mChannelsPerFrame ? noErr : kAudioUnitErr_InvalidPropertyValue;
}

bool AUHAL::CanScheduleParameters() const
{
	return true;
}

bool AUHAL::StreamFormatWritable(AudioUnitScope scope, AudioUnitElement element)
{
	return !m_running;
}

OSStatus AUHAL::Version()
{
	return 1;
}

// Provide data from the microphone: AudioUnitRender(bus 1), normally called from the input callback.
// Never blocks; frames not recorded yet are silence. Bypasses NeedsToRender(), as the client
// decides which timestamp to render.
OSStatus AUHAL::RenderBus(AudioUnitRenderActionFlags& ioActionFlags, const AudioTimeStamp& inTimeStamp, UInt32 inBusNumber, UInt32 inNumberFrames)
{
	if (inBusNumber != kInputBus || !m_enableInput)
		return kAudioUnitErr_NoConnection;

	const CAStreamBasicDescription& desc = GetStreamFormat(kAudioUnitScope_Output, kInputBus);
	const UInt32 sampleBytes = desc.mBitsPerChannel / 8;
	const UInt32 frameBytes = desc.mChannelsPerFrame * sampleBytes;
	if (!frameBytes)
		return kAudioUnitErr_FormatNotSupported;

	AudioBufferList& abl = GetOutput(kInputBus)->GetBufferList();

	if (!(desc.mFormatFlags & kAudioFormatFlagIsNonInterleaved))
	{
		uint8_t* destination = static_cast<uint8_t*>(abl.mBuffers[0].mData);
		size_t frames = m_recordRingBuffer ? m_recordRingBuffer->read(destination, inNumberFrames) : 0;

		memset(destination + frames * frameBytes, 0, (inNumberFrames - frames) * frameBytes);
		abl.mBuffers[0].mDataByteSize = inNumberFrames * frameBytes;
		return noErr;
	}

	if (m_recordScratch.size() < size_t(inNumberFrames) * frameBytes)
		m_recordScratch.resize(size_t(inNumberFrames) * frameBytes);

	const size_t frames = m_recordRingBuffer ? m_recordRingBuffer->read(m_recordScratch.data(), inNumberFrames) : 0;

	for (UInt32 c = 0; c < abl.mNumberBuffers && c < desc.mChannelsPerFrame; c++)
	{
		uint8_t* destination = static_cast<uint8_t*>(abl.mBuffers[c].mData);
		for (size_t f = 0; f < frames; f++)
			memcpy(destination + f * sampleBytes, m_recordScratch.data() + f * frameBytes + c * sampleBytes, sampleBytes);

		memset(destination + frames * sampleBytes, 0, (inNumberFrames - frames) * sampleBytes);
		abl.mBuffers[c].mDataByteSize = inNumberFrames * sampleBytes;
	}
	return noErr;
}

OSStatus AUHAL::ChangeStreamFormat(AudioUnitScope inScope, AudioUnitElement inElement,
	const CAStreamBasicDescription& inPrevFormat, const CAStreamBasicDescription& inNewFormat)
{
	OSStatus result = AUBase::ChangeStreamFormat(inScope, inElement, inPrevFormat, inNewFormat);

	if (result == noErr && inScope == kAudioUnitScope_Output && inElement == kInputBus)
	{
		// The old ring buffer was sized/channeled for inPrevFormat; it must
		// not be reused under a different channel count. Only reachable
		// while stopped (StreamFormatWritable() requires !m_running), so
		// there's no concurrent Render()/doRecord() to race against here.
		m_recordRingBuffer.reset();
	}

	return result;
}

bool AUHAL::ValidFormat(AudioUnitScope inScope, AudioUnitElement inElement, const CAStreamBasicDescription& inNewFormat)
{
	const bool clientSide = (inScope == kAudioUnitScope_Output && inElement == kInputBus)
		|| (inScope == kAudioUnitScope_Input && inElement == kOutputBus);
	if (!clientSide)
		return AUBase::ValidFormat(inScope, inElement, inNewFormat);

	// Native-endian float32 or signed 16/32-bit integers at any rate, which PulseAudio converts.
	// Missing frames are padded with zeros, which is only silence for float and signed samples.
	// 24-bit is left out, as PulseAudio may use 4-byte samples where our copies use 3.
	const UInt32 flags = inNewFormat.mFormatFlags;
	const UInt32 bits = inNewFormat.mBitsPerChannel;
	if (inNewFormat.mFormatID != kAudioFormatLinearPCM || inNewFormat.mFramesPerPacket != 1
		|| !std::isfinite(inNewFormat.mSampleRate) || inNewFormat.mSampleRate <= 0
		|| inNewFormat.mChannelsPerFrame < 1 || inNewFormat.mChannelsPerFrame > 32
		|| (flags & kAudioFormatFlagIsBigEndian) != (kAudioFormatFlagsNativeEndian & kAudioFormatFlagIsBigEndian))
		return false;

	if ((flags & kAudioFormatFlagIsFloat) ? bits != 32 : (!(flags & kAudioFormatFlagIsSignedInteger) || (bits != 16 && bits != 32)))
		return false;

	const UInt32 frameBytes = (flags & kAudioFormatFlagIsNonInterleaved) ? bits / 8 : inNewFormat.mChannelsPerFrame * bits / 8;
	return inNewFormat.mBytesPerFrame == frameBytes && inNewFormat.mBytesPerPacket == frameBytes;
}

// The format with the client's rate and channels and native float32 samples.
static CAStreamBasicDescription floatFormat(const CAStreamBasicDescription& client)
{
	CAStreamBasicDescription desc = client;
	desc.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
	desc.mBitsPerChannel = 32;
	return desc;
}

// The device handles interleaved data only and PulseAudio converts rate, channels and sample
// type, so it runs directly in the client's format.
static OSStatus setDeviceFormat(AudioDeviceID device, bool isInput, const CAStreamBasicDescription& desc)
{
	AudioStreamBasicDescription hardware = desc;
	hardware.mFormatFlags &= ~kAudioFormatFlagIsNonInterleaved;
	hardware.mBytesPerFrame = hardware.mChannelsPerFrame * hardware.mBitsPerChannel / 8;
	hardware.mBytesPerPacket = hardware.mBytesPerFrame;

	return AudioDeviceSetProperty(device, nullptr, 0, isInput, kAudioDevicePropertyStreamFormat, sizeof(hardware), &hardware);
}

OSStatus AUHAL::Start()
{
	if (m_running)
		return noErr;

	// What a run that ended on its own left behind
	removeIOProcs();
	m_lost = false;
	if (m_enableOutput)
		followDefaultDevice(m_outputDevice, m_outputDeviceChosen, kAudioHardwarePropertyDefaultOutputDevice);
	if (m_enableInput)
		followDefaultDevice(m_inputDevice, m_inputDeviceChosen, kAudioHardwarePropertyDefaultInputDevice);
	watchDevices(true);

	m_process = prepareProcessing(m_enableOutput ? &GetStreamFormat(kAudioUnitScope_Input, kOutputBus) : nullptr,
		m_enableInput ? &GetStreamFormat(kAudioUnitScope_Output, kInputBus) : nullptr);
	// Processing takes float32 only: other client formats are converted by the unit even if the device takes them.
	auto setFormat = [this](AudioDeviceID device, bool isInput, const CAStreamBasicDescription& client) -> OSStatus {
		if (m_process && !(client.mFormatFlags & kAudioFormatFlagIsFloat))
			return kAudioDeviceUnsupportedFormatError;
		return setDeviceFormat(device, isInput, client);
	};

	if (m_enableOutput)
	{
		// std::cout << "Output is enabled, starting playback\n";
		OSStatus status = AudioDeviceCreateIOProcID(m_outputDevice, playbackCallback, this, &m_outputProcID);
		if (status != noErr)
			return status;

		// m_auhalData.open("/tmp/auhal.raw", std::ios_base::binary | std::ios_base::out);

		const CAStreamBasicDescription& client = GetStreamFormat(kAudioUnitScope_Input, kOutputBus);
		m_convertPlayback = false;
		m_playbackDeviceRate = 0;
		m_playbackDeviceChannels = 0;
		m_resamplePos = 0.0;
		m_resampleBuf.clear();
		status = setFormat(m_outputDevice, false, client);
		if (status == kAudioDeviceUnsupportedFormatError)
		{
			// A device that takes one sample format only (interleaved float32 on PipeWire) leaves the conversion
			// of the client's format, rate and channels kept, to the unit, as the HAL output units of macOS do.
			status = setDeviceFormat(m_outputDevice, false, floatFormat(client));
			m_convertPlayback = status == noErr;
		}
		if (status == kAudioDeviceUnsupportedFormatError)
		{
			// Fixed-rate / stereo-max devices (e.g. darlinghost): match the device's rate and channel cap
			// and resample in doPlayback().
			AudioObjectPropertyAddress rateAddr = { kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMaster };
			Float64 devRate = 0;
			UInt32 rateSize = sizeof(devRate);
			if (AudioObjectGetPropertyData(m_outputDevice, &rateAddr, 0, nullptr, &rateSize, &devRate) == noErr
				&& devRate > 0 && std::isfinite(devRate))
			{
				UInt32 devCh = std::min<UInt32>(client.mChannelsPerFrame, 2);
				const bool formatDiffers = devRate != client.mSampleRate || devCh != client.mChannelsPerFrame;
				if (formatDiffers)
				{
					CAStreamBasicDescription devFmt = floatFormat(client);
					devFmt.mSampleRate = devRate;
					devFmt.mChannelsPerFrame = devCh;
					devFmt.mBytesPerFrame = devCh * sizeof(Float32);
					devFmt.mBytesPerPacket = devFmt.mBytesPerFrame;
					status = setDeviceFormat(m_outputDevice, false, devFmt);
				}
				if (status == kAudioDeviceUnsupportedFormatError && devCh == 1)
				{
					devCh = 2;
					CAStreamBasicDescription devFmt = floatFormat(client);
					devFmt.mSampleRate = devRate;
					devFmt.mChannelsPerFrame = devCh;
					devFmt.mBytesPerFrame = devCh * sizeof(Float32);
					devFmt.mBytesPerPacket = devFmt.mBytesPerFrame;
					status = setDeviceFormat(m_outputDevice, false, devFmt);
				}
				if (status == noErr && (devRate != client.mSampleRate || devCh != client.mChannelsPerFrame))
				{
					m_convertPlayback = true;
					m_playbackDeviceRate = devRate;
					m_playbackDeviceChannels = devCh;
					AudioObjectPropertyAddress bufAddr = { kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMaster };
					UInt32 bufFrames = 1024, bufSize = sizeof(bufFrames);
					if (AudioObjectGetPropertyData(m_outputDevice, &bufAddr, 0, nullptr, &bufSize, &bufFrames) != noErr || !bufFrames)
						bufFrames = 1024;
					const size_t reserveFrames = size_t(std::ceil(double(bufFrames) * client.mSampleRate / devRate)) + 16;
					m_resampleBuf.reserve(reserveFrames * client.mChannelsPerFrame);
				}
			}
		}
		if (status == noErr)
			status = AudioDeviceStart(m_outputDevice, m_outputProcID);
		if (status != noErr)
		{
			AudioDeviceDestroyIOProcID(m_outputDevice, m_outputProcID);
			m_outputProcID = 0;
			watchDevices(false);
			return status;
		}
	}
	if (m_enableInput)
	{
		const CAStreamBasicDescription& desc = GetStreamFormat(kAudioUnitScope_Output, kInputBus);

		// Constructed here (only reachable while !m_running, i.e. before
		// doRecord()/RenderBus() can run concurrently on separate threads) so
		// RenderBus() never observes a partially-published pointer -- doRecord()
		// only ever writes into an already-constructed buffer.
		const size_t capacityFrames = std::max<size_t>(desc.mSampleRate / 10, size_t(GetMaxFramesPerSlice()) * 2); // at least 100ms
		m_recordRingBuffer = std::make_unique<AURingBuffer>(capacityFrames, desc.mChannelsPerFrame, desc.mBitsPerChannel / 8);

		OSStatus status = AudioDeviceCreateIOProcID(m_inputDevice, recordCallback, this, &m_inputProcID);
		if (status == noErr)
		{
			m_convertRecord = false;
			status = setFormat(m_inputDevice, true, desc);
			if (status == kAudioDeviceUnsupportedFormatError)
			{
				status = setDeviceFormat(m_inputDevice, true, floatFormat(desc));
				m_convertRecord = status == noErr;
			}
			if (status == noErr)
				status = AudioDeviceStart(m_inputDevice, m_inputProcID);
			if (status != noErr)
			{
				AudioDeviceDestroyIOProcID(m_inputDevice, m_inputProcID);
				m_inputProcID = 0;
			}
		}
		if (status != noErr)
		{
			if (m_outputProcID)
			{
				AudioDeviceStop(m_outputDevice, m_outputProcID);
				AudioDeviceDestroyIOProcID(m_outputDevice, m_outputProcID);
				m_outputProcID = 0;
			}
			watchDevices(false);
			return status;
		}
	}

	m_running = m_enableOutput || m_enableInput;
	// A device that stopped on its own while the other side was being started
	if (m_lost)
	{
		Stop();
		return kAudioHardwareUnspecifiedError;
	}
	return noErr;
}

void AUHAL::removeIOProcs()
{
	watchDevices(false);

	if (m_outputProcID)
	{
		AudioDeviceStop(m_outputProcDevice, m_outputProcID);
		AudioDeviceDestroyIOProcID(m_outputProcDevice, m_outputProcID);
		m_outputProcID = 0;
	}
	if (m_inputProcID)
	{
		AudioDeviceStop(m_inputProcDevice, m_inputProcID);
		AudioDeviceDestroyIOProcID(m_inputProcDevice, m_inputProcID);
		m_inputProcID = 0;
	}
}

OSStatus AUHAL::Stop()
{
	removeIOProcs();
	m_running = false;
	return noErr;
}

OSStatus AUHAL::SetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, const void* inData, UInt32 inDataSize)
{
	switch (inID)
	{
		case kAudioUnitProperty_RenderQuality:
		{
			// The value is kept for clients that read it back; this unit renders in the device format
			// and has no converter it could apply it to. Like the macOS HAL output units, it accepts the
			// property in the global scope on any element, and no other scope.
			if (inScope != kAudioUnitScope_Global)
				return kAudioUnitErr_InvalidScope;
			if (!inData || inDataSize == 0)
				return kAudio_ParamError;
			if (inDataSize != sizeof(UInt32))
				goto InvalidPropertyValue;
			UInt32 quality;
			memcpy(&quality, inData, sizeof(quality));
			// QUIRK: kRenderQuality_Max is 127, but the HAL output units store any value up to
			// INT32_MAX, and a larger value (negative as a signed 32-bit number) puts the property
			// back to its initial value instead of failing. Not documented. Evidence: black-box
			// observation of AudioUnitSetProperty/GetProperty on macOS 26.7.3 and 10.14.4 (tier 2).
			// Test: tests/src/auhal_render_quality.c (check_quirk_*)
			m_renderQuality = quality > INT32_MAX ? kRenderQuality_Medium : quality;
			return noErr;
		}
		case kAudioDevicePropertyBufferFrameSizeRange:
			// The device's range is read-only. macOS 27.3 answers 'nope' (black-box observation).
			return kAudioHardwareIllegalOperationError;
		case kAudioDevicePropertyBufferFrameSize:
		{
			// An input-only unit sizes its input device's IO cycle.
			AudioObjectPropertyAddress address = { inID, kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMaster };
			OSStatus status = noErr;

			if (m_enableOutput || !m_enableInput)
				status = AudioObjectSetPropertyData(m_outputDevice, &address, 0, nullptr, inDataSize, inData);
			if (status == noErr && m_enableInput)
			{
				address.mScope = kAudioObjectPropertyScopeInput;
				status = AudioObjectSetPropertyData(m_inputDevice, &address, 0, nullptr, inDataSize, inData);
			}
			return status;
		}
		case kAudioOutputUnitProperty_SetInputCallback:
		{
			ca_require(inDataSize == sizeof(AURenderCallbackStruct), InvalidPropertyValue);
			const AURenderCallbackStruct* cb = static_cast<const AURenderCallbackStruct*>(inData);
			
			m_outputAvailableCb = *cb;

			PropertyChanged(inID, inScope, inElement);
			return noErr;
		}
		case kAudioOutputUnitProperty_EnableIO:
		{
			ca_require(inDataSize == sizeof(UInt32), InvalidPropertyValue);

			const bool enable = *((const UInt32*) inData);

			if (inElement == kOutputBus)
			{
				m_enableOutput = enable;
				PropertyChanged(inID, inScope, inElement);
			}
			else if (inElement == kInputBus)
			{
				m_enableInput = enable;
				PropertyChanged(inID, inScope, inElement);
			}
			else
				return kAudioUnitErr_InvalidElement;

			return noErr;
		}
		case kAudioOutputUnitProperty_CurrentDevice:
		{
			ca_require(inDataSize == sizeof(AudioDeviceID), InvalidPropertyValue);
			const AudioDeviceID* dev = static_cast<const AudioDeviceID*>(inData);
			// An ID that names no device is refused; kAudioObjectUnknown is taken. Observed on macOS 10.14.4 and
			// 26.7.3 for the HAL, default and system output units (tests/coreaudio/test_auhal.c, testCurrentDevice).
			ca_require(*dev == kAudioObjectUnknown || isAudioDevice(*dev), InvalidPropertyValue);

			// A unit has one current device, normally set on element 0.
			// For an input-only unit that is the capture device.
			if (inElement == kOutputBus && m_enableInput && !m_enableOutput)
			{
				m_inputDevice = *dev;
				m_inputDeviceChosen = true;
				PropertyChanged(inID, inScope, inElement);
			}
			else if (inElement == kOutputBus)
			{
				m_outputDevice = *dev;
				m_outputDeviceChosen = true;
				PropertyChanged(inID, inScope, inElement);
			}
			else if (inElement == kInputBus)
			{
				m_inputDevice = *dev;
				m_inputDeviceChosen = true;
				PropertyChanged(inID, inScope, inElement);
			}
			else
				return kAudioUnitErr_InvalidElement;
			return noErr;
		}
	}
	return AUBase::SetProperty(inID, inScope, inElement, inData, inDataSize);
InvalidPropertyValue:
	return kAudioUnitErr_InvalidPropertyValue;
}

OSStatus AUHAL::GetPropertyInfo(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, UInt32& outDataSize, Boolean& outWritable)
{
	switch (inID)
	{
		case kAudioUnitProperty_RenderQuality:
		{
			if (inScope != kAudioUnitScope_Global)
				return kAudioUnitErr_InvalidScope;
			outDataSize = sizeof(UInt32);
			outWritable = true;
			return noErr;
		}
		case kAudioDevicePropertyBufferFrameSize:
		{
			outDataSize = sizeof(UInt32);
			outWritable = true;
			return noErr;
		}
		case kAudioDevicePropertyBufferFrameSizeRange:
		{
			outDataSize = sizeof(AudioValueRange);
			outWritable = false;
			return noErr;
		}
		case kAudioOutputUnitProperty_SetInputCallback:
		{
			outDataSize = sizeof(AURenderCallbackStruct);
			outWritable = true;
			return noErr;
		}
		case kAudioOutputUnitProperty_EnableIO:
		{
			outDataSize = sizeof(UInt32);
			outWritable = true;
			return noErr;
		}
		case kAudioOutputUnitProperty_HasIO:
		{
			outDataSize = sizeof(UInt32);
			outWritable = false;
			return noErr;
		}
		case kAudioOutputUnitProperty_CurrentDevice:
		{
			outDataSize = sizeof(AudioDeviceID);
			outWritable = true;
			return noErr;
		}
		case kAudioOutputUnitProperty_IsRunning:
		{
			outDataSize = sizeof(UInt32);
			outWritable = false;
			return noErr;
		}
	}
	return AUBase::GetPropertyInfo(inID, inScope, inElement, outDataSize, outWritable);
}

OSStatus AUHAL::GetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, void* outData)
{
	switch (inID)
	{
		case kAudioUnitProperty_RenderQuality:
		{
			if (inScope != kAudioUnitScope_Global)
				return kAudioUnitErr_InvalidScope;
			memcpy(outData, &m_renderQuality, sizeof(m_renderQuality));
			return noErr;
		}
		case kAudioDevicePropertyBufferFrameSize:
		{
			const bool input = m_enableInput && !m_enableOutput;
			AudioObjectPropertyAddress address = { inID, input ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMaster };
			UInt32 size = sizeof(UInt32);
			return AudioObjectGetPropertyData(input ? m_inputDevice : m_outputDevice, &address, 0, nullptr, &size, outData);
		}
		case kAudioDevicePropertyBufferFrameSizeRange:
		{
			// Like the frame size itself, a property of the unit's device, whatever the scope (macOS 27.3).
			const bool input = m_enableInput && !m_enableOutput;
			AudioObjectPropertyAddress address = { inID, input ? kAudioObjectPropertyScopeInput : kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMaster };
			UInt32 size = sizeof(AudioValueRange);
			return AudioObjectGetPropertyData(input ? m_inputDevice : m_outputDevice, &address, 0, nullptr, &size, outData);
		}
		case kAudioOutputUnitProperty_SetInputCallback:
		{
			memcpy(outData, &m_outputAvailableCb, sizeof(m_outputAvailableCb));
			return noErr;
		}
		case kAudioOutputUnitProperty_EnableIO:
		case kAudioOutputUnitProperty_HasIO:
		{
			if (inElement == kOutputBus)
			{
				UInt32 value = m_enableOutput;
				memcpy(outData, &value, sizeof(value));
			}
			else if (inElement == kInputBus)
			{
				UInt32 value = m_enableInput;
				memcpy(outData, &value, sizeof(value));
			}
			else
				return kAudioUnitErr_InvalidElement;
			return noErr;
		}
		case kAudioOutputUnitProperty_IsRunning:
		{
			UInt32 value = m_running;
			memcpy(outData, &value, sizeof(value));
			return noErr;
		}
		case kAudioOutputUnitProperty_CurrentDevice:
		{
			if (inElement == kOutputBus && m_enableInput && !m_enableOutput)
			{
				memcpy(outData, &m_inputDevice, sizeof(m_inputDevice));
			}
			else if (inElement == kOutputBus)
			{
				memcpy(outData, &m_outputDevice, sizeof(m_outputDevice));
			}
			else if (inElement == kInputBus)
			{
				memcpy(outData, &m_inputDevice, sizeof(m_inputDevice));
			}
			else
				return kAudioUnitErr_InvalidElement;
			return noErr;
		}
	}
	return AUBase::GetProperty(inID, inScope, inElement, outData);
}

OSStatus AUHAL::playbackCallback(AudioObjectID inObjectID,
	const AudioTimeStamp* inNow, const AudioBufferList* inInputData,
	const AudioTimeStamp* inInputTime,
	AudioBufferList* outOutputData, const AudioTimeStamp* inOutputTime,
	void* inClientData)
{
	AUHAL* This = static_cast<AUHAL*>(inClientData);
	if (This->m_lost)
	{
		for (UInt32 i = 0; i < outOutputData->mNumberBuffers; i++)
			std::memset(outOutputData->mBuffers[i].mData, 0, outOutputData->mBuffers[i].mDataByteSize);
		return noErr;
	}
	return This->doPlayback(inNow, outOutputData, inOutputTime);
}

OSStatus AUHAL::recordCallback(AudioObjectID inObjectID,
	const AudioTimeStamp* inNow, const AudioBufferList* inInputData,
	const AudioTimeStamp* inInputTime,
	AudioBufferList* outOutputData, const AudioTimeStamp* inOutputTime,
	void* inClientData)
{
	AUHAL* This = static_cast<AUHAL*>(inClientData);
	if (This->m_lost)
		return noErr;
	return This->doRecord(inNow, inInputData, inInputTime);
}

static inline Float32 readSampleAsFloat(const uint8_t* sample, bool isFloat, UInt32 sampleBytes)
{
	if (isFloat)
	{
		Float32 value;
		memcpy(&value, sample, sizeof(value));
		return value;
	}
	if (sampleBytes == 2)
	{
		SInt16 integer;
		memcpy(&integer, sample, sizeof(integer));
		return Float32(integer) / 32768.0f;
	}
	SInt32 integer;
	memcpy(&integer, sample, sizeof(integer));
	return Float32(double(integer) / 2147483648.0);
}

OSStatus AUHAL::doPlayback(const AudioTimeStamp* inNow, AudioBufferList* outOutputData, const AudioTimeStamp* inOutputTime)
{
	// std::cout << "AUHAL::DoPlayback()\n";
	if (!HasInput(0))
	{
		// std::cerr << "No connection\n";
		return kAudioUnitErr_NoConnection;
	}

	OSStatus result = noErr;
	AudioUnitRenderActionFlags flags = kAudioUnitRenderAction_PreRender;
	const CAStreamBasicDescription& desc = GetStreamFormat(kAudioUnitScope_Input, kOutputBus);

	const UInt32 sampleBytes = desc.mBitsPerChannel / 8;
	const UInt32 frameBytes = desc.mChannelsPerFrame * sampleBytes;
	if (outOutputData->mNumberBuffers != 1 || !frameBytes || desc.mBitsPerChannel % 8)
		return kAudioUnitErr_FormatNotSupported;

	// The device's frame: the client's, unless the device takes interleaved float32 (and possibly a fixed rate/channel count) only
	const bool convert = m_convertPlayback;
	const bool planar = (desc.mFormatFlags & kAudioFormatFlagIsNonInterleaved) != 0;
	const bool resample = convert && m_playbackDeviceRate > 0 && m_playbackDeviceChannels > 0
		&& (m_playbackDeviceRate != desc.mSampleRate || m_playbackDeviceChannels != desc.mChannelsPerFrame);
	const UInt32 deviceFrameBytes = resample ? m_playbackDeviceChannels * sizeof(Float32)
		: (convert ? desc.mChannelsPerFrame * sizeof(Float32) : frameBytes);
	const UInt32 outFrames = outOutputData->mBuffers[0].mDataByteSize / deviceFrameBytes;

	if (resample)
	{
		if (outFrames == 0)
			return noErr;
		const UInt32 srcCh = desc.mChannelsPerFrame;
		const UInt32 dstCh = m_playbackDeviceChannels;
		const double step = desc.mSampleRate / m_playbackDeviceRate;
		if (!std::isfinite(step) || step <= 0)
			return kAudioUnitErr_FormatNotSupported;
		const double lastPos = m_resamplePos + double(outFrames - 1) * step;
		const double newPos = m_resamplePos + double(outFrames) * step;
		const size_t needTotal = std::max(size_t(std::floor(lastPos)) + 2, size_t(std::floor(newPos)) + 1);
		const size_t have = m_resampleBuf.size() / srcCh;
		const size_t deficit = needTotal > have ? needTotal - have : 0;
		const UInt32 pullFrames = deficit > UINT32_MAX ? UINT32_MAX : UInt32(deficit);

		if (pullFrames > 0)
		{
			const UInt32 maxSlice = std::max<UInt32>(GetMaxFramesPerSlice(), 1);
			const bool isFloat = (desc.mFormatFlags & kAudioFormatFlagIsFloat) != 0;
			AudioTimeStamp ts = *inNow;
			UInt32 remaining = pullFrames;
			while (remaining > 0)
			{
				const UInt32 chunk = std::min(remaining, maxSlice);
				m_playbackSamples.assign(size_t(chunk) * frameBytes, 0);
				const UInt32 buffers = planar ? srcCh : 1;
				m_playbackBufferList.resize(offsetof(AudioBufferList, mBuffers) + buffers * sizeof(AudioBuffer));
				AudioBufferList* rendered = reinterpret_cast<AudioBufferList*>(m_playbackBufferList.data());
				rendered->mNumberBuffers = buffers;
				for (UInt32 c = 0; c < buffers; c++)
				{
					rendered->mBuffers[c].mNumberChannels = planar ? 1 : srcCh;
					rendered->mBuffers[c].mDataByteSize = planar ? chunk * sampleBytes : chunk * frameBytes;
					rendered->mBuffers[c].mData = m_playbackSamples.data() + (planar ? size_t(c) * chunk * sampleBytes : 0);
				}
				AudioUnitRenderActionFlags chunkFlags = kAudioUnitRenderAction_PreRender;
				result = GetInput(kOutputBus)->PullInputWithBufferList(chunkFlags, ts, kOutputBus, chunk, rendered);
				if (result != noErr)
				{
					m_resampleBuf.clear();
					m_resamplePos = 0.0;
					memset(outOutputData->mBuffers[0].mData, 0, outOutputData->mBuffers[0].mDataByteSize);
					return result;
				}

				const size_t base = m_resampleBuf.size();
				m_resampleBuf.resize(base + size_t(chunk) * srcCh, 0.0f);
				float* dst = m_resampleBuf.data() + base;
				for (UInt32 f = 0; f < chunk; f++)
				{
					for (UInt32 c = 0; c < srcCh; c++)
					{
						const uint8_t* data = static_cast<const uint8_t*>(rendered->mBuffers[planar ? c : 0].mData);
						if (!data)
							continue;
						const uint8_t* sample = data + (planar ? size_t(f) * sampleBytes : size_t(f) * frameBytes + c * sampleBytes);
						dst[size_t(f) * srcCh + c] = readSampleAsFloat(sample, isFloat, sampleBytes);
					}
				}
				ts.mSampleTime += chunk;
				remaining -= chunk;
			}
		}

		Float32* out = reinterpret_cast<Float32*>(outOutputData->mBuffers[0].mData);
		for (UInt32 f = 0; f < outFrames; f++)
		{
			const double pos = m_resamplePos + double(f) * step;
			const size_t i0 = size_t(pos);
			const float frac = float(pos - double(i0));
			const float* a = m_resampleBuf.data() + i0 * srcCh;
			const float* b = a + srcCh;
			for (UInt32 c = 0; c < dstCh; c++)
			{
				// Duplicate mono to all output channels; truncate channels above dstCh when srcCh > dstCh.
				const UInt32 sc = (srcCh == 1) ? 0 : c;
				out[size_t(f) * dstCh + c] = a[sc] + (b[sc] - a[sc]) * frac;
			}
		}
		m_resamplePos = newPos;
		const size_t drop = size_t(std::floor(m_resamplePos));
		if (drop > 0)
		{
			const size_t erased = std::min(drop, m_resampleBuf.size() / srcCh);
			m_resampleBuf.erase(m_resampleBuf.begin(), m_resampleBuf.begin() + erased * srcCh);
			m_resamplePos -= double(erased);
		}
		return noErr;
	}

	const UInt32 nFrames = outFrames;

	if (planar || convert)
	{
		// Rendered into storage of the client's format first. Zeroed so that samples a callback leaves unwritten are silence.
		m_playbackSamples.assign(size_t(nFrames) * frameBytes, 0);
		const UInt32 buffers = planar ? desc.mChannelsPerFrame : 1;
		m_playbackBufferList.resize(offsetof(AudioBufferList, mBuffers) + buffers * sizeof(AudioBuffer));

		AudioBufferList* rendered = reinterpret_cast<AudioBufferList*>(m_playbackBufferList.data());
		rendered->mNumberBuffers = buffers;
		for (UInt32 c = 0; c < buffers; c++)
		{
			rendered->mBuffers[c].mNumberChannels = planar ? 1 : desc.mChannelsPerFrame;
			rendered->mBuffers[c].mDataByteSize = planar ? nFrames * sampleBytes : nFrames * frameBytes;
			rendered->mBuffers[c].mData = m_playbackSamples.data() + (planar ? size_t(c) * nFrames * sampleBytes : 0);
		}

		result = GetInput(kOutputBus)->PullInputWithBufferList(flags, *inNow, kOutputBus, nFrames, rendered);

		uint8_t* destination = static_cast<uint8_t*>(outOutputData->mBuffers[0].mData);
		if (result != noErr)
		{
			if (convert)
				memset(destination, 0, outOutputData->mBuffers[0].mDataByteSize);
		}
		else if (!convert)
		{
			for (UInt32 f = 0; f < nFrames; f++)
			{
				for (UInt32 c = 0; c < desc.mChannelsPerFrame; c++)
				{
					memcpy(destination + size_t(f) * frameBytes + c * sampleBytes,
						static_cast<const uint8_t*>(rendered->mBuffers[c].mData) + size_t(f) * sampleBytes, sampleBytes);
				}
			}
		}
		else
		{
			Float32* out = reinterpret_cast<Float32*>(destination);
			const bool isFloat = (desc.mFormatFlags & kAudioFormatFlagIsFloat) != 0;
			for (UInt32 f = 0; f < nFrames; f++)
			{
				for (UInt32 c = 0; c < desc.mChannelsPerFrame; c++)
				{
					const uint8_t* data = static_cast<const uint8_t*>(rendered->mBuffers[planar ? c : 0].mData);
					out[size_t(f) * desc.mChannelsPerFrame + c] = data
						? readSampleAsFloat(data + (planar ? size_t(f) * sampleBytes : size_t(f) * frameBytes + c * sampleBytes), isFloat, sampleBytes)
						: 0.0f;
				}
			}
		}
	}
	else
		result = GetInput(kOutputBus)->PullInputWithBufferList(flags, *inNow, kOutputBus, nFrames, outOutputData);

	if (m_process && result == noErr)
		soundPlayed(static_cast<const Float32*>(outOutputData->mBuffers[0].mData), nFrames, *inOutputTime);

	// std::cout << "Pull result: " << result << std::endl;
	// std::cout << "Bytes: " << outOutputData->mBuffers[0].mDataByteSize << std::endl;
	// m_auhalData.write((char*) outOutputData->mBuffers[0].mData, outOutputData->mBuffers[0].mDataByteSize);
	// m_auhalData.flush();

	return result;
}

OSStatus AUHAL::doRecord(const AudioTimeStamp* inNow, const AudioBufferList* inInputData, const AudioTimeStamp* inInputTime)
{
	// The device records interleaved data in the bus 1 output format (see Start()).
	const CAStreamBasicDescription& desc = GetStreamFormat(kAudioUnitScope_Output, kInputBus);
	const UInt32 frameBytes = desc.mChannelsPerFrame * (desc.mBitsPerChannel / 8);

	// Start() constructs m_recordRingBuffer before the IOProc that calls this
	// is ever installed; this should never be null here.
	if (!m_recordRingBuffer || !inInputData || !inInputData->mNumberBuffers || !frameBytes)
		return noErr;

	const uint8_t* source = static_cast<const uint8_t*>(inInputData->mBuffers[0].mData);
	const bool convert = m_convertRecord && !(desc.mFormatFlags & kAudioFormatFlagIsFloat);
	const UInt32 deviceFrameBytes = convert ? desc.mChannelsPerFrame * sizeof(Float32) : frameBytes;
	const UInt32 totalFrames = inInputData->mBuffers[0].mDataByteSize / deviceFrameBytes;

	// The sound the client gets was recorded this much before the time stamp of the device's buffer.
	UInt32 delay = 0;
	if (m_process)
	{
		const Float32* recorded = reinterpret_cast<const Float32*>(source);
		m_recordProcessed.assign(recorded, recorded + size_t(totalFrames) * desc.mChannelsPerFrame);
		delay = processRecording(m_recordProcessed.data(), totalFrames, *inInputTime);
		source = reinterpret_cast<const uint8_t*>(m_recordProcessed.data());
	}

	if (recordingMuted())
	{
		m_recordConverted.assign(size_t(totalFrames) * frameBytes, 0);
		source = m_recordConverted.data();
	}
	else if (convert)
	{
		const size_t samples = size_t(totalFrames) * desc.mChannelsPerFrame;
		m_recordConverted.resize(size_t(totalFrames) * frameBytes);
		for (size_t i = 0; i < samples; i++)
		{
			Float32 value;
			memcpy(&value, source + i * sizeof(value), sizeof(value));
			// The inverse of doPlayback()'s scaling; what is outside the integer range is clipped.
			if (desc.mBitsPerChannel == 16)
			{
				const SInt16 integer = SInt16(std::min(std::max(value * 32768.0f, -32768.0f), 32767.0f));
				memcpy(&m_recordConverted[i * sizeof(integer)], &integer, sizeof(integer));
			}
			else
			{
				const SInt32 integer = SInt32(std::min(std::max(double(value) * 2147483648.0, -2147483648.0), 2147483647.0));
				memcpy(&m_recordConverted[i * sizeof(integer)], &integer, sizeof(integer));
			}
		}
		source = m_recordConverted.data();
	}

	// AudioUnitRender refuses more than kAudioUnitProperty_MaximumFramesPerSlice frames.
	const UInt32 maxFrames = std::max<UInt32>(1, GetMaxFramesPerSlice());

	static mach_timebase_info_data_t timebase = {0, 0};
	if (!timebase.denom)
		mach_timebase_info(&timebase);

	for (UInt32 offset = 0; offset < totalFrames; )
	{
		const UInt32 frames = std::min(maxFrames, totalFrames - offset);

		// If RenderBus() isn't pulling fast enough, the frames that don't fit are dropped
		// rather than growing the buffer or blocking this (PulseAudio) thread.
		m_recordRingBuffer->write(source + size_t(offset) * frameBytes, frames);

		if (m_outputAvailableCb.inputProc)
		{
			AudioTimeStamp time = *inInputTime;
			time.mSampleTime += offset;
			if (offset != delay && desc.mSampleRate > 0 && timebase.numer)
				time.mHostTime += int64_t((double(offset) - delay) / desc.mSampleRate * 1e9 * timebase.denom / timebase.numer);

			// The client pulls the slice with AudioUnitRender(bus 1, frames) from this callback.
			AudioUnitRenderActionFlags flags = 0;
			m_outputAvailableCb.inputProc(m_outputAvailableCb.inputProcRefCon, &flags, &time, kInputBus, frames, nullptr);
		}
		offset += frames;
	}

	return noErr;
}

// AUDispatch.cpp doesn't implement dispatch code for AudioOutputUnits
OSStatus AUHAL::ComponentEntryDispatch(ComponentParameters *params, AUHAL *This)
{
	if (This == NULL) return kAudio_ParamError;

	OSStatus result = noErr;

	switch (params->what)
	{
		case kComponentCanDoSelect:
			switch (GetSelectorForCanDo(params))
			{
				case kAudioOutputUnitStartSelect:
				case kAudioOutputUnitStopSelect:
					return 1;
			}
			break;
		case kAudioOutputUnitStartSelect:
		{
			CAMutex::Locker lock(This->GetMutex());
			return This->Start();
		}
		case kAudioOutputUnitStopSelect:
		{
			CAMutex::Locker lock(This->GetMutex());
			return This->Stop();
		}
	}

	return AUBase::ComponentEntryDispatch(params, This);
}
