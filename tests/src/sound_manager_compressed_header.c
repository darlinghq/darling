// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Sound Manager (32-bit only): a bufferCmd whose sound header is a compressed header (encode cmpSH) holds plain samples, in the
// format of the header ('twos', 'sowt', 'raw ', 'NONE' with the compression ID notCompressed, 'twos' also with fixedCompression), as a
// program that plays 16-bit stereo sound through a compressed header sends them, or compressed ones: MACE 3:1 and 6:1 (compression IDs
// threeToOne and sixToOne, or the format), 'ima4', 'ulaw' and 'alaw' (fixedCompression or variableCompression with the format). numFrames
// counts packets: 6 samples for MACE, 64 for IMA 4:1, 1 for uLaw and aLaw. SndPlayDoubleBuffer takes the same, with the format in a
// SndDoubleBufferHeader2. Contract: Inside Macintosh: Sound, "Compressed Sound Header" and the SndDoCommand reference; ITU-T G.711.
// The Sound Manager's output cannot be read back, so the decoded samples are checked on the AudioConverter that it decodes with
// (IMA 4:1 values worked out from the IMA ADPCM algorithm), and the Sound Manager is checked by how long it is busy: a wrong number of
// samples per packet shows as a wrong duration.
// The null output is used when the system has no sound device (see sound_manager_null_output.c). Build for i386.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager command interface is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <AudioToolbox/AudioToolbox.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

extern void _SndSetNullOutputWhenUnavailable(int enable);

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static CmpSoundHeader *make_header(int frames, int channels, int bits, OSType format, short compressionID)
{
	size_t bytes = (size_t) frames * channels * (bits / 8);
	CmpSoundHeader *h = calloc(1, sizeof(CmpSoundHeader) + bytes);

	h->numChannels = channels;
	h->sampleRate = (UnsignedFixed) 44100 << 16;
	h->encode = cmpSH;
	h->baseFrequency = 60;
	h->numFrames = frames;
	h->format = format;
	h->compressionID = compressionID;
	h->sampleSize = bits;
	memset(&h->sampleArea[0], bits == 16 ? 0 : 128, bytes);
	return h;
}

typedef struct {
	const UInt8 *data;
	UInt32 bytes, packetBytes;
	int given;
} Feed;

static OSStatus feed_packets(AudioConverterRef converter, UInt32 *packets, AudioBufferList *list, AudioStreamPacketDescription **d, void *ref)
{
	Feed *feed = ref;

	if (feed->given) {
		*packets = 0;
		return 'nodt';
	}
	feed->given = 1;
	*packets = feed->bytes / feed->packetBytes;
	list->mBuffers[0].mData = (void *) feed->data;
	list->mBuffers[0].mDataByteSize = feed->bytes;
	return noErr;
}

// Decodes mono data to 16-bit samples; returns how many there are
static UInt32 decode(OSType format, UInt32 packetBytes, UInt32 packetFrames, const UInt8 *data, UInt32 bytes, SInt16 *out, UInt32 frames)
{
	AudioStreamBasicDescription in = { 0 }, pcm = { 0 };
	AudioConverterRef converter = NULL;
	AudioBufferList list;
	Feed feed = { data, bytes, packetBytes, 0 };

	in.mSampleRate = 8000;
	in.mFormatID = format;
	in.mBytesPerPacket = packetBytes;
	in.mFramesPerPacket = packetFrames;
	in.mChannelsPerFrame = 1;
	pcm.mSampleRate = 8000;
	pcm.mFormatID = kAudioFormatLinearPCM;
	pcm.mFormatFlags = kAudioFormatFlagsNativeEndian | kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked;
	pcm.mBytesPerPacket = pcm.mBytesPerFrame = 2;
	pcm.mFramesPerPacket = 1;
	pcm.mChannelsPerFrame = 1;
	pcm.mBitsPerChannel = 16;
	if (AudioConverterNew(&in, &pcm, &converter) != noErr)
		return 0;
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = 1;
	list.mBuffers[0].mDataByteSize = frames * 2;
	list.mBuffers[0].mData = out;
	AudioConverterFillComplexBuffer(converter, feed_packets, &feed, &frames, &list, NULL);
	AudioConverterDispose(converter);
	return frames;
}

