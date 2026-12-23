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
#include <algorithm>
#include <cstring>
#include <map>
#include <new>
#include <vector>

// ADTS headers are those of ISO/IEC 13818-7 and 14496-3.
// MPEG audio frame headers are those of ISO/IEC 11172-3 and 13818-3 (and the common MPEG 2.5 extension), the tag
// in front of a stream is that of ID3v2, and the Xing and VBRI frames are what encoders write to describe a stream
// of variable bit rate.

// Input is taken in slices of this size, so that the buffer stays small whatever the caller passes.
static const UInt32 kSlice = 64 * 1024;

enum Match { kNoMatch, kNeedMore, kMatch };

struct Frame
{
	UInt32 length; // with the header
	UInt32 headerLength; // what is left out of the packet
	UInt32 key; // the header fields that all frames of one stream share
	AudioFormatID format;
	AudioFileTypeID type;
	UInt32 sampleRate, channels, samples;
	UInt32 bitRate, maxLength;
	UInt32 sideInfoLength; // layer III only
};

// What a Xing or VBRI frame says about the whole stream
struct StreamInfo
{
	UInt32 frames, bytes; // 0 when not stated; bytes include the frame itself
	UInt32 length; // of that frame
	bool hasToc;
	uint8_t toc[100];
};

static UInt32 readBE32(const uint8_t* p)
{
	return UInt32(p[0]) << 24 | UInt32(p[1]) << 16 | UInt32(p[2]) << 8 | p[3];
}

static Match readMpegHeader(const uint8_t* p, size_t size, Frame& frame)
{
	if ((size >= 1 && p[0] != 0xff) || (size >= 2 && (p[1] & 0xe0) != 0xe0))
		return kNoMatch;
	if (size < 4)
		return kNeedMore;

	const UInt32 version = (p[1] >> 3) & 3; // 0: 2.5, 2: 2, 3: 1
	const UInt32 layer = 4 - ((p[1] >> 1) & 3); // 4: reserved
	const UInt32 bitRateIndex = p[2] >> 4;
	const UInt32 rateIndex = (p[2] >> 2) & 3;
	// GUESS: free format streams (bit rate index 0) are not supported
	if (version == 1 || layer == 4 || bitRateIndex == 0 || bitRateIndex == 15 || rateIndex == 3)
		return kNoMatch;

	static const uint16_t kBitRates[5][14] = {
		{ 32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448 }, // MPEG 1, layer I
		{ 32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384 }, // MPEG 1, layer II
		{ 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 }, // MPEG 1, layer III
		{ 32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256 }, // MPEG 2, layer I
		{ 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 }, // MPEG 2, layers II and III
	};
	static const UInt32 kRates[3] = { 44100, 48000, 32000 };

	const bool mpeg1 = version == 3;
	const bool mono = (p[3] >> 6) == 3;
	const uint16_t* rates = kBitRates[mpeg1 ? layer - 1 : (layer == 1 ? 3 : 4)];
	const UInt32 padding = (p[2] >> 1) & 1;

	frame.headerLength = 0;
	frame.type = layer == 1 ? kAudioFileMP1Type : (layer == 2 ? kAudioFileMP2Type : kAudioFileMP3Type);
	frame.format = layer == 1 ? kAudioFormatMPEGLayer1 : (layer == 2 ? kAudioFormatMPEGLayer2 : kAudioFormatMPEGLayer3);
	frame.sampleRate = kRates[rateIndex] >> (mpeg1 ? 0 : (version == 2 ? 1 : 2));
	frame.channels = mono ? 1 : 2;
	frame.samples = layer == 1 ? 384 : (layer == 2 || mpeg1 ? 1152 : 576);
	frame.bitRate = rates[bitRateIndex - 1] * 1000;
	frame.sideInfoLength = mpeg1 ? (mono ? 17 : 32) : (mono ? 9 : 17);
	frame.key = UInt32(p[1] & 0x1e) << 8 | rateIndex << 4 | mono;

	if (layer == 1)
	{
		frame.length = (12 * frame.bitRate / frame.sampleRate + padding) * 4;
		frame.maxLength = (12 * rates[13] * 1000 / frame.sampleRate + 1) * 4;
	}
	else
	{
		frame.length = frame.samples / 8 * frame.bitRate / frame.sampleRate + padding;
		frame.maxLength = frame.samples / 8 * rates[13] * 1000 / frame.sampleRate + 1;
	}
	return kMatch;
}

