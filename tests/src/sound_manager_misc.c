// Copyright (C) 2026 Lubos Dolezel
//
// Sound Manager remainder (32-bit only, as macOS) that needs no sound device: the UPP routines, the
// channel information calls on a channel that does not exist, sound preferences, the mixer and sound
// component calls without an output device or a component instance. Observed on macOS 10.14.4 (i386)
// on a machine without sound hardware, vd-upstream/mac-probes/rl1207-host6/sound/sp3.c, sp4.c, sp5b.c.
// Build for i386 (x86_64 only prints that the test does not apply).
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager calls are 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <string.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_called;
static Boolean paramProc(SoundParamBlockPtr* pb) { g_called++; return true; }
static void completionProc(SPBPtr pb) { g_called++; }
static void interruptProc(SPBPtr pb, Ptr data, short peak, long size) { g_called += size; }
static Boolean fillProc(SoundComponentDataPtr* data, void* refCon) { g_called++; return false; }

static void test_upps(void)
{
	// a UPP is the routine
	CHECK(NewSoundParamUPP(paramProc) == paramProc);
	CHECK(NewSICompletionUPP(completionProc) == completionProc);
	CHECK(NewSIInterruptUPP(interruptProc) == interruptProc);
	CHECK(NewSoundConverterFillBufferDataUPP(fillProc) == fillProc);

	SPB pb;
	memset(&pb, 0, sizeof(pb));
	g_called = 0;
	InvokeSICompletionUPP(&pb, NewSICompletionUPP(completionProc));
	CHECK(g_called == 1);
	g_called = 0;
	InvokeSIInterruptUPP(&pb, NULL, 0, 7, NewSIInterruptUPP(interruptProc));
	CHECK(g_called == 7);
	g_called = 0;
	SoundParamBlockPtr block = NULL;
	CHECK(InvokeSoundParamUPP(&block, NewSoundParamUPP(paramProc)) == true);
	CHECK(g_called == 1);
	g_called = 0;
	SoundComponentDataPtr data = NULL;
	CHECK(InvokeSoundConverterFillBufferDataUPP(&data, NULL, NewSoundConverterFillBufferDataUPP(fillProc)) == false);
	CHECK(g_called == 1);

	DisposeSICompletionUPP(completionProc);
	DisposeSIInterruptUPP(interruptProc);
	DisposeSoundParamUPP(paramProc);
	DisposeSoundConverterFillBufferDataUPP(fillProc);
}

static void test_channel_info(void)
{
	unsigned long value = 0;
	CHECK(SndGetInfo(NULL, 'srat', &value) == -205);
	CHECK(SndSetInfo(NULL, 'srat', &value) == -205);
	CHECK(SndGetInfo(NULL, 'volu', &value) == -205);
	CHECK(SndSetInfo(NULL, 'volu', NULL) == -205);
}

static void test_preferences(void)
{
	// the name is made up for this process: macOS keeps a preference for later runs
	Str255 a, b = { 1, 'b' }, empty = { 0 };
	a[0] = (unsigned char) sprintf((char*) a + 1, "t%d", (int) getpid());
	Handle out = NewHandle(0), in = NewHandle(3);
	memcpy(*in, "xyz", 3);

	CHECK(GetSoundPreference('zzzz', a, out) == -192);
	CHECK(SetSoundPreference('zzzz', a, in) == 0);
	CHECK(GetSoundPreference('zzzz', a, out) == 0);
	CHECK(GetHandleSize(out) == 3 && memcmp(*out, "xyz", 3) == 0);
	CHECK(GetSoundPreference('zzzz', b, out) == -192);
	CHECK(GetSoundPreference('yyyy', a, out) == -192);

	Handle longer = NewHandle(5);
	memcpy(*longer, "12345", 5);
	CHECK(SetSoundPreference('zzzz', a, longer) == 0);
	CHECK(GetSoundPreference('zzzz', a, out) == 0);
	CHECK(GetHandleSize(out) == 5 && memcmp(*out, "12345", 5) == 0);

	CHECK(SetSoundPreference('zzzz', empty, in) == -50);
	CHECK(GetSoundPreference('zzzz', empty, out) == -50);
	CHECK(GetSoundPreference('zzzz', a, NULL) == -50);
	DisposeHandle(out);
	DisposeHandle(in);
	DisposeHandle(longer);
}

static void test_mixer_and_components(void)
{
	// quirk_open_mixer_without_output; this test has no sound device, so it must fail the same way
	SoundComponentData desc;
	memset(&desc, 0, sizeof(desc));
	desc.format = 'twos';
	desc.numChannels = 2;
	desc.sampleSize = 16;
	desc.sampleRate = rate44khz;
	ComponentInstance mixer = (ComponentInstance) -1;
	SndChannelPtr probe = NULL;
	if (SndNewChannel(&probe, sampledSynth, initMono, NULL) != 0)
	{
		CHECK(OpenMixerSoundComponent(&desc, 0, &mixer) == -206);
		CHECK(mixer == (ComponentInstance) -1);
		desc.format = 'zzzz';
		CHECK(OpenMixerSoundComponent(&desc, 0, &mixer) == -206);
	}
	else
		SndDisposeChannel(probe, true);
	CHECK(CloseMixerSoundComponent(NULL) == -3000);

	// calls on an instance that does not exist
	const ComponentResult bad = (ComponentResult) 0x80008001;
	SoundSource source = NULL;
	ComponentInstance other = NULL;
	SoundComponentDataPtr dataPtr = NULL;
	short status;
	unsigned long u1, u2;
	CHECK(SoundComponentInitOutputDevice(NULL, 0) == bad);
	CHECK(SoundComponentSetSource(NULL, NULL, NULL) == bad);
	CHECK(SoundComponentGetSource(NULL, NULL, &other) == bad);
	CHECK(SoundComponentGetSourceData(NULL, &dataPtr) == bad);
	CHECK(SoundComponentSetOutput(NULL, &desc, &dataPtr) == bad);
	CHECK(SoundComponentAddSource(NULL, &source) == bad);
	CHECK(SoundComponentRemoveSource(NULL, NULL) == bad);
	CHECK(SoundComponentGetInfo(NULL, NULL, 'volu', &status) == bad);
	CHECK(SoundComponentSetInfo(NULL, NULL, 'volu', &status) == bad);
	CHECK(SoundComponentStartSource(NULL, 0, NULL) == bad);
	CHECK(SoundComponentStopSource(NULL, 0, NULL) == bad);
	CHECK(SoundComponentPauseSource(NULL, 0, NULL) == bad);
	CHECK(SoundComponentPlaySourceBuffer(NULL, NULL, NULL, 0) == bad);
	CHECK(SndInputGetStatus(NULL, &status, &u1, &u2) == bad);
	CHECK(SndInputPauseRecording(NULL) == bad);
	CHECK(SndInputResumeRecording(NULL) == bad);
	CHECK(SndInputStopRecording(NULL) == bad);
	CHECK(SndInputInitHardware(NULL) == bad);
	CHECK(SndInputGetDeviceInfo(NULL, 'srat', &u1) == bad);
	CHECK(SndInputSetDeviceInfo(NULL, 'srat', &u1) == bad);
}

int main(void)
{
	test_upps();
	test_channel_info();
	test_preferences();
	test_mixer_and_components();
	if (g_failures)
	{
		printf("FAILED: %d checks\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}

#endif
