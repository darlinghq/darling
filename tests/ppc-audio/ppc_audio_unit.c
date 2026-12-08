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

// A PowerPC program that plays a tone through the default output unit, as a Mac OS X 10.5 program does: the unit is a
// component of the Component Manager (FindNextComponent, OpenAComponent), the HAL is asked about the default output
// device with AudioHardwareGetProperty and AudioDeviceGetProperty, and the samples are big-endian floating-point numbers.
//
// The tone is 4 seconds of 440 Hz at 44100 Hz whose level rises linearly from 0.1 to 0.9, the tone that audio-ramp.py of
// darling-skills analyses, so a recording of the sound server's sink shows what arrived. With the argument "input" it
// also records from the default input device (the sink's monitor, if the server has it as the default source).
//
// Build with build.sh in this directory. Run in the guest (DARLING_EMU_GUESTS has ppc), against a private PulseAudio or
// PipeWire server, recording the null sink's monitor.
#include <AudioUnit/AudioUnit.h>
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/AudioHardware.h>
#include <CoreServices/CoreServices.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define RATE 44100.0
#define SECONDS 4
#define FREQ 440.0

static volatile UInt32 g_framesLow;
static volatile int g_renders;
static volatile int g_ended;

static OSStatus render(void* refCon, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time, UInt32 bus,
	UInt32 frames, AudioBufferList* data)
{
	float* out = (float*)data->mBuffers[0].mData;
	const UInt32 total = (UInt32)(SECONDS * RATE);
	for (UInt32 i = 0; i < frames; i++) {
		const UInt32 n = g_framesLow + i;
		float v = 0;
		if (n < total) {
			const double level = 0.1 + 0.8 * (double)n / (double)total;
			v = (float)(level * sin(2 * M_PI * FREQ * (double)n / RATE));
		}
		out[2 * i] = out[2 * i + 1] = v;
	}
	g_framesLow += frames;
	g_renders++;
	return noErr;
}

static AudioUnit g_input;
static SInt16 g_samples[16384];
static volatile int g_inputCallbacks, g_inputFailures, g_peak;

static OSStatus inputAvailable(void* refCon, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* time,
	UInt32 bus, UInt32 frames, AudioBufferList* unused)
{
	AudioBufferList list;
	list.mNumberBuffers = 1;
	list.mBuffers[0].mNumberChannels = 1;
	list.mBuffers[0].mDataByteSize = sizeof(g_samples);
	list.mBuffers[0].mData = g_samples;
	if (AudioUnitRender(g_input, flags, time, 1, frames, &list) != noErr) {
		g_inputFailures++;
		return noErr;
	}
	const UInt32 n = list.mBuffers[0].mDataByteSize / sizeof(SInt16);
	for (UInt32 i = 0; i < n; i++) {
		const int v = abs(g_samples[i]);
		if (v > g_peak)
			g_peak = v;
	}
	g_inputCallbacks++;
	return noErr;
}

static int g_failed;

static void expect(int ok, const char* what)
{
	printf("%s: %s\n", ok ? "ok" : "FAIL", what);
	if (!ok)
		g_failed = 1;
}

