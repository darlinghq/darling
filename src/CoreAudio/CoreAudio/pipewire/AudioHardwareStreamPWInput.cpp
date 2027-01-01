/*
This file is part of Darling.

Copyright (C) 2026 Darling developers

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.
*/

#include "AudioHardwareStreamPWInput.h"
#include "AudioHardwareImplPW.h"
#include "PWConfig.h"
#include <algorithm>

void AudioHardwareStreamPWInput::processBuffer(const darling_pw_buffer& buffer,
	void* cookie)
{
	const uint32_t bytesPerFrame = frameBytes();
	size_t used = 0;
	if (!running())
		m_blocks.clear();
	else if (buffer.data && bytesPerFrame)
	{
		used = std::min<size_t>(buffer.filled, buffer.capacity);
		used -= used % bytesPerFrame;

		// A PipeWire capture buffer can hold more or less than one HAL IOProc block. Each callback gets exactly one
		// block, as it does from a real audio device.
		m_blocks.add(static_cast<const uint8_t*>(buffer.data), used, size_t(blockFrames()) * bytesPerFrame,
			[&](const uint8_t* source, size_t bytes, ptrdiff_t offset)
		{
			const uint32_t frames = PWFramesForBytes(bytes, bytesPerFrame);
			const Timestamps stamp = timestamps(frameCount(), true, offset / ptrdiff_t(bytesPerFrame));

			AudioBufferList list{};
			list.mNumberBuffers = 1;
			list.mBuffers[0].mNumberChannels = channels();
			list.mBuffers[0].mDataByteSize = static_cast<UInt32>(bytes);
			list.mBuffers[0].mData = const_cast<uint8_t*>(source);

			// A failing IOProc must not stop delivery of the captured audio.
			m_callback(m_hw->id(), &stamp.now, &list, &stamp.io, &m_noBuffers, &m_noTime,
				m_clientData);

			advanceFrames(frames);
			m_hw->advanceSampleClock(frames);
			return running();
		});
	}

	queueBuffer(buffer, cookie, used);
}
