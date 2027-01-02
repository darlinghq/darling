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

// Sound Manager channels (sampled sound only), played through an AudioUnit on the default output
// device. Each channel owns an output unit and a play list: a command that makes sound (a sound
// header, a wait) takes its place in it when it is queued, and the other commands that take their
// place in the sequence (callBackCmd, volumeCmd, flushCmd) become entries between them, so that the
// render callback of the output unit moves from one entry to the next without a gap and a callback
// is made when the sound before it has been played.
//
// The samples of a sound header stay in the program's memory and are read when they are played (Inside Macintosh: Sound has the
// program keep a sound that is playing locked in memory), so a program may go on writing into a buffer ahead of the place that
// is being played, or queue one buffer again and again and refill it. Compressed sounds are still decoded when they are queued.

#include <CarbonSound/Sound.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <CoreServices/CoreServices.h>
#include <CarbonCore/MacRecordHeap.h>
#include <CarbonCore/InterruptLevel.h>
#include <CarbonCore/MixedModeCallable.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <thread>
#include <vector>

namespace
{

// QUIRK: SndNewChannel fails with -2004 when the system has no default output device, before it
// looks at its other arguments (a bad synthesizer number fails the same way). The error has no
// name in the public headers. Not documented. Evidence: black-box observation on macOS 10.14.4, i386
// (tier 2), on a machine without an audio output device (the call does not exist in 64-bit
// processes), vd-upstream/mac-probes/v666-snd1.c and v666-snd2.c.
// Test: tests/src/sound_manager_channels.c
const OSErr kNoOutputDeviceErr = -2004;

// QUIRK: a classic program that asks for the null output gets a channel even when the system has no sound device. The Sound
// Manager of the classic Mac OS always had sound output, so the programs of that time do not expect SndNewChannel to fail
// with -2004 (the error that macOS gives without a device, see above) and some of them then wait for a sound to finish for
// ever. With the null output the channel runs as it would with a device that takes samples in real time and plays them to
// nobody: commands are taken at the pace of the channel's sample rate, so the status, callbacks and completion go on.
// Only a program that asks for it (the launcher of classic programs does) gets it; the null output is used only while the
// default output device is missing. The behaviour is the deliberate choice of the project's maintainer (not observed on
// macOS). Test: tests/src/sound_manager_null_output.c
std::atomic<bool> g_nullOutputWhenUnavailable{false};

enum class Kind
{
	Audio,    // samples to play
	Callback, // a callBackCmd waiting for the sound before it
	Volume,   // a volumeCmd waiting for the sound before it
	Flush,    // a flushCmd waiting for the sound before it
	Quiet     // a quietCmd waiting for the sound before it
};

// Plain samples where the program has them
struct Samples
{
	const uint8_t* data = nullptr;
	uint64_t frames = 0;
	unsigned channels = 1, bits = 8;
	OSType coding = 0;
};

// The left and right value of one frame of them
void readSample(const Samples& samples, uint64_t frame, float value[2]);

// Copies the program's memory, without faulting when some of it is no longer there: a sound may be disposed of while it is
// queued. Returns false if it could not all be read.
bool copyProgramMemory(void* to, const void* from, size_t length);

struct Item
{
	Kind kind = Kind::Audio;
	std::vector<float> frames; // interleaved left and right samples, unless they are read from `source`
	Samples source;            // the program's samples (source.data null: the sound is in `frames`)
	double start = 0, step = 1; // the frame of `source` of the item's first frame, and how far each further one moves on
	size_t sourceLength = 0;   // the item's frames when they are read from `source`
	size_t position = 0;       // frames already played
	SndCommand command = {};
	bool isSound = false;      // sampled sound (Kind::Audio is also the silence of a waitCmd)
	bool committed = false;    // its callBackCmd has been sent ahead: to the application this sound is over (see chainDue)

	size_t length() const { return source.data ? sourceLength : frames.size() / 2; }

	void readFrom(const Samples& samples, double from, double each)
	{
		source = samples;
		start = from;
		step = each;
		sourceLength = samples.frames > from ? std::max<size_t>(1, (size_t) ((samples.frames - from) / each + 0.5)) : 0;
	}

	// The item's frames `at` to `at` + `count`, interleaved left and right
	void read(size_t at, size_t count, float* out) const
	{
		if (!source.data)
		{
			std::copy_n(frames.begin() + (std::ptrdiff_t) (2 * at), 2 * count, out);
			return;
		}
		enum { kBlock = 4096 }; // no more than a pipe takes at once (see copyProgramMemory)
		uint8_t block[kBlock];
		const size_t frameBytes = source.channels * (source.bits / 8);
		uint64_t first = 0, held = 0; // the frames of the source that are in the block
		bool readable = false;

		for (size_t i = 0; i < count; i++)
		{
			const double where = start + (double) (at + i) * step;
			const uint64_t a = std::min<uint64_t>(source.frames - 1, (uint64_t) where);
			const uint64_t b = std::min<uint64_t>(source.frames - 1, a + 1);
			const float t = (float) (where - (double) a);
			float value[2] = { 0, 0 }, next[2] = { 0, 0 };

			if (a < first || b >= first + held)
			{
				first = a;
				held = std::min<uint64_t>(source.frames - a, kBlock / frameBytes);
				readable = copyProgramMemory(block, source.data + first * frameBytes, (size_t) held * frameBytes);
			}
			if (readable)
			{
				Samples copy = source;
				copy.data = block;
				readSample(copy, a - first, value);
				if (t > 0)
					readSample(copy, b - first, next);
			}
			out[2 * i] = t > 0 ? value[0] * (1 - t) + next[0] * t : value[0];
			out[2 * i + 1] = t > 0 ? value[1] * (1 - t) + next[1] * t : value[1];
		}
	}

	// Takes the samples now: what the program does with its memory from here on is not heard.
	void copySource()
	{
		if (!source.data)
			return;
		std::vector<float> copy(sourceLength * 2);
		read(0, sourceLength, copy.data());
		frames = std::move(copy);
		source = {};
	}
};

// The compressed sample formats that are played. The data is a sequence of packets of packetBytes bytes, one per channel in turn, each
// of which holds packetFrames samples of its channel; the frames that the Sound Manager counts (numFrames of a compressed header,
// dbNumFrames of a double buffer) are these packets (Inside Macintosh: Sound, "Compressed Sound Header"; GetCompressionInfo).
bool compressedLayout(OSType format, unsigned* packetBytes, unsigned* packetFrames)
{
	switch (format)
	{
		case kMACE3Compression: *packetBytes = 2; *packetFrames = 6; return true;
		case kMACE6Compression: *packetBytes = 1; *packetFrames = 6; return true;
		case kIMACompression: *packetBytes = 34; *packetFrames = 64; return true;
		case kULawCompression:
		case kALawCompression: *packetBytes = 1; *packetFrames = 1; return true;
		default: return false;
	}
}

// Expands compressed sound with AudioToolbox's AudioConverter, one converter for each channel, which keeps the state of the
// decoder from one call to the next (the buffers of a double-buffered sound are parts of one stream).
class CompressedStream
{
public:
	~CompressedStream()
	{
		for (AudioConverterRef converter : m_converters)
			if (converter)
				AudioConverterDispose(converter);
	}

	bool open(OSType format, unsigned channels, Float64 rate)
	{
		if (!compressedLayout(format, &m_packetBytes, &m_packetFrames) || channels < 1 || channels > 2 || rate < 1)
			return false;
		m_format = format;
		m_channels = channels;

		AudioStreamBasicDescription in = {}, out = {};
		in.mSampleRate = (UInt32) rate;
		in.mFormatID = format;
		in.mFramesPerPacket = m_packetFrames;
		in.mBytesPerPacket = m_packetBytes;
		in.mChannelsPerFrame = 1;
		out.mSampleRate = in.mSampleRate;
		out.mFormatID = kAudioFormatLinearPCM;
		out.mFormatFlags = kAudioFormatFlagsNativeEndian | kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked;
		out.mFramesPerPacket = 1;
		out.mBytesPerPacket = out.mBytesPerFrame = sizeof(int16_t);
		out.mChannelsPerFrame = 1;
		out.mBitsPerChannel = 16;
		for (unsigned c = 0; c < channels; c++)
			if (AudioConverterNew(&in, &out, &m_converters[c]) != noErr)
				return false;
		return true;
	}

	unsigned packetFrames() const { return m_packetFrames; }

	// Expands `packets` packets of each channel to interleaved left and right samples; what cannot be decoded is silence.
	void decode(const uint8_t* data, size_t packets, std::vector<float>* stereo)
	{
		const size_t frames = packets * m_packetFrames;
		stereo->assign(frames * 2, 0.0f);
		if (!frames)
			return;

		std::vector<uint8_t> channelData(packets * m_packetBytes);
		std::vector<int16_t> samples(frames);
		for (unsigned c = 0; c < m_channels; c++)
		{
			for (size_t i = 0; i < packets; i++)
				memcpy(&channelData[i * m_packetBytes], data + (i * m_channels + c) * m_packetBytes, m_packetBytes);

			// the decoder of IMA 4:1 takes one packet at a time
			Feed feed = { channelData.data(), channelData.size(), m_packetBytes,
				m_format == kIMACompression ? (size_t) m_packetBytes : channelData.size() };
			AudioBufferList list;
			UInt32 got = (UInt32) frames;
			list.mNumberBuffers = 1;
			list.mBuffers[0].mNumberChannels = 1;
			list.mBuffers[0].mDataByteSize = (UInt32) (frames * sizeof(int16_t));
			list.mBuffers[0].mData = samples.data();
			// the status says that the input has no more for now; `got` says what was decoded
			AudioConverterFillComplexBuffer(m_converters[c], feedPackets, &feed, &got, &list, nullptr);

			for (size_t i = 0; i < got && i < frames; i++)
			{
				const float value = samples[i] / 32768.0f;
				(*stereo)[2 * i + c] = value;
				if (m_channels == 1)
					(*stereo)[2 * i + 1] = value;
			}
		}
	}

private:
	struct Feed
	{
		const uint8_t* data;
		size_t bytes;
		unsigned packetBytes;
		size_t chunk;
	};

	static OSStatus feedPackets(AudioConverterRef, UInt32* packets, AudioBufferList* list, AudioStreamPacketDescription**, void* refCon)
	{
		Feed* feed = static_cast<Feed*>(refCon);
		const size_t bytes = std::min(feed->bytes, feed->chunk);

		if (!bytes)
		{
			// no more data for now: not the end of the stream
			*packets = 0;
			return 'nodt';
		}
		*packets = (UInt32) (bytes / feed->packetBytes);
		list->mNumberBuffers = 1;
		list->mBuffers[0].mNumberChannels = 1;
		list->mBuffers[0].mDataByteSize = (UInt32) bytes;
		list->mBuffers[0].mData = const_cast<uint8_t*>(feed->data);
		feed->data += bytes;
		feed->bytes -= bytes;
		return noErr;
	}

	AudioConverterRef m_converters[2] = {};
	OSType m_format = 0;
	unsigned m_channels = 0, m_packetBytes = 0, m_packetFrames = 0;
};

// A double-buffered sound (SndPlayDoubleBuffer): a copy of the application's header, the buffer that is playing and how far.
struct DoubleBuffering
{
	SndDoubleBufferHeader header;
	int current = 0;
	double position = 0; // frames of the current buffer already played, in the source's own rate
	double step = 1;     // source frames for one output frame
	std::unique_ptr<CompressedStream> compressed; // null: the buffers hold plain samples
	std::vector<float> decoded; // the current buffer of a compressed sound, left and right
	bool isDecoded = false;
	// Buffers shorter than what the device asks for at a time are read ahead of it (see takeBuffer)
	bool readAhead = false;
	std::deque<float> ahead;  // taken from the buffers and not rendered yet, left and right at the output's rate
	size_t slice = 1024;      // the frames the render callback asks for at a time
	unsigned depth = 1;       // the slices to read ahead: more than one once the device has asked for more at once
	size_t lastBuffer = 0;    // the frames of output of the buffer taken last
	bool ended = false;       // the buffer marked as the last one has been taken
	int priming = 3;          // renders that may still wait for the first slice to be there
	std::chrono::steady_clock::time_point nextTake; // buffers are taken at about the rate of the sound
};

struct Channel
{
	SndChannelPtr chan = nullptr;
	bool ownsChan = false;
	SndCallBackUPP callback = nullptr;

