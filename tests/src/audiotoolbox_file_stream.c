// CFLAGS: -DDARLING=1 -framework AudioToolbox -framework CoreFoundation
// Copyright (C) 2026 Lubos Dolezel
//
// AudioFileStream on MP3 and ADTS AAC streams that the test builds itself (valid headers, arbitrary payload):
// whole, byte by byte and in odd pieces, after a tag or junk, over a discontinuity, after a seek, and on broken
// input. The checks outside DARLING follow what macOS 26.7.3 was seen to do:
// https://github.com/cristim/darling/actions/runs/51327658278
// Those under DARLING are Darling's own choices, or not known for macOS.
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_failures = 0;

static size_t g_piece, g_tag; // of the case that test_stream is at

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d (piece %zu, tag %zu): %s\n", __LINE__, g_piece, g_tag, #cond); \
	g_failures++; } } while (0)

enum { kFrames = 8, kMP3Length = 417, kAACLength = 207 };

struct result {
	unsigned char data[16384];
	UInt32 sizes[64], packets;
	size_t used;
	SInt64 firstStart; // of the first packet in its data
	AudioStreamBasicDescription format;
	SInt64 dataOffset;
	int ready;
	int close; // whether the property callback closes its own parser
	OSStatus nested;
};

static OSStatus get(AudioFileStreamID stream, AudioFileStreamPropertyID property, void* value, UInt32 size)
{
	return AudioFileStreamGetProperty(stream, property, &size, value);
}

static void on_property(void* user, AudioFileStreamID stream, AudioFileStreamPropertyID property, AudioFileStreamPropertyFlags* flags)
{
	struct result* r = user;
	CHECK(*flags == kAudioFileStreamPropertyFlag_PropertyIsCached);
	if (property != kAudioFileStreamProperty_ReadyToProducePackets)
		return;
	r->ready++;
	CHECK(get(stream, kAudioFileStreamProperty_DataFormat, &r->format, sizeof(r->format)) == noErr);
	CHECK(get(stream, kAudioFileStreamProperty_DataOffset, &r->dataOffset, sizeof(r->dataOffset)) == noErr);
	if (r->close)
		AudioFileStreamClose(stream);
}

static void on_packets(void* user, UInt32 bytes, UInt32 count, const void* data, AudioStreamPacketDescription* desc)
{
	struct result* r = user;
	if (!r->packets && count && desc)
		r->firstStart = desc[0].mStartOffset;
	for (UInt32 i = 0; i < count && desc; i++)
	{
		const UInt32 size = desc[i].mDataByteSize;
		CHECK(desc[i].mStartOffset >= 0 && desc[i].mStartOffset + size <= bytes);
		if (r->packets < 64 && r->used + size <= sizeof(r->data))
		{
			memcpy(r->data + r->used, (const char*) data + desc[i].mStartOffset, size);
			r->used += size;
			r->sizes[r->packets++] = size;
		}
	}
}

static void on_reentry(void* user, UInt32 bytes, UInt32 count, const void* data, AudioStreamPacketDescription* desc)
{
	struct result* r = user;
	(void) bytes;
	(void) count;
	(void) desc;
	r->nested = AudioFileStreamParseBytes(*(AudioFileStreamID*) r->data, 1, data, 0);
}

static AudioFileStreamID open_stream(struct result* r, AudioFileTypeID type)
{
	AudioFileStreamID stream = NULL;
	memset(r, 0, sizeof(*r));
	CHECK(AudioFileStreamOpen(r, on_property, on_packets, type, &stream) == noErr);
	return stream;
}

static OSStatus feed(AudioFileStreamID stream, const unsigned char* data, size_t size, size_t piece)
{
	OSStatus status = noErr;
	for (size_t at = 0; at < size && status == noErr; at += piece)
		status = AudioFileStreamParseBytes(stream, (UInt32) (size - at < piece ? size - at : piece), data + at, 0);
	return status;
}

