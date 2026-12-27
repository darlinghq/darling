/*
 This file is part of Darling.

 Copyright (C) 2026 Darling contributors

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

// IOProcs that are blocks, built on the function pointer IOProcs of AudioHardwareImpl.
//
// Without a queue the block is called directly. With a queue the IO thread waits for the block, but not for long: the
// queue may be waiting for the IO thread, as when AudioDeviceStop() is called on it. So the block works on buffers of
// its own, which stay valid until it returns, and a block that has not started when the wait ends never does.

#include "AudioHardwareImpl.h"
#include <Block.h>
#include <dispatch/dispatch.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <vector>

namespace
{

const int64_t kMaxWait = 50 * NSEC_PER_MSEC;

// A list with its data. The lists of the backends have one buffer or none.
struct BufferCopy
{
	explicit BufferCopy(const AudioBufferList* from) : list(*from)
	{
		if (!list.mNumberBuffers)
			return;
		const uint8_t* bytes = static_cast<const uint8_t*>(list.mBuffers[0].mData);
		data.assign(bytes, bytes + list.mBuffers[0].mDataByteSize);
		list.mBuffers[0].mData = data.data();
	}

	AudioBufferList list;
	std::vector<uint8_t> data;
};

// One call of the block on the queue.
struct Cycle
{
	Cycle(const AudioTimeStamp* inNow, const AudioBufferList* inputData, const AudioTimeStamp* inInputTime,
			const AudioBufferList* outputData, const AudioTimeStamp* inOutputTime)
	: now(*inNow), inputTime(*inInputTime), outputTime(*inOutputTime), input(inputData), output(outputData)
	{
	}
	~Cycle() { dispatch_release(done); }

	AudioTimeStamp now, inputTime, outputTime;
	BufferCopy input, output;
	std::atomic<bool> taken{false}; // by the queue to call the block, or by the IO thread to skip it
	std::atomic<bool> left{false}; // the queue is through with it
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
};

struct IOBlock
{
	IOBlock(dispatch_queue_t inQueue, AudioDeviceIOBlock inBlock)
	: queue(inQueue), block(Block_copy(inBlock))
	{
		if (queue)
			dispatch_retain(queue);
	}

	~IOBlock()
	{
		if (queue)
			dispatch_release(queue);
		Block_release(block);
	}

	dispatch_queue_t queue;
	AudioDeviceIOBlock block;
	std::shared_ptr<Cycle> late; // the last call that the IO thread did not wait for to the end
};

// Whether the block has filled the output.
bool callOnQueue(IOBlock* io, const AudioTimeStamp* now, const AudioBufferList* inputData, const AudioTimeStamp* inputTime,
		AudioBufferList* outputData, const AudioTimeStamp* outputTime)
{
	// The queue is still busy: neither wait again nor pile up calls.
	if (io->late && !io->late->left)
		return false;

	auto cycle = std::make_shared<Cycle>(now, inputData, inputTime, outputData, outputTime);
	AudioDeviceIOBlock block = io->block; // retained by the block below, as the ID may be destroyed before it runs
	dispatch_async(io->queue, ^{
		if (!cycle->taken.exchange(true))
			block(&cycle->now, &cycle->input.list, &cycle->inputTime, &cycle->output.list, &cycle->outputTime);
		cycle->left = true;
		dispatch_semaphore_signal(cycle->done);
	});
	if (dispatch_semaphore_wait(cycle->done, dispatch_time(DISPATCH_TIME_NOW, kMaxWait)) != 0)
	{
		cycle->taken = true;
		io->late = cycle;
		return false;
	}

	if (outputData->mNumberBuffers)
	{
		AudioBuffer& to = outputData->mBuffers[0];
		to.mDataByteSize = std::min(to.mDataByteSize, cycle->output.list.mBuffers[0].mDataByteSize);
		memcpy(to.mData, cycle->output.data.data(), to.mDataByteSize);
	}
	return true;
}

OSStatus callIOBlock(AudioObjectID, const AudioTimeStamp* now, const AudioBufferList* inputData, const AudioTimeStamp* inputTime,
		AudioBufferList* outputData, const AudioTimeStamp* outputTime, void* clientData)
{
	IOBlock* io = static_cast<IOBlock*>(clientData);

	if (!io->queue)
		io->block(now, inputData, inputTime, outputData, outputTime);
	else if (!callOnQueue(io, now, inputData, inputTime, outputData, outputTime) && outputData->mNumberBuffers)
		memset(outputData->mBuffers[0].mData, 0, outputData->mBuffers[0].mDataByteSize);
	return noErr;
}

}

OSStatus AudioDeviceCreateIOProcIDWithBlock(AudioDeviceIOProcID* outIOProcID, AudioObjectID inDevice,
		dispatch_queue_t inDispatchQueue, AudioDeviceIOBlock inIOBlock)
{
	if (!outIOProcID)
		return kAudioHardwareIllegalOperationError;
	*outIOProcID = nullptr;

	// The errors are those of macOS 26.7.3 (black-box observation).
	if (!inIOBlock)
		return kAudioHardwareIllegalOperationError;
	AudioHardwareImpl* device = GetObject(inDevice);
	if (!device || inDevice == kAudioObjectSystemObject)
		return kAudioHardwareBadDeviceError;

	auto io = std::make_shared<IOBlock>(inDispatchQueue, inIOBlock);
	return device->createIOProcID(callIOBlock, io.get(), outIOProcID, io);
}