	std::mutex mutex; // protects everything below the next line
	std::condition_variable changed;
	std::deque<Item> items;
	std::deque<SndCommand> due; // callbacks to make
	bool chains = false;       // a sound has been queued from the channel's callback: the application plays one after another
	size_t slice = 1024;       // the frames the render callback asked for last
	unsigned chainDepth = 1;   // the slices to have queued for such a chain: more than one once the device has asked for more at once
	std::chrono::steady_clock::time_point nextChain; // its callbacks are sent ahead at about the rate of the sound
	std::unique_ptr<DoubleBuffering> doubleBuffering;
	std::deque<SndDoubleBufferPtr> doubleBackDue; // buffers whose double-back routine is to be called
	bool paused = false;
	bool pausedByRate = false; // paused is the doing of a rateCmd of 0, which belongs to the sound it stopped
	short amplitude = 255;     // ampCmd: 0 to 255, for the sound in progress and the next one
	uint32_t voice = 0;        // soundCmd: the sampled sound header the note commands play (0: none installed)
	double notePitch = 1;      // freqCmd: the factor the sound that is playing was pitched by
	Fixed rate = 0x00010000;   // the rate of the sampled sound of the channel, relative to 22254.5 Hz (getRateCmd, rateCmd)
	Fixed rateBeforePause = 0; // the rate a rateCmd of 0 stopped the sound at
	Fixed rateMultiplier = 0x00010000; // rateMultiplierCmd: the factor every sampled sound of the channel plays at
	bool disposing = false;
	float volumeLeft = 1, volumeRight = 1;
	Float64 outputRate = 44100;
	// when the render callback last handed samples to the device, and how long they last
	std::chrono::steady_clock::time_point renderedAt;
	std::chrono::steady_clock::duration renderedFor{};
	std::thread callbackThread;

	std::mutex unitMutex; // protects the unit and its state; taken before `mutex`
	AudioComponentInstance unit = nullptr;
	Float64 unitRate = 0;
	std::atomic<bool> started{false};
	// the null output: a thread that takes the samples at the channel's rate and plays them to nobody (see g_nullOutputWhenUnavailable)
	bool nullOutput = false;
	std::thread clockThread;
	std::atomic<bool> clockRunning{false};
};

// Never destroyed: sound channels are still disposed of by atexit() handlers and termination routines, which may run after
// the destructors of this library's statics.
std::mutex& g_channelsLock = *new std::mutex;
std::map<SndChannelPtr, std::shared_ptr<Channel>>& g_channels = *new std::map<SndChannelPtr, std::shared_ptr<Channel>>;

std::shared_ptr<Channel> findChannel(SndChannelPtr chan)
{
	std::lock_guard<std::mutex> lock(g_channelsLock);
	auto it = g_channels.find(chan);
	return it == g_channels.end() ? nullptr : it->second;
}

// The buffer flags are written by the application's double-back routine on another thread, and read here. A 68k application places its
// buffers at any even address, and a read-modify-write of a long that is not aligned to 4 bytes is an alignment fault on PowerPC (lwarx), so
// such a flags word is handled through its two aligned halves.
static inline bool flagsAligned(const SndDoubleBuffer* buffer)
{
	return ((uintptr_t) &buffer->dbFlags & 3) == 0;
}

// the halves of the word, most significant first, in the order they have in memory
static inline UInt16* flagsHigh(SndDoubleBuffer* buffer)
{
#ifdef __BIG_ENDIAN__
	return (UInt16*) &buffer->dbFlags;
#else
	return (UInt16*) &buffer->dbFlags + 1;
#endif
}

static inline UInt16* flagsLow(SndDoubleBuffer* buffer)
{
#ifdef __BIG_ENDIAN__
	return (UInt16*) &buffer->dbFlags + 1;
#else
	return (UInt16*) &buffer->dbFlags;
#endif
}

static inline SInt32* flagsAlignedPtr(SndDoubleBuffer* buffer)
{
	// SndDoubleBuffer uses mac68k (2-byte) alignment; callers check flagsAligned() first so dbFlags is 4-byte aligned.
	return static_cast<SInt32*>(__builtin_assume_aligned(&buffer->dbFlags, 4));
}

SInt32 loadFlags(SndDoubleBufferPtr buffer)
{
	if (flagsAligned(buffer))
		return __atomic_load_n(flagsAlignedPtr(buffer), __ATOMIC_ACQUIRE);
	UInt32 high = __atomic_load_n(flagsHigh(buffer), __ATOMIC_ACQUIRE);
	UInt32 low = __atomic_load_n(flagsLow(buffer), __ATOMIC_ACQUIRE);
	return (SInt32) (high << 16 | low);
}

// Clears the dbBufferReady bit (in the low half of the word)
static inline void clearBufferReady(SndDoubleBufferPtr buffer)
{
	if (flagsAligned(buffer))
		__atomic_and_fetch(flagsAlignedPtr(buffer), ~(SInt32) dbBufferReady, __ATOMIC_RELEASE);
	else
		__atomic_and_fetch(flagsLow(buffer), (UInt16) ~dbBufferReady, __ATOMIC_RELEASE);
}

// The left and right value of frame `at` of a buffer (of the decoded samples, for a compressed sound)
void readFrame(const DoubleBuffering& db, const uint8_t* data, size_t at, unsigned channels, unsigned bits, float value[2])
{
	if (db.compressed)
	{
		value[0] = db.decoded[2 * at];
		value[1] = db.decoded[2 * at + 1];
		return;
	}
	for (unsigned c = 0; c < channels; c++)
	{
		if (bits == 16)
		{
			const uint8_t* p = data + (at * channels + c) * 2;
			value[c] = (int16_t) ((p[0] << 8) | p[1]) / 32768.0f;
		}
		else
			value[c] = (data[at * channels + c] - 128) / 128.0f;
	}
	if (channels == 1)
		value[1] = value[0];
}

// The frames of output that a buffer of a double-buffered sound holds
size_t outputFrames(const DoubleBuffering& db, const SndDoubleBuffer* buffer)
{
	const SInt64 total = (SInt64) buffer->dbNumFrames * (db.compressed ? db.compressed->packetFrames() : 1);
	return total > 0 ? (size_t) (total / db.step) : 0;
}

// the channel whose callBackCmd routine this thread is running
thread_local Channel* t_callbackChannel = nullptr;

// The queue as the application knows it starts after the sounds whose callbacks have already been made.
std::deque<Item>::iterator firstUncommitted(Channel* ch)
{
	return std::find_if(ch->items.begin(), ch->items.end(), [](const Item& item) { return !item.committed; });
}

// Sounds whose callbacks are already made are over for the application: a command that stops what is playing stops them too,
// unless it comes from such a callback, which must not cut off the sound it was made for.
void dropCommitted(Channel* ch)
{
	if (t_callbackChannel != ch)
		ch->items.erase(ch->items.begin(), firstUncommitted(ch));
}

// quietCmd: the sound that is playing, as the application knows it, stops
void dropCurrent(Channel* ch)
{
	auto first = firstUncommitted(ch);
	if (first != ch->items.end() && first->kind == Kind::Audio)
		ch->items.erase(first);
	dropCommitted(ch);
}

// A sound shorter than what the device asks for at a time, with a callBackCmd behind it in which the next one is queued: the
// render callback would reach the end of the queue before the application's routine has run. Once the application has shown that
// it plays such a chain, the command is sent while there is still less than a slice (chainDepth of them) to be played before it.
// Returns the command's place in the queue, or end(). Called with ch->mutex held.
std::deque<Item>::iterator chainDue(Channel* ch)
{
	if (!ch->chains || ch->disposing || ch->paused || ch->doubleBuffering || !ch->due.empty())
		return ch->items.end();
	size_t remaining = 0, fresh = 0;
	for (auto it = ch->items.begin(); it != ch->items.end(); ++it)
	{
		if (it->kind == Kind::Audio)
		{
			remaining += it->length() - it->position;
			if (!it->committed)
				fresh += it->length();
		}
		else if (it->kind == Kind::Callback)
			// (also with nothing before it: a sound that ended with a request leaves its callBackCmd at the head)
			return fresh < ch->slice && remaining < ch->chainDepth * ch->slice ? it : ch->items.end();
		else if (it->kind != Kind::Volume)
			break;
	}
	return ch->items.end();
}

// Moves the callBackCmd that chainDue() found to the callbacks to make. Called with ch->mutex held.
void sendAhead(Channel* ch, std::deque<Item>::iterator callback, Float64 rate)
{
	size_t fresh = 0;
	for (auto it = ch->items.begin(); it != callback; ++it)
		if (it->kind == Kind::Audio && !it->committed)
		{
			it->committed = true;
			// to the application this sound is over, so it may write its next one into the same memory
			it->copySource();
			fresh += it->length();
		}
	ch->due.push_back(callback->command);
	ch->items.erase(callback);
	ch->nextChain = std::chrono::steady_clock::now()
		+ std::chrono::microseconds(std::max<long long>((long long) (0.6e6 * fresh / rate), 1000));
}

// The device asks for samples a slice at a time, and the application's two buffers may hold less than that: its double-back routine
// cannot run while the slice is put together. Such buffers are taken ahead of the device, as many as one slice needs; a device that
// asks for several slices in a row (a sound server may) makes that depth grow. Called with ch->mutex held: whether the next one is wanted.
bool wantsBuffer(Channel* ch)
{
	// none of a channel that is being disposed of: the application may free its buffers when that call returns
	if (ch->disposing || !ch->doubleBuffering || !ch->doubleBuffering->readAhead)
		return false;
	DoubleBuffering& db = *ch->doubleBuffering;
	return !db.ended && db.ahead.size() / 2 < db.depth * db.slice && (loadFlags(db.header.dbhBufferPtr[db.current]) & dbBufferReady);
}

// Copies the next buffer, which the application has marked ready, clears the flag and asks for the application's routine (on the callback
// thread) to fill it again. Called with ch->mutex held, when wantsBuffer() says so.
void takeBuffer(Channel* ch)
{
	DoubleBuffering& db = *ch->doubleBuffering;
	const unsigned channels = db.header.dbhNumChannels, bits = db.header.dbhSampleSize;
	SndDoubleBufferPtr buffer = db.header.dbhBufferPtr[db.current];
	const SInt32 flags = loadFlags(buffer);
	const SInt64 total = (SInt64) buffer->dbNumFrames * (db.compressed ? db.compressed->packetFrames() : 1);
	const uint8_t* data = (const uint8_t*) buffer->dbSoundData;

	if (db.compressed && total > 0)
		db.compressed->decode(data, buffer->dbNumFrames, &db.decoded);
	while (total > 0 && (size_t) db.position < (size_t) total)
	{
		float value[2];
		readFrame(db, data, (size_t) db.position, channels, bits, value);
		db.ahead.push_back(value[0]);
		db.ahead.push_back(value[1]);
		db.position += db.step;
	}
	db.position = total > 0 ? db.position - total : 0;
	db.lastBuffer = outputFrames(db, buffer);

	// Taken faster than the sound plays them (the slice is there with time to spare) but not at once: the routine is not called
	// in bursts. The times are a schedule, so that a wait that ends late is made up for. An empty buffer counts as a
	// millisecond, so that a routine that only ever marks such ones does not spin.
	const auto length = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
		std::chrono::duration<double>(std::max(0.6 * db.lastBuffer / ch->outputRate, 0.001)));
	db.nextTake += length;

	clearBufferReady(buffer);
	if (flags & dbLastBuffer)
		db.ended = true;
	else
		ch->doubleBackDue.push_back(buffer);
	db.current ^= 1;
}

