// A render callback of a unit that converts is given buffers of the size asked for and may write
// into them. At equal rates it gets the time of the render; else it counts its own frames.
#include <AudioToolbox/AudioToolbox.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

static int g_failures;
static const char* g_case;

#define CHECK_EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { printf("FAIL %s, line %d: %s == %ld, expected %ld\n", g_case, __LINE__, #a, _a, _b); g_failures++; } } while (0)

enum { kMaxRender = 8192 };

static UInt32 g_channels;
static int g_calls;	// in the current render
static Float64 g_time;	// the sample time expected from the next call

static OSStatus source(void* refCon, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* ts, UInt32 bus, UInt32 frames, AudioBufferList* io)
{
	(void) refCon; (void) flags; (void) bus;
	CHECK_EQ(io->mNumberBuffers, g_channels);
	for (UInt32 b = 0; b < io->mNumberBuffers; b++)
	{
		if (!io->mBuffers[b].mData || io->mBuffers[b].mDataByteSize != frames * sizeof(float))
		{
			printf("FAIL %s: callback given mData %p, %u bytes for %u frames\n", g_case, io->mBuffers[b].mData, (unsigned) io->mBuffers[b].mDataByteSize, (unsigned) frames);
			g_failures++;
			return -50;
		}
	}
	CHECK_EQ(ts->mSampleTime, g_time);
	for (UInt32 b = 0; b < io->mNumberBuffers; b++)
		for (UInt32 i = 0; i < frames; i++)
			((float*) io->mBuffers[b].mData)[i] = (float) ((ts->mSampleTime + i) / 10000.0 + b);
	g_calls++;
	g_time += frames;
	return noErr;
}

// Renders and, without a rate conversion, checks that the output continues the ramp
static void render(AudioUnit u, UInt32 frames, Float64 sampleTime, int ramp)
{
	static float out[2][kMaxRender];
	// AudioBufferList declares room for one buffer; the union adds the second
	static union { AudioBufferList list; char room[sizeof(AudioBufferList) + sizeof(AudioBuffer)]; } io;
	AudioUnitRenderActionFlags flags = 0;
	AudioTimeStamp ts;
	memset(&ts, 0, sizeof(ts));
	ts.mFlags = kAudioTimeStampSampleTimeValid;
	ts.mSampleTime = sampleTime;
	io.list.mNumberBuffers = 2;
	for (UInt32 b = 0; b < 2; b++)
	{
		io.list.mBuffers[b].mNumberChannels = 1;
		io.list.mBuffers[b].mDataByteSize = frames * sizeof(float);
		io.list.mBuffers[b].mData = out[b];
	}

	g_calls = 0;
	CHECK_EQ(AudioUnitRender(u, &flags, &ts, 0, frames, &io.list), noErr);
	CHECK_EQ(g_calls > 0, 1);
	// What the unit puts into the second channel of a mono source is not checked
	for (UInt32 b = 0; ramp && b < g_channels; b++)
	{
		const float* p = (const float*) io.list.mBuffers[b].mData;
		for (UInt32 i = 0; i < frames; i++)
		{
			const float expected = (float) ((sampleTime + i) / 10000.0 + b);
			if (p[i] != expected)
			{
				printf("FAIL %s, sample time %.0f: buffer %u, sample %u == %f, expected %f\n", g_case, sampleTime, (unsigned) b, (unsigned) i, p[i], expected);
				g_failures++;
				break;
			}
		}
	}
}

// maxFrames 0 leaves the default; it is set after the callback and before the unit is initialized
static void test(const char* name, OSType type, OSType subType, Float64 inputRate, UInt32 channels, UInt32 maxFrames, UInt32 frames)
{
	// Continuous renders, a jump forward, a jump back, one more forward, and a reset before the last two
	const UInt32 times[] = { 1000, 1000 + frames, 10000, 3000, 3000 + frames + 88, 20000, 20000 + frames };
	AudioComponentDescription d = { type, subType, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent c = AudioComponentFindNext(NULL, &d);
	AudioUnit u = NULL;
	AURenderCallbackStruct cb = { source, NULL };
	const int resampled = inputRate != 44100;
	// Non-interleaved float: one buffer per channel
	AudioStreamBasicDescription in = { inputRate, kAudioFormatLinearPCM,
		kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | kAudioFormatFlagIsNonInterleaved, 4, 1, 4, channels, 32, 0 };
	AudioStreamBasicDescription out = in;
	out.mSampleRate = 44100;
	out.mChannelsPerFrame = 2;
	g_case = name;
	g_channels = channels;
	CHECK_EQ(AudioComponentInstanceNew(c, &u), noErr);
	if (!u)
		return;
	CHECK_EQ(AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &in, sizeof(in)), noErr);
	CHECK_EQ(AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &out, sizeof(out)), noErr);
	CHECK_EQ(AudioUnitSetProperty(u, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof(cb)), noErr);
	if (maxFrames)
		CHECK_EQ(AudioUnitSetProperty(u, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &maxFrames, sizeof(maxFrames)), noErr);
	CHECK_EQ(AudioUnitInitialize(u), noErr);

	Float64 end = 0;
	for (size_t i = 0; i < sizeof(times) / sizeof(times[0]); i++)
	{
		if (i == 5)
			CHECK_EQ(AudioUnitReset(u, kAudioUnitScope_Global, 0), noErr);
		if (!resampled || i == 0 || i == 5)
			g_time = times[i];
		else if (times[i] > end)
			g_time += times[i] - end;
		end = times[i] + frames;
		render(u, frames, times[i], !resampled);
	}
	AudioUnitUninitialize(u);
	AudioComponentInstanceDispose(u);
}

