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

#ifndef VOICEPROCESSINGAU_H
#define VOICEPROCESSINGAU_H
#include "AUHAL.h"
#include "VoiceProcessor.h"
#include <atomic>
#include <memory>

// The I/O unit for calls: records on element 1 and plays on element 0 from the start, each on a device of its own.
// The echo of what it plays and steady noise are removed from the microphone's sound, and its level is evened out.
class VoiceProcessingAU : public AUHAL
{
public:
	VoiceProcessingAU(AudioComponentInstance inInstance);

	void PostConstructor() override;

	OSStatus SetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, const void* inData, UInt32 inDataSize) override;
	OSStatus GetPropertyInfo(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, UInt32& outDataSize, Boolean& outWritable) override;
	OSStatus GetProperty(AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement, void* outData) override;

protected:
	bool recordingMuted() const override { return m_muted; }
	bool prepareProcessing(const CAStreamBasicDescription* playback, const CAStreamBasicDescription* recording) override;
	void soundPlayed(const Float32* samples, UInt32 frames, const AudioTimeStamp& time) override;
	UInt32 processRecording(Float32* samples, UInt32 frames, const AudioTimeStamp& time) override;

private:
	std::atomic<UInt32>* setting(AudioUnitPropertyID inID);

	std::atomic<UInt32> m_bypass{0}, m_automaticGain{1}, m_muted{0};
	// Replaced only while no device runs
	std::unique_ptr<VoiceProcessor> m_processor;
	AUVoiceIOOtherAudioDuckingConfiguration m_ducking = { false, kAUVoiceIOOtherAudioDuckingLevelDefault };
};

#endif