// Plays the double-buffered sound into out; returns the frames produced. A buffer is played when the application has marked it ready; when
// it has been played the flag is cleared and the application's routine is asked (on the callback thread) to fill it again. A buffer that
// is not ready when its turn comes is waited for, with silence. Called with ch->mutex held.
UInt32 renderDoubleBuffering(Channel* ch, float* out, UInt32 frames)
{
	DoubleBuffering& db = *ch->doubleBuffering;
	const unsigned channels = db.header.dbhNumChannels, bits = db.header.dbhSampleSize;
	UInt32 produced = 0;

	db.slice = frames;
	if (db.readAhead)
	{
		if (db.priming && !db.ended && db.ahead.size() / 2 < frames)
			db.priming--;
		else
		{
			db.priming = 0;
			produced = std::min<size_t>(frames, db.ahead.size() / 2);
			for (UInt32 i = 0; i < produced; i++)
			{
				out[2 * i] = db.ahead[2 * i] * ch->volumeLeft;
				out[2 * i + 1] = db.ahead[2 * i + 1] * ch->volumeRight;
			}
			db.ahead.erase(db.ahead.begin(), db.ahead.begin() + 2 * produced);
			if (produced < frames && !db.ended)
				db.depth = std::min(db.depth + 1, 3u);
		}
		// the schedule of takes starts again with each request: time in which nothing was wanted is not made up for
		db.nextTake = std::max(db.nextTake, std::chrono::steady_clock::now());
		if (db.ended && db.ahead.empty())
			ch->doubleBuffering.reset();
		ch->changed.notify_all();
		return produced;
	}

	while (produced < frames)
	{
		SndDoubleBufferPtr buffer = db.header.dbhBufferPtr[db.current];
		const SInt32 flags = loadFlags(buffer);
		if (!(flags & dbBufferReady))
			break;

		// samples of a channel: a compressed buffer counts packets
		const SInt64 total = (SInt64) buffer->dbNumFrames * (db.compressed ? db.compressed->packetFrames() : 1);
		const size_t at = (size_t) db.position;
		if (total <= 0 || at >= (size_t) total)
		{
			// Played: the buffer is the application's again.
			clearBufferReady(buffer);
			if (flags & dbLastBuffer)
			{
				ch->doubleBuffering.reset();
				ch->changed.notify_all();
				break;
			}
			ch->doubleBackDue.push_back(buffer);
			ch->changed.notify_all();
			db.position = total > 0 ? db.position - total : 0;
			db.current ^= 1;
			db.isDecoded = false;
			continue;
		}

		const uint8_t* data = (const uint8_t*) buffer->dbSoundData;
		float value[2];
		if (db.compressed && !db.isDecoded)
		{
			db.compressed->decode(data, buffer->dbNumFrames, &db.decoded);
			db.isDecoded = true;
		}
		readFrame(db, data, at, channels, bits, value);
		out[2 * produced] = value[0] * ch->volumeLeft;
		out[2 * produced + 1] = value[1] * ch->volumeRight;
		produced++;
		db.position += db.step;
	}
	return produced;
}

void markQueueQuieted(Channel* ch);

// Notes that the render callback handed `frames` frames of sound to the device. Called with ch->mutex held.
void noteRendered(Channel* ch, UInt32 frames)
{
	if (!frames)
		return;
	ch->renderedAt = std::chrono::steady_clock::now();
	ch->renderedFor = std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(frames / ch->outputRate));
}

// How long samples take from the render callback to the loudspeaker: what the default output device reports, and one more of
// its IO cycles for the block that is being handed over.
std::chrono::steady_clock::duration deviceOutputDelay()
{
	AudioObjectPropertyAddress address = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	AudioObjectID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, &device) != noErr || device == kAudioObjectUnknown)
		return {};

	UInt32 latency = 0, cycle = 0;
	Float64 rate = 0;
	address = { kAudioDevicePropertyLatency, kAudioObjectPropertyScopeOutput, kAudioObjectPropertyElementMaster };
	size = sizeof(latency);
	if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &latency) != noErr)
		latency = 0;
	address.mSelector = kAudioDevicePropertyBufferFrameSize;
	size = sizeof(cycle);
	if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &cycle) != noErr)
		cycle = 0;
	address.mSelector = kAudioDevicePropertyNominalSampleRate;
	size = sizeof(rate);
	if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &rate) != noErr || rate <= 0)
		return {};
	return std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>((latency + cycle) / rate));
}

// When the last samples handed to the device have been heard. The render callback hands a sound over before it is heard, and
// stopping the output unit throws away what has not been played yet, so the unit of a channel that has nothing left to play
// runs on until this time. Called with ch->mutex held.
std::chrono::steady_clock::time_point heardBy(const Channel* ch, std::chrono::steady_clock::duration deviceDelay)
{
	return ch->renderedAt + ch->renderedFor + deviceDelay;
}

OSStatus renderCallback(void* refCon, AudioUnitRenderActionFlags* flags, const AudioTimeStamp*, UInt32, UInt32 frames, AudioBufferList* data)
{
	Channel* ch = (Channel*) refCon;
	float* out = (float*) data->mBuffers[0].mData;
	memset(out, 0, (size_t) frames * 2 * sizeof(float));

	std::lock_guard<std::mutex> lock(ch->mutex);
	UInt32 produced = 0;
	bool consumed = false;
	ch->slice = frames;

	if (ch->doubleBuffering && !ch->paused)
	{
		produced = renderDoubleBuffering(ch, out, frames);
		noteRendered(ch, produced);
		if (produced == 0 && flags)
			*flags |= kAudioUnitRenderAction_OutputIsSilence;
		return noErr;
	}

	while (!ch->paused && produced < frames && !ch->items.empty())
	{
		Item& item = ch->items.front();
		switch (item.kind)
		{
			case Kind::Audio:
			{
				const size_t total = item.length();
				const size_t n = std::min<size_t>(frames - produced, total - item.position);
				item.read(item.position, n, out + 2 * (size_t) produced);
				for (size_t i = 0; i < n; i++)
				{
					out[2 * (produced + i)] *= ch->volumeLeft * (ch->amplitude / 255.0f);
					out[2 * (produced + i) + 1] *= ch->volumeRight * (ch->amplitude / 255.0f);
				}
				produced += n;
				item.position += n;
				noteRendered(ch, produced);
				if (item.position >= total)
				{
					ch->items.pop_front();
					consumed = true;
				}
				break;
			}
			case Kind::Callback:
				// reached before it could be sent ahead: the device takes more at a time than one slice
				if (ch->chains && produced > 0 && produced < frames && ch->chainDepth < 3)
					ch->chainDepth++;
				ch->due.push_back(item.command);
				ch->items.pop_front();
				consumed = true;
				break;
			case Kind::Volume:
				ch->volumeLeft = std::min(1.0f, (item.command.param2 & 0xFFFF) / 256.0f);
				ch->volumeRight = std::min(1.0f, ((item.command.param2 >> 16) & 0xFFFF) / 256.0f);
				ch->items.pop_front();
				consumed = true;
				break;
			case Kind::Quiet:
				ch->items.pop_front();
				if (ch->items.empty())
					markQueueQuieted(ch);
				consumed = true;
				break;
			case Kind::Flush:
				ch->items.clear();
				consumed = true;
				break;
		}
	}

	if (produced == 0 && flags)
		*flags |= kAudioUnitRenderAction_OutputIsSilence;
	// (a chain's next callback may be due for what has just been played)
	if (consumed || (ch->chains && produced > 0))
		ch->changed.notify_all();
	return noErr;
}

// Whether the system has a default output device
bool defaultOutputDeviceExists()
{
	AudioObjectPropertyAddress address = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	AudioObjectID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	return AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, &device) == noErr && device != kAudioObjectUnknown;
}

// The thread of the null output: renders the channel into a buffer that nobody hears, one slice at a time, at the rate of real time.
void nullOutputLoop(Channel* ch, Float64 rate)
{
	const UInt32 frames = 512;
	std::vector<float> samples((size_t) frames * 2);
	AudioBufferList list = {};
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = 2;
	list.mBuffers[0].mDataByteSize = frames * 2 * sizeof(float);
	list.mBuffers[0].mData = samples.data();

	const long long sliceNs = (long long) (1e9 * frames / rate);
	struct timespec next;
	clock_gettime(CLOCK_MONOTONIC, &next);
	while (ch->clockRunning)
	{
		AudioUnitRenderActionFlags flags = 0;
		renderCallback(ch, &flags, nullptr, 0, frames, &list);
		next.tv_nsec += sliceNs;
		while (next.tv_nsec >= 1000000000L)
		{
			next.tv_nsec -= 1000000000L;
			next.tv_sec++;
		}
		struct timespec now;
		clock_gettime(CLOCK_MONOTONIC, &now);
		if (now.tv_sec > next.tv_sec || (now.tv_sec == next.tv_sec && now.tv_nsec > next.tv_nsec))
			next = now; // behind: do not try to catch up
		else
		{
			struct timespec wait = { next.tv_sec - now.tv_sec, next.tv_nsec - now.tv_nsec };
			if (wait.tv_nsec < 0)
			{
				wait.tv_nsec += 1000000000L;
				wait.tv_sec--;
			}
			nanosleep(&wait, nullptr);
		}
	}
}

void stopNullOutput(Channel* ch)
{
	if (ch->clockRunning.exchange(false) && ch->clockThread.joinable())
		ch->clockThread.join();
}

// Creates the output unit, or changes its sample rate. Called with unitMutex held.
bool prepareUnit(Channel* ch, Float64 rate)
{
	if (g_nullOutputWhenUnavailable && !ch->unit && !defaultOutputDeviceExists())
	{
		ch->nullOutput = true;
		ch->unitRate = rate;
		return true;
	}
	if (ch->nullOutput)
	{
		ch->unitRate = rate;
		return true;
	}
	if (ch->unit && ch->unitRate == rate)
		return true;

	if (ch->unit)
	{
		AudioOutputUnitStop(ch->unit);
		AudioUnitUninitialize(ch->unit);
		AudioComponentInstanceDispose(ch->unit);
		ch->unit = nullptr;
		ch->started = false;
	}

	AudioComponentDescription desc = {};
	desc.componentType = kAudioUnitType_Output;
	desc.componentSubType = kAudioUnitSubType_DefaultOutput;
	desc.componentManufacturer = kAudioUnitManufacturer_Apple;
	AudioComponent component = AudioComponentFindNext(nullptr, &desc);
	if (!component || AudioComponentInstanceNew(component, &ch->unit) != noErr)
	{
		ch->unit = nullptr;
		return false;
	}

	AURenderCallbackStruct render = { renderCallback, ch };
	AudioStreamBasicDescription format = {};
	format.mSampleRate = rate;
	format.mFormatID = kAudioFormatLinearPCM;
	format.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
	format.mBytesPerPacket = format.mBytesPerFrame = 2 * sizeof(float);
	format.mFramesPerPacket = 1;
	format.mChannelsPerFrame = 2;
	format.mBitsPerChannel = 32;

	if (AudioUnitSetProperty(ch->unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &render, sizeof(render)) != noErr
		|| AudioUnitSetProperty(ch->unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &format, sizeof(format)) != noErr
		|| AudioUnitInitialize(ch->unit) != noErr)
	{
		AudioComponentInstanceDispose(ch->unit);
		ch->unit = nullptr;
		return false;
	}

	ch->unitRate = rate;
	return true;
}

bool startOutput(Channel* ch)
{
	std::lock_guard<std::mutex> unitLock(ch->unitMutex);
	if (ch->started)
		return true;

	Float64 rate;
	{
		std::lock_guard<std::mutex> lock(ch->mutex);
		rate = ch->outputRate;
	}
	if (!prepareUnit(ch, rate))
		return false;
	if (ch->nullOutput)
	{
		ch->clockRunning = true;
		ch->clockThread = std::thread(nullOutputLoop, ch, rate);
		ch->started = true;
		return true;
	}
	if (AudioOutputUnitStart(ch->unit) != noErr)
		return false;

	ch->started = true;
	return true;
}

// Stops the output unit when nothing is left to play.
void stopOutputIfIdle(Channel* ch)
{
	std::lock_guard<std::mutex> unitLock(ch->unitMutex);
	if (!ch->started)
		return;

	{
		std::lock_guard<std::mutex> lock(ch->mutex);
		if (!ch->items.empty() || ch->doubleBuffering)
			return;
	}
	if (ch->nullOutput)
		stopNullOutput(ch);
	else
		AudioOutputUnitStop(ch->unit);
	ch->started = false;
}

OSErr submit(Channel* ch, const SndCommand& cmd, bool noWait, bool immediate);

// Stops and releases the output unit of a channel.
void releaseUnit(Channel* ch)
{
	std::lock_guard<std::mutex> unitLock(ch->unitMutex);
	stopNullOutput(ch);
	if (ch->unit)
	{
		AudioOutputUnitStop(ch->unit);
		AudioUnitUninitialize(ch->unit);
		AudioComponentInstanceDispose(ch->unit);
		ch->unit = nullptr;
		ch->started = false;
	}
}