static Match readAdtsHeader(const uint8_t* p, size_t size, Frame& frame)
{
	if (size < 7)
		return kNeedMore;

	static const UInt32 kRates[13] = { 96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350 };
	const UInt32 rateIndex = (p[2] >> 2) & 15;
	const UInt32 channelConfig = (p[2] & 1) << 2 | p[3] >> 6;

	frame.headerLength = (p[1] & 1) ? 7 : 9; // 9: with a CRC
	frame.length = UInt32(p[3] & 3) << 11 | UInt32(p[4]) << 3 | p[5] >> 5;
	// GUESS: no channel configuration in the stream (0) and several data blocks in a frame are not supported
	if (rateIndex > 12 || channelConfig == 0 || (p[6] & 3) || frame.length <= frame.headerLength)
		return kNoMatch;

	frame.type = kAudioFileAAC_ADTSType;
	frame.format = kAudioFormatMPEG4AAC;
	frame.sampleRate = kRates[rateIndex];
	frame.channels = channelConfig == 7 ? 8 : channelConfig;
	frame.samples = 1024;
	frame.bitRate = 0;
	frame.maxLength = 0x1fff - 7;
	frame.sideInfoLength = 0;
	frame.key = UInt32(p[1] & 0x09) << 16 | UInt32(p[2] & 0xfd) << 8 | (p[3] & 0xc0);
	return kMatch;
}

static Match readHeader(const uint8_t* p, size_t size, Frame& frame)
{
	// The layer bits, 0 in ADTS, are reserved in MPEG audio.
	if (size >= 2 && p[0] == 0xff && (p[1] & 0xf6) == 0xf0)
		return readAdtsHeader(p, size, frame);
	return readMpegHeader(p, size, frame);
}

// The whole size of an ID3v2 tag that starts at p
static Match readTag(const uint8_t* p, size_t size, UInt32& length)
{
	if (memcmp(p, "ID3", std::min<size_t>(size, 3)) != 0)
		return kNoMatch;
	if (size < 10)
		return kNeedMore;
	if (p[3] == 0xff || p[4] == 0xff || ((p[6] | p[7] | p[8] | p[9]) & 0x80))
		return kNoMatch;

	length = 10 + (UInt32(p[6]) << 21 | UInt32(p[7]) << 14 | UInt32(p[8]) << 7 | p[9]);
	if (p[5] & 0x10) // a footer
		length += 10;
	return kMatch;
}

// Whether the frame at p, all of which is there, is a Xing, Info or VBRI frame
static bool readStreamInfo(const uint8_t* p, const Frame& frame, StreamInfo& info)
{
	if (frame.format != kAudioFormatMPEGLayer3)
		return false;

	size_t at = 4 + frame.sideInfoLength;
	if (at + 8 <= frame.length && (memcmp(p + at, "Xing", 4) == 0 || memcmp(p + at, "Info", 4) == 0))
	{
		const UInt32 flags = readBE32(p + at + 4);
		at += 8;
		if ((flags & 1) && at + 4 <= frame.length)
		{
			info.frames = readBE32(p + at);
			at += 4;
		}
		if ((flags & 2) && at + 4 <= frame.length)
		{
			info.bytes = readBE32(p + at);
			at += 4;
		}
		if ((flags & 4) && at + sizeof(info.toc) <= frame.length)
		{
			info.hasToc = true;
			memcpy(info.toc, p + at, sizeof(info.toc));
		}
	}
	else if (4 + 32 + 18 <= frame.length && memcmp(p + 4 + 32, "VBRI", 4) == 0)
	{
		info.bytes = readBE32(p + 4 + 32 + 10);
		info.frames = readBE32(p + 4 + 32 + 14);
	}
	else
		return false;

	info.length = frame.length;
	return true;
}

