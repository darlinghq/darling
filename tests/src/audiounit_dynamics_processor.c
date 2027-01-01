// Copyright (C) 2026 Lubos Dolezel
//
// The dynamics processor effect unit (kAudioUnitType_Effect,
// kAudioUnitSubType_DynamicsProcessor, kAudioUnitManufacturer_Apple): its
// parameters and properties, gain reduction on a loud sine and none on a quiet
// one, downward expansion, linked stereo, the meters and the saved state.
// Parameter ranges and defaults, the sign of CompressionAmount and what the
// amplitude meters show are as observed on macOS 26.7.3. Latency and tail time
// are those of this implementation.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)
#define CHECK_NEAR(a, b, tol) do { double _a = (a), _b = (b); if (!(fabs(_a - _b) <= (tol))) { printf("FAIL %d: %s == %g, expected %g\n", __LINE__, #a, _a, _b); g_failures++; } } while (0)

static void on_alarm(int sig)
{
	(void) sig;
	printf("FAIL: timed out\n");
	fflush(stdout);
	_exit(2);
}

enum { N = 512 };
// The right channel is 20 dB below the left one
static float g_amplitude;
static double g_phase;
static int g_frames;

static OSStatus input(void* ref, AudioUnitRenderActionFlags* flags, const AudioTimeStamp* ts,
	UInt32 bus, UInt32 frames, AudioBufferList* io)
{
	(void) ref; (void) flags; (void) ts; (void) bus;
	for (UInt32 i = 0; i < frames; i++)
	{
		float v = g_amplitude * (float) sin(g_phase);
		g_phase += 2 * M_PI * 1000 / 44100;
		((float*) io->mBuffers[0].mData)[i] = v;
		((float*) io->mBuffers[1].mData)[i] = v / 10;
	}
	return noErr;
}

static float parameter(AudioUnit u, AudioUnitParameterID id)
{
	AudioUnitParameterValue v = -1000;
	CHECK(AudioUnitGetParameter(u, id, kAudioUnitScope_Global, 0, &v) == noErr);
	return v;
}

// Renders two seconds of a sine and returns the gain of each channel in dB,
// measured by the peaks of the last block
static void render(AudioUnit u, float peakDB, double* leftGain, double* rightGain)
{
	static float out[2][N];
	g_amplitude = (float) pow(10, peakDB / 20);
	for (int block = 0; block < 172; block++)
	{
		struct { AudioBufferList list; AudioBuffer second; } abl;
		abl.list.mNumberBuffers = 2;
		for (int c = 0; c < 2; c++)
		{
			abl.list.mBuffers[c].mNumberChannels = 1;
			abl.list.mBuffers[c].mDataByteSize = N * sizeof(float);
			abl.list.mBuffers[c].mData = out[c];
		}
		AudioTimeStamp ts;
		memset(&ts, 0, sizeof(ts));
		ts.mFlags = kAudioTimeStampSampleTimeValid;
		ts.mSampleTime = g_frames;
		g_frames += N;
		AudioUnitRenderActionFlags flags = 0;
		OSStatus s = AudioUnitRender(u, &flags, &ts, 0, N, &abl.list);
		if (s != noErr)
		{
			printf("FAIL: AudioUnitRender %d\n", (int) s);
			g_failures++;
			break;
		}
		// The result may be in a buffer of the unit
		for (int c = 0; c < 2; c++)
			if (abl.list.mBuffers[c].mData != out[c])
				memcpy(out[c], abl.list.mBuffers[c].mData, sizeof(out[c]));
	}
	float left = 0, right = 0;
	for (int i = 0; i < N; i++)
	{
		left = fmaxf(left, fabsf(out[0][i]));
		right = fmaxf(right, fabsf(out[1][i]));
	}
	*leftGain = 20 * log10(left) - peakDB;
	*rightGain = 20 * log10(right) - (peakDB - 20);
}

