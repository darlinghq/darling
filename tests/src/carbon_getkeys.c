// Copyright (C) 2026 Lubos Dolezel
//
// GetKeys() and the state of the keyboard: GetKeys() fills a KeyMap with one bit for each of the 128 virtual key
// codes, bit n counted from the lowest bit of byte n / 8 (the map is an array of big-endian 32-bit words on PowerPC
// and the bit test of the documentation is a test of bytes, so the layout does not depend on the byte order of the
// processor). It must tell what CGEventSourceKeyState() tells for each key, modifier keys included, and it must be a
// lot cheaper than asking 128 times, as programs poll it once per frame.
//
// The keys are held by the harness (tests/carbon_getkeys.sh) while the program is running:
//   carbon_getkeys           prints READY, waits until the keys a, Shift and Control are held, compares, waits until
//                            they are released, compares again and times the polls
// Without a window system session in Darling the program prints SKIP.
#include <ApplicationServices/ApplicationServices.h>
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static double now(void)
{
	struct timeval t;
	gettimeofday(&t, NULL);
	return t.tv_sec + t.tv_usec / 1e6;
}

// The test of a key in the map, as the documentation does it: a test of a bit of a byte
static int keyInMap(const KeyMap map, int code)
{
	return (((const unsigned char*) map)[code >> 3] >> (code & 7)) & 1;
}

// How many keys differ between the map and the keys asked one at a time. The keys are held still when it is called.
static int mapMismatches(void)
{
	KeyMap map;
	int mismatches = 0;

	GetKeys(map);
	for (int code = 0; code < 128; code++)
	{
		int one = CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, (CGKeyCode) code) ? 1 : 0;

		if (keyInMap(map, code) != one)
		{
			printf("key %d: GetKeys %d, CGEventSourceKeyState %d\n", code, keyInMap(map, code), one);
			mismatches++;
		}
	}
	return mismatches;
}

static int countKeys(void)
{
	KeyMap map;
	int count = 0;

	GetKeys(map);
	for (int code = 0; code < 128; code++)
		count += keyInMap(map, code);
	return count;
}

// Waits until the number of keys down is `count` and stays so for a while (the keys are pressed one after another)
static int waitForKeys(int count)
{
	double stable = 0;

	for (int i = 0; i < 300; i++)
	{
		if (countKeys() == count)
		{
			if (stable == 0)
				stable = now();
			if (now() - stable > 0.4)
				return 1;
		}
		else
			stable = 0;
		usleep(50000);
	}
	return 0;
}

int main(int argc, char** argv)
{
	int external = argc > 1 && strcmp(argv[1], "external") == 0;

	setbuf(stdout, NULL);
	if (access("/Volumes/SystemRoot", F_OK) == 0 && !getenv("DISPLAY") && !getenv("WAYLAND_DISPLAY"))
	{
		printf("SKIP no window system session\n");
		return 0;
	}

	// Nothing is held at the start
	CHECK(mapMismatches() == 0);
	CHECK(countKeys() == 0);

	if (external)
	{
		printf("READY\n");
		// a (0), Shift (56) and Control (59) held by the harness
		CHECK(waitForKeys(3));
		KeyMap map;
		GetKeys(map);
		printf("keys down:");
		for (int code = 0; code < 128; code++)
			if (keyInMap(map, code))
				printf(" %d", code);
		printf("\n");
		CHECK(keyInMap(map, kVK_ANSI_A));
		CHECK(keyInMap(map, kVK_Shift));
		CHECK(keyInMap(map, kVK_Control));
		CHECK(!keyInMap(map, kVK_ANSI_S));
		// the bits of the map: the key code 0 in the lowest bit of the first byte, 56 and 59 in byte 7
		CHECK(((unsigned char*) map)[0] == 0x01);
		CHECK(((unsigned char*) map)[7] == 0x09);
		CHECK(mapMismatches() == 0);
		// the modifiers of the state agree with the keys
		CHECK((GetCurrentKeyModifiers() & (shiftKey | controlKey)) == (shiftKey | controlKey));

		printf("HELD\n");
		CHECK(waitForKeys(0));
		CHECK(mapMismatches() == 0);
		CHECK(GetCurrentKeyModifiers() == 0);
	}

	// The cost of a poll: a map of 128 keys against 128 questions
	const int rounds = 200;
	double start = now();
	for (int i = 0; i < rounds; i++)
	{
		KeyMap map;

		GetKeys(map);
	}
	double mapTime = now() - start;
	start = now();
	for (int i = 0; i < rounds; i++)
	{
		for (int code = 0; code < 128; code++)
			CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState, (CGKeyCode) code);
	}
	double askTime = now() - start;
	printf("timing: GetKeys %.1f us, 128 CGEventSourceKeyState %.1f us per poll\n", mapTime / rounds * 1e6, askTime / rounds * 1e6);
	CHECK(mapTime * 4 < askTime);

	if (g_failures)
		printf("FAILED %d checks\n", g_failures);
	else
		printf("PASS carbon_getkeys\n");
	return g_failures != 0;
}