// QUIRK: the command queue of a channel is the record's own queue array. Inside Macintosh: Sound documents the record (qLength, qHead,
// qTail, queue: "the sound commands pending for the sound channel", processed first in, first out) and calls the three indexes
// "used internally", but a program that keeps its sound going from a callback writes into that array itself: it moves qHead back
// one slot and stores a command there, so that it runs before what was queued. The indexes are read the way an independent
// implementation of the Sound Manager (the systemless emulator) uses them, which also fits that program: the queue is a ring of
// qLength commands; qTail is the slot where the next command goes, qHead the next one to run; qHead == qTail is an empty queue.
// SndDoCommand stores the command at qTail and moves qTail on; Darling takes commands into its play list at once, so qHead
// follows qTail, and after a callback the commands from qHead up to qTail are taken in order. Evidence: tier 1 for the
// record and its FIFO (IM:Sound, the Sound Manager chapter, pp. 2-13 and 2-99), tier 4 for the index convention (an independent
// emulator and the callback of a classic music program that does exactly this), not a black-box observation (the one Mac with
// this API here has no output device). Test: sound_manager_direct_queue, sound_manager_queue_record
void normalizeQueueIndexes(SndChannelPtr c)
{
	if (c->qLength <= 0 || c->qHead < 0 || c->qHead >= c->qLength || c->qTail < 0 || c->qTail >= c->qLength)
		c->qHead = c->qTail = 0;
}

// Stores a command at the tail of the record's queue, as a command that is waiting would be; the queue is empty again at once,
// as Darling's play list has the command.
void recordEnqueue(Channel* ch, const SndCommand& cmd)
{
	std::lock_guard<std::mutex> lock(ch->mutex);
	SndChannelPtr c = ch->chan;

	normalizeQueueIndexes(c);
	if (c->qLength <= 0)
		return;
	c->queue[c->qTail] = cmd;
	c->qTail = (short) ((c->qTail + 1) % c->qLength);
	c->qHead = c->qTail;
}

// QUIRK: once a queued quietCmd has been reached and nothing waits behind it, the record's qHead reads -1. Inside Macintosh:
// Sound calls the queue indexes "used internally" and does not say what they hold. Observed behaviour: -1 in qHead is the
// Sound Manager's mark of an empty command queue. A classic program queues a quietCmd with SndDoCommand and then reads the
// record until qHead is -1; with any other value (qHead equal to qTail included) it waits for ever. Evidence: tier 1,
// Apple's public sample code CarbonSndPlayDB (CarbonSndPlayDB.c, version 1.0.3) treats a qHead of -1 as an empty queue
// before it puts a command at the front of a channel's queue:
// https://developer.apple.com/library/archive/samplecode/CarbonSndPlayDB/Listings/CarbonSndPlayDB_c.html
// Darling marks only the queue a quietCmd has emptied; other drained queues keep qHead equal to qTail. The next command
// starts the queue again at slot 0 (normalizeQueueIndexes). Test: sound_manager_quiet_queue. Called with the channel's
// mutex held.
void markQueueQuieted(Channel* ch)
{
	ch->chan->qHead = -1;
}

// The commands a callback left in the record's queue (qHead up to qTail) are taken in order.
void takeDirectCommands(Channel* ch)
{
	SndChannelPtr c = ch->chan;

	normalizeQueueIndexes(c);
	while (c->qLength > 0 && c->qHead != c->qTail)
	{
		SndCommand cmd = c->queue[c->qHead];

		c->qHead = (short) ((c->qHead + 1) % c->qLength);
		submit(ch, cmd, true, false);
	}
}

void callbackLoop(std::shared_ptr<Channel> ch)
{
	std::unique_lock<std::mutex> lock(ch->mutex);
	for (;;)
	{
		const auto takeNow = [&] { return wantsBuffer(ch.get()) && std::chrono::steady_clock::now() >= ch->doubleBuffering->nextTake; };
		const auto chainNow = [&] { return std::chrono::steady_clock::now() >= ch->nextChain && chainDue(ch.get()) != ch->items.end(); };
		const auto work = [&] { return ch->disposing || !ch->due.empty() || !ch->doubleBackDue.empty() || takeNow() || chainNow()
			|| (ch->items.empty() && !ch->doubleBuffering && ch->started); };
		while (!work())
		{
			if (wantsBuffer(ch.get()))
				ch->changed.wait_until(lock, ch->doubleBuffering->nextTake);
			else if (chainDue(ch.get()) != ch->items.end())
				ch->changed.wait_until(lock, ch->nextChain);
			else
				ch->changed.wait(lock);
		}
		if (takeNow())
		{
			takeBuffer(ch.get());
			continue;
		}
		if (chainNow())
		{
			sendAhead(ch.get(), chainDue(ch.get()), ch->outputRate);
			continue;
		}

		if (!ch->doubleBackDue.empty() || !ch->due.empty())
		{
			// The application's routines run at interrupt level: one at a time in the process (InterruptLevel.h). The level is
			// taken without the channel's lock, and what is due is looked at only then: the channel may have been disposed of
			// while this thread waited.
			lock.unlock();
			_CarbonInterruptLevelEnter();
			lock.lock();
			if (!ch->doubleBackDue.empty())
			{
				SndDoubleBufferPtr buffer = ch->doubleBackDue.front();
				ch->doubleBackDue.pop_front();
				// The routine is the one of the header that was passed in; a sound that was replaced meanwhile does not call it.
				SndDoubleBackUPP doubleBack = ch->doubleBuffering ? ch->doubleBuffering->header.dbhDoubleBack : nullptr;
				lock.unlock();
				if (doubleBack)
					InvokeSndDoubleBackUPP(ch->chan, buffer, doubleBack);
			}
			else if (!ch->due.empty())
			{
				SndCommand cmd = ch->due.front();
				ch->due.pop_front();
				ch->changed.notify_all();
				lock.unlock();
				// the channel's callBack field is the program's to set, so the routine is read from it
				if (SndCallBackUPP callback = ch->chan->callBack)
				{
					t_callbackChannel = ch.get();
					InvokeSndCallBackUPP(ch->chan, &cmd, callback);
					takeDirectCommands(ch.get());
					t_callbackChannel = nullptr;
				}
			}
			else
				lock.unlock();
			_CarbonInterruptLevelLeave();
			lock.lock();
			continue;
		}
		if (ch->disposing)
			break;

		// nothing is left to play: the unit is stopped when what it was given has been heard, unless more comes before
		lock.unlock();
		const auto delay = deviceOutputDelay(); // not under the mutex that the render callback takes
		lock.lock();
		const auto until = heardBy(ch.get(), delay);
		if (ch->changed.wait_until(lock, until, [&] { return ch->disposing || !ch->due.empty() || !ch->doubleBackDue.empty()
			|| !ch->items.empty() || ch->doubleBuffering; }))
			continue;

		lock.unlock();
		stopOutputIfIdle(ch.get());
		lock.lock();
	}
}

// ---- Sound headers ---------------------------------------------------------------------------

// The sample formats of a compressed sound header that holds plain samples: unsigned 8-bit ('raw '), signed big-endian ('twos'), signed
// little-endian ('sowt'); a format of 0 or 'NONE' (kSoundNotCompressed) means unsigned 8-bit or signed
// big-endian 16-bit samples
enum
{
	kRawSampleFormat = 'raw ',
	kTwosSampleFormat = 'twos',
	kLittleEndianSampleFormat = 'sowt'
};

// What the sound header at `param2` of a sound command says about its samples (the samples themselves are not read).
struct SoundDescription
{
	uint64_t frames;
	unsigned channels, bits;
	const uint8_t* data;
	OSType coding;	// the sample format: 'raw ', 'twos', 'sowt' or a compressed one, 0 for that of a standard header
	uint64_t packets;	// of each channel, when the format is compressed (else 0)
	Float64 sourceRate;
};

// Reads the header fields of the sound header at `param2` and checks them. Standard headers hold unsigned 8-bit mono; extended
// headers 8-bit unsigned or 16-bit signed samples in one or two channels; compressed headers plain samples, or MACE 3:1 and
// 6:1, IMA 4:1, uLaw and aLaw. Other sample sizes and formats and sounds found through an offset into a resource are not supported.
OSErr describeSound(const SndCommand& cmd, SoundDescription* out)
{
#if __LP64__
	// The command's 32-bit parameter cannot hold the address of the header.
	return unimpErr;
#else
	if (cmd.cmd & dataOffsetFlag)
		return badFormat;
	if (cmd.param2 == 0)
		return paramErr;

	const SoundHeader* header = (const SoundHeader*) (intptr_t) cmd.param2;
	OSType coding = 0;
	uint64_t frames, packets = 0;
	unsigned channels, bits;
	const uint8_t* data;

	if (header->encode == stdSH)
	{
		frames = header->length;
		channels = 1;
		bits = 8;
		data = header->samplePtr ? (const uint8_t*) header->samplePtr : header->sampleArea;
	}
	else if (header->encode == extSH)
	{
		const ExtSoundHeader* ext = (const ExtSoundHeader*) header;
		frames = ext->numFrames;
		channels = ext->numChannels;
		bits = ext->sampleSize;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
		// The 16-bit samples are in the byte order of the processor. Inference from two observations on macOS 10.14.4 (i386): the Resource Manager
		// puts the samples of this header, and of no other, into that order, and GetCompressionInfo calls uncompressed 16-bit samples 'sowt'.
		// Test: sound_manager_resource_order
		if (bits == 16)
			coding = kLittleEndianSampleFormat;
#endif
		data = ext->samplePtr ? (const uint8_t*) ext->samplePtr : ext->sampleArea;
	}
	else if (header->encode == cmpSH)
	{
		// Inside Macintosh: Sound, "Compressed Sound Header": the compression IDs threeToOne and sixToOne name MACE; with
		// fixedCompression and variableCompression the format field names the coding. A header with notCompressed, or with
		// fixedCompression and a plain PCM format (which is how GetCompressionInfo describes 16-bit PCM), holds plain samples.
		const CmpSoundHeader* cmp = (const CmpSoundHeader*) header;
		channels = cmp->numChannels;
		bits = cmp->sampleSize;
		data = cmp->samplePtr ? (const uint8_t*) cmp->samplePtr : cmp->sampleArea;
		if (cmp->compressionID == threeToOne)
			coding = kMACE3Compression;
		else if (cmp->compressionID == sixToOne)
			coding = kMACE6Compression;
		else if (cmp->compressionID == notCompressed || cmp->compressionID == fixedCompression || cmp->compressionID == variableCompression)
			coding = cmp->format;
		else
			return badFormat;

		unsigned packetBytes, packetFrames;
		if (cmp->compressionID != notCompressed && compressedLayout(coding, &packetBytes, &packetFrames))
		{
			packets = cmp->numFrames;
			frames = packets * packetFrames;
		}
		else
		{
			if (cmp->compressionID == variableCompression || (cmp->compressionID == fixedCompression && coding == 0))
				return badFormat;
			frames = cmp->numFrames;
			if (coding == kSoundNotCompressed)
				coding = 0;
			if (coding != 0 && coding != kRawSampleFormat && coding != kTwosSampleFormat && coding != kLittleEndianSampleFormat)
				return badFormat;
		}
	}
	else
		return badFormat;

	// the sample size of compressed data does not say how it is stored
	if ((channels != 1 && channels != 2) || (!packets && bits != 8 && bits != 16) || header->sampleRate == 0)
		return badFormat;

	out->frames = frames;
	out->channels = channels;
	out->bits = bits;
	out->data = data;
	out->coding = coding;
	out->packets = packets;
	out->sourceRate = header->sampleRate / 65536.0;
	return noErr;
#endif
}

bool copyProgramMemory(void* to, const void* from, size_t length)
{
	// write() answers EFAULT for memory that is not mapped, where a plain copy would end the process
	static std::mutex& lock = *new std::mutex;
	static int ends[2] = { -1, -1 };
	std::lock_guard<std::mutex> guard(lock);

	if (ends[0] < 0)
	{
		if (pipe(ends) != 0)
			return false;
		fcntl(ends[0], F_SETFD, FD_CLOEXEC);
		fcntl(ends[1], F_SETFD, FD_CLOEXEC);
	}
	const ssize_t written = write(ends[1], from, length);
	if (written <= 0)
	{
		if (written < 0 && errno == EBADF)
			ends[0] = -1; // a program that closes every descriptor takes the pipe too: the next call opens another
		return false;
	}
	for (ssize_t done = 0; done < written;)
	{
		const ssize_t got = read(ends[0], (char*) to + done, (size_t) (written - done));
		if (got <= 0)
			return false;
		done += got;
	}
	return (size_t) written == length;
}

