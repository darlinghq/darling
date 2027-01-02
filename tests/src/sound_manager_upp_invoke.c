/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Darling Developers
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
#include <stdio.h>

// The Sound Manager's procedure pointers that a program supplies (Inside Macintosh: Sound, Sound Manager callbacks: the
// SoundParam, SoundConverterFillBufferData, SIInterrupt and SICompletion routines; Inside Macintosh: PowerPC System Software,
// Mixed Mode Manager) must run through the Mixed Mode converter: a PowerPC program's UPP is a transition vector, not code.
// The UPP here is a token only the converter maps to a function, so a direct call jumps into the token's bytes. The Sound
// Manager converters are 32-bit only (SoundConverter.cpp), so that part is skipped on LP64. Hand-run under Darling: no CI builds tests/src.

#include <Carbon/Carbon.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

struct MixedModeCallableHook
{
	void *ctx;
	void *(*callable)(void *ctx, void *proc);
};
void _MixedModeSetCallableHook(const struct MixedModeCallableHook *hook);

static char g_token[16];
static void *g_target;
static int g_conversions, g_param, g_fill, g_interrupt, g_completion;

static Boolean paramProc(SoundParamBlockPtr *pb) { g_param++; return true; }

static short g_samples[10];
static SoundComponentData g_chunk;

static Boolean fillProc(SoundComponentDataPtr *data, void *refCon)
{
	g_fill++;
	if (g_fill > 1)
	{
		*data = NULL;
		return false;
	}
	memset(&g_chunk, 0, sizeof(g_chunk));
	g_chunk.format = 'sowt';
	g_chunk.numChannels = 1;
	g_chunk.sampleSize = 16;
	g_chunk.sampleRate = 0xAC440000;
	g_chunk.sampleCount = 10;
	g_chunk.buffer = (Byte *) g_samples;
	*data = &g_chunk;
	return true;
}

static void interruptProc(SPBPtr pb, Ptr buffer, short peak, long size) { g_interrupt++; }
static void completionProc(SPBPtr pb) { g_completion++; }

static void *convert(void *ctx, void *proc)
{
	if (proc != (void *) g_token)
		return proc;
	g_conversions++;
	return g_target;
}

static int expect(const char *what, int ok)
{
	if (!ok)
		printf("FAIL %s: conversions %d\n", what, g_conversions);
	return !ok;
}

int main(void)
{
	struct MixedModeCallableHook hook = { NULL, convert };
	int failures = 0;

	_MixedModeSetCallableHook(&hook);

	g_conversions = 0;
	g_target = (void *) paramProc;
	failures += expect("InvokeSoundParamUPP", InvokeSoundParamUPP(NULL, (SoundParamUPP) g_token) && g_param == 1 && g_conversions == 1);

	g_conversions = 0;
	g_target = (void *) fillProc;
	g_fill = 0;
	SoundComponentDataPtr given = NULL;
	failures += expect("InvokeSoundConverterFillBufferDataUPP", InvokeSoundConverterFillBufferDataUPP(&given, NULL, (SoundConverterFillBufferDataUPP) g_token) && g_fill == 1 && given == &g_chunk && g_conversions == 1);

	g_conversions = 0;
	g_target = (void *) interruptProc;
	InvokeSIInterruptUPP(NULL, NULL, 0, 0, (SIInterruptUPP) g_token);
	failures += expect("InvokeSIInterruptUPP", g_interrupt == 1 && g_conversions == 1);

	g_conversions = 0;
	g_target = (void *) completionProc;
	InvokeSICompletionUPP(NULL, (SICompletionUPP) g_token);
	failures += expect("InvokeSICompletionUPP", g_completion == 1 && g_conversions == 1);

#if !__LP64__
	// SoundConverterFillBuffer asks the program's routine for its packets through the converter too
	{
		SoundComponentData in, out;
		SoundConverter sc;
		unsigned char buf[40];
		unsigned long bytes = 0, frames = 0, flags = 0;

		memset(&in, 0, sizeof(in));
		in.format = 'sowt';
		in.numChannels = 1;
		in.sampleSize = 16;
		in.sampleRate = 0xAC440000;
		out = in;
		out.format = 'twos';
		g_conversions = 0;
		g_target = (void *) fillProc;
		g_fill = 0;
		if (SoundConverterOpen(&in, &out, &sc) != 0)
		{
			printf("FAIL SoundConverterOpen\n");
			failures++;
		}
		else
		{
			OSErr e = SoundConverterFillBuffer(sc, (SoundConverterFillBufferDataUPP) g_token, NULL, buf, sizeof(buf), &bytes, &frames, &flags);
			failures += expect("SoundConverterFillBuffer", e == 0 && g_fill >= 1 && g_conversions >= 1 && frames == 10);
			SoundConverterClose(sc);
		}
	}

#else
	printf("SKIP SoundConverterFillBuffer part (32-bit only API)\n");
#endif

	// A plain function pointer is its own callable pointer
	g_param = 0;
	failures += expect("plain UPP", InvokeSoundParamUPP(NULL, NewSoundParamUPP(paramProc)) && g_param == 1);

	_MixedModeSetCallableHook(NULL);
	if (failures)
		return 1;
	printf("PASS sound_manager_upp_invoke\n");
	return 0;
}