// MPEG 1 layer III, 44.1 kHz stereo, 128 kbit/s
static size_t mp3_frame(unsigned char* p, int index)
{
	memset(p, index + 1, kMP3Length);
	memcpy(p, "\xff\xfb\x90\x00", 4);
	return kMP3Length;
}

// AAC LC, 44.1 kHz stereo, no CRC
static size_t adts_frame(unsigned char* p, int index)
{
	const unsigned char header[7] = { 0xff, 0xf1, 0x50, 0x80, kAACLength >> 3, (kAACLength & 7) << 5 | 0x1f, 0xfc };
	memset(p, index + 1, kAACLength);
	memcpy(p, header, sizeof(header));
	return kAACLength;
}

// Whether the packets are frames of the stream in order, from `first` on. A packet may or may not have its header.
static int packets_match(const struct result* r, UInt32 first, size_t (*frame)(unsigned char*, int), size_t header)
{
	size_t at = 0;
	for (UInt32 i = 0; i < r->packets; i++)
	{
		unsigned char expected[1024];
		const size_t length = frame(expected, first + i);
		const size_t skip = r->sizes[i] == length ? 0 : header;
		if (r->sizes[i] != length - skip || memcmp(r->data + at, expected + skip, length - skip) != 0)
			return 0;
		at += r->sizes[i];
	}
	return 1;
}

static void test_stream(AudioFileTypeID type, size_t (*frame)(unsigned char*, int), size_t header, size_t tag)
{
	static unsigned char data[8192];
	static struct result r;
	const size_t pieces[] = { sizeof(data), 1, 7, 100, 417, 1000 };
	const int aac = type == kAudioFileAAC_ADTSType;
	size_t size = 0;

	if (tag) // an ID3v2 tag whose contents look like frame headers
	{
		memset(data, 0xff, tag);
		memcpy(data, "ID3\3\0\0\0\0", 8);
		data[8] = (tag - 10) >> 7;
		data[9] = (tag - 10) & 0x7f;
		size = tag;
	}
	for (int i = 0; i < kFrames; i++)
		size += frame(data + size, i);

	for (size_t i = 0; i < sizeof(pieces) / sizeof(pieces[0]); i++)
	{
		AudioFileStreamID stream = open_stream(&r, type);
		g_piece = pieces[i];
		g_tag = tag;
		CHECK(feed(stream, data, size, pieces[i]) == noErr);
#ifdef DARLING
		const int lost = 0;
#else
		const int lost = tag >= pieces[i]; // inferred: macOS loses its place in a split tag
#endif
		if (!lost)
		{
			CHECK(r.ready == 1);
			CHECK(r.format.mSampleRate == 44100);
			CHECK(r.format.mFormatID == (aac ? kAudioFormatMPEG4AAC : kAudioFormatMPEGLayer3));
			CHECK(r.format.mFramesPerPacket == (aac ? 1024 : 1152));
			CHECK(r.format.mChannelsPerFrame == 2);
			CHECK(r.dataOffset == (SInt64) tag);
			// Byte by byte, macOS delivers only the first MP3 packet.
			CHECK(r.packets >= (pieces[i] == 1 && !aac ? 1u : kFrames - 1u) && packets_match(&r, 0, frame, header));
		}
		if (pieces[i] == sizeof(data))
			CHECK(r.firstStart == (SInt64) header);
#ifdef DARLING
		CHECK(r.packets == kFrames && r.used == kFrames * ((aac ? kAACLength : kMP3Length) - header));
#endif
		UInt32 unknown = 0;
		if (aac && !lost)
			CHECK(AudioFileStreamGetPropertyInfo(stream, kAudioFileStreamProperty_MagicCookieData, &unknown, NULL) == kAudioFileStreamError_ValueUnknown);
		CHECK(AudioFileStreamClose(stream) == noErr);
		g_piece = g_tag = 0;
	}
}

