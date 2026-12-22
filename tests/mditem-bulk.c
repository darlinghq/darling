/* Copyright (C) 2026 Lubos Dolezel. */
#include <CoreServices/CoreServices.h>
#include <CoreFoundation/CFNumber.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		return 1; \
	} \
} while (0)

typedef CFArrayRef (*CopyAttributesBulk)(CFArrayRef, CFArrayRef);

static MDItemRef createFileItem(const char *path)
{
	CFStringRef string = CFStringCreateWithFileSystemRepresentation(NULL, path);
	MDItemRef item = string ? MDItemCreate(NULL, string) : NULL;
	if (string)
		CFRelease(string);
	return item;
}

static Boolean rowMatches(CFArrayRef result, CFIndex index, CFStringRef expectedName, int64_t expectedSize)
{
	CFDictionaryRef row = CFArrayGetValueAtIndex(result, index);
	if (!row || CFGetTypeID(row) != CFDictionaryGetTypeID() || CFDictionaryGetCount(row) != 2)
		return false;
	CFStringRef name = CFDictionaryGetValue(row, kMDItemFSName);
	CFNumberRef size = CFDictionaryGetValue(row, kMDItemFSSize);
	int64_t actual = -1;
	return name && CFEqual(name, expectedName) && size && CFGetTypeID(size) == CFNumberGetTypeID() &&
		CFNumberGetValue(size, kCFNumberSInt64Type, &actual) && actual == expectedSize;
}

int main(int argc, char **argv)
{
	alarm(15);
	CHECK(argc == 3);
	CopyAttributesBulk copy = (CopyAttributesBulk)dlsym(RTLD_DEFAULT, "MDItemCopyAttributesBulk");
	if (!copy) {
		fprintf(stderr, "Metadata bulk export unavailable\n");
		return 77;
	}

	MDItemRef first = createFileItem(argv[1]);
	MDItemRef second = createFileItem(argv[2]);
	CHECK(first && second);
	const void *orderedItems[] = { second, first, second };
	const void *requestedNames[] = { kMDItemFSName, kMDItemFSSize, CFSTR("org.darling.probe.missing"), kMDItemFSSize };
	CFArrayRef items = CFArrayCreate(NULL, orderedItems, 3, &kCFTypeArrayCallBacks);
	CFArrayRef names = CFArrayCreate(NULL, requestedNames, 4, &kCFTypeArrayCallBacks);
	CFArrayRef empty = CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	CHECK(items && names && empty);
	CFRelease(first);
	CFRelease(second);

	CFArrayRef result = copy(items, names);
	CHECK(result && CFGetTypeID(result) == CFArrayGetTypeID() && CFArrayGetCount(result) == 3);
	CHECK(rowMatches(result, 0, CFSTR("two.txt"), 7));
	CHECK(rowMatches(result, 1, CFSTR("one.txt"), 5));
	CHECK(rowMatches(result, 2, CFSTR("two.txt"), 7));
	CFRelease(result);

	result = copy(empty, names);
	CHECK(result && CFGetTypeID(result) == CFArrayGetTypeID() && CFArrayGetCount(result) == 0);
	CFRelease(result);

	result = copy(items, empty);
	CHECK(result && CFGetTypeID(result) == CFArrayGetTypeID() && CFArrayGetCount(result) == 3);
	for (CFIndex index = 0; index < CFArrayGetCount(result); ++index) {
		CFTypeRef row = CFArrayGetValueAtIndex(result, index);
		CHECK(row && CFGetTypeID(row) == CFDictionaryGetTypeID() && CFDictionaryGetCount(row) == 0);
	}
	CFRelease(result);

	const void *unsupportedName = CFSTR("org.darling.probe.missing");
	CFArrayRef unsupported = CFArrayCreate(NULL, &unsupportedName, 1, &kCFTypeArrayCallBacks);
	CHECK(unsupported);
	result = copy(items, unsupported);
	CHECK(result && CFArrayGetCount(result) == 3);
	for (CFIndex index = 0; index < CFArrayGetCount(result); ++index)
		CHECK(CFDictionaryGetCount(CFArrayGetValueAtIndex(result, index)) == 0);
	CFRelease(result);
	CFRelease(unsupported);
	CFRelease(empty);
	CFRelease(names);
	CFRelease(items);
	puts("PASS bulk metadata preserves order, repeat entries and empty dictionaries");
	return 0;
}
