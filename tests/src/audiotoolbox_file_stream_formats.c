// CFLAGS: -DDARLING=1 -framework AudioToolbox -framework CoreFoundation
// Copyright (C) 2026 Lubos Dolezel
//
// The kinds of MPEG audio and ADTS frames AudioFileStream takes, a VBRI frame, a changed configuration, the
// discontinuity flag and the calls a packet callback may make. The checks outside DARLING pass on macOS 26.7.3 or
// follow what was seen there: https://github.com/cristim/darling/actions/runs/51327658278
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d (%s): %s\n", __LINE__, g_row, #cond); g_failures++; } } while (0)

static const char* g_row = "";

struct row {
	const char* name;
	unsigned char header[9];
	UInt32 headerLength, length; // headerLength: what is left out of a packet
	AudioFileTypeID type;
	AudioFormatID format;
	double rate;
	UInt32 channels, samples;
};

static const struct row kRows[] = {
	{ "MPEG 1 layer III, padded", { 0xff, 0xfb, 0x92, 0 }, 0, 418, kAudioFileMP3Type, kAudioFormatMPEGLayer3, 44100, 2, 1152 },
	{ "MPEG 2 layer III", { 0xff, 0xf3, 0x80, 0 }, 0, 208, kAudioFileMP3Type, kAudioFormatMPEGLayer3, 22050, 2, 576 },
	{ "MPEG 2.5 layer III, mono", { 0xff, 0xe3, 0x48, 0xc0 }, 0, 288, kAudioFileMP3Type, kAudioFormatMPEGLayer3, 8000, 1, 576 },
	{ "layer I, padded", { 0xff, 0xff, 0x4a, 0 }, 0, 196, kAudioFileMP1Type, kAudioFormatMPEGLayer1, 32000, 2, 384 },
	{ "layer II", { 0xff, 0xfd, 0xa4, 0 }, 0, 576, kAudioFileMP2Type, kAudioFormatMPEGLayer2, 48000, 2, 1152 },
	{ "ADTS with a CRC", { 0xff, 0xf0, 0x50, 0x80, 25, 0xff, 0xfc }, 9, 207, kAudioFileAAC_ADTSType, kAudioFormatMPEG4AAC, 44100, 2, 1024 },
	{ "ADTS, six channels", { 0xff, 0xf1, 0x51, 0x80, 25, 0xff, 0xfc }, 7, 207, kAudioFileAAC_ADTSType, kAudioFormatMPEG4AAC, 44100, 6, 1024 },
};

struct result {
	UInt32 packets, lastSize;
	AudioStreamBasicDescription format;
	AudioFileStreamID stream;
	int action; // what the packet callback does: 1 seeks, 2 closes
	OSStatus nested;
};

static void on_property(void* user, AudioFileStreamID stream, AudioFileStreamPropertyID property, AudioFileStreamPropertyFlags* flags)
{
	struct result* r = user;
	UInt32 size = sizeof(r->format);
	(void) flags;
	if (property == kAudioFileStreamProperty_ReadyToProducePackets)
		CHECK(AudioFileStreamGetProperty(stream, kAudioFileStreamProperty_DataFormat, &size, &r->format) == noErr);
}

static void on_packets(void* user, UInt32 bytes, UInt32 count, const void* data, AudioStreamPacketDescription* desc)
{
	struct result* r = user;
	(void) bytes;
	(void) data;
	r->packets += count;
	if (desc && count)
		r->lastSize = desc[count - 1].mDataByteSize;
	if (r->action == 1)
	{
		SInt64 offset;
		AudioFileStreamSeekFlags flags;
		r->nested = AudioFileStreamSeek(r->stream, 0, &offset, &flags);
	}
	else if (r->action == 2)
		r->nested = AudioFileStreamClose(r->stream);
}

static AudioFileStreamID open_stream(struct result* r, AudioFileTypeID type)
{
	memset(r, 0, sizeof(*r));
	CHECK(AudioFileStreamOpen(r, on_property, on_packets, type, &r->stream) == noErr);
	return r->stream;
}

// `count` frames of one kind, each with an empty payload
static size_t frames(unsigned char* p, const struct row* row, int count)
{
	for (int i = 0; i < count; i++)
	{
		memset(p + i * row->length, 0, row->length);
		memcpy(p + i * row->length, row->header, sizeof(row->header));
	}
	return (size_t) count * row->length;
}

