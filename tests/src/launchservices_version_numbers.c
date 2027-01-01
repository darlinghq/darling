// CFLAGS: -framework CoreFoundation -framework CoreServices -lMobileGestalt
// Copyright (C) 2026 Darling Developers
// Private functions that Photos, Voice Memos and QuickTime Player import. The results are those of macOS 26.7.3.
#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>

typedef struct { uint64_t major, minor, patch, reserved; } Version;
Version _LSMakeVersionNumber(uint64_t major, uint64_t minor, uint64_t patch);
Version _LSVersionNumberMakeWithString(CFStringRef string);
uint64_t _LSVersionNumberGetMajorComponent(Version version);
Boolean _CSDeviceSupportsAirDrop(void);
Boolean MobileGestalt_get_wapiCapability(const void *device);

static int failures;

static void check(const char *what, Version v, uint64_t major, uint64_t minor, uint64_t patch)
{
	if (v.major != major || v.minor != minor || v.patch != patch || v.reserved || _LSVersionNumberGetMajorComponent(v) != major) {
		printf("FAIL %s: %llu %llu %llu %llu\n", what, v.major, v.minor, v.patch, v.reserved);
		failures++;
	}
}

int main(void)
{
	static const struct { const char *text; uint64_t major, minor, patch; } rows[] = {
		{ "", 0, 0, 0 }, { "abc", 0, 0, 0 }, { "1", 1, 0, 0 }, { "10.15.7", 10, 15, 7 }, { "26.7", 26, 7, 0 },
		{ "1.2.3.4.5", 1, 2, 3 }, { "300.70000.5", 300, 70000, 5 }, { " 4.5", 4, 5, 0 }, { "v2.3", 2, 3, 0 },
		{ "-1.2", 1, 2, 0 }, { ".5", 5, 0, 0 }, { "5.", 5, 0, 0 }, { "a.b.8", 8, 0, 0 }, { "1..3", 1, 0, 3 },
		{ "1.x5.2", 1, 0, 0 }, { "1.2x5.7", 1, 2, 0 }, { "1.2b3", 1, 2, 0 }, { "1.2.3b4.5", 1, 2, 3 }, { "1,2", 1, 0, 0 },
		{ "1 .2", 1, 0, 0 }, { "1. 2", 1, 0, 0 }, { "0x10.2", 0, 0, 0 }, { "007.08", 7, 8, 0 }, { "15A5278f", 15, 0, 0 },
		{ "18446744073709551615.1", UINT64_MAX, 1, 0 }, { "18446744073709551616.1", 0, 1, 0 },
		{ "\xd9\xa1.\xd9\xa2", 0, 0, 0 }, // Arabic digits
	};
	for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
		CFStringRef string = CFStringCreateWithCString(NULL, rows[i].text, kCFStringEncodingUTF8);
		check(rows[i].text, _LSVersionNumberMakeWithString(string), rows[i].major, rows[i].minor, rows[i].patch);
		CFRelease(string);
	}
	check("NULL", _LSVersionNumberMakeWithString(NULL), 0, 0, 0);
	check("numbers", _LSMakeVersionNumber(UINT64_MAX, 70000, (1ULL << 33) + 5), UINT64_MAX, 70000, (1ULL << 33) + 5);

	if (_CSDeviceSupportsAirDrop() || MobileGestalt_get_wapiCapability(NULL)) {
		printf("FAIL AirDrop %d, WAPI %d\n", _CSDeviceSupportsAirDrop(), MobileGestalt_get_wapiCapability(NULL));
		failures++;
	}
	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
