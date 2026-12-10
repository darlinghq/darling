/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

// A PowerPC program that plays a tone through the Sound Manager (Mac OS X 10.5 API), the way Mac OS X programs of that
// time made sound: a sound channel (SndNewChannel), a sampled sound header sent with SndDoCommand (bufferCmd), a
// callback command (callBackCmd) that says when the sound has been played, and a 'snd ' resource of format 1 played with
// SndPlay. The tone is the 4 seconds of 440 Hz of ppc_audio_unit.c, 8-bit samples at 11025 Hz, with a rising level.
#include <CarbonSound/Sound.h>
#include <CoreServices/CoreServices.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define RATE 11025
#define SECONDS 4
#define FREQ 440.0

static int g_failed;
static volatile int g_callbacks;
static volatile long g_lastParam;

static void expect(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		g_failed = 1;
}

static void tone(UInt8* samples, int count)
{
	for (int n = 0; n < count; n++) {
		const double level = 0.1 + 0.8 * (double)n / (double)count;
		samples[n] = (UInt8)(128 + 127 * level * sin(2 * M_PI * FREQ * (double)n / RATE));
	}
}

static void callback(SndChannelPtr channel, SndCommand* command)
{
	g_lastParam = command->param2;
	g_callbacks++;
}

static void put16(UInt8* p, UInt16 v) { p[0] = v >> 8; p[1] = v; }
static void put32(UInt8* p, UInt32 v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

int main(void)
{
	const int count = RATE * SECONDS;
	SndCallBackUPP upp = NewSndCallBackUPP(callback);

	long version = SndSoundManagerVersion().stage;
	printf("Sound Manager version stage %ld\n", version);

	SndChannelPtr channel = NULL;
	expect(SndNewChannel(&channel, sampledSynth, initMono, upp) == noErr && channel != NULL, "SndNewChannel");
	if (channel == NULL) {
		printf("FAIL\n");
		return 1;
	}

	// a standard sound header followed by its samples
	const size_t headerSize = 22;
	UInt8* sound = calloc(1, headerSize + count);
	put32(sound + 0, 0);                    // samplePtr: the samples follow the header
	put32(sound + 4, count);                // length
	put32(sound + 8, (UInt32)RATE << 16);   // sampleRate, 16.16
	put32(sound + 12, 0);                   // loopStart
	put32(sound + 16, 0);                   // loopEnd
	sound[20] = stdSH;                      // encode
	sound[21] = 60;                         // baseFrequency
	tone(sound + headerSize, count);

	SndCommand command;
	command.cmd = bufferCmd;
	command.param1 = 0;
	command.param2 = (long)sound;
	expect(SndDoCommand(channel, &command, true) == noErr, "SndDoCommand bufferCmd");
	command.cmd = callBackCmd;
	command.param1 = 0;
	command.param2 = 12345;
	expect(SndDoCommand(channel, &command, true) == noErr, "SndDoCommand callBackCmd");
	for (int i = 0; i < 100 && g_callbacks == 0; i++)
		usleep(100000);
	expect(g_callbacks == 1 && g_lastParam == 12345, "the callback command came back with its parameter");

	SCStatus status;
	expect(SndChannelStatus(channel, sizeof(status), &status) == noErr, "SndChannelStatus");
	expect(SndDisposeChannel(channel, true) == noErr, "SndDisposeChannel");

	// a 'snd ' resource of format 1: the header, the sampled synthesizer, and a bufferCmd with an offset to the header
	const size_t resourceSize = 20 + headerSize + count / 4;
	UInt8* resource = calloc(1, resourceSize);
	put16(resource + 0, 1);                 // format
	put16(resource + 2, 1);                 // number of synthesizers
	put16(resource + 4, sampledSynth);
	put32(resource + 6, initMono);
	put16(resource + 10, 1);                // number of commands
	put16(resource + 12, bufferCmd | dataOffsetFlag);
	put16(resource + 14, 0);
	put32(resource + 16, 20);               // the header
	memcpy(resource + 20, sound, headerSize);
	put32(resource + 20 + 4, count / 4);
	tone(resource + 20 + headerSize, count / 4);
	Handle h = NewHandle(resourceSize);
	expect(h != NULL, "NewHandle");
	memcpy(*h, resource, resourceSize);
	expect(SndPlay(NULL, (SndListHandle)h, false) == noErr, "SndPlay of a format 1 resource");
	DisposeHandle(h);
	free(resource);
	free(sound);
	DisposeSndCallBackUPP(upp);
	printf("%s\n", g_failed ? "FAIL" : "PASS");
	return g_failed;
}
