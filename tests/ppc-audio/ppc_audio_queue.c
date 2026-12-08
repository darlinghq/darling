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

// A PowerPC program that plays a tone through an AudioQueue (Mac OS X 10.5 API): the same 4 seconds of a 440 Hz tone
// with a rising level that ppc_audio_unit.c plays, as big-endian 16-bit integers, in buffers that the callback refills
// on the queue's own thread.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreServices/CoreServices.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define RATE 44100.0
#define SECONDS 4
#define FREQ 440.0
#define BUFFER_FRAMES 4410

static UInt32 g_frames;
static volatile int g_callbacks;
static volatile int g_finished;
static int g_failed;

static void expect(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		g_failed = 1;
}

static void fill(AudioQueueBufferRef buffer)
{
	SInt16* out = (SInt16*)buffer->mAudioData;
	const UInt32 total = (UInt32)(SECONDS * RATE);
	for (UInt32 i = 0; i < BUFFER_FRAMES; i++) {
		const UInt32 n = g_frames + i;
		double v = 0;
		if (n < total) {
			const double level = 0.1 + 0.8 * (double)n / (double)total;
			v = level * sin(2 * M_PI * FREQ * (double)n / RATE);
		}
		out[2 * i] = out[2 * i + 1] = (SInt16)(v * 32767);
	}
	g_frames += BUFFER_FRAMES;
	buffer->mAudioDataByteSize = BUFFER_FRAMES * 4;
}

static void callback(void* userData, AudioQueueRef queue, AudioQueueBufferRef buffer)
{
	g_callbacks++;
	if (g_frames >= (SECONDS + 1) * RATE) {
		g_finished = 1;
		return;
	}
	fill(buffer);
	AudioQueueEnqueueBuffer(queue, buffer, 0, NULL);
}

int main(void)
{
	AudioStreamBasicDescription format;
	memset(&format, 0, sizeof(format));
	format.mSampleRate = RATE;
	format.mFormatID = kAudioFormatLinearPCM;
	format.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked | kAudioFormatFlagsNativeEndian;
	format.mBytesPerPacket = format.mBytesPerFrame = 4;
	format.mFramesPerPacket = 1;
	format.mChannelsPerFrame = 2;
	format.mBitsPerChannel = 16;

	AudioQueueRef queue = NULL;
	expect(AudioQueueNewOutput(&format, callback, NULL, NULL, NULL, 0, &queue) == noErr && queue != NULL,
		"AudioQueueNewOutput");
	AudioQueueBufferRef buffers[3];
	for (int i = 0; i < 3; i++) {
		expect(AudioQueueAllocateBuffer(queue, BUFFER_FRAMES * 4, &buffers[i]) == noErr, "AudioQueueAllocateBuffer");
		fill(buffers[i]);
		expect(AudioQueueEnqueueBuffer(queue, buffers[i], 0, NULL) == noErr, "AudioQueueEnqueueBuffer");
	}
	expect(AudioQueueStart(queue, NULL) == noErr, "AudioQueueStart");
	for (int i = 0; i < 100 && !g_finished; i++)
		usleep(100000);
	expect(g_finished, "the queue played to the end");

	AudioTimeStamp now;
	Boolean discontinuity;
	expect(AudioQueueGetCurrentTime(queue, NULL, &now, &discontinuity) == noErr && now.mSampleTime > RATE,
		"AudioQueueGetCurrentTime");
	UInt32 running = 0, size = sizeof(running);
	expect(AudioQueueGetProperty(queue, kAudioQueueProperty_IsRunning, &running, &size) == noErr && running == 1,
		"the queue is running");
	expect(AudioQueueStop(queue, true) == noErr, "AudioQueueStop");
	size = sizeof(running);
	expect(AudioQueueGetProperty(queue, kAudioQueueProperty_IsRunning, &running, &size) == noErr && running == 0,
		"the queue has stopped");
	expect(AudioQueueDispose(queue, true) == noErr, "AudioQueueDispose");
	printf("callbacks %d, frames %u (%.2f s)\n", g_callbacks, (unsigned)g_frames, g_frames / RATE);
	expect(g_callbacks >= (int)((SECONDS * RATE) / BUFFER_FRAMES), "the buffers came back");
	printf("%s\n", g_failed ? "FAIL" : "PASS");
	return g_failed;
}