void readSample(const Samples& samples, uint64_t i, float value[2])
{
	const unsigned channels = samples.channels;
	const uint8_t* const data = samples.data;

	for (unsigned c = 0; c < channels && c < 2; c++)
	{
		if (samples.bits == 16)
		{
			const uint8_t* p = data + (i * channels + c) * 2;
			const int16_t sample = samples.coding == kLittleEndianSampleFormat ? (int16_t) ((p[1] << 8) | p[0]) : (int16_t) ((p[0] << 8) | p[1]);
			value[c] = sample / 32768.0f;
		}
		else if (samples.coding == kTwosSampleFormat)
			value[c] = (int8_t) data[i * channels + c] / 128.0f;
		else
			value[c] = (data[i * channels + c] - 128) / 128.0f;
	}
	if (channels == 1)
		value[1] = value[0];
}

// Takes the sound of the sound header at `cmd.param2`: plain samples stay where they are (`samples`), the compressed ones are
// decoded to interleaved stereo samples at the sound's own rate (`decoded`).
OSErr parseSound(const SndCommand& cmd, Float64* sourceRate, Samples* samples, std::vector<float>* decoded)
{
	SoundDescription sound;
	OSErr err = describeSound(cmd, &sound);
	if (err != noErr)
		return err;

	*sourceRate = sound.sourceRate;
	if (sound.packets)
	{
		CompressedStream stream;
		if (!stream.open(sound.coding, sound.channels, sound.sourceRate))
			return badFormat;
		stream.decode(sound.data, (size_t) sound.packets, decoded);
		return noErr;
	}
	*samples = { sound.data, sound.frames, sound.channels, sound.bits, sound.coding };
	return noErr;
}

std::vector<float> resample(const std::vector<float>& in, Float64 from, Float64 to)
{
	if (from == to || in.empty())
		return in;

	const size_t inFrames = in.size() / 2;
	const size_t outFrames = std::max<size_t>(1, (size_t) ((double) inFrames * to / from + 0.5));
	std::vector<float> out(outFrames * 2);
	for (size_t i = 0; i < outFrames; i++)
	{
		const double at = (double) i * from / to;
		const size_t a = std::min(inFrames - 1, (size_t) at);
		const size_t b = std::min(inFrames - 1, a + 1);
		const float t = (float) (at - (double) a);
		for (int c = 0; c < 2; c++)
			out[2 * i + c] = in[2 * a + c] * (1 - t) + in[2 * b + c] * t;
	}
	return out;
}

// Puts a sound that parseSound() took into an item, at `ratio` times the output's frames to one of its own
void setSound(Item* item, const Samples& samples, const std::vector<float>& decoded, Float64 from, Float64 to)
{
	if (samples.data)
		item->readFrom(samples, 0, from / to);
	else
		item->frames = resample(decoded, from, to);
}

// The rest of a sound that is playing goes on at another pitch: `from` / `to` times as fast as before
void repitch(Item* item, Float64 from, Float64 to)
{
	if (item->source.data)
		item->readFrom(item->source, item->start + (double) item->position * item->step, item->step * from / to);
	else
	{
		std::vector<float> rest(item->frames.begin() + (std::ptrdiff_t) std::min(item->frames.size(), 2 * item->position), item->frames.end());
		item->frames = resample(rest, from, to);
	}
	item->position = 0;
}

// ---- Commands --------------------------------------------------------------------------------

OSErr enqueue(Channel* ch, Item item, bool noWait, bool atFront)
{
	bool needStart = false;
	{
		std::unique_lock<std::mutex> lock(ch->mutex);

		if (!atFront)
		{
			while (!ch->disposing && ch->items.size() >= stdQLength)
			{
				// at interrupt level, as with noWait: room comes from the callback thread, which may be waiting for the level
				if (noWait || _CarbonInterruptLevelHeld())
					return queueFull;
				ch->changed.wait(lock);
			}
		}
		if (ch->disposing)
			return badChannel;

		// The pause of a rateCmd of 0 is the rate of the sound it stopped: a sound that takes its place, or one that is queued
		// when that sound is gone, plays at its own rate. A pause of pauseCmd is the channel's and stays.
		if (item.isSound && ch->pausedByRate
			&& (atFront || std::none_of(ch->items.begin(), ch->items.end(), [](const Item& queued) { return queued.isSound; })))
		{
			ch->paused = ch->pausedByRate = false;
			ch->rateBeforePause = 0;
			ch->changed.notify_all();
		}
		if (item.isSound && t_callbackChannel == ch)
			ch->chains = true;
		if (item.kind == Kind::Audio)
			needStart = true;
		else if (ch->items.empty() && !ch->paused)
		{
			// Nothing is playing for the command to wait for: act on it now.
			if (item.kind == Kind::Quiet)
				markQueueQuieted(ch);
			else if (item.kind == Kind::Callback)
				ch->due.push_back(item.command);
			else if (item.kind == Kind::Volume)
			{
				ch->volumeLeft = std::min(1.0f, (item.command.param2 & 0xFFFF) / 256.0f);
				ch->volumeRight = std::min(1.0f, ((item.command.param2 >> 16) & 0xFFFF) / 256.0f);
			}
			ch->changed.notify_all();
			return noErr;
		}

		if (atFront)
		{
			// An immediate sound replaces the one that is playing, with what was sent ahead unless it comes from such a callback.
			dropCommitted(ch);
			auto first = firstUncommitted(ch);
			if (first != ch->items.end() && first->kind == Kind::Audio)
				first = ch->items.erase(first);
			ch->items.insert(first, std::move(item));
		}
		else
			ch->items.push_back(std::move(item));
	}

	if (needStart && !startOutput(ch))
	{
		std::lock_guard<std::mutex> lock(ch->mutex);
		ch->items.clear();
		ch->changed.notify_all();
		return siDeviceBusyErr;
	}
	return noErr;
}

// The commands that change and read the pitch and the amplitude of a sampled sound are documented in Inside Macintosh: Sound ("Sound Command Numbers") but
// are not in the public header. How macOS answers them is not observed here; the behaviour below is the documented one.
enum { freqDurationCmd = 40, restCmd = 41, freqCmd = 42, ampCmd = 43, getAmpCmd = 45, rateCmd = 82, getRateCmd = 85 };

static uint32_t durationInHalfMilliseconds(SInt16 duration)
{
	return duration < 0 ? 32767u + (uint32_t) -(int32_t) duration : (uint16_t) duration;
}

