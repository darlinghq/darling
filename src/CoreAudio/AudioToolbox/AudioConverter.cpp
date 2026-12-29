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

#include "AudioConverter.h"
#include "AudioConverterImpl.h"
#include "PCMConverter.h"
#include <CarbonCore/MacErrors.h>
#include <stdexcept>
#include <cstring>
#include <initializer_list>

OSStatus AudioConverterNew(const AudioStreamBasicDescription* inSourceFormat, const AudioStreamBasicDescription* inDestinationFormat, AudioConverterRef* outAudioConverter)
{
	return AudioConverter::create(inSourceFormat, inDestinationFormat, (AudioConverter**)outAudioConverter);
}

OSStatus AudioConverterNewSpecific(const AudioStreamBasicDescription* inSourceFormat, const AudioStreamBasicDescription* inDestinationFormat, UInt32 inNumberClassDescriptions, const AudioClassDescription* nClassDescriptions, AudioConverterRef* outAudioConverter)
{
	// FIXME
	return AudioConverterNew(inSourceFormat, inDestinationFormat, outAudioConverter);
}

OSStatus AudioConverterReset(AudioConverterRef inAudioConverter)
{
	if (inAudioConverter)
	{
		((AudioConverter*)inAudioConverter)->flush();
		return noErr;
	}
	else
		return paramErr;
}

OSStatus AudioConverterDispose(AudioConverterRef inAudioConverter)
{
	delete (AudioConverter*)inAudioConverter;
	return noErr;
}

OSStatus AudioConverterGetProperty(AudioConverterRef inAudioConverter, AudioConverterPropertyID inPropertyID, UInt32 *ioPropertyDataSize, void *outPropertyData)
{
	return ((AudioConverter*)inAudioConverter)->getProperty(inPropertyID, ioPropertyDataSize, outPropertyData);
}

OSStatus AudioConverterGetPropertyInfo(AudioConverterRef inAudioConverter, AudioConverterPropertyID inPropertyID, UInt32 *outSize, Boolean *outWritable)
{
	return ((AudioConverter*)inAudioConverter)->getPropertyInfo(inPropertyID, outSize, outWritable);
}

OSStatus AudioConverterSetProperty(AudioConverterRef inAudioConverter, AudioConverterPropertyID inPropertyID, UInt32 inPropertyDataSize, const void *inPropertyData)
{
	return ((AudioConverter*)inAudioConverter)->setProperty(inPropertyID, inPropertyDataSize, inPropertyData);
}

OSStatus AudioConverterConvertBuffer(AudioConverterRef inAudioConverter, UInt32 inInputDataSize, const void* inInputData, UInt32 *ioOutputDataSize, void *outOutputData)
{
	AudioBufferList in, out;
	OSStatus stat;

	if (!inAudioConverter)
		return paramErr;

	if (PCMConverter* pcm = ((AudioConverter*)inAudioConverter)->nativeConverter())
		return pcm->convertBuffer(inInputDataSize, inInputData, ioOutputDataSize, outOutputData);

	in.mNumberBuffers = out.mNumberBuffers = 1;

	in.mBuffers[0].mNumberChannels = 2;
	out.mBuffers[0].mNumberChannels = 2;

	in.mBuffers[0].mDataByteSize = inInputDataSize;
	in.mBuffers[0].mData = const_cast<void*>(inInputData);

	out.mBuffers[0].mDataByteSize = *ioOutputDataSize;
	out.mBuffers[0].mData = outOutputData;

	stat = AudioConverterConvertComplexBuffer(inAudioConverter, inInputDataSize/((AudioConverter*)inAudioConverter)->frameSize(), &in, &out);
	*ioOutputDataSize = out.mBuffers[0].mDataByteSize;

	return stat;
}

namespace {

struct ByteInput
{
	AudioConverterInputDataProc proc;
	void* userData;
	UInt32 bytesPerPacket, channels;
};

OSStatus byteInputProc(AudioConverterRef converter, UInt32* ioPackets, AudioBufferList* data, AudioStreamPacketDescription**, void* opaque)
{
	const ByteInput* input = static_cast<const ByteInput*>(opaque);
	bool& split = reinterpret_cast<AudioConverter*>(converter)->m_splitInput;
	const UInt32 wanted = *ioPackets * input->bytesPerPacket;
	UInt32 size;
	void* bytes;
	OSStatus status;

	// The whole packets are used. A read with none is not the end of the input, so the callback is asked again
	do
	{
		size = wanted;
		bytes = nullptr;
		status = input->proc(converter, &size, &bytes, input->userData);
		if (status == noErr)
		{
			if (split && size)
				status = kAudioConverterErr_InvalidInputSize;
			else
				split = size % input->bytesPerPacket;
		}
	}
	while (status == noErr && size && size < input->bytesPerPacket);

	*ioPackets = size / input->bytesPerPacket;
	data->mBuffers[0].mNumberChannels = input->channels;
	data->mBuffers[0].mDataByteSize = *ioPackets * input->bytesPerPacket;
	data->mBuffers[0].mData = bytes;
	return status;
}

}

