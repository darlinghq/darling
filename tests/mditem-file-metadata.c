/* Copyright (C) 2026 Lubos Dolezel. */
#include <CoreServices/CoreServices.h>
#include <CoreFoundation/CFNumber.h>
#include <stdio.h>
#include <string.h>

#define CHECK(condition) do { \
	if (!(condition)) { \
		fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
		return 1; \
	} \
} while (0)

static MDItemRef createFileItem(const char *path)
{
	CFStringRef string = CFStringCreateWithFileSystemRepresentation(NULL, path);
	MDItemRef item = string ? MDItemCreate(NULL, string) : NULL;
	if (string)
		CFRelease(string);
	return item;
}

static int64_t getNumber(MDItemRef item, CFStringRef name)
{
	CFTypeRef value = MDItemCopyAttribute(item, name);
	int64_t number = -1;
	if (value && CFGetTypeID(value) == CFNumberGetTypeID())
		CFNumberGetValue(value, kCFNumberSInt64Type, &number);
	if (value)
		CFRelease(value);
	return number;
}

static Boolean hasValue(MDItemRef item, CFStringRef name, CFTypeRef expected)
{
	CFTypeRef value = MDItemCopyAttribute(item, name);
	Boolean matches = value && CFEqual(value, expected);
	if (value)
		CFRelease(value);
	return matches;
}

int main(int argc, char **argv)
{
	CHECK(argc == 7);
	MDItemRef file = createFileItem(argv[1]);
	MDItemRef hidden = createFileItem(argv[2]);
	MDItemRef folder = createFileItem(argv[3]);
	MDItemRef link = createFileItem(argv[4]);
	CHECK(file && hidden && folder && link);
	CHECK(CFGetTypeID(file) == MDItemGetTypeID());
	CHECK(!createFileItem(argv[5]));
	CHECK(!createFileItem(argv[6]));
	CFURLRef fileURL = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)argv[1], strlen(argv[1]), false);
	CHECK(fileURL);
	MDItemRef fromURL = MDItemCreateWithURL(NULL, fileURL);
	CFRelease(fileURL);
	CHECK(fromURL);
	CFURLRef external = CFURLCreateWithString(NULL, CFSTR("https://example.invalid/fixture.txt"), NULL);
	CHECK(external && !MDItemCreateWithURL(NULL, external));
	CFRelease(external);

	CHECK(hasValue(file, kMDItemFSName, CFSTR("fixture.txt")));
	CHECK(hasValue(link, kMDItemFSName, CFSTR("fixture.txt")));
	CHECK(hasValue(fromURL, kMDItemFSName, CFSTR("fixture.txt")));
	fileURL = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *)argv[1], strlen(argv[1]), false);
	CHECK(fileURL);
	CFTypeRef type = NULL;
	CHECK(CFURLCopyResourcePropertyForKey(fileURL, kCFURLTypeIdentifierKey, &type, NULL) && type);
	CHECK(hasValue(file, kMDItemContentType, type));
	CFRelease(type);
	CFRelease(fileURL);
	CHECK(hasValue(folder, kMDItemContentType, CFSTR("public.folder")));
	CHECK(hasValue(hidden, kMDItemFSInvisible, kCFBooleanTrue));
	CHECK(hasValue(file, kMDItemFSInvisible, kCFBooleanFalse));
	CHECK(getNumber(file, kMDItemFSSize) == 5);
	CHECK(getNumber(file, kMDItemFSNodeCount) == 5);
	CHECK(getNumber(folder, kMDItemFSSize) == 2);
	CHECK(getNumber(folder, kMDItemFSNodeCount) == 2);
	CHECK(getNumber(file, kMDItemFSOwnerUserID) >= 0);
	CHECK(MDItemCopyAttribute(file, CFSTR("org.darling.probe.missing")) == NULL);

	CFStringRef keys[] = { kMDItemFSName, kMDItemFSSize, CFSTR("org.darling.probe.missing") };
	CFArrayRef requested = CFArrayCreate(NULL, (const void **)keys, 3, &kCFTypeArrayCallBacks);
	CFDictionaryRef selected = MDItemCopyAttributes(file, requested);
	CFRelease(requested);
	CHECK(selected && CFDictionaryGetCount(selected) == 2);
	CHECK(CFEqual(CFDictionaryGetValue(selected, kMDItemFSName), CFSTR("fixture.txt")));
	CFDictionaryRef list = MDItemCopyAttributeList(file, keys[0], keys[1], keys[2], NULL);
	CHECK(list && CFEqual(list, selected));
	CFRelease(list);
	CFRelease(selected);

	CFArrayRef names = MDItemCopyAttributeNames(file);
	CHECK(names && CFArrayContainsValue(names, CFRangeMake(0, CFArrayGetCount(names)), kMDItemFSName));
	CFRelease(names);
	CFRelease(fromURL);
	CFRelease(link);
	CFRelease(folder);
	CFRelease(hidden);
	CFRelease(file);
	puts("PASS filesystem metadata values, URL handling and attribute selection");
	return 0;
}