struct OpaqueAudioFileStreamID
{
	void* clientData;
	AudioFileStream_PropertyListenerProc propertyListener;
	AudioFileStream_PacketsProc packetsProc;
	// Bytes not parsed yet, and the position in the stream of the first of them
	std::vector<uint8_t> pending;
	uint64_t position;
	UInt32 skip; // left of a tag
	// A header is expected right where the parser is, so it needs no second header to confirm it
	bool trusted;
	bool delivered; // a packet, since the start or the last discontinuity
	bool flagged; // the last ParseBytes call had the discontinuity flag
	bool busy, closed; // inside ParseBytes; Close was called there
	bool ready;
	Frame first;
	StreamInfo info;
	SInt64 dataOffset;
	// The audio frames parsed, for estimating where a packet is
	uint64_t frameCount, frameBytes;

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
	void announce(AudioFileStreamPropertyID property);
	void start(const Frame& frame, uint64_t offset);
	void parse();
};

void OpaqueAudioFileStreamID::announce(AudioFileStreamPropertyID property)
{
	if (closed || !propertyListener || !properties.count(property))
		return;

	// Every value stays readable, so it is cached whether or not the listener asks for that.
	AudioFileStreamPropertyFlags flags = kAudioFileStreamPropertyFlag_PropertyIsCached;
	propertyListener(clientData, this, property, &flags);
}

// The first audio frame tells what the stream is.
void OpaqueAudioFileStreamID::start(const Frame& frame, uint64_t offset)
{
	ready = true;
	first = frame;
	dataOffset = SInt64(offset);

	AudioStreamBasicDescription format = {};
	format.mSampleRate = frame.sampleRate;
	format.mFormatID = frame.format;
	format.mFramesPerPacket = frame.samples;
	format.mChannelsPerFrame = frame.channels;

	// GUESS: the file format is the file type of the layer, or ADTS. Apple's page calls it an audio data format ID,
	// which would be the value of mFormatID.
	set(kAudioFileStreamProperty_FileFormat, frame.type);
	set(kAudioFileStreamProperty_DataFormat, format);
	UInt32 bitRate = frame.bitRate;
	const UInt32 audioBytes = info.bytes > info.length ? info.bytes - info.length : 0;
	if (audioBytes)
		set(kAudioFileStreamProperty_AudioDataByteCount, UInt64(audioBytes));
	if (info.frames)
		set(kAudioFileStreamProperty_AudioDataPacketCount, UInt64(info.frames));
	if (audioBytes && info.frames)
	{
		const UInt64 average = UInt64(audioBytes) * 8 * frame.sampleRate / (UInt64(info.frames) * frame.samples);
		bitRate = UInt32(std::min<UInt64>(average, UINT32_MAX));
	}

	set(kAudioFileStreamProperty_MaximumPacketSize, frame.maxLength);
	// GUESS: an ADTS stream states no bit rate, so none is reported
	if (bitRate)
		set(kAudioFileStreamProperty_BitRate, bitRate);
	set(kAudioFileStreamProperty_DataOffset, SInt64(offset));

	// The callbacks macOS makes, in its order: it reports no format list, magic cookie or channel layout for these
	// streams, and calls back for no bit rate. GUESS: where the two counts go, as its WAVE parser places them.
	announce(kAudioFileStreamProperty_FileFormat);
	announce(kAudioFileStreamProperty_DataFormat);
	announce(kAudioFileStreamProperty_AudioDataByteCount);
	announce(kAudioFileStreamProperty_DataOffset);
	announce(kAudioFileStreamProperty_AudioDataPacketCount);
	set(kAudioFileStreamProperty_ReadyToProducePackets, UInt32(1));
	announce(kAudioFileStreamProperty_ReadyToProducePackets);
}