static void check_decoding(void)
{
	const UInt8 ulaw[] = { 0xFF, 0x7F, 0x00, 0x80 }, alaw[] = { 0xD5, 0x55, 0xAA, 0x2A };
	UInt8 ima[34];
	SInt16 out[64];

	CHECK(decode('ulaw', 1, 1, ulaw, 4, out, 4) == 4);
	CHECK(out[0] == 0 && out[1] == 0 && out[2] == -32124 && out[3] == 32124);
	CHECK(decode('alaw', 1, 1, alaw, 4, out, 4) == 4);
	CHECK(out[0] == 8 && out[1] == -8 && out[2] == 32256 && out[3] == -32256);
	// predictor 0 and step index 0, then the nibble 7 throughout
	ima[0] = ima[1] = 0;
	memset(ima + 2, 0x77, 32);
	CHECK(decode('ima4', 34, 64, ima, 34, out, 64) == 64);
	CHECK(out[0] == 11 && out[1] == 41 && out[2] == 104);
}

// A sound of `packets` packets of each channel of silence (all bytes zero, or the zero code of the format)
static CmpSoundHeader *make_compressed(UInt32 packets, int channels, UInt32 packetBytes, int fill, OSType format, short compressionID)
{
	size_t bytes = (size_t) packets * channels * packetBytes;
	CmpSoundHeader *h = calloc(1, sizeof(CmpSoundHeader) + bytes);

	h->numChannels = channels;
	h->sampleRate = (UnsignedFixed) 8000 << 16;
	h->encode = cmpSH;
	h->baseFrequency = 60;
	h->numFrames = packets;
	h->format = format;
	h->compressionID = compressionID;
	h->sampleSize = 16;
	memset(&h->sampleArea[0], fill, bytes);
	return h;
}

static double now_ms(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec * 1000.0 + tv.tv_usec / 1000.0;
}

// How long the channel stays busy, in milliseconds
static double wait_idle(SndChannelPtr chan, double start)
{
	SCStatus status;

	while (SndChannelStatus(chan, sizeof(status), &status) == noErr && status.scChannelBusy && now_ms() - start < 5000)
		usleep(2000);
	return now_ms() - start;
}

static OSErr play(SndChannelPtr chan, CmpSoundHeader *h);

// Plays the header, which lasts half a second
static void check_half_second(SndChannelPtr chan, CmpSoundHeader *h, int line)
{
	double start = now_ms(), took;
	OSErr err = play(chan, h);

	took = wait_idle(chan, start);
	if (err != noErr || took < 350 || took > 1500) {
		printf("FAIL %d: error %d, busy for %.0f ms\n", line, (int) err, took);
		g_failures++;
	}
	free(h);
}

// Two buffers of 32 IMA 4:1 packets (0.256 s each), the second one the last
static void check_double_buffer(SndChannelPtr chan)
{
	SndDoubleBufferHeader2 header;
	double start, took;
	int i;

	memset(&header, 0, sizeof(header));
	header.dbhNumChannels = 2;
	header.dbhSampleSize = 16;
	header.dbhCompressionID = fixedCompression;
	header.dbhSampleRate = (UnsignedFixed) 8000 << 16;
	header.dbhFormat = 'ima4';
	for (i = 0; i < 2; i++) {
		SndDoubleBufferPtr buffer = calloc(1, sizeof(SndDoubleBuffer) + 32 * 2 * 34);

		buffer->dbNumFrames = 32;
		buffer->dbFlags = i ? dbBufferReady | dbLastBuffer : dbBufferReady;
		header.dbhBufferPtr[i] = buffer;
	}
	start = now_ms();
	CHECK(SndPlayDoubleBuffer(chan, (SndDoubleBufferHeaderPtr) &header) == noErr);
	took = wait_idle(chan, start);
	CHECK(took > 350 && took < 1500);
	free(header.dbhBufferPtr[0]);
	free(header.dbhBufferPtr[1]);
}

