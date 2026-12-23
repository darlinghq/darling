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

#include <AudioToolbox/AudioFileStream.h>
#include <cstring>
#include <map>
#include <new>
#include <vector>

struct OpaqueAudioFileStreamID
{
	void* clientData;
	AudioFileStream_PropertyListenerProc propertyListener;
	AudioFileStream_PacketsProc packetsProc;
	bool ready; // the audio data is reached
	// The values found so far. All of them are kept until the parser is closed.
	std::map<AudioFileStreamPropertyID, std::vector<uint8_t>> properties;

	void set(AudioFileStreamPropertyID property, const void* value, size_t size)
	{
		const uint8_t* bytes = static_cast<const uint8_t*>(value);
		properties[property].assign(bytes, bytes + size);
	}

	template <typename T> void set(AudioFileStreamPropertyID property, const T& value)
	{
		set(property, &value, sizeof(value));
	}

	OSStatus find(AudioFileStreamPropertyID property, const std::vector<uint8_t>** value) const;
};

OSStatus OpaqueAudioFileStreamID::find(AudioFileStreamPropertyID property, const std::vector<uint8_t>** value) const
{
	auto it = properties.find(property);
	if (it != properties.end())
	{
		*value = &it->second;
		return noErr;
	}

	switch (property)
	{
		case kAudioFileStreamProperty_FileFormat:
		case kAudioFileStreamProperty_DataFormat:
		case kAudioFileStreamProperty_FormatList:
		case kAudioFileStreamProperty_MagicCookieData:
		case kAudioFileStreamProperty_AudioDataByteCount:
		case kAudioFileStreamProperty_AudioDataPacketCount:
		case kAudioFileStreamProperty_MaximumPacketSize:
		case kAudioFileStreamProperty_DataOffset:
		case kAudioFileStreamProperty_ChannelLayout:
		case kAudioFileStreamProperty_PacketSizeUpperBound:
		case kAudioFileStreamProperty_BitRate:
		{
			// The two errors macOS gives: 'more' before the audio data is reached and 'unk?' after it
			return ready ? kAudioFileStreamError_ValueUnknown : kAudioFileStreamError_DataUnavailable;
		}
		default:
			return kAudioFileStreamError_UnsupportedProperty;
	}
}

OSStatus AudioFileStreamOpen(void* inClientData,
	AudioFileStream_PropertyListenerProc inPropertyListenerProc,
	AudioFileStream_PacketsProc inPacketsProc,
	AudioFileTypeID inFileTypeHint,
	AudioFileStreamID* outAudioFileStream)
{
	if (!outAudioFileStream)
		return kAudio_ParamError;
	*outAudioFileStream = nullptr;

	// The MPEG audio and ADTS headers tell each other apart, so the hint only rules out the other file types.
	switch (inFileTypeHint)
	{
		case 0:
		case kAudioFileMP1Type:
		case kAudioFileMP2Type:
		case kAudioFileMP3Type:
			break;
		default:
			return kAudioFileStreamError_UnsupportedFileType;
	}

	AudioFileStreamID stream = new (std::nothrow) OpaqueAudioFileStreamID();
	if (!stream)
		return kAudio_MemFullError;

	stream->clientData = inClientData;
	stream->propertyListener = inPropertyListenerProc;
	stream->packetsProc = inPacketsProc;
	stream->set(kAudioFileStreamProperty_ReadyToProducePackets, UInt32(0));

	*outAudioFileStream = stream;
	return noErr;
}

OSStatus AudioFileStreamClose(AudioFileStreamID inAudioFileStream)
{
	if (!inAudioFileStream)
		return kAudio_ParamError;

	delete inAudioFileStream;
	return noErr;
}

OSStatus AudioFileStreamGetPropertyInfo(AudioFileStreamID inAudioFileStream,
	AudioFileStreamPropertyID inPropertyID,
	UInt32* outPropertyDataSize,
	Boolean* outWritable)
{
	if (!inAudioFileStream)
		return kAudio_ParamError;

	const std::vector<uint8_t>* value = nullptr;
	OSStatus status = inAudioFileStream->find(inPropertyID, &value);
	// macOS states the size of these before it has the value.
	const bool fixedSize = inPropertyID == kAudioFileStreamProperty_FileFormat
		|| inPropertyID == kAudioFileStreamProperty_MaximumPacketSize
		|| inPropertyID == kAudioFileStreamProperty_PacketSizeUpperBound
		|| inPropertyID == kAudioFileStreamProperty_BitRate;
	if (status != noErr && !fixedSize)
		return status;

	if (outPropertyDataSize)
		*outPropertyDataSize = value ? UInt32(value->size()) : sizeof(UInt32);
	if (outWritable)
		*outWritable = false;
	return noErr;
}

OSStatus AudioFileStreamGetProperty(AudioFileStreamID inAudioFileStream,
	AudioFileStreamPropertyID inPropertyID,
	UInt32* ioPropertyDataSize,
	void* outPropertyData)
{
	if (!inAudioFileStream || !ioPropertyDataSize || !outPropertyData)
		return kAudio_ParamError;

	const std::vector<uint8_t>* value;
	OSStatus status = inAudioFileStream->find(inPropertyID, &value);
	if (status != noErr)
		return status;

	// macOS refuses a larger buffer as well as a smaller one.
	if (*ioPropertyDataSize != value->size())
		return kAudioFileStreamError_BadPropertySize;

	memcpy(outPropertyData, value->data(), value->size());
	return noErr;
}

OSStatus AudioFileStreamSetProperty(AudioFileStreamID inAudioFileStream,
	AudioFileStreamPropertyID inPropertyID,
	UInt32 inPropertyDataSize,
	const void* inPropertyData)
{
	if (!inAudioFileStream)
		return kAudio_ParamError;

	// No property of a stream parser can be written.
	return kAudioFileStreamError_UnsupportedProperty;
}