// Parses what is pending, passes the complete packets to the caller and drops the bytes used.
void OpaqueAudioFileStreamID::parse()
{
	std::vector<AudioStreamPacketDescription> packets;
	size_t at = 0, data = 0, end = 0;

	while (!closed)
	{
		size_t available = pending.size() - at;
		if (skip)
		{
			const size_t count = std::min<size_t>(skip, available);
			at += count;
			skip -= UInt32(count);
			if (skip)
				break;
			continue;
		}
		if (!available)
			break;

		const uint8_t* p = pending.data() + at;
		if (trusted)
		{
			UInt32 tag;
			const Match match = readTag(p, available, tag);
			if (match == kNeedMore)
				break;
			if (match == kMatch)
			{
				skip = tag;
				continue;
			}
		}

		Frame frame;
		Match match = readHeader(p, available, frame);
		if (match == kMatch && ready && frame.key != first.key)
			match = kNoMatch;
		if (match == kNeedMore || (match == kMatch && available < frame.length))
			break;
		if (match == kMatch && !trusted)
		{
			Frame next;
			match = readHeader(p + frame.length, available - frame.length, next);
			if (match == kNeedMore)
				break;
			if (match == kMatch && next.key != frame.key)
				match = kNoMatch;
		}
		if (match == kNoMatch)
		{
			// Junk is skipped however much there is of it, as on macOS.
			trusted = false;
			at++;
			continue;
		}

		trusted = true;
		// GUESS: a Xing, Info or VBRI frame is not a packet, and the audio data starts after it
		if (ready || info.length || !readStreamInfo(p, frame, info))
		{
			if (!ready)
				start(frame, position + at);

			// As on macOS, the data passed starts with the first frame, and an ADTS header is not part of its packet.
			if (packets.empty())
				data = at;
			packets.push_back({ SInt64(at + frame.headerLength - data), 0, frame.length - frame.headerLength });
			end = at + frame.length;
			frameCount++;
			frameBytes += frame.length;
			delivered = true;
		}
		at += frame.length;
	}

	if (!packets.empty() && !closed && packetsProc)
		packetsProc(clientData, UInt32(end - data), UInt32(packets.size()), pending.data() + data, packets.data());

	pending.erase(pending.begin(), pending.begin() + at);
	position += at;
}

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
	// Programs pass an MPEG audio hint for AAC streams.
	switch (inFileTypeHint)
	{
		case 0:
		case kAudioFileMP1Type:
		case kAudioFileMP2Type:
		case kAudioFileMP3Type:
		case kAudioFileAAC_ADTSType:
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
	stream->trusted = true;
	stream->set(kAudioFileStreamProperty_ReadyToProducePackets, UInt32(0));

	*outAudioFileStream = stream;
	return noErr;
}

OSStatus AudioFileStreamClose(AudioFileStreamID inAudioFileStream)
{
	if (!inAudioFileStream)
		return kAudio_ParamError;

	// A callback closed the parser that is calling it: ParseBytes frees it on the way out.
	if (inAudioFileStream->busy)
	{
		inAudioFileStream->closed = true;
		return noErr;
	}

	delete inAudioFileStream;
	return noErr;
}

