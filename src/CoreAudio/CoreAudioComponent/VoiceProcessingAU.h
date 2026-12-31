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
#include <atomic>

// The I/O unit for calls: records on element 1 and plays on element 0 from the start, each on a device of its own.
// The microphone's sound isn't processed yet (echo, noise, gain); the settings for it are kept.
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

private:
	std::atomic<UInt32>* setting(AudioUnitPropertyID inID);

	std::atomic<UInt32> m_bypass{0}, m_automaticGain{1}, m_muted{0};
	AUVoiceIOOtherAudioDuckingConfiguration m_ducking = { false, kAUVoiceIOOtherAudioDuckingLevelDefault };
};

#endif
