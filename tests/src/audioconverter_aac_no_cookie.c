// CFLAGS: -framework AudioToolbox -framework CoreFoundation
// Copyright (C) 2026 Lubos Dolezel
//
// AudioConverter decodes raw AAC packets (no ADTS header) from the stream description alone, without a magic cookie.
// That is all a program has for an ADTS stream parsed by AudioFileStream, which reports no cookie. The packet is a
// silent AAC LC stereo frame. Exits with 77 where Darling has no host FFmpeg libraries.
#include <AudioToolbox/AudioToolbox.h>
#include <math.h>
#include <stdio.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static unsigned char kSilence[] = { 0x21, 0x00, 0x49, 0x90, 0x02, 0x19, 0x00, 0x23, 0x80 };

static OSStatus next_packet(AudioConverterRef converter, UInt32* count, AudioBufferList* data,
	AudioStreamPacketDescription** description, void* user)
{
	static AudioStreamPacketDescription packet = { 0, 0, sizeof(kSilence) };
	int* left = user;

	(void) converter;
	*count = *left ? 1 : 0;
	data->mBuffers[0].mData = *left ? kSilence : NULL;
	data->mBuffers[0].mDataByteSize = *left ? sizeof(kSilence) : 0;
	data->mBuffers[0].mNumberChannels = 2;
	if (description)
		*description = &packet;
	if (*left)
		(*left)--;
	return noErr;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	AudioStreamBasicDescription aac = { 44100, kAudioFormatMPEG4AAC, 0, 0, 1024, 0, 2, 0, 0 };
	AudioStreamBasicDescription pcm = { 44100, kAudioFormatLinearPCM,
		kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 8, 1, 8, 2, 32, 0 };
	AudioConverterRef converter = NULL;

	OSStatus status = AudioConverterNew(&aac, &pcm, &converter);
	if (status == kAudioConverterErr_FormatNotSupported)
	{
		printf("SKIP: no host FFmpeg\n");
		return 77;
	}
	CHECK(status == noErr);
	if (status != noErr)
		return 1;

	static float samples[2 * 1024];
	int left = 8;
	UInt32 total = 0, frames = 1;
	float loudest = 0;
	while (status == noErr && frames && total < 16 * 1024)
	{
		AudioBufferList out = { 1, { { 2, sizeof(samples), samples } } };
		frames = 1024;
		status = AudioConverterFillComplexBuffer(converter, next_packet, &left, &frames, &out, NULL);
		for (UInt32 i = 0; i < 2 * frames && i < 2 * 1024; i++)
			if (fabsf(samples[i]) > loudest)
				loudest = fabsf(samples[i]);
		total += frames;
	}
	CHECK(status == noErr);
	CHECK(total >= 1024);
	CHECK(loudest < 0.001f);
	CHECK(AudioConverterDispose(converter) == noErr);

	printf("%s (%d failures)\n", g_failures ? "FAIL" : "PASS", g_failures);
	return g_failures != 0;
}