OSStatus AudioFileStreamParseBytes(AudioFileStreamID inAudioFileStream,
	UInt32 inDataByteSize,
	const void* inData,
	AudioFileStreamParseFlags inFlags)
{
	AudioFileStreamID stream = inAudioFileStream;
	if (!stream || (inDataByteSize && !inData))
		return kAudio_ParamError;
	// macOS allows a callback to feed the parser that is calling it. Refused here: the packets passed to the
	// callback are in the buffer that the call would change.
	if (stream->busy)
		return kAudioFileStreamError_IllegalOperation;

	// What was received before the gap is dropped, with the partial packet in it. Callers may repeat the flag
	// until packets arrive, so what was collected since the gap is kept then. Before the first byte there is no gap
	// to drop, and a tag may follow: FreeStreamer flags its first call.
	const bool flag = inFlags & kAudioFileStreamParseFlag_Discontinuity;
	if (flag && !(stream->flagged && !stream->delivered) && (stream->position || !stream->pending.empty()))
	{
		stream->position += stream->pending.size();
		stream->pending.clear();
		stream->skip = 0;
		stream->trusted = false;
		stream->delivered = false;
	}
	stream->flagged = flag;

	const uint8_t* bytes = static_cast<const uint8_t*>(inData);
	stream->busy = true;
	while (inDataByteSize && !stream->closed)
	{
		const UInt32 count = std::min(inDataByteSize, kSlice);
		stream->pending.insert(stream->pending.end(), bytes, bytes + count);
		bytes += count;
		inDataByteSize -= count;
		stream->parse();
	}
	stream->busy = false;

	if (stream->closed)
	{
		delete stream;
	}
	return noErr;
}

// The offset returned is from the start of the audio data, as the programs that call this add
// kAudioFileStreamProperty_DataOffset to it. As on macOS it is always marked as an estimate, and any packet number
// is taken, also one past the end or below 0.
OSStatus AudioFileStreamSeek(AudioFileStreamID inAudioFileStream,
	SInt64 inPacketOffset,
	SInt64* outDataByteOffset,
	AudioFileStreamSeekFlags* ioFlags)
{
	AudioFileStreamID stream = inAudioFileStream;
	if (!stream || !outDataByteOffset || !ioFlags)
		return kAudio_ParamError;
	// Refused from a callback like ParseBytes, though macOS allows it
	if (stream->busy)
		return kAudioFileStreamError_IllegalOperation;
	// GUESS: the error before the audio data is reached
	if (!stream->ready)
		return kAudioFileStreamError_DataUnavailable;

	const StreamInfo& info = stream->info;
	const double audioBytes = info.bytes > info.length ? info.bytes - info.length : 0;
	double offset = 0;
	// GUESS: macOS uses the table too
	if (info.hasToc && audioBytes && inPacketOffset > 0 && UInt64(inPacketOffset) < info.frames)
	{
		// The table gives, for each percent of the duration, the 256th of the bytes (the frame holding it
		// included) where that part starts.
		const double percent = 100.0 * inPacketOffset / info.frames;
		const int index = int(percent);
		const double low = info.toc[index];
		const double high = index < 99 ? info.toc[index + 1] : 256;
		offset = (low + (high - low) * (percent - index)) / 256 * info.bytes - info.length;
		offset = std::max(0.0, std::min(offset, audioBytes));
	}
	else
	{
		// ready is set by the first frame, so there is at least one to average. As on macOS, the headers count
		// except the first one's: 8 ADTS frames of 207 bytes make an average of 206.125.
		const double average = info.frames && audioBytes ? audioBytes / info.frames
			: double(stream->frameBytes - stream->first.headerLength) / stream->frameCount;
		offset = inPacketOffset * average;
		const double limit = double(INT64_MAX / 2);
		if (offset > limit || offset < -limit)
			return kAudioFileStreamError_InvalidPacketOffset; // GUESS
	}

	*outDataByteOffset = SInt64(offset);
	*ioFlags = kAudioFileStreamSeekFlag_OffsetIsEstimated;

	// The next bytes parsed are those at this offset. A frame starts exactly there only at offset 0.
	stream->pending.clear();
	stream->skip = 0;
	stream->trusted = !inPacketOffset;
	stream->delivered = false;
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