OSErr submit(Channel* ch, const SndCommand& cmd, bool noWait, bool immediate)
{
	const unsigned base = cmd.cmd & ~(unsigned) dataOffsetFlag;

	switch (base)
	{
		case nullCmd:
		case syncCmd:
		case emptyCmd:
		case reInitCmd:
			return noErr;

		case quietCmd:
		{
			// A quiet command that waits its turn finds nothing playing.
			if (!immediate)
			{
				Item item;
				item.kind = Kind::Quiet;
				return enqueue(ch, std::move(item), noWait, false);
			}
			std::lock_guard<std::mutex> lock(ch->mutex);
			dropCurrent(ch);
			ch->doubleBuffering.reset();
			ch->doubleBackDue.clear();
			ch->changed.notify_all();
			return noErr;
		}

		case flushCmd:
		{
			if (immediate)
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				auto first = firstUncommitted(ch);
				if (first != ch->items.end() && first->kind == Kind::Audio)
					++first;
				ch->items.erase(first, ch->items.end());
				dropCommitted(ch);
				ch->changed.notify_all();
				return noErr;
			}
			Item item;
			item.kind = Kind::Flush;
			return enqueue(ch, std::move(item), noWait, false);
		}

		case pauseCmd:
		case resumeCmd:
		{
			std::lock_guard<std::mutex> lock(ch->mutex);
			ch->paused = base == pauseCmd;
			ch->pausedByRate = false;
			ch->changed.notify_all();
			return noErr;
		}

		case callBackCmd:
		{
			SndCommand queued = cmd;
			queued.cmd = callBackCmd;
			if (immediate)
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				ch->due.push_back(queued);
				ch->changed.notify_all();
				return noErr;
			}
			Item item;
			item.kind = Kind::Callback;
			item.command = queued;
			return enqueue(ch, std::move(item), noWait, false);
		}

		case volumeCmd:
		{
			if (immediate)
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				ch->volumeLeft = std::min(1.0f, (cmd.param2 & 0xFFFF) / 256.0f);
				ch->volumeRight = std::min(1.0f, ((cmd.param2 >> 16) & 0xFFFF) / 256.0f);
				return noErr;
			}
			Item item;
			item.kind = Kind::Volume;
			item.command = cmd;
			return enqueue(ch, std::move(item), noWait, false);
		}

		case restCmd:
		case waitCmd:
		{
			if (immediate)
				return noErr;
			Item item;
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				const Float64 rate = (ch->items.empty() && !ch->started) ? 44100 : ch->outputRate;
				ch->outputRate = rate;
				// param1 is the duration in half-milliseconds.
				item.frames.assign((size_t) ((double) durationInHalfMilliseconds(cmd.param1) * rate / 2000.0) * 2, 0.0f);
			}
			return enqueue(ch, std::move(item), noWait, false);
		}

		case freqDurationCmd:
		{
			// A timed note uses the installed sampled voice, its MIDI pitch, and the signed duration in half-milliseconds.
			// GUESS: a negative duration counts on above 32767 half-milliseconds, a base frequency of 0 means middle C (60),
			// and no voice or a note outside 0..127 gives unimpErr.
			uint32_t voice;
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				voice = ch->voice;
			}
			if (voice == 0 || cmd.param2 < 0 || cmd.param2 > 127)
				return unimpErr;
			const unsigned stored = ((const SoundHeader*) (uintptr_t) voice)->baseFrequency, base = stored != 0 ? stored : 60;
			const double pitch = std::pow(2.0, ((double) cmd.param2 - (double) base) / 12.0);
			SndCommand play = cmd;
			play.cmd = bufferCmd;
			play.param2 = (SInt32) voice;
			Float64 sourceRate = 0;
			Samples samples;
			std::vector<float> decoded;
			OSErr err = parseSound(play, &sourceRate, &samples, &decoded);
			if (err != noErr)
				return err;
			Item item;
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				if (ch->items.empty() && !ch->started)
					ch->outputRate = sourceRate;
				setSound(&item, samples, decoded, sourceRate * pitch, ch->outputRate);
				item.isSound = true;
				ch->notePitch = pitch;
				// The note lasts for the duration: a longer voice is cut off and a shorter one is followed by silence. Plain samples
				// are copied for that, as `source` has no silence after its end and repitch() would take it to its end again.
				const size_t length = (size_t) ((double) durationInHalfMilliseconds(cmd.param1) * ch->outputRate / 2000.0);
				item.sourceLength = std::min(item.sourceLength, length);
				item.copySource();
				item.frames.resize(length * 2, 0.0f);
			}
			return enqueue(ch, std::move(item), noWait, immediate);
		}

		case soundCmd:
		{
			// Inside Macintosh: Sound, "Sound Command Numbers": soundCmd installs a sampled sound as a voice of the channel, and does
			// not play it; the sound is played by the note commands (freqCmd and freqDurationCmd). The samples are read when
			// a note plays, not here: the program may build the header ahead of a note, and its sample memory is not yet its own.
			SoundDescription sound;
			OSErr err = describeSound(cmd, &sound);
			if (err == noErr)
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				ch->voice = (uint32_t) cmd.param2;
			}
			return err;
		}

		case freqCmd:
		{
			// Inside Macintosh: Sound, "Sound Command Numbers": freqCmd sets the pitch of a note, given in param2 as a MIDI note value (60
			// is middle C). With a sampled sound installed as the voice of the channel (soundCmd) and nothing playing, the voice starts to
			// play at that pitch; while a sound plays, the rest of it takes the new pitch. A sampled sound plays at its own rate at its
			// base frequency, and each semitone is a factor of the twelfth root of 2. The voice is played once (its loop is not repeated).
			// A channel without a sampled voice would play the square-wave synthesizer, which is not implemented, nor are the values of
			// param2 past 127.
			uint32_t voice;
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				voice = ch->voice;
			}
			if (voice == 0 || cmd.param2 < 0 || cmd.param2 > 127)
				return unimpErr;
			// GUESS: a header whose base frequency is 0 is taken as middle C, the value the documentation gives as the usual one
			const unsigned stored = ((const SoundHeader*) (uintptr_t) voice)->baseFrequency, base = stored != 0 ? stored : 60;
			const double pitch = std::pow(2.0, ((double) cmd.param2 - (double) base) / 12.0);
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				if (!ch->items.empty() && ch->items.front().kind == Kind::Audio)
				{
					if (pitch != ch->notePitch)
					{
						Item& front = ch->items.front();
						repitch(&front, pitch, ch->notePitch);
						ch->notePitch = pitch;
						ch->changed.notify_all();
					}
					return noErr;
				}
			}
			SndCommand play = cmd;
			play.cmd = bufferCmd;
			play.param2 = (SInt32) voice;
			Float64 sourceRate = 0;
			Samples samples;
			std::vector<float> decoded;
			OSErr err = parseSound(play, &sourceRate, &samples, &decoded);
			if (err != noErr)
				return err;
			Item item;
			{
				std::lock_guard<std::mutex> lock(ch->mutex);
				if (ch->items.empty() && !ch->started)
					ch->outputRate = sourceRate;
				setSound(&item, samples, decoded, sourceRate * pitch, ch->outputRate);
				item.isSound = true;
				ch->notePitch = pitch;
			}
			return enqueue(ch, std::move(item), noWait, immediate);
		}

		case bufferCmd:
		{
			Float64 sourceRate = 0;
			Samples samples;
			std::vector<float> decoded;
			OSErr err = parseSound(cmd, &sourceRate, &samples, &decoded);
			if (err != noErr)
				return err;

			Item item;
			{
				// While nothing is playing, the rate of the new sound becomes the rate of the output.
				std::lock_guard<std::mutex> lock(ch->mutex);
				if (ch->items.empty() && !ch->started)
					ch->outputRate = sourceRate;
				setSound(&item, samples, decoded, sourceRate * ((Float64) ch->rateMultiplier / 65536.0), ch->outputRate);
				item.isSound = true;
				ch->rate = (Fixed) (sourceRate / 22254.5454 * 65536.0 + 0.5);
			}
			return enqueue(ch, std::move(item), noWait, immediate);
		}

		case getRateCmd:
		{
#if __LP64__
			return unimpErr;
#else
			// the current rate of the channel's sampled sound goes to the Fixed that param2 points at (Inside Macintosh: Sound, "Using
			// Sound Commands to Change the Pitch")
			if (cmd.param2 == 0)
				return paramErr;
			std::lock_guard<std::mutex> lock(ch->mutex);
			*(Fixed*) (uintptr_t) cmd.param2 = ch->rate;
			return noErr;
#endif
		}

		case rateCmd:
		{
			// Sets the pitch of the sampled sound that is playing, to the rate in param2 (a Fixed relative to 22254.5 Hz): the part of the
			// sound that is left plays faster or slower, and a rate of 0 stops it until a rate is set again. It has no effect when
			// nothing is playing (the documented way to pause a sound).
			const Fixed wanted = (Fixed) cmd.param2;
			std::lock_guard<std::mutex> lock(ch->mutex);
			if (wanted == 0)
			{
				const bool playing = ch->doubleBuffering || (!ch->items.empty() && ch->items.front().isSound);
				if (playing && !ch->paused && ch->rate != 0)
				{
					ch->rateBeforePause = ch->rate;
					ch->rate = 0;
					ch->paused = ch->pausedByRate = true;
					ch->changed.notify_all();
				}
				return noErr;
			}
			const Fixed before = ch->rate != 0 ? ch->rate : ch->rateBeforePause;
			const bool audio = !ch->items.empty() && ch->items.front().kind == Kind::Audio;
			if ((!audio && !ch->doubleBuffering) || before == 0)
				return noErr;
			if (before != wanted && audio)
			{
				Item& front = ch->items.front();
				repitch(&front, (Float64) wanted, (Float64) before);
			}
			ch->rate = wanted;
			ch->rateBeforePause = 0;
			ch->paused = ch->pausedByRate = false;
			ch->changed.notify_all();
			return noErr;
		}

		case rateMultiplierCmd:
		{
			// Sound Manager 3.1 and later: param2 is a Fixed factor for the rate of every sampled sound the channel plays, the one in
			// progress and the next ones, on top of each sound's own rate (1.0 plays the sounds as they are, 2.0 an octave higher and
			// in half the time). The rest of the sound in progress takes the new factor at once.
			// GUESS: a factor that is not positive has no effect, and the command succeeds: the documentation names no meaning for
			// it, and programs that compute the factor (from a speed, say) pass 0 and stop when the command fails. Refusing it with
			// paramErr, the earlier guess, ended such a program.
			// Test: tests/src/sound_manager_rate_cmd.c
			const Fixed wanted = (Fixed) cmd.param2;
			if (wanted <= 0)
				return noErr;
			std::lock_guard<std::mutex> lock(ch->mutex);
			const Fixed before = ch->rateMultiplier;
			if (before != wanted && !ch->items.empty() && ch->items.front().kind == Kind::Audio)
			{
				Item& front = ch->items.front();
				repitch(&front, (Float64) wanted, (Float64) before);
				ch->changed.notify_all();
			}
			ch->rateMultiplier = wanted;
			return noErr;
		}

		case getRateMultiplierCmd:
		{
#if __LP64__
			return unimpErr;
#else
			// the factor rateMultiplierCmd set (1.0 until set) goes to the Fixed that param2 points at
			if (cmd.param2 == 0)
				return paramErr;
			std::lock_guard<std::mutex> lock(ch->mutex);
			*(Fixed*) (uintptr_t) cmd.param2 = ch->rateMultiplier;
			return noErr;
#endif
		}

		case ampCmd:
		{
			// Inside Macintosh: Sound, "Sound Command Numbers" and "Using Sound Commands to Change the Amplitude": the amplitude, 0 to 255, in param1,
			// for the sound in progress and, with none playing, for the next one
			std::lock_guard<std::mutex> lock(ch->mutex);
			ch->amplitude = (short) std::max<int>(0, std::min<int>(255, cmd.param1));
			return noErr;
		}

		case getAmpCmd:
		{
#if __LP64__
			return unimpErr;
#else
			if (cmd.param2 == 0)
				return paramErr;
			std::lock_guard<std::mutex> lock(ch->mutex);
			*(short*) (uintptr_t) cmd.param2 = ch->amplitude;
			return noErr;
#endif
		}

		default:
			return unimpErr;
	}
}

} // namespace

// ---- Public interface ------------------------------------------------------------------------

