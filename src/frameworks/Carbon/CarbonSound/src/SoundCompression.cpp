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

// The Sound Manager routines that expand MACE 3:1 and 6:1 data to 8-bit offset binary samples: Exp1to3 and
// Exp1to6 (Inside Macintosh: Sound, "Sound Manager Reference"; the QuickTime developer documentation of the
// Sound Manager):
//
//   Exp1to3(inBuffer, outBuffer, cnt, inState, outState, numChannels, whichChannel)
//
// cnt is the number of packets of the chosen channel, a packet being 2 bytes for 3:1 and 1 byte for 6:1, and
// each packet expands to 6 samples of 1 byte. The packets of several channels are interleaved packet by packet
// and whichChannel (1 to numChannels) names the one to expand. A state block (128 bytes, StateBlock) holds the
// state of the expansion between calls: it is zeroed to start a stream, and inState and outState may be the
// same block; NULL for either one is allowed.
//
// Layering: the decoding is that of AudioToolbox's AudioConverter (kAudioFormatMACE3 / kAudioFormatMACE6).
//
// GUESS (Darling-specific, not the documented contract): the state of a decoder cannot be written into the 128 bytes
// of a state block, and the MACE algorithm is not specified in the public documentation. The AudioConverter of
// AudioToolbox does not resume a stream either: an input that has no more data ends it. A state block therefore holds
// a token and a position (the number of packets of the stream so far) naming a stream whose packets this process
// keeps, and each call decodes the kept packets and the new ones with a new converter and returns the samples of the
// new ones, which is exactly what continuing the decoder gives. The block can be used again after a later call
// (it resumes at its own position) and inState and outState may be the same block. A zeroed block, a block of
// another kind or process, or one whose stream was dropped starts a new stream with the initial state. The kept
// packets are limited (kMaxStreamBytes per stream, kMaxStreams streams, the oldest dropped first): past the limit the
// decoder starts with the packets that are left instead of from the beginning of the stream, and the first samples
// differ slightly. Calling with outState NULL ends the stream, because the next call cannot name it.
//
// Invalid arguments (NULL buffers, numChannels 0 or whichChannel outside 1 to numChannels) are not documented
// to fail, since the routines return nothing; they leave the output untouched.
//
// Comp3to1 and Comp6to1 are not provided: the host's FFmpeg has no MACE encoder.
// Test: tests/src/sound_manager_mace.c, tests/ppc-audio/ppc_sound_manager.c

#include <CarbonSound/Sound.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudioTypes.h>
#include <list>
#include <mutex>
#include <stdint.h>
#include <string.h>
#include <vector>

#if !__LP64__

