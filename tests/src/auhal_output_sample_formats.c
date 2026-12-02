// Copyright (C) 2026 Lubos Dolezel
//
// The default output unit takes any linear PCM sample format on its input: the unit converts what the client renders
// to the format of the device. The test starts the unit (kAudioUnitSubType_DefaultOutput) with 16 and 32 bit signed
// integer and 32 bit float samples, interleaved and not, at 44100 Hz stereo, and checks that AudioOutputUnitStart
// succeeds, that the render callback is called with buffers of the format that was set (one buffer or one per channel)
// and with frames to fill, and that a mono format works as well. The callback renders silence.
// Prints SKIP when the system has no default output device (AudioOutputUnitStart fails with an error other than
// kAudioDeviceUnsupportedFormatError ('!dat'), which is the failure this test is about).
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

typedef struct {
	volatile int calls;
	volatile int wrongBuffers;
	volatile int noFrames;
	UInt32 expectedBuffers;
} State;

static OSStatus render(void *ref, AudioUnitRenderActionFlags *flags, const AudioTimeStamp *time, UInt32 bus, UInt32 frames, AudioBufferList *data)
{
	State *state = ref;
	if (data->mNumberBuffers != state->expectedBuffers)
		state->wrongBuffers++;
	if (frames == 0)
		state->noFrames++;
	for (UInt32 i = 0; i < data->mNumberBuffers; i++)
		memset(data->mBuffers[i].mData, 0, data->mBuffers[i].mDataByteSize);
	state->calls++;
	return noErr;
}

// Returns 1 when the format was played, 0 when the system has no output device
static int try_format(const char *name, UInt32 flags, UInt32 bits, UInt32 channels)
{
	AudioComponentDescription desc = { kAudioUnitType_Output, kAudioUnitSubType_DefaultOutput, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent component = AudioComponentFindNext(NULL, &desc);
	AudioUnit unit = NULL;
	if (!component || AudioComponentInstanceNew(component, &unit) != noErr)
		return 0;

	const int nonInterleaved = (flags & kAudioFormatFlagIsNonInterleaved) != 0;
	AudioStreamBasicDescription format = { 0 };
	format.mSampleRate = 44100;
	format.mFormatID = kAudioFormatLinearPCM;
	format.mFormatFlags = flags | kAudioFormatFlagIsPacked;
	format.mFramesPerPacket = 1;
	format.mChannelsPerFrame = channels;
	format.mBitsPerChannel = bits;
	format.mBytesPerFrame = format.mBytesPerPacket = (nonInterleaved ? 1 : channels) * bits / 8;

	State state = { 0, 0, 0, nonInterleaved ? channels : 1 };
	AURenderCallbackStruct callback = { render, &state };
	OSStatus status = AudioUnitSetProperty(unit, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &format, sizeof(format));
	if (status != noErr)
		printf("%s: setting the format returned %d\n", name, (int) status);
	CHECK(status == noErr);
	CHECK(AudioUnitSetProperty(unit, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &callback, sizeof(callback)) == noErr);
	CHECK(AudioUnitInitialize(unit) == noErr);

	status = AudioOutputUnitStart(unit);
	if (status != noErr)
		printf("%s: AudioOutputUnitStart returned %d ('%.4s')\n", name, (int) status, (const char *) &(UInt32){ __builtin_bswap32((UInt32) status) });
	if (status != noErr && status != (OSStatus) kAudioDeviceUnsupportedFormatError)
	{
		AudioComponentInstanceDispose(unit);
		return 0;
	}
	CHECK(status == noErr);
	for (int i = 0; i < 40 && state.calls < 3; i++)
		usleep(50000);
	AudioOutputUnitStop(unit);
	AudioUnitUninitialize(unit);
	AudioComponentInstanceDispose(unit);

	if (status == noErr)
	{
		printf("%s: %d callbacks\n", name, state.calls);
		CHECK(state.calls >= 3);
		CHECK(state.wrongBuffers == 0);
		CHECK(state.noFrames == 0);
	}
	return 1;
}

int main(void)
{
	setbuf(stdout, NULL);
	const UInt32 inter = 0, planar = kAudioFormatFlagIsNonInterleaved;
	const UInt32 sint = kAudioFormatFlagIsSignedInteger | kAudioFormatFlagsNativeEndian, flt = kAudioFormatFlagIsFloat | kAudioFormatFlagsNativeEndian;
	if (!try_format("float32 interleaved stereo", flt | inter, 32, 2))
	{
		printf("SKIP no default output device\n");
		return 0;
	}
	try_format("float32 non-interleaved stereo", flt | planar, 32, 2);
	try_format("sint16 interleaved stereo", sint | inter, 16, 2);
	try_format("sint16 non-interleaved stereo", sint | planar, 16, 2);
	try_format("sint32 interleaved stereo", sint | inter, 32, 2);
	try_format("sint16 interleaved mono", sint | inter, 16, 1);

	if (g_failures)
		printf("FAILED %d checks\n", g_failures);
	else
		printf("PASS auhal_output_sample_formats\n");
	return g_failures != 0;
}
