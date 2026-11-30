// CFLAGS: -framework CoreFoundation -framework CoreMedia
/*
 * CMTimeCopyAsDictionary and CMTimeMakeFromDictionary, from the documented contract: the dictionary holds the four
 * fields of the time as CFNumbers under kCMTimeValueKey, kCMTimeScaleKey, kCMTimeEpochKey and kCMTimeFlagsKey, and
 * converting back gives the same time (numeric, infinite, indefinite and invalid times alike); a dictionary that
 * lacks a field, or is not a dictionary, gives kCMTimeInvalid. Apps store times in sample buffer attachments this way.
 */
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMedia/CoreMedia.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static void roundTrip(CMTime time)
{
	CFDictionaryRef dictionary = CMTimeCopyAsDictionary(time, kCFAllocatorDefault);
	CHECK(dictionary != NULL);
	if (dictionary == NULL)
		return;
	CMTime back = CMTimeMakeFromDictionary(dictionary);
	CHECK(back.value == time.value && back.timescale == time.timescale && back.flags == time.flags && back.epoch == time.epoch);
	CFRelease(dictionary);
}

int main(void)
{
	CMTime frame = CMTimeMakeWithEpoch(1001, 24000, 3);
	CFDictionaryRef dictionary = CMTimeCopyAsDictionary(frame, kCFAllocatorDefault);
	CHECK(dictionary != NULL && CFDictionaryGetCount(dictionary) == 4);
	if (dictionary != NULL) {
		int64_t value = 0, epoch = 0;
		int32_t scale = 0;
		CFNumberRef n = CFDictionaryGetValue(dictionary, kCMTimeValueKey);
		CHECK(n != NULL && CFNumberGetValue(n, kCFNumberSInt64Type, &value) && value == 1001);
		n = CFDictionaryGetValue(dictionary, kCMTimeScaleKey);
		CHECK(n != NULL && CFNumberGetValue(n, kCFNumberSInt32Type, &scale) && scale == 24000);
		n = CFDictionaryGetValue(dictionary, kCMTimeEpochKey);
		CHECK(n != NULL && CFNumberGetValue(n, kCFNumberSInt64Type, &epoch) && epoch == 3);
		CHECK(CFDictionaryGetValue(dictionary, kCMTimeFlagsKey) != NULL);
		CFRelease(dictionary);
	}
	roundTrip(frame);
	roundTrip(CMTimeMake(-5, 600));
	roundTrip(kCMTimeZero);
	roundTrip(kCMTimeInvalid);
	roundTrip(kCMTimeIndefinite);
	roundTrip(kCMTimePositiveInfinity);
	roundTrip(kCMTimeNegativeInfinity);

	CFMutableDictionaryRef partial = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	int32_t one = 1;
	CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &one);
	CFDictionarySetValue(partial, kCMTimeValueKey, number);
	CHECK(CMTimeMakeFromDictionary(partial).flags == 0); // the other fields are missing
	CFRelease(partial);
	CFRelease(number);
	CHECK(CMTimeMakeFromDictionary(NULL).flags == 0);
	CHECK(CMTimeMakeFromDictionary((CFDictionaryRef)CFSTR("no")).flags == 0);

	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
