/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

#include "VoiceProcessingAU.h"
#include <CoreAudio/HostTime.h>
#include <cstring>
#include <limits>
#include <stdexcept>

#pragma GCC visibility push(default)
AUDIOCOMPONENT_ENTRY(AUOutputBaseFactory, VoiceProcessingAU);
#pragma GCC visibility pop

VoiceProcessingAU::VoiceProcessingAU(AudioComponentInstance inInstance)
: AUHAL(inInstance)
{
	// Unlike the HAL output unit's, both directions are on (macOS 27.3).
	m_enableInput = true;
	m_renderQuality = kRenderQuality_Max;
}

void VoiceProcessingAU::PostConstructor()
{
	AUHAL::PostConstructor();

	// The client records one channel unless it asks for more (macOS 27.3).
	CAStreamBasicDescription mono = GetStreamFormat(kAudioUnitScope_Output, 1);
	mono.mFormatID = kAudioFormatLinearPCM;
	mono.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
	mono.mChannelsPerFrame = 1;
	mono.mFramesPerPacket = 1;
	mono.mBitsPerChannel = 32;
	mono.mBytesPerFrame = mono.mBytesPerPacket = sizeof(Float32);
	GetOutput(1)->SetStreamFormat(mono);
}

bool VoiceProcessingAU::prepareProcessing(const CAStreamBasicDescription* playback, const CAStreamBasicDescription* recording)
{
	m_processor.reset();
	if (!recording)
		return false;

	const VoiceProcessor::Format microphone = { recording->mSampleRate, recording->mChannelsPerFrame };
	try
	{
		m_processor = std::make_unique<VoiceProcessor>(microphone, playback
			? VoiceProcessor::Format{ playback->mSampleRate, playback->mChannelsPerFrame } : microphone);
	}
	catch (const std::invalid_argument&)
	{
		// A rate or number of channels outside of what is processed: the sound is recorded as it is.
		return false;
	}
	return true;
}

// Host time in seconds; not a number if the device doesn't tell it
static double hostSeconds(const AudioTimeStamp& time)
{
	return (time.mFlags & kAudioTimeStampHostTimeValid) ? AudioConvertHostTimeToNanos(time.mHostTime) / 1e9
		: std::numeric_limits<double>::quiet_NaN();
}

void VoiceProcessingAU::soundPlayed(const Float32* samples, UInt32 frames, const AudioTimeStamp& time)
{
	m_processor->playback(samples, frames, hostSeconds(time));
}

UInt32 VoiceProcessingAU::processRecording(Float32* samples, UInt32 frames, const AudioTimeStamp& time)
{
	m_processor->setBypass(m_bypass);
	m_processor->setAutomaticGain(m_automaticGain);
	m_processor->capture(samples, frames, hostSeconds(time));
	return UInt32(m_processor->latencyFrames());
}

std::atomic<UInt32>* VoiceProcessingAU::setting(AudioUnitPropertyID inID)
{
	switch (inID)
	{
		case kAUVoiceIOProperty_BypassVoiceProcessing: return &m_bypass;
		// On by default in the documentation; a unit of macOS 27.3 answers 0 before it is initialized.
		case kAUVoiceIOProperty_VoiceProcessingEnableAGC: return &m_automaticGain;
		case kAUVoiceIOProperty_MuteOutput: return &m_muted;
		default: return nullptr;
	}
}

// The settings are documented for the global scope. macOS 27.3 takes and answers them in the input scope as well and on
// both elements.
OSStatus VoiceProcessingAU::SetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, const void* inData, UInt32 inDataSize)
{
	if (std::atomic<UInt32>* value = setting(inID))
	{
		// macOS 27.3 gives this error for a wrong size and for a value other than 0 and 1.
		if (!inData || inDataSize != sizeof(UInt32))
			return kAudioHardwareBadPropertySizeError;
		UInt32 enable;
		memcpy(&enable, inData, sizeof(enable));
		if (enable > 1)
			return kAudioHardwareBadPropertySizeError;
		if (value->exchange(enable) != enable)
			PropertyChanged(inID, inScope, inElement);
		return noErr;
	}
	if (inID == kAUVoiceIOProperty_OtherAudioDuckingConfiguration)
	{
		// Kept only: the sound of other programs is not made quieter.
		if (!inData || inDataSize != sizeof(m_ducking))
			return kAudioHardwareBadPropertySizeError;
		memcpy(&m_ducking, inData, sizeof(m_ducking));
		return noErr;
	}
	return AUHAL::SetProperty(inID, inScope, inElement, inData, inDataSize);
}

OSStatus VoiceProcessingAU::GetPropertyInfo(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, UInt32& outDataSize, Boolean& outWritable)
{
	const bool ducking = inID == kAUVoiceIOProperty_OtherAudioDuckingConfiguration;
	if (ducking || setting(inID))
	{
		outDataSize = ducking ? sizeof(m_ducking) : sizeof(UInt32);
		outWritable = true;
		return noErr;
	}
	return AUHAL::GetPropertyInfo(inID, inScope, inElement, outDataSize, outWritable);
}

OSStatus VoiceProcessingAU::GetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, void* outData)
{
	if (const std::atomic<UInt32>* value = setting(inID))
	{
		const UInt32 enabled = *value;
		memcpy(outData, &enabled, sizeof(enabled));
		return noErr;
	}
	if (inID == kAUVoiceIOProperty_OtherAudioDuckingConfiguration)
	{
		memcpy(outData, &m_ducking, sizeof(m_ducking));
		return noErr;
	}
	return AUHAL::GetProperty(inID, inScope, inElement, outData);
}
