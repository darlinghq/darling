// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The Sound Manager (32-bit only) with a sound server that does not answer ("hung": it takes the connection and never replies) or that
// is gone ("refused"). SndNewChannel fails with an error (-2004, the error that a Mac without a sound device gives), SetSoundOutputInfo,
// GetSoundOutputInfo and the volume calls report that there is no output device, and none of them waits for the server for ever:
// the calls of the whole test come back in less than twenty seconds. Run it as `sound_manager_pulse_hung_server hung` and
// `sound_manager_pulse_hung_server refused`; each prints PASS or the failures. See pulse_hung_server.h. Build for i386 or ppc.
#include <stdio.h>

#if __LP64__

int main(void)
{
	printf("SKIP: the Sound Manager command interface is 32-bit only\n");
	return 0;
}

#else

#include <Carbon/Carbon.h>
#include "pulse_hung_server.h"

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

int main(int argc, char** argv)
{
	const char* mode = pulseTestEnvironment(argc, argv);

	startWatchdog(90);
	const double start = now_seconds();
	SndChannelPtr channel = NULL;
	UInt32 hardwareVolume = 0x01000100;
	long level = 0;

	CHECK(SetSoundOutputInfo(NULL, siHardwareVolume, &hardwareVolume) == (-2004));
	printf("%s: SetSoundOutputInfo returned after %.1f s\n", mode, now_seconds() - start);
	CHECK(GetDefaultOutputVolume(&level) == (-2004));
	CHECK(SndNewChannel(&channel, sampledSynth, initMono, NULL) == (-2004) && channel == NULL);
	printf("%s: SndNewChannel returned after %.1f s\n", mode, now_seconds() - start);
	CHECK(now_seconds() - start < 20);

	pulseTestCleanup();
	printf(g_failures ? "FAILED\n" : "PASS\n");
	return g_failures != 0;
}

#endif