SndCallBackUPP NewSndCallBackUPP(SndCallBackProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeSndCallBackUPP(SndCallBackUPP userUPP)
{
	// A UPP is the routine itself; there is nothing to release.
}

void InvokeSndCallBackUPP(SndChannelPtr chan, SndCommand* cmd, SndCallBackUPP userUPP)
{
	// the callback is a program's UPP: a PowerPC program's is a transition vector (MixedModeCallable.h)
	_MixedModeCallableProc(userUPP)(chan, cmd);
}

SndDoubleBackUPP NewSndDoubleBackUPP(SndDoubleBackProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeSndDoubleBackUPP(SndDoubleBackUPP userUPP)
{
	// A UPP is the routine itself; there is nothing to release.
}

void InvokeSndDoubleBackUPP(SndChannelPtr inSP, SndDoubleBufferPtr inDoubleBufferPtr, SndDoubleBackUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(inSP, inDoubleBufferPtr);
}

SoundParamUPP NewSoundParamUPP(SoundParamProcPtr userRoutine) { return userRoutine; }
SoundConverterFillBufferDataUPP NewSoundConverterFillBufferDataUPP(SoundConverterFillBufferDataProcPtr userRoutine) { return userRoutine; }
SIInterruptUPP NewSIInterruptUPP(SIInterruptProcPtr userRoutine) { return userRoutine; }
SICompletionUPP NewSICompletionUPP(SICompletionProcPtr userRoutine) { return userRoutine; }

// A UPP is the routine itself; there is nothing to release.
void DisposeSoundParamUPP(SoundParamUPP userUPP) {}
void DisposeSoundConverterFillBufferDataUPP(SoundConverterFillBufferDataUPP userUPP) {}
void DisposeSIInterruptUPP(SIInterruptUPP userUPP) {}
void DisposeSICompletionUPP(SICompletionUPP userUPP) {}

// the routines are a program's UPPs: a PowerPC program's is a transition vector (MixedModeCallable.h)
Boolean InvokeSoundParamUPP(SoundParamBlockPtr* pb, SoundParamUPP userUPP) { return _MixedModeCallableProc(userUPP)(pb); }
Boolean InvokeSoundConverterFillBufferDataUPP(SoundComponentDataPtr* data, void* refCon, SoundConverterFillBufferDataUPP userUPP) { return _MixedModeCallableProc(userUPP)(data, refCon); }
void InvokeSIInterruptUPP(SPBPtr inParamPtr, Ptr dataBuffer, short peakAmplitude, long sampleSize, SIInterruptUPP userUPP) { _MixedModeCallableProc(userUPP)(inParamPtr, dataBuffer, peakAmplitude, sampleSize); }
void InvokeSICompletionUPP(SPBPtr inParamPtr, SICompletionUPP userUPP) { _MixedModeCallableProc(userUPP)(inParamPtr); }

// Asks for the null output (see g_nullOutputWhenUnavailable): the launcher of classic programs calls it before the program runs.
extern "C" __attribute__((visibility("default"))) void _SndSetNullOutputWhenUnavailable(int enable)
{
	g_nullOutputWhenUnavailable = enable != 0;
}

OSErr SndNewChannel(SndChannelPtr* chan, short synth, long init, SndCallBackUPP userRoutine)
{
	AudioObjectPropertyAddress address = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	AudioObjectID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	if ((AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, &device) != noErr || device == kAudioObjectUnknown)
		&& !g_nullOutputWhenUnavailable)
		return kNoOutputDeviceErr;

	if (!chan)
		return paramErr;
	// Only sampled sound is played; the square-wave and wave-table synthesizers are not available. 0 names no data type: the sound
	// played on the channel says it (Inside Macintosh: Sound, SndNewChannel).
	if (synth != sampledSynth && synth != 0)
		return notEnoughHardwareErr;

	std::shared_ptr<Channel> ch(new Channel);
	ch->callback = userRoutine;
	ch->ownsChan = *chan == nullptr;
	// a program that can address only the low part of memory gets the channel there (MacRecordHeap.h)
	ch->chan = ch->ownsChan ? (SndChannelPtr) _RecordNewPtr(sizeof(SndChannel)) : *chan;
	if (!ch->chan)
		return notEnoughHardwareErr;

	ch->chan->callBack = userRoutine;
	ch->chan->qLength = stdQLength;
	ch->chan->qHead = 0;
	ch->chan->qTail = 0;

	{
		std::lock_guard<std::mutex> unitLock(ch->unitMutex);
		if (!prepareUnit(ch.get(), ch->outputRate))
		{
			if (ch->ownsChan)
				_RecordDisposePtr(ch->chan);
			return kNoOutputDeviceErr;
		}
	}

	ch->callbackThread = std::thread(callbackLoop, ch);
	{
		std::lock_guard<std::mutex> lock(g_channelsLock);
		g_channels[ch->chan] = ch;
	}
	*chan = ch->chan;
	return noErr;
}

OSErr SndDisposeChannel(SndChannelPtr chan, Boolean quietNow)
{
	std::shared_ptr<Channel> ch = findChannel(chan);
	if (!ch)
		return badChannel;

	const bool ownThread = std::this_thread::get_id() == ch->callbackThread.get_id();
	// A routine at interrupt level cannot wait for this or another channel: its callback thread may be waiting for the level.
	const bool fromCallback = ownThread || _CarbonInterruptLevelHeld();
	bool cutShort = false; // a sound that was still to be played is thrown away
	{
		std::unique_lock<std::mutex> lock(ch->mutex);
		// GUESS: a double-buffered sound is stopped by disposing of its channel, never waited for: it only ends with a buffer that the
		// application marks as the last, and an application that does not would wait for ever.
		cutShort = ch->doubleBuffering != nullptr;
		ch->doubleBuffering.reset();
		ch->doubleBackDue.clear();
		// Disposed of by a callback that was sent ahead: the sound it belongs to plays out first.
		if (fromCallback)
			ch->changed.wait_for(lock, std::chrono::seconds(1), [&] { return ch->paused || ch->items.empty() || !ch->items.front().committed; });
		if (quietNow || fromCallback)
		{
			for (const Item& item : ch->items)
				cutShort = cutShort || (item.kind == Kind::Audio && item.position < item.length());
			ch->items.clear();
			ch->due.clear();
		}
		else
		{
			// Let what is queued play out, callbacks included.
			ch->paused = false;
			ch->changed.wait(lock, [&] { return ch->items.empty() && ch->due.empty(); });
		}
		ch->disposing = true;
		ch->changed.notify_all();
	}

	{
		std::lock_guard<std::mutex> lock(g_channelsLock);
		g_channels.erase(chan);
	}

	if (fromCallback)
		ch->callbackThread.detach();
	else
		ch->callbackThread.join();

	// A program disposes of the channel when its callback says that the sound is done, or waits here for that, while the end
	// of the sound is still on its way to the loudspeaker: the unit is then released, on a thread of its own, once that has
	// been heard. A sound that was still to be played is stopped at once.
	std::chrono::steady_clock::time_point until{};
	if (!cutShort)
	{
		const auto delay = deviceOutputDelay();
		std::lock_guard<std::mutex> lock(ch->mutex);
		until = heardBy(ch.get(), delay);
	}
	bool running;
	{
		std::lock_guard<std::mutex> unitLock(ch->unitMutex);
		running = ch->started && ch->unit;
	}
	if (running && until > std::chrono::steady_clock::now())
		std::thread([ch, until]
		{
			std::this_thread::sleep_until(until);
			releaseUnit(ch.get());
		}).detach();
	else
		releaseUnit(ch.get());

	if (ch->ownsChan)
		_RecordDisposePtr(ch->chan);
	return noErr;
}

OSErr SndDoCommand(SndChannelPtr chan, const SndCommand* cmd, Boolean noWait)
{
	std::shared_ptr<Channel> ch = findChannel(chan);
	if (!ch)
		return badChannel;
	if (!cmd)
		return paramErr;
	recordEnqueue(ch.get(), *cmd);
	return submit(ch.get(), *cmd, noWait, false);
}

OSErr SndDoImmediate(SndChannelPtr chan, const SndCommand* cmd)
{
	std::shared_ptr<Channel> ch = findChannel(chan);
	if (!ch)
		return badChannel;
	if (!cmd)
		return paramErr;
	return submit(ch.get(), *cmd, true, true);
}

// Plays the application's two buffers of samples, one after the other, as the sound of the channel: the first buffer first. Both buffers
// are expected to be filled and marked dbBufferReady by the caller. When a buffer has been played the Sound Manager clears its ready
// flag and calls the header's double-back routine with the channel and the buffer; the routine fills the buffer again and marks it ready,
// or marks it dbLastBuffer too when the sound ends with it. GUESS: the sound plays at once, replacing what the channel was playing, and
// the header is copied, so the application may reuse its own.
OSErr SndPlayDoubleBuffer(SndChannelPtr chan, SndDoubleBufferHeaderPtr theParams)
{
	std::shared_ptr<Channel> ch = findChannel(chan);
	if (!ch)
		return badChannel;
	if (!theParams || !theParams->dbhBufferPtr[0] || !theParams->dbhBufferPtr[1])
		return paramErr;
	// Samples of one or two channels: plain ones of unsigned 8 bits or signed 16 bits, or compressed ones
	if ((theParams->dbhNumChannels != 1 && theParams->dbhNumChannels != 2) || theParams->dbhSampleRate == 0)
		return badFormat;

	OSType format = 0;
	switch (theParams->dbhCompressionID)
	{
		case notCompressed:
			if (theParams->dbhSampleSize != 8 && theParams->dbhSampleSize != 16)
				return badFormat;
			break;
		case threeToOne:
			format = kMACE3Compression;
			break;
		case sixToOne:
			format = kMACE6Compression;
			break;
		case fixedCompression:
		case variableCompression:
			// the header is then a SndDoubleBufferHeader2, which names the format
			format = ((const SndDoubleBufferHeader2*) theParams)->dbhFormat;
			break;
		default:
			return badFormat;
	}

	std::unique_ptr<DoubleBuffering> db(new DoubleBuffering);
	db->header = *theParams;
	const Float64 sourceRate = theParams->dbhSampleRate / 65536.0;
	if (theParams->dbhCompressionID != notCompressed)
	{
		db->compressed.reset(new CompressedStream);
		if (!db->compressed->open(format, theParams->dbhNumChannels, sourceRate))
			return badFormat;
	}
	{
		std::lock_guard<std::mutex> lock(ch->mutex);
		ch->items.clear();
		ch->doubleBackDue.clear();
		if (!ch->started)
			ch->outputRate = sourceRate;
		db->step = sourceRate / ch->outputRate;
		DoubleBuffering& sound = *db;
		ch->doubleBuffering = std::move(db);
		sound.readAhead = outputFrames(sound, theParams->dbhBufferPtr[0]) < sound.slice;
		if (ch->pausedByRate)
		{
			ch->paused = ch->pausedByRate = false;
			ch->rateBeforePause = 0;
		}
		ch->changed.notify_all();
	}
	if (!startOutput(ch.get()))
	{
		std::lock_guard<std::mutex> lock(ch->mutex);
		ch->doubleBuffering.reset();
		ch->changed.notify_all();
		return siDeviceBusyErr;
	}
	return noErr;
}

OSErr SndChannelStatus(SndChannelPtr chan, short theLength, SCStatus* theStatus)
{
	std::shared_ptr<Channel> ch = findChannel(chan);
	if (!ch)
		return badChannel;
	if (!theStatus || theLength < 0)
		return paramErr;

	SCStatus status;
	memset(&status, 0, sizeof(status));
	{
		std::lock_guard<std::mutex> lock(ch->mutex);
		status.scChannelBusy = firstUncommitted(ch.get()) != ch->items.end() || !ch->due.empty() || ch->doubleBuffering;
		status.scChannelPaused = ch->paused;
	}
	memcpy(theStatus, &status, std::min<size_t>(theLength, sizeof(status)));
	return noErr;
}

#if !__LP64__

// The alert sound: Darling has no sound of the user's choice to play, so the alert is a short falling two-note beep,
// 8-bit mono at 22050 Hz, played on a channel of its own that a thread of the call disposes of when the sound is
// over. A beep that is asked for while one is still sounding is not played again (alerts do not pile up). A system
// with no output device has no beep, as on macOS. SysBeep's duration is not used.
void SysBeep(short duration)
{
	static std::atomic<bool> beeping(false);

	if (beeping.exchange(true))
		return;
	std::thread([]
	{
		const unsigned rate = 22050, frames = rate * 3 / 10;
		const size_t size = sizeof(SoundHeader) + frames;
		SoundHeader* header = static_cast<SoundHeader*>(calloc(1, size));
		SndChannelPtr channel = nullptr;

		if (!header)
		{
			beeping = false;
			return;
		}
		header->samplePtr = nullptr;
		header->length = frames;
		header->sampleRate = rate << 16;
		header->encode = stdSH;
		header->baseFrequency = 60;
		for (unsigned i = 0; i < frames; i++)
		{
			// two notes of 150 ms, 880 Hz and 660 Hz, each fading out
			double t = (i % (frames / 2)) / double(rate), frequency = i < frames / 2 ? 880.0 : 660.0;
			double level = 0.4 * (1.0 - double(i % (frames / 2)) / (frames / 2));
			header->sampleArea[i] = static_cast<UInt8>(128 + 127 * level * sin(2 * M_PI * frequency * t));
		}
		if (SndNewChannel(&channel, sampledSynth, initMono, nullptr) == noErr)
		{
			SndCommand command = { bufferCmd, 0, static_cast<SInt32>(reinterpret_cast<intptr_t>(header)) };

			if (SndDoCommand(channel, &command, false) == noErr)
				SndDisposeChannel(channel, false); // false: after the queued sound
			else
				SndDisposeChannel(channel, true);
		}
		free(header);
		beeping = false;
	}).detach();
}

#endif

#if !__LP64__

// ---- Sound Manager version, status, volumes, output information and SndPlay

namespace
{

// QUIRK: the Sound Manager reports version 3.8 (NumVersion: major revision 3, minor and bug fix revision 0x80, stage 0,
// non-release revision 0; the bytes 00 00 80 03 of a little-endian program), 100 as the CPU load limit, the
// number of its open channels and a CPU load of 0; the sound beep state is on (1) and the sound beep volume
// 0x01000100 (full on both sides) until set. Not documented. Evidence: black-box observation on macOS 10.14.4
// i386 (tier 2), vd-upstream/mac-probes/rl1203-host5/sn1.c.
// Test: tests/src/sound_manager_info.c

// Never destroyed: sound channels are still disposed of by atexit() handlers and termination routines, which may run after
// the destructors of this library's statics.
std::mutex& g_settingsLock = *new std::mutex;
short g_sysBeepState = 1;
long g_sysBeepVolume = 0x01000100;
long g_defaultOutputVolume = 0x01000100;
UInt32 g_hardwareVolume = 0x01000100;
short g_hardwareMute = 0;

bool haveOutputDevice(AudioObjectID* deviceOut)
{
	AudioObjectPropertyAddress address = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	AudioObjectID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, &device) != noErr || device == kAudioObjectUnknown)
		return false;
	if (deviceOut)
		*deviceOut = device;
	return true;
}

Float64 outputSampleRate(AudioObjectID device)
{
	Float64 rate = 0;
	AudioObjectPropertyAddress address = { kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
	UInt32 size = sizeof(rate);
	if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &rate) != noErr)
		rate = 0;
	if (rate <= 0)
		return 44100;
	return rate;
}

// A handle of rates, sizes or the like as the info of a SoundInfoList
OSErr infoList(const void* items, size_t itemSize, short count, void* infoPtr)
{
	Handle handle = NewHandle(itemSize * count);
	if (!handle)
		return MemError() ? MemError() : memFullErr;
	memcpy(*handle, items, itemSize * count);
	short* list = (short*) infoPtr; // struct SoundInfoList: short count; Handle infoHandle (2-byte packing)
	list[0] = count;
	memcpy(list + 1, &handle, sizeof(handle));
	return noErr;
}

} // namespace

NumVersion SndSoundManagerVersion(void)
{
	// The fields, not the bytes of one byte order: the ppc slice is big-endian, where the same bytes make another version
	NumVersion version;
	// QUIRK: Sound Manager 3.8 with a stage byte of 0, not the 0x80 of a final release (the NumVersion of MacTypes.h).
	// Evidence: black-box observation on Mac OS X 10.14.4, i386 (tier 2): the call returns 0x03800000.
	// Test: tests/src/sound_manager_info.c
	version.majorRev = 3;
	version.minorAndBugRev = 0x80;
	version.stage = 0;
	version.nonRelRev = 0;
	return version;
}

OSErr SndManagerStatus(short theLength, SMStatusPtr theStatus)
{
	if (!theStatus || theLength < 0)
		return paramErr;

	SMStatus status;
	{
		std::lock_guard<std::mutex> lock(g_channelsLock);
		status.smNumChannels = (short) g_channels.size();
	}
	status.smMaxCPULoad = 100;
	status.smCurCPULoad = 0;
	memcpy(theStatus, &status, std::min<size_t>(theLength, sizeof(status)));
	return noErr;
}

void SndGetSysBeepState(short* sysBeepState)
{
	std::lock_guard<std::mutex> lock(g_settingsLock);
	if (sysBeepState)
		*sysBeepState = g_sysBeepState;
}

OSErr SndSetSysBeepState(short sysBeepState)
{
	std::lock_guard<std::mutex> lock(g_settingsLock);
	g_sysBeepState = sysBeepState;
	return noErr;
}

// The level of the Sound Driver's GetSoundVol and SetSoundVol, 0 to 7; a program that never sets it finds the loudest (GUESS.tsv C65). A level
// outside the range is clamped to it. The host's own volume is not changed: it stays what the user set.
static short g_soundVol = 7;