namespace
{

const short kStateMagic = 0x4D43; // a block that was written by these routines

// Indexes into StateBlock::stateVar
enum { kMagic, kKind, kTokenHigh, kTokenLow, kPositionHigh, kPositionLow };

struct Stream
{
	uint32_t token;
	unsigned kind;               // 3 or 6
	uint32_t base;               // packets dropped from the front of bytes
	std::vector<uint8_t> bytes;  // packets of the stream, from base on
};

std::mutex g_lock;
std::list<Stream> g_streams; // most recently used first
uint32_t g_nextToken = 1;
const size_t kMaxStreams = 64;
const size_t kMaxStreamBytes = 1 << 20;

struct Feed
{
	const uint8_t* data;
	UInt32 bytes;
	UInt32 packetBytes;
	bool given;
};

OSStatus feedPackets(AudioConverterRef, UInt32* packets, AudioBufferList* list, AudioStreamPacketDescription**, void* refCon)
{
	Feed* feed = static_cast<Feed*>(refCon);

	if (feed->given)
	{
		*packets = 0;
		return noErr;
	}
	feed->given = true;
	*packets = feed->bytes / feed->packetBytes;
	list->mNumberBuffers = 1;
	list->mBuffers[0].mNumberChannels = 1;
	list->mBuffers[0].mDataByteSize = feed->bytes;
	list->mBuffers[0].mData = const_cast<uint8_t*>(feed->data);
	return noErr;
}

AudioConverterRef newConverter(unsigned kind)
{
	AudioStreamBasicDescription in = {}, out = {};
	AudioConverterRef converter = NULL;

	in.mSampleRate = 22254.5454;
	in.mFormatID = kind == 3 ? kAudioFormatMACE3 : kAudioFormatMACE6;
	in.mFramesPerPacket = 6;
	in.mBytesPerPacket = kind == 3 ? 2 : 1;
	in.mChannelsPerFrame = 1;
	out.mSampleRate = in.mSampleRate;
	out.mFormatID = kAudioFormatLinearPCM;
	out.mFormatFlags = kAudioFormatFlagsNativeEndian | kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked;
	out.mFramesPerPacket = 1;
	out.mBytesPerPacket = out.mBytesPerFrame = 2;
	out.mChannelsPerFrame = 1;
	out.mBitsPerChannel = 16;
	if (AudioConverterNew(&in, &out, &converter) != noErr)
		return NULL;
	return converter;
}

bool readState(const void* inState, unsigned kind, uint32_t& token, uint32_t& position)
{
	if (!inState)
		return false;
	const StateBlock* block = static_cast<const StateBlock*>(inState);
	if (block->stateVar[kMagic] != kStateMagic || block->stateVar[kKind] != (short) kind)
		return false;
	token = ((uint32_t) (uint16_t) block->stateVar[kTokenHigh] << 16) | (uint16_t) block->stateVar[kTokenLow];
	position = ((uint32_t) (uint16_t) block->stateVar[kPositionHigh] << 16) | (uint16_t) block->stateVar[kPositionLow];
	return true;
}

void writeState(void* outState, unsigned kind, uint32_t token, uint32_t position)
{
	StateBlock* block = static_cast<StateBlock*>(outState);
	memset(block, 0, sizeof(*block));
	block->stateVar[kMagic] = kStateMagic;
	block->stateVar[kKind] = (short) kind;
	block->stateVar[kTokenHigh] = (short) (token >> 16);
	block->stateVar[kTokenLow] = (short) (token & 0xffff);
	block->stateVar[kPositionHigh] = (short) (position >> 16);
	block->stateVar[kPositionLow] = (short) (position & 0xffff);
}

// Decodes packets (whole packets of kind) with a new converter: the 16-bit samples, empty on failure
std::vector<int16_t> decode(unsigned kind, const std::vector<uint8_t>& packets)
{
	const unsigned packetBytes = kind == 3 ? 2 : 1;
	std::vector<int16_t> samples(packets.size() / packetBytes * 6);
	AudioConverterRef converter = newConverter(kind);

	if (!converter)
		return std::vector<int16_t>();
	Feed feed = { packets.data(), (UInt32) packets.size(), packetBytes, false };
	AudioBufferList list;
	UInt32 frames = (UInt32) samples.size();
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = 1;
	list.mBuffers[0].mDataByteSize = frames * 2;
	list.mBuffers[0].mData = samples.data();
	AudioConverterFillComplexBuffer(converter, feedPackets, &feed, &frames, &list, NULL);
	AudioConverterDispose(converter);
	if (frames != samples.size())
		return std::vector<int16_t>();
	return samples;
}

void expand(unsigned kind, const void* inBuffer, void* outBuffer, unsigned long cnt, const void* inState, void* outState,
	unsigned long numChannels, unsigned long whichChannel)
{
	const unsigned packetBytes = kind == 3 ? 2 : 1;

	if (cnt == 0 || numChannels == 0 || whichChannel < 1 || whichChannel > numChannels || !inBuffer || !outBuffer)
		return;

	// The packets of the chosen channel
	std::vector<uint8_t> packets(cnt * packetBytes);
	const uint8_t* in = static_cast<const uint8_t*>(inBuffer);
	for (unsigned long i = 0; i < cnt; i++)
		memcpy(&packets[i * packetBytes], in + (i * numChannels + whichChannel - 1) * packetBytes, packetBytes);

	std::lock_guard<std::mutex> guard(g_lock);
	std::list<Stream>::iterator stream = g_streams.end();
	uint32_t token, position;

	// The stream of the incoming state, if the block's position is one the kept packets still reach
	if (readState(inState, kind, token, position))
	{
		for (std::list<Stream>::iterator it = g_streams.begin(); it != g_streams.end(); ++it)
			if (it->token == token && it->kind == kind && position >= it->base
				&& position - it->base <= it->bytes.size() / packetBytes)
			{
				stream = it;
				break;
			}
	}
	if (stream == g_streams.end())
	{
		g_streams.push_front(Stream { g_nextToken++, kind, 0, std::vector<uint8_t>() });
		if (g_nextToken == 0)
			g_nextToken = 1;
		stream = g_streams.begin();
		if (g_streams.size() > kMaxStreams)
			g_streams.pop_back();
		position = 0;
	}
	else if (stream != g_streams.begin())
		g_streams.splice(g_streams.begin(), g_streams, stream);

	// A block from earlier than the end of the kept packets resumes there
	stream->bytes.resize((position - stream->base) * packetBytes);
	stream->bytes.insert(stream->bytes.end(), packets.begin(), packets.end());

	std::vector<int16_t> samples = decode(kind, stream->bytes);
	if (samples.size() >= cnt * 6)
	{
		// The expanded samples are 8-bit offset binary: the upper byte of the 16-bit decode, unsigned
		uint8_t* out = static_cast<uint8_t*>(outBuffer);
		const int16_t* last = samples.data() + (samples.size() - cnt * 6);
		for (unsigned long i = 0; i < cnt * 6; i++)
			out[i] = (uint8_t) ((last[i] >> 8) + 128);
	}

	if (stream->bytes.size() > kMaxStreamBytes)
	{
		size_t drop = (stream->bytes.size() - kMaxStreamBytes) / packetBytes * packetBytes;
		stream->bytes.erase(stream->bytes.begin(), stream->bytes.begin() + drop);
		stream->base += drop / packetBytes;
	}
	if (outState)
		writeState(outState, kind, stream->token, stream->base + stream->bytes.size() / packetBytes);
	else
		g_streams.erase(stream);
}

} // namespace

void Exp1to3(const void* inBuffer, void* outBuffer, unsigned long cnt, const void* inState, void* outState,
	unsigned long numChannels, unsigned long whichChannel)
{
	expand(3, inBuffer, outBuffer, cnt, inState, outState, numChannels, whichChannel);
}

void Exp1to6(const void* inBuffer, void* outBuffer, unsigned long cnt, const void* inState, void* outState,
	unsigned long numChannels, unsigned long whichChannel)
{
	expand(6, inBuffer, outBuffer, cnt, inState, outState, numChannels, whichChannel);
}

#endif