static void test_properties_and_seek(void)
{
	static unsigned char data[8192];
	static struct result r;
	size_t size = 0;
	UInt32 value = 0;
	AudioFileStreamSeekFlags flags = 0;
	SInt64 offset = -1;

	for (int i = 0; i < kFrames; i++)
		size += mp3_frame(data + size, i);

	AudioFileStreamID stream = open_stream(&r, kAudioFileMP3Type);
	CHECK(get(stream, kAudioFileStreamProperty_ReadyToProducePackets, &value, sizeof(value)) == noErr && value == 0);
	CHECK(AudioFileStreamGetPropertyInfo(stream, kAudioFileStreamProperty_FileFormat, &value, NULL) == noErr && value == 4);
	CHECK(get(stream, kAudioFileStreamProperty_FileFormat, &value, sizeof(value)) == kAudioFileStreamError_DataUnavailable);
	CHECK(AudioFileStreamGetPropertyInfo(stream, kAudioFileStreamProperty_DataFormat, &value, NULL) == kAudioFileStreamError_DataUnavailable);
	CHECK(feed(stream, data, size, size) == noErr);
	CHECK(AudioFileStreamGetPropertyInfo(stream, kAudioFileStreamProperty_FormatList, &value, NULL) == kAudioFileStreamError_ValueUnknown);
	CHECK(AudioFileStreamGetPropertyInfo(stream, kAudioFileStreamProperty_AudioDataPacketCount, &value, NULL) == kAudioFileStreamError_ValueUnknown);
	CHECK(get(stream, kAudioFileStreamProperty_ReadyToProducePackets, &value, sizeof(value)) == noErr && value == 1);
	CHECK(get(stream, kAudioFileStreamProperty_PacketSizeUpperBound, &value, sizeof(value)) == kAudioFileStreamError_ValueUnknown);
	CHECK(get(stream, kAudioFileStreamProperty_BitRate, &value, sizeof(value)) == noErr && value == 128000);
	unsigned char larger[64];
	CHECK(get(stream, kAudioFileStreamProperty_DataFormat, larger, 1) == kAudioFileStreamError_BadPropertySize);
	CHECK(get(stream, kAudioFileStreamProperty_DataFormat, larger, sizeof(larger)) == kAudioFileStreamError_BadPropertySize);
	CHECK(get(stream, 'zzzz', &value, sizeof(value)) == kAudioFileStreamError_UnsupportedProperty);
	CHECK(AudioFileStreamSetProperty(stream, kAudioFileStreamProperty_BitRate, sizeof(value), &value) == kAudioFileStreamError_UnsupportedProperty);

	CHECK(AudioFileStreamSeek(stream, -1, &offset, &flags) == noErr && offset == -kMP3Length);
	CHECK(AudioFileStreamSeek(stream, 100000, &offset, &flags) == noErr && offset == 100000 * kMP3Length);
	CHECK(AudioFileStreamSeek(stream, 3, &offset, &flags) == noErr);
	CHECK(offset == 3 * kMP3Length && flags == kAudioFileStreamSeekFlag_OffsetIsEstimated);
	r.packets = 0;
	r.used = 0;
	CHECK(AudioFileStreamParseBytes(stream, 500, data + 3 * kMP3Length, kAudioFileStreamParseFlag_Discontinuity) == noErr);
	CHECK(feed(stream, data + 3 * kMP3Length + 500, size - 3 * kMP3Length - 500, 100) == noErr);
	CHECK(r.packets >= kFrames - 4 && packets_match(&r, 3, mp3_frame, 0));
	CHECK(AudioFileStreamClose(stream) == noErr);

	// A discontinuity: half of the third frame, then the stream from the fifth on. No piece of the third comes out.
	stream = open_stream(&r, kAudioFileMP3Type);
	CHECK(feed(stream, data, 2 * kMP3Length + 200, 100) == noErr);
	CHECK(r.packets == 2 && packets_match(&r, 0, mp3_frame, 0));
	r.packets = 0;
	r.used = 0;
	CHECK(AudioFileStreamParseBytes(stream, (UInt32) (size - 4 * kMP3Length), data + 4 * kMP3Length, kAudioFileStreamParseFlag_Discontinuity) == noErr);
	CHECK(r.packets == kFrames - 4 && packets_match(&r, 4, mp3_frame, 0));
	CHECK(AudioFileStreamClose(stream) == noErr);

	// The same before the first packet: the partial first frame must not be glued to what follows.
	stream = open_stream(&r, kAudioFileMP3Type);
	CHECK(feed(stream, data, 200, 200) == noErr);
	CHECK(AudioFileStreamParseBytes(stream, (UInt32) (size - 4 * kMP3Length), data + 4 * kMP3Length, kAudioFileStreamParseFlag_Discontinuity) == noErr);
	CHECK(r.packets >= kFrames - 5 && packets_match(&r, 4, mp3_frame, 0));
	CHECK(AudioFileStreamClose(stream) == noErr);
}

