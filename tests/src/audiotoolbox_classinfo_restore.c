// CFLAGS: -framework AudioToolbox -framework CoreFoundation
//
// kAudioUnitProperty_ClassInfo on a unit built on AUBase (the graphic equalizer): a saved state restores, and a state
// with a truncated or lying "data" blob or a value of another type is refused and changes nothing. Each blob ends at
// an inaccessible page, so that a read past its end faults.
// Exits 0 if everything passed, 1 on failure.
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <libkern/OSByteOrder.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

static int g_failures = 0;
static const char *g_case = "setup";

#define CHECK_EQ(a, b) do { long _a = (long)(a), _b = (long)(b); if (_a != _b) { printf("FAIL %d (%s): %s == %ld, expected %ld\n", __LINE__, g_case, #a, _a, _b); g_failures++; } } while (0)

static void on_fault(int sig)
{
	printf("FAIL: signal %d in case: %s\n", sig, g_case);
	fflush(stdout);
	_exit(1);
}

enum { BANDS = 10 };
static AudioUnit g_unit;

static void set_gains(float base)
{
	for (int i = 0; i < BANDS; i++)
		CHECK_EQ(AudioUnitSetParameter(g_unit, i, kAudioUnitScope_Global, 0, base + i, 0), noErr);
}

static void check_gains(float base)
{
	for (int i = 0; i < BANDS; i++)
	{
		AudioUnitParameterValue value = -100;
		CHECK_EQ(AudioUnitGetParameter(g_unit, i, kAudioUnitScope_Global, 0, &value), noErr);
		CHECK_EQ(value * 10, (base + i) * 10);
	}
}

static OSStatus restore(CFDictionaryRef state)
{
	CFPropertyListRef plist = state;
	return AudioUnitSetProperty(g_unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &plist, sizeof(plist));
}

// Restores `saved` with `value` under `key`, or without the key for NULL, over other gains than the saved ones, and
// checks the result and which gains are left.
static void check_value(CFDictionaryRef saved, CFStringRef key, CFTypeRef value, OSStatus expected)
{
	CFMutableDictionaryRef state = CFDictionaryCreateMutableCopy(NULL, 0, saved);
	if (value != NULL)
		CFDictionarySetValue(state, key, value);
	else
		CFDictionaryRemoveValue(state, key);
	set_gains(-5);
	CHECK_EQ(restore(state), expected);
	CFRelease(state);
}

// A data blob of `length` bytes that ends where an inaccessible page begins.
static void check_data(CFDictionaryRef saved, const UInt8 *bytes, size_t length, OSStatus expected)
{
	size_t page = (size_t) sysconf(_SC_PAGESIZE);
	UInt8 *map = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (map == MAP_FAILED || mprotect(map + page, page, PROT_NONE) != 0)
	{
		printf("FAIL: no guard page\n");
		g_failures++;
		return;
	}
	UInt8 *start = map + page - length;
	memcpy(start, bytes, length);
	CFDataRef data = CFDataCreateWithBytesNoCopy(NULL, start, length, kCFAllocatorNull);
	check_value(saved, CFSTR(kAUPresetDataKey), data, expected);
	CFRelease(data);
	munmap(map, 2 * page);
}

