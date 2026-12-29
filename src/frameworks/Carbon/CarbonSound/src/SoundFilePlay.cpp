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

// The play-from-disk routines of the Sound Manager (SndStartFilePlay, SndPauseFilePlay, SndStopFilePlay), SndControl and
// SndAddModifier (Inside Macintosh: Sound, "Sound Manager").
//
// Layering: a file play is a feeder on top of the channel commands of SoundManager.cpp. The sound is read from the AIFF or
// AIFF-C file (or the 'snd ' resource) in pieces, each piece is turned into an extended sound header with plain samples and
// queued with a bufferCmd; pauseCmd, resumeCmd, flushCmd and quietCmd pause and stop it. The feeder runs on a thread of its
// own for an asynchronous play and on the caller's thread for a synchronous one.
//
// Sound data: integer PCM (AIFF, and AIFF-C 'NONE', 'twos', 'sowt', 'raw ', 'in24', 'in32') and MACE 3:1 and 6:1 (through
// Exp1to3 and Exp1to6). Other compression types fail with siInvalidCompression.
//
// Choices the documentation leaves open are in Classic/GUESS.tsv (SF101 to SF103).
// Test: tests/src/sound_manager_file_play.c

#include <CarbonSound/Sound.h>
#include <CarbonCore/InterruptLevel.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CoreServices/CoreServices.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <map>
#include <math.h>
#include <memory>
#include <mutex>
#include <stdint.h>
#include <string.h>
#include <thread>
#include <vector>

#if !__LP64__

namespace
{

// The size of the input buffer of a caller that passes 0; Inside Macintosh asks for at least 20480 bytes.
const long kDefaultBufferSize = 32768;

// The sound to be played: a file or a copy of a resource, and where its samples are.
struct Source
{
	short refNum = 0;              // 0: the sound is in `resource`
	std::vector<uint8_t> resource;
	OSType format = 0;
	unsigned channels = 0;
	unsigned bits = 0;             // of a PCM sample
	UnsignedFixed rate = 0;
	uint64_t dataOffset = 0;
	uint64_t packets = 0;          // sample frames, or MACE packets per channel
	unsigned framesPerPacket = 1;
	unsigned bytesPerPacket = 0;   // of all the channels together
};

struct Play
{
	SndChannelPtr chan = nullptr;
	Source source;
	uint64_t first = 0, last = 0;  // the sample frames to play: [first, last)
	uint8_t* appBuffer = nullptr;  // the caller's input buffer, or null
	long chunkBytes = 0;
	FilePlayCompletionUPP completion = nullptr;
	std::atomic<bool> stop{false};
	bool paused = false;           // under g_lock
	bool finished = false;         // under g_lock