#ifdef DARLING
static void test_darling_choices(void)
{
	static unsigned char data[8192];
	static struct result r;
	AudioFileStreamID stream = NULL;
	UInt32 value = 0;
	AudioFileStreamSeekFlags flags = 0;
	UInt64 count = 0;
	SInt64 offset = 0;

	CHECK(AudioFileStreamOpen(&r, on_property, on_packets, kAudioFileWAVEType, &stream) == kAudioFileStreamError_UnsupportedFileType);
	CHECK(AudioFileStreamOpen(&r, on_property, on_packets, kAudioFileM4AType, &stream) == kAudioFileStreamError_UnsupportedFileType);

	// One ADTS frame in one call is enough, also under an MPEG audio hint.
	adts_frame(data, 0);
	stream = open_stream(&r, kAudioFileMP1Type);
	CHECK(AudioFileStreamParseBytes(stream, kAACLength, data, 0) == noErr && r.packets == 1);
	CHECK(get(stream, kAudioFileStreamProperty_BitRate, &value, sizeof(value)) == kAudioFileStreamError_ValueUnknown);
	CHECK(AudioFileStreamClose(stream) == noErr);

	// A Xing frame: 8 frames and the bytes of 9, half of them at the middle of the table.
	mp3_frame(data, 0);
	memset(data + 4, 0, kMP3Length - 4);
	memcpy(data + 36, "Xing\0\0\0\7\0\0\0\10\0\0\x0e\xa9", 16);
	for (int i = 0; i < 100; i++)
		data[52 + i] = i * 256 / 100;
	size_t size = kMP3Length;
	for (int i = 0; i < kFrames; i++)
		size += mp3_frame(data + size, i);
	stream = open_stream(&r, kAudioFileMP3Type);
	CHECK(feed(stream, data, size, 3) == noErr);
	CHECK(r.packets == kFrames && r.dataOffset == kMP3Length && packets_match(&r, 0, mp3_frame, 0));
	CHECK(get(stream, kAudioFileStreamProperty_AudioDataPacketCount, &count, sizeof(count)) == noErr && count == kFrames);
	CHECK(get(stream, kAudioFileStreamProperty_AudioDataByteCount, &count, sizeof(count)) == noErr && count == kFrames * kMP3Length);
	CHECK(AudioFileStreamSeek(stream, 4, &offset, &flags) == noErr && offset == 9 * kMP3Length / 2 - kMP3Length);
	CHECK(AudioFileStreamSeek(stream, kFrames, &offset, &flags) == noErr && offset == kFrames * kMP3Length);
	CHECK(AudioFileStreamSeek(stream, 0, &offset, &flags) == noErr && offset == 0 && flags == kAudioFileStreamSeekFlag_OffsetIsEstimated);
	CHECK(AudioFileStreamClose(stream) == noErr);

	// Junk in front; a partial last frame stays unreported.
	memset(data, 0x55, 1000);
	size = 1000;
	for (int i = 0; i < 3; i++)
		size += mp3_frame(data + size, i);
	stream = open_stream(&r, 0);
	CHECK(feed(stream, data, size - 1, 13) == noErr);
	CHECK(r.packets == 2 && r.dataOffset == 1000 && packets_match(&r, 0, mp3_frame, 0));
	CHECK(AudioFileStreamClose(stream) == noErr);

	// Callbacks that close or feed their own parser
	size = mp3_frame(data, 0);
	size += mp3_frame(data + size, 1);
	stream = open_stream(&r, 0);
	r.close = 1;
	CHECK(AudioFileStreamParseBytes(stream, (UInt32) size, data, 0) == noErr && r.packets == 0);
	CHECK(AudioFileStreamOpen(&r, NULL, on_reentry, 0, &stream) == noErr);
	memcpy(r.data, &stream, sizeof(stream));
	CHECK(AudioFileStreamParseBytes(stream, (UInt32) size, data, 0) == noErr && r.nested == kAudioFileStreamError_IllegalOperation);
	CHECK(AudioFileStreamClose(stream) == noErr);
}
#endif

