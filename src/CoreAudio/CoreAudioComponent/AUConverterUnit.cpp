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

#include "AUConverterUnit.h"

#pragma GCC visibility push(default)
AUDIOCOMPONENT_ENTRY(AUBaseFactory, AUConverterUnit);
#pragma GCC visibility pop

AUConverterUnit::AUConverterUnit(AudioComponentInstance inInstance)
: AUBase(inInstance, 1, 1)
{
}

AUConverterUnit::~AUConverterUnit()
{
	Cleanup();
}

void AUConverterUnit::Cleanup()
{
	m_converter.Dispose();
	AUBase::Cleanup();
}

OSStatus AUConverterUnit::Initialize()
{
	OSStatus s = AUBase::Initialize();
	if (s != noErr)
		return s;

	const CAStreamBasicDescription& in = GetStreamFormat(kAudioUnitScope_Input, 0);
	const CAStreamBasicDescription& out = GetStreamFormat(kAudioUnitScope_Output, 0);

	return m_converter.Create(in, out, GetMaxFramesPerSlice());
}

OSStatus AUConverterUnit::Reset(AudioUnitScope inScope, AudioUnitElement inElement)
{
	// The converter keeps what a render callback supplied beyond the request: Render drops it
	m_converter.RequestReset();
	return AUBase::Reset(inScope, inElement);
}

OSStatus AUConverterUnit::Render(AudioUnitRenderActionFlags& ioActionFlags, const AudioTimeStamp& inTimeStamp, UInt32 inNumberFrames)
{
	if (!m_converter)
		return kAudioUnitErr_Uninitialized;
	// Without a source the input element has no callback to call, or only a removed one
	if (!HasInput(0))
		return kAudioUnitErr_NoConnection;

	AudioBufferList& outBuffer = GetOutput(0)->GetBufferList();

	return m_converter.Render(*GetInput(0), ioActionFlags, inTimeStamp, inNumberFrames, outBuffer);
}
