/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "AudioHardwareStreamPWOutput.h"
#include "AudioHardwareImplPW.h"
#include "PWConfig.h"
#include <algorithm>
#include <cstring>

void AudioHardwareStreamPWOutput::processBuffer(const darling_pw_buffer& buffer,
	void* cookie)
{
	const uint32_t bytesPerFrame = frameBytes();
	if (!buffer.data || !bytesPerFrame)
	{
		queueBuffer(buffer, cookie, 0);
		return;
	}

	// A raise of the latency waits for a buffer that already has the new size (see followBufferSize()).
	const uint32_t frames = std::min<uint32_t>(
		std::max(buffer.requested_frames ? buffer.requested_frames : blockFrames(), m_latencyRaise),
		PWFramesForBytes(buffer.capacity, bytesPerFrame));

	const size_t filled = m_blocks.fill(static_cast<uint8_t*>(buffer.data),
		size_t(frames) * bytesPerFrame,
		[this] { return running(); },
		[this, bytesPerFrame] { return size_t(blockFrames()) * bytesPerFrame; },
		[this, bytesPerFrame](uint8_t* data, size_t bytes, size_t ahead)
		{
			const Timestamps stamp = timestamps(frameCount(), false,
				PWFramesForBytes(ahead, bytesPerFrame));

			AudioBufferList list{};
			list.mNumberBuffers = 1;
			list.mBuffers[0].mNumberChannels = channels();
			list.mBuffers[0].mDataByteSize = static_cast<UInt32>(bytes);
			list.mBuffers[0].mData = data;

			const OSStatus status = m_callback(m_hw->id(), &stamp.now, &m_noBuffers, &m_noTime,
				&list, &stamp.io, m_clientData);

			size_t used = bytes;
			if (running() && status == noErr && list.mBuffers[0].mDataByteSize)
				used = std::min<size_t>(used, list.mBuffers[0].mDataByteSize);
			used -= used % bytesPerFrame;

			// The IOProc is allowed to substitute the buffer it writes into.
			if (used && list.mBuffers[0].mData && list.mBuffers[0].mData != data)
				std::memcpy(data, list.mBuffers[0].mData, used);

			const uint32_t rendered = PWFramesForBytes(used, bytesPerFrame);
			advanceFrames(rendered);
			m_hw->advanceSampleClock(rendered);
			return used;
		});

	queueBuffer(buffer, cookie, filled);
}