OSStatus AudioConverterFillBuffer(AudioConverterRef inAudioConverter, AudioConverterInputDataProc inInputDataProc, void* inInputDataProcUserData, UInt32* ioOutputDataSize, void* outOutputData)
{
	if (!ioOutputDataSize)
		return paramErr;

	const UInt32 capacity = *ioOutputDataSize;
	*ioOutputDataSize = 0;

	if (!inAudioConverter || !inInputDataProc || !outOutputData)
		return paramErr;

	AudioStreamBasicDescription source, destination;
	UInt32 size = sizeof(source);
	OSStatus status = AudioConverterGetProperty(inAudioConverter, kAudioConverterCurrentInputStreamDescription, &size, &source);
	if (status == noErr)
		status = AudioConverterGetProperty(inAudioConverter, kAudioConverterCurrentOutputStreamDescription, &size, &destination);
	if (status != noErr)
		return status;

	// This interface has no packet descriptions and only one buffer on each side
	if (!source.mBytesPerPacket || !destination.mBytesPerPacket)
		return kAudioConverterErr_RequiresPacketDescriptionsError;
	for (const AudioStreamBasicDescription* format : { &source, &destination })
	{
		if (format->mFormatID == kAudioFormatLinearPCM && (format->mFormatFlags & kAudioFormatFlagIsNonInterleaved) && format->mChannelsPerFrame > 1)
			return kAudioConverterErr_OperationNotSupported;
	}

	ByteInput input = { inInputDataProc, inInputDataProcUserData, source.mBytesPerPacket, source.mChannelsPerFrame };
	UInt32 packets = capacity / destination.mBytesPerPacket;
	const UInt32 requested = packets * destination.mBytesPerPacket;
	AudioBufferList list = { 1, { { destination.mChannelsPerFrame, requested, outOutputData } } };

	status = AudioConverterFillComplexBuffer(inAudioConverter, byteInputProc, &input, &packets, &list, nullptr);

	// An error that leaves the size as requested means the call was refused before anything was written
	if (status == noErr || list.mBuffers[0].mDataByteSize != requested)
		*ioOutputDataSize = list.mBuffers[0].mDataByteSize;
	return status;
}

OSStatus AudioConverterFillComplexBuffer(AudioConverterRef inAudioConverter, AudioConverterComplexInputDataProc inInputDataProc, void *inInputDataProcUserData, UInt32 *ioOutputDataPacketSize, AudioBufferList *outOutputData, AudioStreamPacketDescription* outPacketDescription)
{
	return ((AudioConverter*)inAudioConverter)->fillComplex(inInputDataProc, inInputDataProcUserData, ioOutputDataPacketSize, outOutputData, outPacketDescription);
}

OSStatus AudioConverterConvertComplexBuffer(AudioConverterRef inAudioConverter, UInt32 inNumberPCMFrames, const AudioBufferList *inInputData, AudioBufferList *outOutputData)
{
	OSStatus status;
	UInt32 dataPacketSize;
	int64_t totalOutBytes = 0;

	if (!inAudioConverter)
		return paramErr;

	if (PCMConverter* pcm = ((AudioConverter*)inAudioConverter)->nativeConverter())
		return pcm->convertComplexBuffer(inNumberPCMFrames, inInputData, outOutputData);

	// TODO: no input is supplied for the non-PCM conversion yet
	AudioConverterComplexInputDataProc proc = [](AudioConverterRef audioConverter, UInt32* numberDataPackets, AudioBufferList* data, AudioStreamPacketDescription** dataPacketDescription, void* userData) -> OSStatus
	{
		if (dataPacketDescription)
			*dataPacketDescription = nullptr;
		return unimpErr;
	};

	for (UInt32 i = 0; i < outOutputData->mNumberBuffers; i++)
		totalOutBytes += outOutputData->mBuffers[i].mDataByteSize;

	dataPacketSize = totalOutBytes / ((AudioConverter*)inAudioConverter)->frameSize();

	status = AudioConverterFillComplexBuffer(inAudioConverter, proc, (void*) inInputData, &dataPacketSize, outOutputData, nullptr);
	return status;
}