static void test_rows(void)
{
	static unsigned char data[16384];
	static struct result r;

	for (size_t i = 0; i < sizeof(kRows) / sizeof(kRows[0]); i++)
	{
		const struct row* row = &kRows[i];
		g_row = row->name;
		const size_t size = frames(data, row, 8);
		AudioFileStreamID stream = open_stream(&r, row->type);
		CHECK(AudioFileStreamParseBytes(stream, (UInt32) size, data, 0) == noErr);
		CHECK(r.format.mFormatID == row->format && r.format.mSampleRate == row->rate);
		CHECK(r.format.mChannelsPerFrame == row->channels && r.format.mFramesPerPacket == row->samples);
		UInt32 unknown = 0;
		CHECK(AudioFileStreamGetPropertyInfo(stream, kAudioFileStreamProperty_ChannelLayout, &unknown, NULL) == kAudioFileStreamError_ValueUnknown);
		CHECK(AudioFileStreamGetPropertyInfo(stream, kAudioFileStreamProperty_FormatList, &unknown, NULL) == kAudioFileStreamError_ValueUnknown);
#ifdef DARLING
		CHECK(r.packets == 8 && r.lastSize == row->length - row->headerLength);
#endif
		CHECK(AudioFileStreamClose(stream) == noErr);
	}
}

#ifdef DARLING
static void test_darling_choices(void)
{
	static unsigned char data[8192];
	static struct result r;
	const struct row first = { "", { 0xff, 0xfb, 0x90, 0 }, 0, 417, 0, 0, 0, 0, 0 };
	const struct row other = { "", { 0xff, 0xfb, 0x94, 0 }, 0, 384, 0, 0, 0, 0, 0 }; // 48 kHz
	UInt64 count = 0;
	UInt32 size = sizeof(count);

	g_row = "VBRI";
	frames(data, &first, 4);
	memcpy(data + 36, "VBRI\0\1\0\0\0\0\0\0\x06\x84\0\0\0\3", 18); // 4 * 417 bytes, 3 frames
	AudioFileStreamID stream = open_stream(&r, kAudioFileMP3Type);
	CHECK(AudioFileStreamParseBytes(stream, 4 * 417, data, 0) == noErr && r.packets == 3);
	CHECK(AudioFileStreamGetProperty(stream, kAudioFileStreamProperty_AudioDataPacketCount, &size, &count) == noErr && count == 3);
	CHECK(AudioFileStreamGetProperty(stream, kAudioFileStreamProperty_AudioDataByteCount, &size, &count) == noErr && count == 3 * 417);
	CHECK(AudioFileStreamClose(stream) == noErr);

	g_row = "changed configuration";
	size_t length = frames(data, &first, 3);
	length += frames(data + length, &other, 3);
	stream = open_stream(&r, kAudioFileMP3Type);
	CHECK(AudioFileStreamParseBytes(stream, (UInt32) length, data, 0) == noErr && r.packets == 3);
	CHECK(AudioFileStreamClose(stream) == noErr);

	// A first call with the flag, as FreeStreamer makes: the tag in front is still skipped.
	g_row = "flagged first call";
	memset(data, 0, 110);
	memcpy(data, "ID3\3\0\0\0\0\0\144", 10);
	length = 110 + frames(data + 110, &first, 2);
	stream = open_stream(&r, kAudioFileMP3Type);
	CHECK(AudioFileStreamParseBytes(stream, (UInt32) length, data, kAudioFileStreamParseFlag_Discontinuity) == noErr && r.packets == 2);
	CHECK(AudioFileStreamClose(stream) == noErr);

	// The flag repeated until a packet arrives, as Hermes does: what came since the gap is kept.
	g_row = "repeated flag";
	length = frames(data, &first, 4);
	stream = open_stream(&r, kAudioFileMP3Type);
	CHECK(AudioFileStreamParseBytes(stream, 100, data, 0) == noErr);
	for (size_t at = 417; at < length; at += 300)
		CHECK(AudioFileStreamParseBytes(stream, (UInt32) (length - at < 300 ? length - at : 300), data + at,
			r.packets ? 0 : kAudioFileStreamParseFlag_Discontinuity) == noErr);
	CHECK(r.packets == 3);
	CHECK(AudioFileStreamClose(stream) == noErr);

	g_row = "seek from the packet callback";
	stream = open_stream(&r, kAudioFileMP3Type);
	r.action = 1;
	CHECK(AudioFileStreamParseBytes(stream, (UInt32) length, data, 0) == noErr);
	CHECK(r.nested == kAudioFileStreamError_IllegalOperation);
	CHECK(AudioFileStreamClose(stream) == noErr);

	g_row = "close from the packet callback";
	stream = open_stream(&r, kAudioFileMP3Type);
	r.action = 2;
	r.nested = -1;
	CHECK(AudioFileStreamParseBytes(stream, (UInt32) length, data, 0) == noErr);
	CHECK(r.nested == noErr && r.packets == 4);
}
#endif

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	test_rows();
#ifdef DARLING
	test_darling_choices();
#endif

	printf("%s (%d failures)\n", g_failures ? "FAIL" : "PASS", g_failures);
	return g_failures != 0;
}