// Broken input: no crash, and junk is skipped however much there is of it.
static void test_hostile(void)
{
	static struct result r;
	const size_t length = 300000;
	const unsigned char bad[][10] = {
		{ 'I', 'D', '3', 4, 0, 0x10, 0x7f, 0x7f, 0x7f, 0x7f }, // a tag of 256 MB
		{ 0xff, 0xf1, 0x50, 0x80, 0, 0x1f, 0xfc }, // an ADTS frame of no length
		{ 0xff, 0xf0, 0x50, 0x83, 0xff, 0xff, 0xfc }, // the longest one, with a CRC
		{ 0xff, 0xfd, 0xea, 0x00 }, // the longest MPEG 1 layer II frame, 1729 bytes
		{ 0xff, 0xe5, 0xea, 0x00 }, // the longest frame of all MPEG audio: 2.5, layer II, 2881 bytes
		{ 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff },
	};
	unsigned char* data = malloc(length);
	unsigned seed = 1;

	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
	{
		for (size_t size = 1; size <= sizeof(bad[i]); size++)
		{
			unsigned char* exact = malloc(size); // nothing to read past the end
			memcpy(exact, bad[i], size);
			AudioFileStreamID stream = open_stream(&r, kAudioFileMP3Type);
			feed(stream, exact, size, size);
			CHECK(r.packets == 0);
			AudioFileStreamClose(stream);
			free(exact);
		}
		for (size_t at = 0; at < length; at++)
			data[at] = bad[i][at % sizeof(bad[i])];
		AudioFileStreamID stream = open_stream(&r, kAudioFileMP3Type);
		feed(stream, data, length, 4093);
		AudioFileStreamClose(stream);
	}

	for (size_t at = 0; at < length; at++)
		data[at] = (seed = seed * 1103515245 + 12345) >> 16;
	AudioFileStreamID stream = open_stream(&r, kAudioFileMP3Type);
	feed(stream, data, length, length);
	AudioFileStreamClose(stream);

	memset(data, 0, length);
	stream = open_stream(&r, kAudioFileMP3Type);
	CHECK(feed(stream, data, length, 1000) == noErr);
	size_t size = 0;
	for (int i = 0; i < kFrames; i++)
		size += mp3_frame(data + size, i);
	CHECK(AudioFileStreamParseBytes(stream, (UInt32) size, data, 0) == noErr);
	CHECK(r.packets >= kFrames - 1);
	AudioFileStreamClose(stream);

	AudioFileStreamID* nowhere = NULL; // a literal NULL warns: the parameter is nonnull
	CHECK(AudioFileStreamOpen(&r, on_property, on_packets, 0, nowhere) == kAudio_ParamError);
	CHECK(AudioFileStreamParseBytes(NULL, 1, data, 0) == kAudio_ParamError);
	CHECK(AudioFileStreamClose(NULL) == kAudio_ParamError);
	free(data);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	test_stream(kAudioFileMP3Type, mp3_frame, 0, 0);
	test_stream(kAudioFileMP3Type, mp3_frame, 0, 300);
	test_stream(kAudioFileAAC_ADTSType, adts_frame, 7, 0);
	test_properties_and_seek();
	test_hostile();
#ifdef DARLING
	test_darling_choices();
#endif

	printf("%s (%d failures)\n", g_failures ? "FAIL" : "PASS", g_failures);
	return g_failures != 0;
}