// Appends the words of a blob, which are big-endian.
static size_t put(UInt8 *blob, size_t at, const UInt32 *words, size_t count)
{
	for (size_t i = 0; i < count; i++)
		OSWriteBigInt32(blob, at + 4 * i, words[i]);
	return at + 4 * count;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	signal(SIGSEGV, on_fault);
	signal(SIGBUS, on_fault);

	AudioComponentDescription desc = { kAudioUnitType_Effect, kAudioUnitSubType_GraphicEQ, kAudioUnitManufacturer_Apple, 0, 0 };
	AudioComponent component = AudioComponentFindNext(NULL, &desc);
	if (component == NULL || AudioComponentInstanceNew(component, &g_unit) != noErr)
	{
		printf("FAIL: no graphic equalizer unit\n");
		return 1;
	}

	g_case = "round trip";
	set_gains(1);
	CFDictionaryRef saved = NULL;
	UInt32 size = sizeof(saved);
	CHECK_EQ(AudioUnitGetProperty(g_unit, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &saved, &size), noErr);
	if (saved == NULL)
		return 1;
	set_gains(-5);
	CHECK_EQ(restore(saved), noErr);
	check_gains(1);

	CFDataRef data = CFDictionaryGetValue(saved, CFSTR(kAUPresetDataKey));
	const UInt8 *good = CFDataGetBytePtr(data);
	size_t length = (size_t) CFDataGetLength(data);
	UInt8 blob[1024];
	if (length == 0 || length + 64 > sizeof(blob))
	{
		printf("FAIL: unexpected data length %zu\n", length);
		return 1;
	}

	g_case = "no data, empty data";
	check_value(saved, CFSTR(kAUPresetDataKey), NULL, noErr);
	check_gains(-5);
	check_data(saved, good, 0, noErr);
	check_gains(-5);

	// The saved data is one block (only the global element has parameters), so every shorter length is bad.
	static char name[32];
	for (size_t cut = 1; cut < length; cut++)
	{
		snprintf(name, sizeof(name), "truncated to %zu", cut);
		g_case = name;
		check_data(saved, good, cut, kAudioUnitErr_InvalidPropertyValue);
		check_gains(-5);
	}

	g_case = "good block, then a truncated one";
	memcpy(blob, good, length);
	memcpy(blob + length, good, 16);
	check_data(saved, blob, length + 16, kAudioUnitErr_InvalidPropertyValue);
	check_gains(-5);

	// Scope, element, number of parameters. 0x20000000 entries of 8 bytes are 0 bytes in 32 bits.
	const UInt32 counts[] = { 2, 0x20000000, 0xffffffff };
	for (int i = 0; i < 3; i++)
		for (UInt32 element = 0; element <= 7; element += 7)
		{
			const UInt32 words[] = { kAudioUnitScope_Global, element, counts[i] };
			g_case = element == 0 ? "count too large" : "count too large, unknown element";
			check_data(saved, blob, put(blob, 0, words, 3), kAudioUnitErr_InvalidPropertyValue);
			check_gains(-5);
		}

	g_case = "unknown element, then a good block";
	{
		const UInt32 words[] = { kAudioUnitScope_Global, 7, 1, 0, 0 };
		size_t at = put(blob, 0, words, 5);
		memcpy(blob + at, good, length);
		check_data(saved, blob, at + length, noErr);
		check_gains(1);
	}

	g_case = "good block, then an unknown scope";
	{
		const UInt32 words[] = { 99, 0, 0 };
		memcpy(blob, good, length);
		check_data(saved, blob, put(blob, length, words, 3), kAudioUnitErr_InvalidScope);
		check_gains(-5);
	}

	g_case = "wrong types";
	int one = 1;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberIntType, &one);
	const CFStringRef keys[] = { CFSTR(kAUPresetVersionKey), CFSTR(kAUPresetSubtypeKey), CFSTR(kAUPresetManufacturerKey),
		CFSTR(kAUPresetDataKey), CFSTR(kAUPresetNameKey), CFSTR(kAUPresetRenderQualityKey), CFSTR(kAUPresetCPULoadKey),
		CFSTR(kAUPresetElementNameKey) };
	for (int i = 0; i < 8; i++)
	{
		bool isNumber = !CFEqual(keys[i], CFSTR(kAUPresetDataKey)) && !CFEqual(keys[i], CFSTR(kAUPresetNameKey))
			&& !CFEqual(keys[i], CFSTR(kAUPresetElementNameKey));
		check_value(saved, keys[i], isNumber ? (CFTypeRef) CFSTR("text") : (CFTypeRef) number,
			kAudioUnitErr_InvalidPropertyValue);
		check_gains(-5);
	}

	g_case = "wrong types of element names";
	{
		const void *scope = CFSTR("0"), *element = CFSTR("0"), *wrong = number;
		CFDictionaryRef names = CFDictionaryCreate(NULL, &element, &wrong, 1, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		const void *bad[] = { number, names };
		for (int i = 0; i < 2; i++)
		{
			CFDictionaryRef scopes = CFDictionaryCreate(NULL, &scope, &bad[i], 1, &kCFTypeDictionaryKeyCallBacks,
				&kCFTypeDictionaryValueCallBacks);
			check_value(saved, CFSTR(kAUPresetElementNameKey), scopes, kAudioUnitErr_InvalidPropertyValue);
			check_gains(-5);
			CFRelease(scopes);
		}
		CFRelease(names);
	}

	// The global scope has one element, so that the name for element 7 is never read.
	g_case = "wrong type of the name for an element the unit does not have";
	{
		const void *scope = CFSTR("0"), *element = CFSTR("7"), *wrong = number;
		CFDictionaryRef names = CFDictionaryCreate(NULL, &element, &wrong, 1, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		const void *value = names;
		CFDictionaryRef scopes = CFDictionaryCreate(NULL, &scope, &value, 1, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		check_value(saved, CFSTR(kAUPresetElementNameKey), scopes, noErr);
		check_gains(1);
		CFRelease(scopes);
		CFRelease(names);
	}
	CFRelease(number);
	CFRelease(saved);
	AudioComponentInstanceDispose(g_unit);

	printf("%s\n", g_failures ? "FAILED" : "PASS");
	return g_failures != 0;
}
