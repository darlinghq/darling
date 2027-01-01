// Copyright (C) 2026 Lubos Dolezel
//
// Sound Manager: version, status, sound beep state and volume, output information, SndPlay and
// GetSoundHeaderOffset on an "snd " resource of format 1. The values are those observed on macOS 10.14.4 (i386);
// that machine had no audio output device, where the calls that need one give -2004.
#include <Carbon/Carbon.h>
#include <CarbonSound/Sound.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

#ifdef __LP64__
int main(void)
{
	printf("SKIP sound_manager_info (32-bit only)\n");
	return 0;
}
#else
int main(void)
{
	OSErr e;
	setbuf(stdout, NULL);

	NumVersion v = SndSoundManagerVersion();
	// 3.8, in the fields: the bytes of the structure depend on the byte order of the program
	CHECK(v.majorRev == 3 && v.minorAndBugRev == 0x80 && v.stage == 0 && v.nonRelRev == 0);

	SMStatus status;
	memset(&status, 0x5a, sizeof status);
	CHECK(SndManagerStatus(sizeof status, &status) == noErr);
	CHECK(status.smMaxCPULoad == 100 && status.smNumChannels == 0 && status.smCurCPULoad == 0);

	short state = -1;
	SndGetSysBeepState(&state);
	CHECK(state == 1);
	long volume = -1;
	{
		short level = -1;

		GetSoundVol(&level);
		CHECK(level == 7);  /* the loudest until a program sets it */
		SetSoundVol(3);
		GetSoundVol(&level);
		CHECK(level == 3);
		SetSoundVol(12);
		GetSoundVol(&level);
		CHECK(level == 7);  /* clamped to 0..7 */
		SetSoundVol(-4);
		GetSoundVol(&level);
		CHECK(level == 0);
		GetSoundVol(NULL);  /* no result pointer: nothing to do */
		SetSoundVol(7);
	}
	CHECK(GetSysBeepVolume(&volume) == noErr && volume == 0x01000100);
	CHECK(SetSysBeepVolume(0x00800080) == noErr && GetSysBeepVolume(&volume) == noErr && volume == 0x00800080);
	CHECK(SetSysBeepVolume(0x01000100) == noErr);

	// "snd " resource, format 1: one synthesizer (sampled), one bufferCmd with an offset, a header of four samples
	unsigned char res[20 + 22 + 4];
	memset(res, 0, sizeof res);
	*(short*) (res + 0) = 1;              // format
	*(short*) (res + 2) = 1;              // numModifiers
	*(unsigned short*) (res + 4) = sampledSynth;
	*(long*) (res + 6) = 0;               // modInit
	*(short*) (res + 10) = 1;             // numCommands
	*(unsigned short*) (res + 12) = bufferCmd | dataOffsetFlag;
	*(short*) (res + 14) = 0;
	*(long*) (res + 16) = 20;             // offset of the sound header
	{
		// SoundHeader at 20: samplePtr 0, length 4, rate 22254.54, no loop, stdSH, base frequency 60 (2-byte packing)
		unsigned char* h = res + 20;
		*(unsigned long*) (h + 4) = 4;
		*(unsigned long*) (h + 8) = 0x56EE8BA3;
		h[20] = stdSH;
		h[21] = 60;
	}
	Handle h = NewHandle(sizeof res);
	CHECK(h != NULL);
	memcpy(*h, res, sizeof res);

	long offset = -1;
	CHECK(GetSoundHeaderOffset((SndListHandle) h, &offset) == noErr && offset == 20);
	CHECK(SndPlay(NULL, NULL, false) == resProblem);
	{
		SndChannelPtr chan = NULL;
		e = SndNewChannel(&chan, sampledSynth, 0, NULL);
		if (e == noErr) {
			CHECK(SndPlay(chan, NULL, false) == resProblem);
			e = SndPlay(chan, (SndListHandle) h, false);
			if (e != noErr)
				printf("SndPlay on a channel: %d\n", (int) e);
			CHECK(e == noErr);
			CHECK(SndManagerStatus(sizeof status, &status) == noErr && status.smNumChannels == 1);
			// the format of the output, asked of the channel
			UnsignedFixed channelRate = 0;
			short bits = 0, count = 0;
			CHECK(SndGetInfo(chan, siSampleRate, &channelRate) == noErr && channelRate >= (8000u << 16));
			CHECK(SndGetInfo(chan, siSampleSize, &bits) == noErr && bits == 16);
			CHECK(SndGetInfo(chan, siNumberChannels, &count) == noErr && count == 2);
			CHECK(SndGetInfo(chan, 'zzzz', &channelRate) == siUnknownInfoType);
			CHECK(SndDisposeChannel(chan, true) == noErr);
		}
	}

	// the output device: with one, the information of the default device; without, -2004
	long output = -1;
	OSErr noDevice = GetDefaultOutputVolume(&output);
	CHECK(noDevice == noErr || noDevice == -2004);
	if (noDevice == -2004) {
		unsigned char buf[8];
		CHECK(GetSoundOutputInfo(NULL, siSampleRate, buf) == -2004);
		CHECK(SndPlay(NULL, (SndListHandle) h, false) == -2004);
	} else {
		UnsignedFixed rate = 0;
		short size = 0, channels = 0;
		unsigned char name[256];
		CHECK(GetSoundOutputInfo(NULL, siSampleRate, &rate) == noErr && rate >= (8000u << 16));
		CHECK(GetSoundOutputInfo(NULL, siSampleSize, &size) == noErr && size == 16);
		CHECK(GetSoundOutputInfo(NULL, siNumberChannels, &channels) == noErr && channels == 2);
		CHECK(GetSoundOutputInfo(NULL, siOutputDeviceName, name) == noErr);
		CHECK(GetSoundOutputInfo(NULL, 'zzzz', &rate) == siUnknownInfoType);
		e = SndPlay(NULL, (SndListHandle) h, false);
		if (e != noErr)
			printf("SndPlay without a channel: %d\n", (int) e);
		CHECK(e == noErr);
	}
	CHECK(SoundManagerGetInfo('smsv', &state) == siUnknownInfoType);

	printf(g_failures ? "FAILED %d checks\n" : "PASS sound_manager_info\n", g_failures);
	return g_failures != 0;
}
#endif
