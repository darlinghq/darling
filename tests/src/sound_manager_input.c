// Copyright (C) 2026 Lubos Dolezel
//
// Sound Input Manager (32-bit only, as macOS): the SPB calls on a machine without usable sound
// input: the default device opens but is not connected, nothing can be recorded, and the calls
// that take a reference number fail with siBadRefNum for a closed device.
// Observed on macOS 10.14.4 (i386) on a machine without sound input hardware,
// vd-upstream/mac-probes/rl1207-host6/sound/sp1.c and sp2.c. The checks that name a device
// assume it has no input device called "Built-in Microphone". Build for i386 (x86_64 only prints
// that the test does not apply).
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Input Manager is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include <string.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static int g_completed;
static void completion(SPBPtr pb) { g_completed++; }

int main(void)
{
	NumVersion version = SPBVersion();
	unsigned raw;
	memcpy(&raw, &version, 4);
	CHECK(raw == 0x01058000);

	Str255 name;
	Handle icon = (Handle) 5;
	CHECK(SPBGetIndexedDevice(0, name, &icon) == -221);

	Str255 empty = { 0 };
	long ref = -77;
	CHECK(SPBOpenDevice(empty, siReadPermission, &ref) == 0);
	CHECK(ref != -77 && ref != 0);

	// the default device is not connected and has no sample rate
	short s = -1;
	UnsignedFixed rate = 1;
	OSType type = 0;
	unsigned char buf[16];
	CHECK(SPBGetDeviceInfo(ref, 'dcon', &s) == 0 && s == siDeviceNotConnected);
	CHECK(SPBGetDeviceInfo(ref, 'srat', &rate) == 0 && rate == 0);
	CHECK(SPBGetDeviceInfo(ref, 'ssiz', &s) == 0 && s == 16);
	CHECK(SPBGetDeviceInfo(ref, 'chan', &s) == 0 && s == 2);
	CHECK(SPBGetDeviceInfo(ref, 'comp', &type) == 0 && type == 'sowt');
	CHECK(SPBGetDeviceInfo(ref, 'cont', &s) == 0 && s == 0);
	CHECK(SPBGetDeviceInfo(ref, 'asyn', &s) == 0 && s == 1);
	CHECK(SPBGetDeviceInfo(ref, 'lmet', buf) == -200);
	CHECK(SPBGetDeviceInfo(ref, 'hwbs', buf) == -200);
	static const OSType unsupported[] = { 'qual', 'inav', 'gain', 'sgai', 'plth', 'twos', 'cmpn', 'inpt', 'wide', 'agc ', 'zzzz' };
	for (unsigned i = 0; i < sizeof(unsupported) / sizeof(unsupported[0]); i++)
		CHECK(SPBGetDeviceInfo(ref, unsupported[i], buf) == -32766);

	unsigned char in[16];
	memset(in, 0, sizeof(in));
	*(UnsignedFixed*) in = rate22khz;
	CHECK(SPBSetDeviceInfo(ref, 'srat', in) == -225);
	*(short*) in = 8;
	CHECK(SPBSetDeviceInfo(ref, 'ssiz', in) == -226);
	*(short*) in = 1;
	CHECK(SPBSetDeviceInfo(ref, 'chan', in) == -201);
	*(OSType*) in = 'NONE';
	CHECK(SPBSetDeviceInfo(ref, 'comp', in) == 0);
	*(OSType*) in = siBestQuality;
	CHECK(SPBSetDeviceInfo(ref, 'qual', in) == 0);
	*(short*) in = 1;
	CHECK(SPBSetDeviceInfo(ref, 'cont', in) == 0);
	CHECK(SPBSetDeviceInfo(ref, 'lmet', in) == 0);
	*(OSType*) in = 'none';
	CHECK(SPBSetDeviceInfo(ref, 'sour', in) == -50);
	CHECK(SPBSetDeviceInfo(ref, 'twos', in) == -32766);
	CHECK(SPBSetDeviceInfo(ref, 'gain', in) == -32766);

	long ms = 250, bytes = 1000;
	CHECK(SPBMillisecondsToBytes(ref, &ms) == 0 && ms == 0);
	CHECK(SPBBytesToMilliseconds(ref, &bytes) == 0 && bytes == 2147483647);

	CHECK(SPBPauseRecording(ref) == 0);
	CHECK(SPBResumeRecording(ref) == 0);
	CHECK(SPBStopRecording(ref) == 0);

	// there is nothing to record from
	short status = -9, meter = -9;
	unsigned long a = 9, b = 9, c = 9, d = 9;
	CHECK(SPBGetRecordingStatus(ref, &status, &meter, &a, &b, &c, &d) == -200);
	CHECK(status == -9 && meter == -9 && a == 9 && d == 9);

	static char buffer[4096];
	SPB pb;
	memset(&pb, 0, sizeof(pb));
	pb.inRefNum = ref;
	pb.milliseconds = 200;
	pb.bufferLength = sizeof(buffer);
	pb.bufferPtr = buffer;
	CHECK(SPBRecord(&pb, false) == -200);
	CHECK(pb.error == 0);

	// quirk_async_record_marks_in_progress
	memset(&pb, 0, sizeof(pb));
	pb.inRefNum = ref;
	pb.count = 1000;
	pb.bufferLength = sizeof(buffer);
	pb.bufferPtr = buffer;
	pb.completionRoutine = completion;
	g_completed = 0;
	CHECK(SPBRecord(&pb, true) == -200);
	CHECK(pb.error == 1);
	CHECK(pb.count == 1000);
	CHECK(g_completed == 0);

	memset(&pb, 0, sizeof(pb));
	pb.inRefNum = ref;
	pb.bufferPtr = buffer;
	CHECK(SPBRecord(&pb, false) == -200); // no buffer length
	memset(&pb, 0, sizeof(pb));
	pb.inRefNum = ref;
	pb.bufferLength = sizeof(buffer);
	CHECK(SPBRecord(&pb, false) == -222); // no buffer
	memset(&pb, 0, sizeof(pb));
	pb.inRefNum = 99999;
	pb.bufferLength = sizeof(buffer);
	pb.bufferPtr = buffer;
	pb.count = 100;
	CHECK(SPBRecord(&pb, false) == -32767);

	CHECK(SPBCloseDevice(ref) == 0);
	CHECK(SPBCloseDevice(ref) == -229);
	CHECK(SPBCloseDevice(12345) == -229);
	CHECK(SPBPauseRecording(12345) == -229);
	CHECK(SPBResumeRecording(12345) == -229);
	CHECK(SPBStopRecording(12345) == -229);
	CHECK(SPBGetRecordingStatus(12345, &status, &meter, &a, &b, &c, &d) == -229);
	CHECK(SPBGetDeviceInfo(12345, 'srat', buf) == -229);
	CHECK(SPBSetDeviceInfo(12345, 'srat', buf) == -229);
	CHECK(SPBMillisecondsToBytes(12345, &ms) == -229);
	CHECK(SPBBytesToMilliseconds(12345, &bytes) == -229);

	// a device that does not exist; the device is opened with either permission
	Str255 mic = { 19, 'B', 'u', 'i', 'l', 't', '-', 'i', 'n', ' ', 'M', 'i', 'c', 'r', 'o', 'p', 'h', 'o', 'n', 'e' };
	ref = -77;
	CHECK(SPBOpenDevice(mic, siReadPermission, &ref) == -221);
	CHECK(ref == -77);
	CHECK(SPBOpenDevice(empty, siWritePermission, &ref) == 0 && ref != -77);
	CHECK(SPBCloseDevice(ref) == 0);

	CHECK(SPBSignInDevice(1, mic) == -4);
	CHECK(SPBSignOutDevice(1) == -4);

	// quirk_snd_record_without_input
	Handle snd = NULL;
	Point corner = { 50, 50 };
	CHECK(SndRecord(NULL, corner, siBestQuality, (SndListHandle*) &snd) == -2004);

	if (g_failures)
	{
		printf("FAILED: %d checks\n", g_failures);
		return 1;
	}
	printf("PASS\n");
	return 0;
}

#endif
