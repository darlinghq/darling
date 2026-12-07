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

// An i386 program that plays a tone through the default output unit: the in-process i386 bridge's audio path
// (CoreAudio's PulseAudio or PipeWire backend calling the host's client library).
//
// It plays 4 seconds of a 440 Hz tone at 44100 Hz whose level rises linearly from 0.1 to 0.9, the tone the
// darling-skills audio-ramp.py script analyses, so a recording of the server's sink shows what arrived. It also reads
// the default output device's name, which comes from the server's sink list, and records from the default input
// device while it plays: with the sink's monitor as the default source, the recording has the tone in it.
//
// Build (host clang and ld64, Darling's SDK, linking the installed frameworks by path):
//   clang -target i386-apple-macos10.13 -isysroot $SDK -Wall -o audio32 i386_audio.c \
//       -framework AudioToolbox -framework CoreAudio -framework CoreFoundation
// Run under a private sound server with a null sink, recording its monitor, and analyse the recording:
//   darling shell /Volumes/SystemRoot/path/to/audio32
//   audio-ramp.py analyze capture.raw --seconds 4
#include <AudioToolbox/AudioComponent.h>
#include <AudioToolbox/AudioOutputUnit.h>
#include <AudioToolbox/AudioUnitProperties.h>
#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define RATE 44100.0
#define SECONDS 4
#define FREQ 440.0

static volatile UInt64 g_frames;
static volatile int g_renders;

static OSStatus render(void* refCon, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time, UInt32 bus,
	UInt32 frames, AudioBufferList* data)
{
	float* out = data->mBuffers[0].mData;
	const UInt64 total = (UInt64)(SECONDS * RATE);
	for (UInt32 i = 0; i < frames; i++) {
		const UInt64 n = g_frames + i;
		float v = 0;
		if (n < total) {
			const double level = 0.1 + 0.8 * (double)n / (double)total;
			v = (float)(level * sin(2 * M_PI * FREQ * (double)n / RATE));
		}
		out[2 * i] = out[2 * i + 1] = v;
	}
	g_frames += frames;
	g_renders++;
	return noErr;
}

static AudioUnit g_input;
static int16_t g_samples[16384];
static volatile int g_inputCallbacks, g_inputFailures, g_peak;

static OSStatus inputAvailable(void* refCon, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time,
	UInt32 bus, UInt32 frames, AudioBufferList* unused)
{
	AudioBufferList list = { 1, { { 1, sizeof(g_samples), g_samples } } };
	if (AudioUnitRender(g_input, flags, time, 1, frames, &list) != noErr) {
		g_inputFailures++;
		return noErr;
	}
	const UInt32 n = list.mBuffers[0].mDataByteSize / sizeof(int16_t);
	for (UInt32 i = 0; i < n; i++) {
		const int v = abs(g_samples[i]);
		if (v > g_peak)
			g_peak = v;
	}
	g_inputCallbacks++;
	return noErr;
}

static int g_failed;

static void check(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		g_failed = 1;
}

int main(void)
{
	AudioObjectPropertyAddress addr = { kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal,
		kAudioObjectPropertyElementMaster };
	AudioDeviceID device = 0;
	UInt32 size = sizeof(device);
	OSStatus s = AudioObjectGetPropertyData(kAudioObjectSystemObject, &addr, 0, NULL, &size, &device);
	check(s == noErr && device != 0, "a default output device");
	CFStringRef name = NULL;
	size = sizeof(name);
	addr.mSelector = kAudioObjectPropertyName;
	s = AudioObjectGetPropertyData(device, &addr, 0, NULL, &size, &name);
	char buf[256] = "";
	if (s == noErr && name != NULL)
		CFStringGetCString(name, buf, sizeof(buf), kCFStringEncodingUTF8);
	printf("default output device: %u \"%s\"\n", (unsigned)device, buf);
	check(s == noErr && name != NULL, "its name");
	if (name != NULL)
		CFRelease(name);

	AudioComponentDescription desc = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput,
		kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent comp = AudioComponentFindNext(NULL, &desc);
	check(comp != NULL, "the default output unit");
	if (comp == NULL)
		return 1;
	AudioUnit unit = NULL;
	check(AudioComponentInstanceNew(comp, &unit) == noErr, "AudioComponentInstanceNew");
	AudioStreamBasicDescription asbd = { RATE, kAudioFormatLinearPCM,
		kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked, 8, 1, 8, 2, 32, 0 };
	check(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &asbd,
		sizeof(asbd)) == noErr, "stream format");
	AURenderCallbackStruct cb = { render, NULL };
	check(AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb,
		sizeof(cb)) == noErr, "render callback");
	check(AudioUnitInitialize(unit) == noErr, "AudioUnitInitialize");

	// recording: 16-bit mono
	AudioComponentDescription hal = { kAudioUnitType_Output, kAudioUnitSubType_HALOutput, kAudioUnitManufacturer_Apple,
		0, 0 };
	AudioComponent halComp = AudioComponentFindNext(NULL, &hal);
	check(halComp != NULL && AudioComponentInstanceNew(halComp, &g_input) == noErr, "an input unit");
	UInt32 on = 1, off = 0;
	check(AudioUnitSetProperty(g_input, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input, 1, &on,
		sizeof(on)) == noErr && AudioUnitSetProperty(g_input, kAudioOutputUnitProperty_EnableIO,
		kAudioUnitScope_Output, 0, &off, sizeof(off)) == noErr, "input enabled");
	AudioStreamBasicDescription in = { RATE, kAudioFormatLinearPCM,
		kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked, 2, 1, 2, 1, 16, 0 };
	check(AudioUnitSetProperty(g_input, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 1, &in,
		sizeof(in)) == noErr, "input format");
	AURenderCallbackStruct icb = { inputAvailable, NULL };
	check(AudioUnitSetProperty(g_input, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global, 0, &icb,
		sizeof(icb)) == noErr, "input callback");
	check(AudioUnitInitialize(g_input) == noErr, "input AudioUnitInitialize");
	check(AudioOutputUnitStart(g_input) == noErr, "input AudioOutputUnitStart");

	check(AudioOutputUnitStart(unit) == noErr, "AudioOutputUnitStart");
	// the tone, and a second for what the server still holds
	for (int i = 0; i < 100 && g_frames < (SECONDS + 1) * RATE; i++)
		usleep(100000);
	check(AudioOutputUnitStop(unit) == noErr, "AudioOutputUnitStop");
	AudioOutputUnitStop(g_input);
	AudioUnitUninitialize(unit);
	AudioComponentInstanceDispose(unit);
	AudioUnitUninitialize(g_input);
	AudioComponentInstanceDispose(g_input);
	printf("renders %d, frames %llu (%.2f s)\n", g_renders, (unsigned long long)g_frames, g_frames / RATE);
	check(g_frames >= SECONDS * RATE, "the whole tone rendered");
	printf("input: %d callbacks, %d failed renders, peak %d\n", g_inputCallbacks, g_inputFailures, g_peak);
	check(g_inputCallbacks > 0 && g_inputFailures == 0, "recording");
	// the tone's level is 0.1 to 0.9 of full scale
	check(g_peak > 32767 / 20, "the tone in the recording");
	printf("%s\n", g_failed ? "FAIL" : "PASS");
	return g_failed;
}