int main(void)
{
	signal(SIGALRM, on_alarm);
	alarm(120);

	AudioComponentDescription d = { kAudioUnitType_Effect, kAudioUnitSubType_DynamicsProcessor, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent c = AudioComponentFindNext(NULL, &d);
	CHECK(c != NULL);
	AudioUnit u = NULL;
	if (c)
		CHECK(AudioComponentInstanceNew(c, &u) == noErr);
	if (!u)
	{
		printf("FAIL: no dynamics processor unit\n");
		return 1;
	}

	AudioUnitParameterID ids[16];
	UInt32 size = sizeof(ids);
	CHECK(AudioUnitGetProperty(u, kAudioUnitProperty_ParameterList, kAudioUnitScope_Global, 0, ids, &size) == noErr);
	CHECK(size == 7 * sizeof(ids[0]));

	static const float ranges[7][3] = {
		{ -100, 20, -15 }, { 0.1f, 40, 5.6f }, { 1, 50, 1 }, { -120, 0, -100 },
		{ 0.001f, 0.3f, 0.05f }, { 0.01f, 3, 0.03f }, { -40, 40, 0 }
	};
	for (AudioUnitParameterID id = 0; id < 7; id++)
	{
		AudioUnitParameterInfo info;
		memset(&info, 0, sizeof(info));
		size = sizeof(info);
		CHECK(AudioUnitGetProperty(u, kAudioUnitProperty_ParameterInfo, kAudioUnitScope_Global, id, &info, &size) == noErr);
		CHECK_NEAR(info.minValue, ranges[id][0], 1e-5);
		CHECK_NEAR(info.maxValue, ranges[id][1], 1e-5);
		CHECK_NEAR(info.defaultValue, ranges[id][2], 1e-5);
		CHECK_NEAR(parameter(u, id), ranges[id][2], 1e-5);
		CHECK(info.cfNameString != NULL);
	}

	AURenderCallbackStruct cb = { input, NULL };
	CHECK(AudioUnitSetProperty(u, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof(cb)) == noErr);
	CHECK(AudioUnitInitialize(u) == noErr);

	Float64 latency = -1, tail = -1;
	size = sizeof(latency);
	CHECK(AudioUnitGetProperty(u, kAudioUnitProperty_Latency, kAudioUnitScope_Global, 0, &latency, &size) == noErr);
	CHECK(latency == 0);
	size = sizeof(tail);
	CHECK(AudioUnitGetProperty(u, kAudioUnitProperty_TailTime, kAudioUnitScope_Global, 0, &tail, &size) == noErr);
	CHECK_NEAR(tail, parameter(u, kDynamicsProcessorParam_ReleaseTime), 1e-6);

	CHECK(AudioUnitSetParameter(u, kDynamicsProcessorParam_Threshold, kAudioUnitScope_Global, 0, -20, 0) == noErr);
	CHECK(AudioUnitSetParameter(u, kDynamicsProcessorParam_HeadRoom, kAudioUnitScope_Global, 0, 5, 0) == noErr);
	CHECK(AudioUnitSetParameter(u, kDynamicsProcessorParam_CompressionAmount, kAudioUnitScope_Global, 0, 1, 0) == noErr);

	double left, right;

	// Loud: compressed, kept below threshold + headroom, both channels alike
	render(u, -3, &left, &right);
	float compression = parameter(u, kDynamicsProcessorParam_CompressionAmount);
	CHECK(compression > 6);
	CHECK(left < -6 && -3 + left < -14.5);
	CHECK_NEAR(right, left, 0.05);
	CHECK_NEAR(left, -compression, 0.5);
	CHECK_NEAR(parameter(u, kDynamicsProcessorParam_InputAmplitude), -3, 1);
	CHECK_NEAR(parameter(u, kDynamicsProcessorParam_OutputAmplitude),
		parameter(u, kDynamicsProcessorParam_InputAmplitude) - compression, 0.01);

	// Quiet: untouched
	render(u, -40, &left, &right);
	CHECK_NEAR(parameter(u, kDynamicsProcessorParam_CompressionAmount), 0, 0.01);
	CHECK_NEAR(left, 0, 0.05);
	CHECK_NEAR(right, 0, 0.05);

	// Makeup gain, which OutputAmplitude does not include
	AudioUnitSetParameter(u, kDynamicsProcessorParam_MasterGain, kAudioUnitScope_Global, 0, 6, 0);
	render(u, -40, &left, &right);
	CHECK_NEAR(left, 6, 0.05);
	CHECK_NEAR(parameter(u, kDynamicsProcessorParam_OutputAmplitude),
		parameter(u, kDynamicsProcessorParam_InputAmplitude), 0.01);
	AudioUnitSetParameter(u, kDynamicsProcessorParam_MasterGain, kAudioUnitScope_Global, 0, 0, 0);

	// Expansion: 10 dB below the expansion threshold at 2:1 loses another 10 dB
	AudioUnitSetParameter(u, kDynamicsProcessorParam_ExpansionThreshold, kAudioUnitScope_Global, 0, -30, 0);
	AudioUnitSetParameter(u, kDynamicsProcessorParam_ExpansionRatio, kAudioUnitScope_Global, 0, 2, 0);
	render(u, -40, &left, &right);
	CHECK_NEAR(left, -10, 1);
	CHECK_NEAR(parameter(u, kDynamicsProcessorParam_CompressionAmount), 10, 1);

	// The saved state brings the parameters back
	CFPropertyListRef state = NULL;
	size = sizeof(state);
	CHECK(AudioUnitGetProperty(u, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &state, &size) == noErr);
	AudioUnitSetParameter(u, kDynamicsProcessorParam_Threshold, kAudioUnitScope_Global, 0, 0, 0);
	AudioUnitSetParameter(u, kDynamicsProcessorParam_ExpansionRatio, kAudioUnitScope_Global, 0, 1, 0);
	if (state)
	{
		CHECK(AudioUnitSetProperty(u, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &state, sizeof(state)) == noErr);
		CFRelease(state);
		CHECK_NEAR(parameter(u, kDynamicsProcessorParam_Threshold), -20, 0);
		CHECK_NEAR(parameter(u, kDynamicsProcessorParam_ExpansionRatio), 2, 0);
	}

	CHECK(AudioUnitUninitialize(u) == noErr);
	CHECK(AudioComponentInstanceDispose(u) == noErr);

	if (g_failures)
		printf("FAIL: %d check(s) failed\n", g_failures);
	else
		printf("PASS\n");
	fflush(stdout);
	return g_failures ? 1 : 0;
}