static OSErr play(SndChannelPtr chan, CmpSoundHeader *h)
{
	SndCommand cmd = { bufferCmd, 0, (SInt32) (intptr_t) h };
	return SndDoCommand(chan, &cmd, 0);
}

int main(void)
{
	SndChannelPtr chan = NULL;

	check_decoding();
	_SndSetNullOutputWhenUnavailable(1);
	if (SndNewChannel(&chan, sampledSynth, 0, NULL) != noErr) {
		printf("SKIP: no sound output\n");
		return g_failures != 0;
	}

	CmpSoundHeader *twos = make_header(441, 2, 16, 'twos', notCompressed);
	CmpSoundHeader *sowt = make_header(441, 2, 16, 'sowt', notCompressed);
	CmpSoundHeader *raw = make_header(441, 1, 8, 'raw ', notCompressed);
	CmpSoundHeader *plain = make_header(441, 2, 16, 0, notCompressed);
	CmpSoundHeader *mace = make_header(441, 1, 16, 0, threeToOne);
	CmpSoundHeader *odd = make_header(441, 2, 12, 'twos', notCompressed);
	CmpSoundHeader *other = make_header(441, 2, 16, 'ima4', notCompressed);
	CmpSoundHeader *none16 = make_header(441, 2, 16, kSoundNotCompressed, notCompressed);
	CmpSoundHeader *none8 = make_header(441, 1, 8, kSoundNotCompressed, notCompressed);
	CmpSoundHeader *fixedTwos = make_header(441, 2, 16, 'twos', fixedCompression);
	CmpSoundHeader *fixedNone = make_header(441, 2, 16, 0, fixedCompression);

	CHECK(play(chan, twos) == noErr);
	CHECK(play(chan, sowt) == noErr);
	CHECK(play(chan, raw) == noErr);
	CHECK(play(chan, plain) == noErr);
	CHECK(play(chan, none16) == noErr);
	CHECK(play(chan, none8) == noErr);
	CHECK(play(chan, mace) == noErr);
	CHECK(play(chan, odd) == badFormat);
	CHECK(play(chan, other) == badFormat);
	CHECK(play(chan, fixedTwos) == noErr);
	CHECK(play(chan, fixedNone) == badFormat);

	wait_idle(chan, now_ms());

	check_half_second(chan, make_compressed(667, 1, 2, 0, 0, threeToOne), __LINE__);
	check_half_second(chan, make_compressed(667, 2, 1, 0, 0, sixToOne), __LINE__);
	check_half_second(chan, make_compressed(667, 1, 2, 0, 'MAC3', fixedCompression), __LINE__);
	check_half_second(chan, make_compressed(63, 1, 34, 0, 'ima4', fixedCompression), __LINE__);
	check_half_second(chan, make_compressed(63, 2, 34, 0, 'ima4', variableCompression), __LINE__);
	check_half_second(chan, make_compressed(4000, 2, 1, 0xFF, 'ulaw', fixedCompression), __LINE__);
	check_half_second(chan, make_compressed(4000, 1, 1, 0xD5, 'alaw', fixedCompression), __LINE__);
	check_double_buffer(chan);

	SndDisposeChannel(chan, true);
	free(twos); free(sowt); free(raw); free(plain); free(mace); free(odd); free(other); free(none16); free(none8); free(fixedTwos); free(fixedNone);
	if (g_failures)
		return 1;
	printf("PASS sound_manager_compressed_header\n");
	return 0;
}

#endif
