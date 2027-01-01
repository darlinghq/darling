// Copyright (C) 2026 Lubos Dolezel
//
// The voice processing I/O unit (kAudioUnitSubType_VoiceProcessingIO): both directions are enabled from the start, its
// settings have the documented values and can be changed, and one unit records and plays 16 kHz mono 16-bit samples on
// two devices chosen by element. Muting gives the client silence. Default values as on macOS 27.3.
// Without an input or an output device only the settings are tested, and without a sound server of the run's own too (exit status
// 77; --real-microphone uses the real one, private_sound_input.h). Prints PASS or FAIL lines.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreAudio/CoreAudio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "private_sound_input.h"

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

typedef struct {
	AudioUnit unit;
	volatile int recorded, played, errors, peak;
} State;

static OSStatus play(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *time, UInt32 bus, UInt32 frames, AudioBufferList *data)
{
	State *state = ref;
	if (bus != 0 || data->mNumberBuffers != 1 || data->mBuffers[0].mDataByteSize != frames * 2)
		state->errors++;
	memset(data->mBuffers[0].mData, 0, data->mBuffers[0].mDataByteSize);
	state->played += frames;
	return noErr;
}

static OSStatus record(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *time, UInt32 bus, UInt32 frames, AudioBufferList *unused)
{
	State *state = ref;
	SInt16 samples[8192];
	AudioBufferList list = { 1, { { 1, frames * 2, samples } } };
	if (bus != 1 || frames > 8192 || AudioUnitRender(state->unit, flags, time, bus, frames, &list) != noErr)
	{
		state->errors++;
		return noErr;
	}
	for (UInt32 i = 0; i < frames; i++)
		if (abs(samples[i]) > state->peak)
			state->peak = abs(samples[i]);
	state->recorded += frames;
	return noErr;
}

static UInt32 get(AudioUnit unit, AudioUnitPropertyID property, AudioUnitScope scope, AudioUnitElement element)
{
	UInt32 value = 0xdead, size = sizeof(value);
	return AudioUnitGetProperty(unit, property, scope, element, &value, &size) == noErr ? value : 0xbad;
}

static OSStatus set(AudioUnit unit, AudioUnitPropertyID property, AudioUnitScope scope, AudioUnitElement element, UInt32 value)
{
	return AudioUnitSetProperty(unit, property, scope, element, &value, sizeof(value));
}

static AudioDeviceID default_device(AudioObjectPropertySelector selector)
{
	AudioObjectPropertyAddress address = { selector, kAudioObjectPropertyScopeGlobal, 0 };
	AudioDeviceID device = kAudioObjectUnknown;
	UInt32 size = sizeof(device);
	return AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, NULL, &size, &device) == noErr ? device : kAudioObjectUnknown;
}

static void test_settings(AudioUnit unit)
{
	CHECK(get(unit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Input, 1) == 1);
	CHECK(get(unit, kAudioOutputUnitProperty_EnableIO, kAudioUnitScope_Output, 0) == 1);

	AudioStreamBasicDescription format;
	UInt32 size = sizeof(format);
	CHECK(AudioUnitGetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 1, &format, &size) == noErr);
	CHECK(format.mChannelsPerFrame == 1 && format.mBitsPerChannel == 32 && (format.mFormatFlags & kAudioFormatFlagIsFloat));

	CHECK(get(unit, kAUVoiceIOProperty_BypassVoiceProcessing, kAudioUnitScope_Global, 0) == 0);
	CHECK(get(unit, kAUVoiceIOProperty_VoiceProcessingEnableAGC, kAudioUnitScope_Global, 0) == 1);
	CHECK(get(unit, kAUVoiceIOProperty_MuteOutput, kAudioUnitScope_Global, 0) == 0);
	const AudioUnitPropertyID settings[] = { kAUVoiceIOProperty_BypassVoiceProcessing, kAUVoiceIOProperty_VoiceProcessingEnableAGC, kAUVoiceIOProperty_MuteOutput };
	for (int i = 0; i < 3; i++)
	{
		const UInt32 before = get(unit, settings[i], kAudioUnitScope_Global, 0);
		CHECK(set(unit, settings[i], kAudioUnitScope_Global, 0, !before) == noErr);
		CHECK(get(unit, settings[i], kAudioUnitScope_Global, 0) == !before);
		CHECK(set(unit, settings[i], kAudioUnitScope_Global, 1, before) == noErr);
		CHECK(AudioUnitSetProperty(unit, settings[i], kAudioUnitScope_Global, 0, &before, 2) != noErr);
		CHECK(get(unit, settings[i], kAudioUnitScope_Global, 0) == before);
	}
	CHECK(set(unit, kAUVoiceIOProperty_VoiceProcessingEnableAGC, kAudioUnitScope_Global, 0, 7) != noErr);

	AUVoiceIOOtherAudioDuckingConfiguration ducking = { 1, 99 };
	size = sizeof(ducking);
	CHECK(AudioUnitGetProperty(unit, kAUVoiceIOProperty_OtherAudioDuckingConfiguration, kAudioUnitScope_Global, 0, &ducking, &size) == noErr);
	CHECK(size == 8 && !ducking.mEnableAdvancedDucking && ducking.mDuckingLevel == kAUVoiceIOOtherAudioDuckingLevelDefault);
	ducking.mDuckingLevel = kAUVoiceIOOtherAudioDuckingLevelMin;
	CHECK(AudioUnitSetProperty(unit, kAUVoiceIOProperty_OtherAudioDuckingConfiguration, kAudioUnitScope_Global, 0, &ducking, size) == noErr);
}

