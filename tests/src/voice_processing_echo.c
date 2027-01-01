// Copyright (C) 2026 Lubos Dolezel
//
// The voice processing I/O unit takes the sound it plays out of what the microphone records, as documented for
// kAudioUnitSubType_VoiceProcessingIO; kAUVoiceIOProperty_BypassVoiceProcessing leaves it in. Needs a default input
// device that hears the default output device (a virtual one will do); without one only the running of the unit is
// tested. Arguments: sample rate, channels played, --real-microphone. Without the last one the run has to name a sound server of
// its own (private_sound_input.h), or the test is skipped (77). Prints PASS or FAIL lines.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "private_sound_input.h"

static double g_rate = 48000;
static UInt32 g_channels = 1;

typedef struct {
	AudioUnit unit;
	unsigned random;
	double low, lower;
	UInt64 played;
	// Of the recorded second that is under way
	double sum;
	UInt32 count;
	double levels[32];
	volatile int seconds, errors;
} State;

// Noise with the bandwidth and the pauses of speech
static float next_sample(State *state)
{
	state->random = state->random * 1664525u + 1013904223u;
	const double noise = (int)state->random / 2147483648.0, time = state->played++ / g_rate;
	state->low += (noise - state->low) * (1 - exp(-6.2832 * 2000 / g_rate));
	state->lower += (state->low - state->lower) * (1 - exp(-6.2832 * 200 / g_rate));
	const double syllable = sin(3.1416 * time * 3.3);
	return 0.6 * (state->low - state->lower) * syllable * syllable;
}

static bool g_quiet;

static OSStatus play(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *time, UInt32 bus, UInt32 frames, AudioBufferList *data)
{
	float *samples = data->mBuffers[0].mData;
	for (UInt32 i = 0; i < frames; i++)
	{
		const float sample = next_sample(ref);
		for (UInt32 c = 0; c < g_channels; c++)
			*samples++ = g_quiet ? 0 : sample;
	}
	return noErr;
}

static OSStatus record(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *time, UInt32 bus, UInt32 frames, AudioBufferList *unused)
{
	State *state = ref;
	static float samples[16384];
	AudioBufferList list = { 1, { { 1, frames * 4, samples } } };
	if (frames > 16384 || AudioUnitRender(state->unit, flags, time, bus, frames, &list) != noErr)
	{
		state->errors++;
		return noErr;
	}
	for (UInt32 i = 0; i < frames; i++)
	{
		state->sum += samples[i] * samples[i];
		if (++state->count == (UInt32)g_rate)
		{
			if (state->seconds < 32)
				state->levels[state->seconds] = 10 * log10(state->sum / state->count + 1e-12);
			state->sum = state->count = 0;
			state->seconds++;
		}
	}
	return noErr;
}

// The level in the last two of the recorded seconds, in dB of full scale
static double run(State *state, UInt32 bypass, int seconds)
{
	state->seconds = 0;
	state->sum = state->count = 0;
	AudioUnitSetProperty(state->unit, kAUVoiceIOProperty_BypassVoiceProcessing, kAudioUnitScope_Global, 0, &bypass, sizeof(bypass));
	if (AudioOutputUnitStart(state->unit) != noErr)
		state->errors++;
	for (int i = 0; i < (seconds + 3) * 20 && state->seconds < seconds; i++)
		usleep(50000);
	AudioOutputUnitStop(state->unit);
	printf("%s:", bypass ? "bypassed" : "processed");
	for (int i = 0; i < state->seconds; i++)
		printf(" %.1f", state->levels[i]);
	printf(" dB\n");
	if (state->seconds < seconds)
	{
		state->errors++;
		return 0;
	}
	return (state->levels[seconds - 1] + state->levels[seconds - 2]) / 2;
}

int main(int argc, char **argv)
{
	if (!sound_input_allowed(argc, (const char *const *)argv))
		return SOUND_INPUT_SKIP;
	if (argc > 1 && argv[1][0] != '-')
		g_rate = atof(argv[1]);
	if (argc > 2 && argv[2][0] != '-')
		g_channels = atoi(argv[2]);

	AudioComponentDescription description = { kAudioUnitType_Output, kAudioUnitSubType_VoiceProcessingIO, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent component = AudioComponentFindNext(NULL, &description);
	State state = { NULL, 1 };
	if (!component || AudioComponentInstanceNew(component, &state.unit) != noErr)
	{
		printf("FAIL: no unit\n");
		return 1;
	}
	const AudioObjectPropertySelector defaults[] = { kAudioHardwarePropertyDefaultInputDevice, kAudioHardwarePropertyDefaultOutputDevice };
	for (int i = 0; i < 2; i++)
	{
		const AudioObjectPropertyAddress address = { defaults[i], kAudioObjectPropertyScopeGlobal, 0 };
		AudioDeviceID device = kAudioObjectUnknown;
		UInt32 size = sizeof(device);
		if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) != noErr || device == kAudioObjectUnknown)
		{
			printf("PASS (no input or no output device, nothing tested)\n");
			return 0;
		}
	}

	const AudioStreamBasicDescription recorded = { g_rate, kAudioFormatLinearPCM, kAudioFormatFlagsNativeFloatPacked, 4, 1, 4, 1, 32, 0 },
		played = { g_rate, kAudioFormatLinearPCM, kAudioFormatFlagsNativeFloatPacked, 4 * g_channels, 1, 4 * g_channels, g_channels, 32, 0 };
	const AURenderCallbackStruct recorder = { record, &state }, player = { play, &state };
	if (AudioUnitSetProperty(state.unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 1, &recorded, sizeof(recorded)) != noErr
		|| AudioUnitSetProperty(state.unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &played, sizeof(played)) != noErr
		|| AudioUnitSetProperty(state.unit, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global, 0, &recorder, sizeof(recorder)) != noErr
		|| AudioUnitSetProperty(state.unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &player, sizeof(player)) != noErr
		|| AudioUnitInitialize(state.unit) != noErr)
	{
		printf("FAIL: the unit can't be set up\n");
		return 1;
	}

	g_quiet = true;
	const double room = run(&state, 1, 2);
	g_quiet = false;
	const double heard = run(&state, 1, 3), left = run(&state, 0, 6);
	AudioComponentInstanceDispose(state.unit);
	if (state.errors)
	{
		printf("FAIL: %d errors\n", state.errors);
		return 1;
	}
	if (heard < -50 || heard - room < 20)
	{
		printf("PASS (the microphone doesn't hear the speaker: only the running was tested)\n");
		return 0;
	}
	// Usually 40 dB or more. A virtual microphone without a room around it can hit the canceller's weakest delays.
	printf("%s: echo %.1f dB lower\n", heard - left >= 6 ? "PASS" : "FAIL", heard - left);
	return heard - left < 6;
}