// A converter that nothing feeds fails the render, before a callback was set and after it was removed.
// The status follows the public header and GenericOutputAU; macOS's value for this unit is not measured.
// Each render has its own sample time: the unit does not render a time twice, even after a failure.
static void test_no_input(void)
{
	AudioComponentDescription d = { kAudioUnitType_FormatConverter, kAudioUnitSubType_AUConverter, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent c = AudioComponentFindNext(NULL, &d);
	AudioUnit u = NULL;
	AudioStreamBasicDescription in = { 96000, kAudioFormatLinearPCM,
		kAudioFormatFlagIsFloat | kAudioFormatFlagIsPacked | kAudioFormatFlagIsNonInterleaved, 4, 1, 4, 1, 32, 0 };
	AudioStreamBasicDescription out = in;
	AURenderCallbackStruct cb = { source, NULL }, none = { NULL, NULL };
	static float samples[2][512];
	static union { AudioBufferList list; char room[sizeof(AudioBufferList) + sizeof(AudioBuffer)]; } io;
	AudioUnitRenderActionFlags flags = 0;
	AudioTimeStamp ts;

	out.mSampleRate = 44100;
	out.mChannelsPerFrame = 2;
	g_case = "converter without input";
	g_channels = 1;
	memset(&ts, 0, sizeof(ts));
	ts.mFlags = kAudioTimeStampSampleTimeValid;
	io.list.mNumberBuffers = 2;
	for (UInt32 b = 0; b < 2; b++)
	{
		io.list.mBuffers[b].mNumberChannels = 1;
		io.list.mBuffers[b].mDataByteSize = sizeof(samples[b]);
		io.list.mBuffers[b].mData = samples[b];
	}
	// Shows how far it got, and keeps what was already reported, if a render crashes
	printf("INFO %s\n", g_case);
	fflush(stdout);

	CHECK_EQ(AudioComponentInstanceNew(c, &u), noErr);
	if (!u)
		return;
	CHECK_EQ(AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Input, 0, &in, sizeof(in)), noErr);
	CHECK_EQ(AudioUnitSetProperty(u, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &out, sizeof(out)), noErr);
	CHECK_EQ(AudioUnitInitialize(u), noErr);
	CHECK_EQ(AudioUnitRender(u, &flags, &ts, 0, 512, &io.list), kAudioUnitErr_NoConnection);

	CHECK_EQ(AudioUnitSetProperty(u, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof(cb)), noErr);
	ts.mSampleTime = g_time = 512;
	g_calls = 0;
	CHECK_EQ(AudioUnitRender(u, &flags, &ts, 0, 512, &io.list), noErr);
	CHECK_EQ(g_calls > 0, 1);

	CHECK_EQ(AudioUnitSetProperty(u, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &none, sizeof(none)), noErr);
	g_calls = 0;
	ts.mSampleTime = 1024;
	CHECK_EQ(AudioUnitRender(u, &flags, &ts, 0, 512, &io.list), kAudioUnitErr_NoConnection);
	CHECK_EQ(g_calls, 0);
	AudioUnitUninitialize(u);
	AudioComponentInstanceDispose(u);
}

int main(void)
{
	const OSType converterType = kAudioUnitType_FormatConverter, converter = kAudioUnitSubType_AUConverter;
	const OSType outputType = kAudioUnitType_Output, generic = kAudioUnitSubType_GenericOutput;
	test("converter, same rate", converterType, converter, 44100, 1, 0, 512);
	test("converter, two channels", converterType, converter, 44100, 2, 0, 512);
	test("converter, resampled", converterType, converter, 96000, 1, 512, 512);
	test("converter, raised slice", converterType, converter, 44100, 1, kMaxRender, kMaxRender);
	test("generic output, same rate", outputType, generic, 44100, 1, 0, 512);
	test("generic output, resampled", outputType, generic, 96000, 1, 512, 512);
	test("generic output, raised slice", outputType, generic, 44100, 1, kMaxRender, kMaxRender);
	test_no_input();

	if (!g_failures)
		printf("PASS\n");
	return g_failures != 0;
}