static void run(State *state)
{
	state->recorded = state->played = state->peak = 0;
	CHECK(AudioOutputUnitStart(state->unit) == noErr);
	for (int i = 0; i < 60 && (state->recorded < 16000 || state->played < 16000); i++)
		usleep(50000);
	AudioOutputUnitStop(state->unit);
	printf("recorded %d played %d errors %d peak %d\n", state->recorded, state->played, state->errors, state->peak);
	CHECK(state->recorded >= 16000);
	CHECK(state->played >= 16000);
	CHECK(state->errors == 0);
}

int main(int argc, char **argv)
{
	AudioComponentDescription description = { kAudioUnitType_Output, kAudioUnitSubType_VoiceProcessingIO, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent component = AudioComponentFindNext(NULL, &description);
	State state = { NULL };
	int skipped = 0;
	CHECK(component != NULL);
	if (!component || AudioComponentInstanceNew(component, &state.unit) != noErr)
	{
		printf("FAIL: no unit\n");
		return 1;
	}
	test_settings(state.unit);

	const AudioDeviceID input = default_device(kAudioHardwarePropertyDefaultInputDevice), output = default_device(kAudioHardwarePropertyDefaultOutputDevice);
	if (input == kAudioObjectUnknown || output == kAudioObjectUnknown)
		printf("no input or output device: settings only\n");
	else if (!sound_input_allowed(argc, (const char *const *)argv))
		skipped = 1;
	else
	{
		AudioUnit unit = state.unit;
		CHECK(set(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 1, input) == noErr);
		CHECK(set(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 0, output) == noErr);
		const AudioStreamBasicDescription format = { 16000, kAudioFormatLinearPCM,
			kAudioFormatFlagIsSignedInteger | kAudioFormatFlagIsPacked, 2, 1, 2, 1, 16, 0 };
		CHECK(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 1, &format, sizeof(format)) == noErr);
		CHECK(AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &format, sizeof(format)) == noErr);
		const AURenderCallbackStruct recorder = { record, &state }, player = { play, &state };
		CHECK(AudioUnitSetProperty(unit, kAudioOutputUnitProperty_SetInputCallback, kAudioUnitScope_Global, 0, &recorder, sizeof(recorder)) == noErr);
		CHECK(AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &player, sizeof(player)) == noErr);
		CHECK(AudioUnitInitialize(unit) == noErr);
		CHECK(get(unit, kAudioOutputUnitProperty_CurrentDevice, kAudioUnitScope_Global, 1) == input);
		run(&state);
		const int heard = state.peak;
		CHECK(set(unit, kAUVoiceIOProperty_MuteOutput, kAudioUnitScope_Global, 0, 1) == noErr);
		run(&state);
		CHECK(state.peak == 0);
		CHECK(set(unit, kAUVoiceIOProperty_MuteOutput, kAudioUnitScope_Global, 0, 0) == noErr);
		run(&state);
		CHECK((state.peak > 0) == (heard > 0));
		AudioUnitUninitialize(unit);
	}
	CHECK(AudioComponentInstanceDispose(state.unit) == noErr);
	if (!g_failures)
		printf(skipped ? "SKIPPED\n" : "PASS\n");
	return g_failures ? 1 : skipped ? SOUND_INPUT_SKIP : 0;
}