void GetSoundVol(short* level)
{
	if (!level)
		return;
	std::lock_guard<std::mutex> lock(g_settingsLock);
	*level = g_soundVol;
}

void SetSoundVol(short level)
{
	std::lock_guard<std::mutex> lock(g_settingsLock);
	g_soundVol = level < 0 ? 0 : level > 7 ? 7 : level;
}

OSErr GetSysBeepVolume(long* level)
{
	if (!level)
		return paramErr;
	std::lock_guard<std::mutex> lock(g_settingsLock);
	*level = g_sysBeepVolume;
	return noErr;
}

OSErr SetSysBeepVolume(long level)
{
	std::lock_guard<std::mutex> lock(g_settingsLock);
	g_sysBeepVolume = level;
	return noErr;
}

// The default output volume is that of the output device: without one, the same error as SndNewChannel
OSErr GetDefaultOutputVolume(long* level)
{
	if (!level)
		return paramErr;
	*level = -1;
	if (!haveOutputDevice(nullptr))
		return kNoOutputDeviceErr;
	std::lock_guard<std::mutex> lock(g_settingsLock);
	*level = g_defaultOutputVolume;
	return noErr;
}

OSErr SetDefaultOutputVolume(long level)
{
	if (!haveOutputDevice(nullptr))
		return kNoOutputDeviceErr;
	std::lock_guard<std::mutex> lock(g_settingsLock);
	g_defaultOutputVolume = level;
	return noErr;
}

// The output device is the default one (NULL) or none: another component is not an instance of one.
OSErr GetSoundOutputInfo(Component outputDevice, OSType selector, void* infoPtr)
{
	AudioObjectID device;

	if (outputDevice || !haveOutputDevice(&device))
		return kNoOutputDeviceErr;
	if (!infoPtr)
		return paramErr;

	switch (selector)
	{
		case siSampleRate:
			*(UnsignedFixed*) infoPtr = (UnsignedFixed) (outputSampleRate(device) * 65536.0);
			return noErr;
		case siSampleSize:
			*(short*) infoPtr = 16;
			return noErr;
		case siNumberChannels:
			*(short*) infoPtr = 2;
			return noErr;
		case siHardwareVolume:
		{
			std::lock_guard<std::mutex> lock(g_settingsLock);
			*(UInt32*) infoPtr = g_hardwareVolume;
			return noErr;
		}
		case siHardwareMute:
		case siHardwareMuteNoPrefs:
		{
			std::lock_guard<std::mutex> lock(g_settingsLock);
			*(short*) infoPtr = g_hardwareMute;
			return noErr;
		}
		case siHardwareBusy:
		{
			std::lock_guard<std::mutex> lock(g_channelsLock);
			*(short*) infoPtr = g_channels.empty() ? 0 : 1;
			return noErr;
		}
		case siOutputDeviceName:
		{
			AudioObjectPropertyAddress address = { kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMaster };
			CFStringRef name = nullptr;
			UInt32 size = sizeof(name);
			unsigned char* name255 = (unsigned char*) infoPtr;
			name255[0] = 0;
			if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &name) == noErr && name)
			{
				CFIndex length = 0;
				CFStringGetBytes(name, CFRangeMake(0, CFStringGetLength(name)), kCFStringEncodingMacRoman, '?', false, name255 + 1, 255, &length);
				name255[0] = (unsigned char) length;
				CFRelease(name);
			}
			return noErr;
		}
		case siSampleRateAvailable:
		{
			UnsignedFixed rates[2] = { (UnsignedFixed) (44100 << 16), (UnsignedFixed) (48000 << 16) };
			return infoList(rates, sizeof(rates[0]), 2, infoPtr);
		}
		case siSampleSizeAvailable:
		{
			short sizes[1] = { 16 };
			return infoList(sizes, sizeof(sizes[0]), 1, infoPtr);
		}
		default:
			return siUnknownInfoType;
	}
}

OSErr SetSoundOutputInfo(Component outputDevice, OSType selector, const void* infoPtr)
{
	if (outputDevice || !haveOutputDevice(nullptr))
		return kNoOutputDeviceErr;
	if (!infoPtr)
		return paramErr;

	std::lock_guard<std::mutex> lock(g_settingsLock);
	switch (selector)
	{
		case siHardwareVolume:
			g_hardwareVolume = *(const UInt32*) infoPtr;
			return noErr;
		case siHardwareMute:
		case siHardwareMuteNoPrefs:
			g_hardwareMute = *(const short*) infoPtr;
			return noErr;
		default:
			return siUnknownInfoType;
	}
}

// The Sound Manager has no information of its own to give or take that applications can name.
OSErr SoundManagerGetInfo(OSType selector, void* infoPtr)
{
	return siUnknownInfoType;
}

OSErr SoundManagerSetInfo(OSType selector, const void* infoPtr)
{
	return siUnknownInfoType;
}

namespace
{

// The sound commands of an 'snd ' resource of format 1 or 2; the offsets of the data are relative to the resource.
struct SndCommandList
{
	const SndCommand* commands;
	short count;
};

bool findSndCommands(const UInt8* data, size_t size, SndCommandList* out, short* synth)
{
	if (size < 4)
		return false;
	size_t offset;

	// the resource is in the byte order of the processor, as the resource system leaves it in memory
	short nativeFormat = *(const short*) data;
	if (nativeFormat == 1)
	{
		short numModifiers = *(const short*) (data + 2);
		if (numModifiers < 0 || size < 4 + (size_t) numModifiers * 6 + 2)
			return false;
		if (synth)
			*synth = numModifiers > 0 ? *(const short*) (data + 4) : sampledSynth;
		offset = 4 + (size_t) numModifiers * 6;
	}
	else if (nativeFormat == 2)
	{
		if (synth)
			*synth = sampledSynth;
		offset = 4;
	}
	else
		return false;
	short numCommands = *(const short*) (data + offset);
	offset += 2;
	if (numCommands < 0 || size < offset + (size_t) numCommands * sizeof(SndCommand))
		return false;
	out->commands = (const SndCommand*) (data + offset);
	out->count = numCommands;
	return true;
}

} // namespace

OSErr GetSoundHeaderOffset(SndListHandle sndHandle, long* offset)
{
	if (!sndHandle || !*sndHandle || !offset)
		return paramErr;

	SndCommandList list;
	if (!findSndCommands((const UInt8*) *sndHandle, _RecordGetMMHandleSize((Handle) sndHandle), &list, nullptr))
		return badFormat;
	for (short i = 0; i < list.count; i++)
	{
		unsigned base = list.commands[i].cmd & ~(unsigned) dataOffsetFlag;
		if ((list.commands[i].cmd & dataOffsetFlag) && (base == soundCmd || base == bufferCmd))
		{
			*offset = list.commands[i].param2;
			return noErr;
		}
	}
	return resProblem;
}

OSErr SndPlay(SndChannelPtr chan, SndListHandle sndHandle, Boolean async)
{
	if (!sndHandle || !*sndHandle)
		return resProblem;

	SndCommandList list;
	short synth = sampledSynth;
	size_t size = _RecordGetMMHandleSize((Handle) sndHandle);
	if (!findSndCommands((const UInt8*) *sndHandle, size, &list, &synth))
		return badFormat;

	// without a channel the Sound Manager opens one for the call, and the call waits for the sound
	SndChannelPtr own = nullptr;
	if (!chan)
	{
		OSErr error = SndNewChannel(&own, synth, 0, nullptr);
		if (error != noErr)
			return error;
		chan = own;
		async = false;
	}

	// the resource is locked while its commands are queued
	SignedByte state = HGetState((Handle) sndHandle);
	HLock((Handle) sndHandle);
	const UInt8* base = (const UInt8*) *sndHandle;
	OSErr error = noErr;
	for (short i = 0; i < list.count && error == noErr; i++)
	{
		SndCommand command = list.commands[i];
		if (command.cmd & dataOffsetFlag)
		{
			command.cmd &= ~dataOffsetFlag;
			if (command.param2 < 0 || (size_t) command.param2 >= size)
			{
				error = badFormat;
				break;
			}
			command.param2 = (SInt32) (intptr_t) (base + command.param2);
		}
		error = SndDoCommand(chan, &command, true);
	}
	// SndPlay gives the handle back in the state it had, so what goes on after it returns is a copy
	if (async)
	{
		if (std::shared_ptr<Channel> ch = findChannel(chan))
		{
			std::lock_guard<std::mutex> lock(ch->mutex);
			for (Item& item : ch->items)
				item.copySource();
		}
	}
	HSetState((Handle) sndHandle, state);

	if (!async && error == noErr)
	{
		// wait until the sound has been played
		for (;;)
		{
			SCStatus status;
			if (SndChannelStatus(chan, sizeof(status), &status) != noErr || !status.scChannelBusy)
				break;
			usleep(5000);
		}
	}
	if (own)
		SndDisposeChannel(own, error != noErr);
	return error;
}

// ---- Channel information and sound preferences ----------------------------------------------

OSErr SndGetInfo(SndChannelPtr chan, OSType selector, void* infoPtr)
{
	std::shared_ptr<Channel> ch = findChannel(chan);
	if (!ch)
		return badChannel;
	if (!infoPtr)
		return paramErr;
	switch (selector)
	{
		case siVolume:
		{
			std::lock_guard<std::mutex> lock(ch->mutex);
			short* v = (short*) infoPtr;
			v[0] = (short) (ch->volumeLeft * 256.0f + 0.5f);
			v[1] = (short) (ch->volumeRight * 256.0f + 0.5f);
			return noErr;
		}
		// The format the channel's sound comes out in: that of the output device (Inside Macintosh: Sound, "Sound Input and
		// Output Information Selectors"). A channel with the null output has no device to ask.
		case siSampleRate:
		case siSampleSize:
		case siNumberChannels:
			if (!ch->nullOutput)
				return GetSoundOutputInfo(nullptr, selector, infoPtr);
			if (selector == siSampleRate)
				*(UnsignedFixed*) infoPtr = (UnsignedFixed) (ch->unitRate * 65536.0);
			else
				*(short*) infoPtr = selector == siSampleSize ? 16 : 2;
			return noErr;
	}
	return siUnknownInfoType;
}

OSErr SndSetInfo(SndChannelPtr chan, OSType selector, const void* infoPtr)
{
	std::shared_ptr<Channel> ch = findChannel(chan);
	if (!ch)
		return badChannel;
	if (!infoPtr)
		return paramErr;
	switch (selector)
	{
		case siVolume:
		{
			std::lock_guard<std::mutex> lock(ch->mutex);
			const short* v = (const short*) infoPtr;
			ch->volumeLeft = std::min(1.0f, std::max(0.0f, v[0] / 256.0f));
			ch->volumeRight = std::min(1.0f, std::max(0.0f, v[1] / 256.0f));
			return noErr;
		}
	}
	return siUnknownInfoType;
}

namespace
{
// Never destroyed: sound channels are still disposed of by atexit() handlers and termination routines, which may run after
// the destructors of this library's statics.
std::mutex& g_prefsLock = *new std::mutex;
std::map<std::pair<OSType, std::string>, std::vector<uint8_t>>& g_prefs = *new std::map<std::pair<OSType, std::string>, std::vector<uint8_t>>;
}

// The preferences live as long as the process.
OSErr SetSoundPreference(OSType theType, Str255 name, Handle settings)
{
	if (!name || name[0] == 0)
		return paramErr;
	long size = settings && *settings ? GetHandleSize(settings) : 0;
	std::lock_guard<std::mutex> lock(g_prefsLock);
	g_prefs[{ theType, std::string((const char*) name + 1, name[0]) }].assign(size ? (uint8_t*) *settings : nullptr, size ? (uint8_t*) *settings + size : nullptr);
	return noErr;
}

OSErr GetSoundPreference(OSType theType, Str255 name, Handle settings)
{
	if (!name || name[0] == 0 || !settings)
		return paramErr;
	std::lock_guard<std::mutex> lock(g_prefsLock);
	auto it = g_prefs.find({ theType, std::string((const char*) name + 1, name[0]) });
	if (it == g_prefs.end())
		return resNotFound;
	SetHandleSize(settings, it->second.size());
	if (MemError() != noErr)
		return MemError();
	memcpy(*settings, it->second.data(), it->second.size());
	return noErr;
}

#endif