int main(int argc, char** argv)
{
	const int withInput = argc > 1 && strcmp(argv[1], "input") == 0;

	// the HAL of Mac OS X 10.4
	AudioDeviceID device = 0;
	UInt32 size = sizeof(device);
	OSStatus s = AudioHardwareGetProperty(kAudioHardwarePropertyDefaultOutputDevice, &size, &device);
	expect(s == noErr && device != 0, "a default output device");
	char name[256] = "";
	size = sizeof(name);
	s = AudioDeviceGetProperty(device, 0, false, kAudioDevicePropertyDeviceName, &size, name);
	printf("default output device: %u \"%s\"\n", (unsigned)device, name);
	expect(s == noErr && name[0] != 0, "its name");

	ComponentDescription desc;
	memset(&desc, 0, sizeof(desc));
	desc.componentType = kAudioUnitType_Output;
	desc.componentSubType = kAudioUnitSubType_DefaultOutput;
	desc.componentManufacturer = kAudioUnitManufacturer_Apple;
	Component comp = FindNextComponent(NULL, &desc);
	expect(comp != NULL, "the default output unit");
	if (comp == NULL) {
		printf("FAIL\n");
		return 1;
	}
	expect(CountComponents(&desc) >= 1, "CountComponents");
	AudioUnit unit = NULL;
	expect(OpenAComponent(comp, &unit) == noErr && unit != NULL, "OpenAComponent");

	AudioStreamBasicDescription asbd;
	memset(&asbd, 0, sizeof(asbd));
	asbd.mSampleRate = RATE;
	asbd.mFormatID = kAudioFormatLinearPCM;
	asbd.mFormatFlags = kAudioFormatFlagsNativeFloatPacked;
	asbd.mBytesPerPacket = asbd.mBytesPerFrame = 8;
	asbd.mFramesPerPacket = 1;
	asbd.mChannelsPerFrame = 2;
	asbd.mBitsPerChannel = 32;
	expect(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &asbd,
		sizeof(asbd)) == noErr, "stream format (big-endian floating-point)");
	AudioStreamBasicDescription back;
	UInt32 backSize = sizeof(back);
	s = AudioUnitGetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &back, &backSize);
	printf("stream format read back: status %d, %g Hz, format %08x, flags %08x, %u bytes per frame, %u channels, %u bits\n", (int)s,
		back.mSampleRate, (unsigned)back.mFormatID, (unsigned)back.mFormatFlags, (unsigned)back.mBytesPerFrame,
		(unsigned)back.mChannelsPerFrame, (unsigned)back.mBitsPerChannel);
	expect(s == noErr && back.mSampleRate == RATE && back.mChannelsPerFrame == 2 &&
		(back.mFormatFlags & kAudioFormatFlagIsBigEndian), "stream format read back");
	AURenderCallbackStruct cb = { render, NULL };
	expect(AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb,
		sizeof(cb)) == noErr, "render callback");
	expect(AudioUnitInitialize(unit) == noErr, "AudioUnitInitialize");

	if (withInput) {
		ComponentDescription hal;
		memset(&hal, 0, sizeof(hal));
		hal.componentType = kAudioUnitType_Output;
		hal.componentSubType = kAudioUnitSubType_HALOutput;
		hal.componentManufacturer = kAudioUnitManufacturer_Apple;
		Component halComp = FindNextComponent(NULL, &hal);
		expect(halComp != NULL && OpenAComponent(halComp, &g_input) == noErr, "an input unit");
		UInt32 on = 1, off = 0;
		expect(AudioUnitSetProperty(g_input, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input, 1, &on,
			sizeof(on)) == noErr && AudioUnitSetProperty(g_input, kAudioOutputUnitProperty_EnableIO,
			kAudioUnitScope_Output, 0, &off, sizeof(off)) == noErr, "input enabled");
		AudioStreamBasicDescription in;
		memset(&in, 0, sizeof(in));
		in.mSampleRate = RATE;
		in.mFormatID = kAudioFormatLinearPCM;
		in.mFormatFlags = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked | kAudioFormatFlagsNativeEndian;
		in.mBytesPerPacket = in.mBytesPerFrame = 2;
		in.mFramesPerPacket = 1;
		in.mChannelsPerFrame = 1;
		in.mBitsPerChannel = 16;
		expect(AudioUnitSetProperty(g_input, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 1, &in,
			sizeof(in)) == noErr, "input format");
		AURenderCallbackStruct icb = { inputAvailable, NULL };
		expect(AudioUnitSetProperty(g_input, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global, 0, &icb,
			sizeof(icb)) == noErr, "input callback");
		expect(AudioUnitInitialize(g_input) == noErr, "input AudioUnitInitialize");
		expect(AudioOutputUnitStart(g_input) == noErr, "input AudioOutputUnitStart");
	}

	expect(AudioOutputUnitStart(unit) == noErr, "AudioOutputUnitStart");
	// the tone, and a second for what the server still holds
	for (int i = 0; i < 100 && g_framesLow < (SECONDS + 1) * RATE; i++)
		usleep(100000);
	expect(AudioOutputUnitStop(unit) == noErr, "AudioOutputUnitStop");
	if (withInput)
		AudioOutputUnitStop(g_input);
	AudioUnitUninitialize(unit);
	CloseComponent(unit);
	if (withInput) {
		AudioUnitUninitialize(g_input);
		CloseComponent(g_input);
	}
	printf("renders %d, frames %u (%.2f s)\n", g_renders, (unsigned)g_framesLow, g_framesLow / RATE);
	expect(g_framesLow >= SECONDS * RATE, "the whole tone rendered");
	if (withInput) {
		printf("input: %d callbacks, %d failed renders, peak %d\n", g_inputCallbacks, g_inputFailures, g_peak);
		expect(g_inputCallbacks > 0 && g_inputFailures == 0, "recording");
		expect(g_peak > 32767 / 20, "the tone in the recording");
	}
	printf("%s\n", g_failed ? "FAIL" : "PASS");
	return g_failed;
}
