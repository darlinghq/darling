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

#ifndef _CA_CONVERTER_INPUT_H
#define _CA_CONVERTER_INPUT_H
#include "AUBase.h"
#include "AUBuffer.h"
#include <AudioToolbox/AudioConverter.h>
#include <algorithm>
#include <atomic>

// The input side of a unit that converts: an AudioConverter fed from the unit's input element.
// The buffers and sample times given to a render callback were measured on macOS 26.7.3.
class ConverterInput
{
public:
	~ConverterInput() { Dispose(); }
	explicit operator bool() const { return m_converter != nullptr; }
	// Render takes no lock, so it is left to apply the reset
	void RequestReset() { m_reset = true; }

	OSStatus Create(const CAStreamBasicDescription& in, const CAStreamBasicDescription& out, UInt32 maxFrames)
	{
		// The converter asks for at most 4096 frames when resampling, else for what is left of the render
		m_format = in;
		m_buffers.Allocate(in, std::max<UInt32>(4096, maxFrames));
		m_resampling = in.mSampleRate != out.mSampleRate;
		m_restart = true;
		return AudioConverterNew(&in, &out, &m_converter);
	}

	void Dispose()
	{
		if (m_converter)
			AudioConverterDispose(m_converter);
		m_converter = nullptr;
		// Allocate() on memory it already has would leave a freed pointer if it failed
		m_buffers.Deallocate();
	}

	OSStatus Render(AUInputElement& input, AudioUnitRenderActionFlags& ioActionFlags, const AudioTimeStamp& inTimeStamp,
		UInt32 inNumberFrames, AudioBufferList& outBuffer)
	{
		if (m_reset.exchange(false))
		{
			OSStatus s = AudioConverterReset(m_converter);
			if (s != noErr)
				return s;
			m_restart = true;
		}

		// At another rate the source counts its own frames, and follows only jumps forward of the render time
		if (!m_resampling || m_restart)
			m_sampleTime = inTimeStamp.mSampleTime;
		else if (inTimeStamp.mSampleTime > m_renderEnd)
			m_sampleTime += inTimeStamp.mSampleTime - m_renderEnd;
		m_restart = false;
		m_renderEnd = inTimeStamp.mSampleTime + inNumberFrames;

		m_input = &input;
		m_actionFlags = &ioActionFlags;
		m_timeStamp = inTimeStamp;
		UInt32 packets = inNumberFrames;
		return AudioConverterFillComplexBuffer(m_converter, InputProc, this, &packets, &outBuffer, nullptr);
	}

private:
	static OSStatus InputProc(AudioConverterRef, UInt32* ioNumberDataPackets, AudioBufferList* ioData,
		AudioStreamPacketDescription** outDataPacketDescription, void* inUserData)
	{
		ConverterInput* self = static_cast<ConverterInput*>(inUserData);
		const UInt32 frames = *ioNumberDataPackets;
		*ioNumberDataPackets = 0;

		if (outDataPacketDescription)
			*outDataPacketDescription = nullptr;
		// Checked here, as PrepareBuffer() would throw through the converter
		if (frames > self->m_buffers.GetAllocatedFrames())
			return kAudioUnitErr_TooManyFramesToProcess;

		// The converter passes no memory, but a render callback expects to be given some
		const AudioBufferList& memory = self->m_buffers.PrepareBuffer(self->m_format, frames);
		for (UInt32 b = 0; b < ioData->mNumberBuffers; b++)
			ioData->mBuffers[b] = memory.mBuffers[b];

		self->m_timeStamp.mSampleTime = self->m_sampleTime;
		OSStatus s = self->m_input->PullInputWithBufferList(*self->m_actionFlags, self->m_timeStamp, 0, frames, ioData);
		if (s != noErr)
			return s;

		// The source may supply fewer frames (the end of a finite one) or, from its own memory, more
		if (ioData->mNumberBuffers > 0 && self->m_format.mBytesPerFrame > 0)
			*ioNumberDataPackets = ioData->mBuffers[0].mDataByteSize / self->m_format.mBytesPerFrame;
		self->m_sampleTime += *ioNumberDataPackets;
		return noErr;
	}

	AudioConverterRef m_converter = nullptr;
	std::atomic<bool> m_reset{false};
	CAStreamBasicDescription m_format;
	AUBufferList m_buffers;
	bool m_resampling = false, m_restart = true;
	Float64 m_sampleTime = 0, m_renderEnd = 0;
	// Of the render in progress, for InputProc()
	AUInputElement* m_input = nullptr;
	AudioUnitRenderActionFlags* m_actionFlags = nullptr;
	AudioTimeStamp m_timeStamp = {};
};

#endif