	// feeder state
	uint64_t nextPacket = 0;
	uint8_t maceState[2][128] = {};
};

// Never destroyed: sound channels are still disposed of by atexit() handlers and termination routines, which may run after
// the destructors of this library's statics.
std::mutex& g_lock = *new std::mutex;
std::condition_variable& g_finished = *new std::condition_variable;
std::map<SndChannelPtr, std::shared_ptr<Play>>& g_plays = *new std::map<SndChannelPtr, std::shared_ptr<Play>>;

std::shared_ptr<Play> findPlay(SndChannelPtr chan)
{
	std::lock_guard<std::mutex> lock(g_lock);
	auto it = g_plays.find(chan);
	return it == g_plays.end() ? nullptr : it->second;
}

bool channelExists(SndChannelPtr chan)
{
	SCStatus status;
	return chan && SndChannelStatus(chan, sizeof(status), &status) == noErr;
}

uint32_t be32(const uint8_t* p) { return ((uint32_t) p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
unsigned be16(const uint8_t* p) { return (p[0] << 8) | p[1]; }

// The 80-bit IEEE extended number of a COMM chunk as a 16.16 unsigned fixed-point rate
UnsignedFixed rateFromExtended(const uint8_t* p)
{
	const int exponent = (int) (be16(p) & 0x7FFF) - 16383;
	const uint64_t mantissa = ((uint64_t) be32(p + 2) << 32) | be32(p + 6);
	const double rate = ldexp((double) mantissa, exponent - 63);
	if (!(rate >= 0) || rate >= 65536.0)
		return 0;
	return (UnsignedFixed) (rate * 65536.0);
}

bool isPlain(OSType format)
{
	return format == kSoundNotCompressed || format == 'twos' || format == 'sowt' || format == 'raw ' || format == 'in24'
		|| format == 'in32';
}

// Fills in the packet layout from format, channels and bits
OSErr setPacketLayout(Source* s)
{
	if (s->channels != 1 && s->channels != 2)
		return badFormat;
	if (s->format == kMACE3Compression || s->format == kMACE6Compression)
	{
		s->framesPerPacket = 6;
		s->bytesPerPacket = (s->format == kMACE3Compression ? 2 : 1) * s->channels;
	}
	else if (isPlain(s->format))
	{
		if (s->bits < 1 || s->bits > 32)
			return badFormat;
		s->framesPerPacket = 1;
		s->bytesPerPacket = (s->bits + 7) / 8 * s->channels;
	}
	else
		return siInvalidCompression;
	return s->rate ? noErr : badFormat;
}

bool readFile(short refNum, uint64_t offset, void* out, size_t length, size_t* got)
{
	ByteCount actual = 0;
	const OSErr error = FSReadFork(refNum, fsFromStart, (SInt64) offset, length, out, &actual);
	*got = actual;
	return error == noErr || error == eofErr;
}

// Walks the chunks of an AIFF or AIFF-C file (the COMM chunk may follow the sound data).
OSErr openAIFF(Source* s)
{
	uint8_t head[12];
	size_t got = 0;
	if (!readFile(s->refNum, 0, head, sizeof(head), &got) || got != sizeof(head) || memcmp(head, "FORM", 4) != 0
		|| (memcmp(head + 8, "AIFF", 4) != 0 && memcmp(head + 8, "AIFC", 4) != 0))
		return badFileFormat;
	const bool aifc = head[11] == 'C';
	const uint64_t end = 8 + (uint64_t) be32(head + 4);

	bool haveComm = false, haveData = false;
	uint64_t offset = 12, dataLength = 0, frames = 0;
	while (offset + 8 <= end && !(haveComm && haveData))
	{
		uint8_t chunk[8 + 22];
		if (!readFile(s->refNum, offset, chunk, sizeof(chunk), &got) || got < 8)
			break;
		const uint64_t length = be32(chunk + 4);
		if (memcmp(chunk, "COMM", 4) == 0)
		{
			if (length < (aifc ? 22u : 18u) || got < (aifc ? 30u : 26u))
				return badFileFormat;
			s->channels = be16(chunk + 8);
			frames = be32(chunk + 10);
			s->bits = be16(chunk + 14);
			s->rate = rateFromExtended(chunk + 16);
			s->format = aifc ? be32(chunk + 26) : (OSType) kSoundNotCompressed;
			haveComm = true;
		}
		else if (memcmp(chunk, "SSND", 4) == 0)
		{
			if (length < 8 || got < 16)
				return badFileFormat;
			const uint64_t skip = be32(chunk + 8);
			if (skip > length - 8)
				return badFileFormat;
			s->dataOffset = offset + 16 + skip;
			dataLength = length - 8 - skip;
			haveData = true;
		}
		offset += 8 + length + (length & 1);
	}
	if (!haveComm || (!haveData && frames != 0))
		return badFileFormat;

	OSErr error = setPacketLayout(s);
	if (error != noErr)
		return error;
	// a file that is shorter than its COMM chunk says plays as far as it goes
	s->packets = std::min<uint64_t>(frames, dataLength / s->bytesPerPacket);
	return noErr;
}

OSErr openResource(Source* s, short resNum)
{
	Handle handle = GetResource('snd ', resNum);
	if (!handle)
		return resProblem;
	LoadResource(handle);
	if (!*handle)
		return resProblem;

	const SignedByte state = HGetState(handle);
	HLock(handle);
	SoundComponentData info;
	unsigned long frames = 0, offset = 0;
	bool nativeSamples = false;
	OSErr error = ParseSndHeader((SndListHandle) handle, &info, &frames, &offset);
	if (error == noErr)
	{
		const size_t size = GetHandleSize(handle);
		s->resource.assign((const uint8_t*) *handle, (const uint8_t*) *handle + size);
		// the samples of an extended sound header are in the byte order of the processor (see SoundHeaders.cpp), whatever ParseSndHeader calls them
		nativeSamples = offset >= 64 && offset <= size && s->resource[offset - 64 + 20] == extSH;
	}
	HSetState(handle, state);
	if (error != noErr)
		return badFormat;

	s->format = info.format;
	// an extended or standard header names its samples by their format in the header parsing of ParseSndHeader
	if (s->format == k8BitOffsetBinaryFormat)
		s->format = 'raw ';
	else if (s->format == k16BitBigEndianFormat)
		s->format = 'twos';
	else if (s->format == 0)
		s->format = info.sampleSize == 8 ? (OSType) 'raw ' : (OSType) 'twos';
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
	if (nativeSamples && info.sampleSize == 16)
		s->format = 'sowt';
#else
	(void) nativeSamples;
#endif
	s->channels = info.numChannels;
	s->bits = info.sampleSize;
	s->rate = info.sampleRate;
	s->dataOffset = offset;

	error = setPacketLayout(s);
	if (error != noErr)
		return error;
	const uint64_t available = offset < s->resource.size() ? (s->resource.size() - offset) / s->bytesPerPacket : 0;
	s->packets = std::min<uint64_t>(frames, available);
	return noErr;
}

// Reads the next piece of the sound and converts it to the samples of an extended sound header (8-bit offset binary or 16-bit
// in the byte order of the processor, interleaved). `out` holds only the frames that belong to the selection. False at the end of the sound.
bool nextChunk(Play& play, std::vector<uint8_t>& own, std::vector<uint8_t>& out, unsigned* outBits)
{
	const Source& s = play.source;
	const uint64_t endPacket = std::min<uint64_t>(s.packets, (play.last + s.framesPerPacket - 1) / s.framesPerPacket);
	if (play.nextPacket >= endPacket)
		return false;

	const uint64_t packets = std::min<uint64_t>(endPacket - play.nextPacket, play.chunkBytes / s.bytesPerPacket);
	size_t bytes = (size_t) packets * s.bytesPerPacket;
	const uint8_t* in;
	if (!s.refNum)
		in = s.resource.data() + s.dataOffset + play.nextPacket * s.bytesPerPacket;
	else
	{
		uint8_t* buffer = play.appBuffer;
		if (!buffer)
		{
			own.resize(bytes);
			buffer = own.data();
		}
		size_t got = 0;
		if (!readFile(s.refNum, s.dataOffset + play.nextPacket * s.bytesPerPacket, buffer, bytes, &got) || got < s.bytesPerPacket)
			return false;
		bytes = got - got % s.bytesPerPacket;
		in = buffer;
	}

	const size_t count = bytes / s.bytesPerPacket;
	const size_t frames = count * s.framesPerPacket;
	const uint64_t chunkStart = play.nextPacket * s.framesPerPacket;
	play.nextPacket += count;

	std::vector<uint8_t> samples;
	if (s.framesPerPacket == 6)
	{
		*outBits = 8;
		samples.resize(frames * s.channels);
		std::vector<uint8_t> one(frames);
		for (unsigned c = 0; c < s.channels; c++)
		{
			(s.format == kMACE3Compression ? Exp1to3 : Exp1to6)(in, one.data(), count, play.maceState[c], play.maceState[c], s.channels,
				c + 1);
			for (size_t i = 0; i < frames; i++)
				samples[i * s.channels + c] = one[i];
		}
	}
	else
	{
		// left-justified big-endian integers keep their top bytes
		const unsigned width = (s.bits + 7) / 8;
		const size_t total = frames * s.channels;
		*outBits = width == 1 ? 8 : 16;
		samples.resize(total * (*outBits / 8));
		for (size_t i = 0; i < total; i++)
		{
			const uint8_t* p = in + i * width;
			if (width == 1)
				samples[i] = s.format == 'raw ' ? p[0] : (uint8_t) (p[0] ^ 0x80);
			else
			{
				const bool little = s.format == 'sowt';
				const uint8_t high = little ? p[width - 1] : p[0], low = little ? p[width - 2] : p[1];
				const uint16_t sample = (uint16_t) (high << 8 | low);
				memcpy(&samples[2 * i], &sample, sizeof(sample));
			}
		}
	}

	const size_t frameBytes = s.channels * (*outBits / 8);
	const uint64_t from = std::max<uint64_t>(chunkStart, play.first);
	const uint64_t to = std::min<uint64_t>(chunkStart + frames, play.last);
	out.clear();
	if (from < to)
		out.assign(samples.begin() + (std::ptrdiff_t) ((from - chunkStart) * frameBytes),
			samples.begin() + (std::ptrdiff_t) ((to - chunkStart) * frameBytes));
	return true;
}

OSErr queueChunk(Play& play, std::vector<uint8_t>& samples, unsigned bits, Boolean noWait)
{
	ExtSoundHeader header;
	memset(&header, 0, sizeof(header));
	header.samplePtr = (Ptr) samples.data();
	header.numChannels = play.source.channels;
	header.sampleRate = play.source.rate;
	header.encode = extSH;
	header.baseFrequency = kMiddleC;
	header.numFrames = samples.size() / (play.source.channels * (bits / 8));
	header.sampleSize = bits;

	// the channel copies the samples before the call returns
	SndCommand command = { bufferCmd, 0, (SInt32) (intptr_t) &header };
	return SndDoCommand(play.chan, &command, noWait);
}

// Queues the first piece of the sound that has any samples, so that the errors of the channel are returned by SndStartFilePlay
OSErr queueFirst(Play& play)
{
	std::vector<uint8_t> own, samples;
	unsigned bits = 8;
	while (nextChunk(play, own, samples, &bits))
	{
		if (!samples.empty())
			return queueChunk(play, samples, bits, true);
	}
	return noErr;
}

// Feeds the rest of the sound, waits for it to be played and ends the file play
void run(std::shared_ptr<Play> play, bool callCompletion)
{
	std::vector<uint8_t> own, samples;
	unsigned bits = 8;
	bool gone = false;

	while (!play->stop && !gone && nextChunk(*play, own, samples, &bits))
	{
		// waits while the queue of the channel is full
		if (!samples.empty())
			gone = queueChunk(*play, samples, bits, false) != noErr;
	}
	while (!play->stop && !gone)
	{
		SCStatus status;
		if (SndChannelStatus(play->chan, sizeof(status), &status) != noErr)
			gone = true;
		else if (!status.scChannelBusy)
			break;
		else
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	{
		std::lock_guard<std::mutex> lock(g_lock);
		auto it = g_plays.find(play->chan);
		if (it != g_plays.end() && it->second == play)
			g_plays.erase(it);
		play->finished = true;
	}
	g_finished.notify_all();

	// Inside Macintosh: Sound, "Completion Routines": the routine runs when the sound has finished playing, not when
	// SndStopFilePlay stopped it. A channel that was disposed of is not passed to it.
	if (callCompletion && !play->stop && !gone && play->completion)
	{
		// the routine runs at interrupt level, as a channel's callbacks do (InterruptLevel.h)
		_CarbonInterruptLevelEnter();
		InvokeFilePlayCompletionUPP(play->chan, play->completion);
		_CarbonInterruptLevelLeave();
	}
}

// An 'snd ' resource or an AIFF file, and the sample frames of the selection
OSErr openPlay(Play& play, short fRefNum, short resNum, AudioSelectionPtr selection)
{
	Source& s = play.source;
	s.refNum = fRefNum;
	const OSErr error = fRefNum ? openAIFF(&s) : openResource(&s, resNum);
	if (error != noErr)
		return error;

	const uint64_t total = s.packets * s.framesPerPacket;
	play.first = 0;
	play.last = total;
	if (selection && (UInt32) selection->unitType != unitTypeNoSelection)
	{
		// the only unit of the public header is seconds, as 16.16 fixed-point numbers
		if (selection->unitType != unitTypeSeconds)
			return paramErr;
		const double rate = s.rate / 65536.0;
		play.first = std::min<uint64_t>(total, (uint64_t) (selection->selStart / 65536.0 * rate));
		play.last = std::min<uint64_t>(total, (uint64_t) (selection->selEnd / 65536.0 * rate));
		play.last = std::max(play.first, play.last);
	}
	// MACE is decoded from the start of the sound, plain samples are read from the selection on
	play.nextPacket = s.framesPerPacket == 1 ? play.first : 0;
	return noErr;
}

void command(SndChannelPtr chan, unsigned short cmd)
{
	const SndCommand c = { cmd, 0, 0 };
	SndDoImmediate(chan, &c);
}

} // namespace

FilePlayCompletionUPP NewFilePlayCompletionUPP(FilePlayCompletionProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeFilePlayCompletionUPP(FilePlayCompletionUPP userUPP)
{
	// A UPP is the routine itself; there is nothing to release.
}

void InvokeFilePlayCompletionUPP(SndChannelPtr chan, FilePlayCompletionUPP userUPP)
{
	// a PowerPC program's UPP is a transition vector (MixedModeCallable.h)
	_MixedModeCallableProc(userUPP)(chan);
}

OSErr SndStartFilePlay(SndChannelPtr chan, short fRefNum, short resNum, long bufferSize, void* theBuffer,
	AudioSelectionPtr theSelection, FilePlayCompletionUPP theCompletion, Boolean async)
{
	// only a channel of the application can play asynchronously
	if (!chan && async)
		return badChannel;
	if (chan && !channelExists(chan))
		return badChannel;
	if (chan && findPlay(chan))
		return channelBusy;

	std::shared_ptr<Play> play(new Play);
	OSErr error = openPlay(*play, fRefNum, resNum, theSelection);
	if (error != noErr)
		return error;

	// the input buffer is used as two halves: one read takes half of it
	const long size = bufferSize ? bufferSize : kDefaultBufferSize;
	play->chunkBytes = size / 2 - (size / 2) % (long) play->source.bytesPerPacket;
	if (size < 0 || play->chunkBytes <= 0)
		return buffersTooSmall;
	play->appBuffer = bufferSize ? (uint8_t*) theBuffer : nullptr;
	play->completion = theCompletion;

	SndChannelPtr own = nullptr;
	if (!chan)
	{
		error = SndNewChannel(&own, sampledSynth, 0, nullptr);
		if (error != noErr)
			return error;
		chan = own;
	}
	play->chan = chan;

	{
		std::lock_guard<std::mutex> lock(g_lock);
		if (!g_plays.emplace(chan, play).second)
			return channelBusy;
	}

	error = queueFirst(*play);
	if (error != noErr)
	{
		std::lock_guard<std::mutex> lock(g_lock);
		g_plays.erase(chan);
		play->finished = true;
	}
	else if (async)
		std::thread(run, play, true).detach();
	else
		run(play, false);
	g_finished.notify_all();

	if (own)
		SndDisposeChannel(own, true);
	return error;
}

OSErr SndPauseFilePlay(SndChannelPtr chan)
{
	if (!channelExists(chan))
		return badChannel;
	std::lock_guard<std::mutex> lock(g_lock);
	auto it = g_plays.find(chan);
	if (it == g_plays.end())
		return channelNotBusy;
	it->second->paused = !it->second->paused;
	command(chan, it->second->paused ? pauseCmd : resumeCmd);
	return noErr;
}

OSErr SndStopFilePlay(SndChannelPtr chan, Boolean quietNow)
{
	if (!channelExists(chan))
		return badChannel;
	std::shared_ptr<Play> play = findPlay(chan);
	if (!play)
		return noErr;

	std::unique_lock<std::mutex> lock(g_lock);
	if (!quietNow)
	{
		// wait for the sound to be played to its end; a paused play would never get there
		if (play->paused)
		{
			play->paused = false;
			command(chan, resumeCmd);
		}
		g_finished.wait(lock, [&] { return play->finished; });
		return noErr;
	}

	play->stop = true;
	while (!play->finished)
	{
		// the flush also frees a feeder that waits for room in the queue
		lock.unlock();
		command(chan, flushCmd);
		command(chan, quietCmd);
		lock.lock();
		g_finished.wait_for(lock, std::chrono::milliseconds(5), [&] { return play->finished; });
	}
	lock.unlock();
	command(chan, flushCmd);
	command(chan, quietCmd);
	if (play->paused)
		command(chan, resumeCmd);
	return noErr;
}

// Inside Macintosh: Sound, "SndControl" and "Sound Command Numbers": information about a data type, with or without a channel.
OSErr SndControl(short id, SndCommand* cmd)
{
	if (!cmd)
		return paramErr;
	switch (cmd->cmd)
	{
		case availableCmd:
			// only sampled sound is played (SndNewChannel)
			cmd->param1 = id == sampledSynth ? 1 : 0;
			return noErr;
		case versionCmd:
			// the major revision in the high word, the minor one in the low word
			cmd->param2 = id == sampledSynth ? 0x00030000 : 0;
			return noErr;
		default:
			// totalLoadCmd and loadCmd are not supported since Sound Manager 3.0
			return unimpErr;
	}
}

// Modifiers are obsolete. The one supported use is to set the data type of a channel by the ID of its synthesizer.
OSErr SndAddModifier(SndChannelPtr chan, void* modifier, short id, long init)
{
	if (!channelExists(chan))
		return badChannel;
	// there are no 'snth' resources to load
	return !modifier && id == sampledSynth ? noErr : resProblem;
}

#endif
