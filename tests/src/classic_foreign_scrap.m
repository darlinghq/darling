// Copyright (C) 2026 Lubos Dolezel
// Pasteboard Manager Reference and Inside Macintosh: Text (TextEdit).
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>

#include <spawn.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

#define CHECK(test) do { if (!(test)) { fprintf(stderr, "line %d: %s\n", __LINE__, #test); return 1; } } while (0)

static const unsigned char mixedUTF8[] = "Caf\xc3\xa9\r\n" "A\nB\r\xe4\xb8\xad";
static const unsigned char mixedMac[] = "Caf\x8e\rA\rB\r?";
static const unsigned char legacyMac[] = "caf\x8e\rnext";
static const unsigned char modernUTF8[] = "caf\xc3\xa9\nnext";
static CFStringRef const utf8Type = CFSTR("public.utf8-plain-text");
static CFStringRef const macType = CFSTR("com.apple.traditional-mac-plain-text");

static OSStatus refusePromise(PasteboardRef board, PasteboardItemID item, CFStringRef type, void *context);

static int writer(const char *mode)
{
	NSPasteboard *board = [NSPasteboard generalPasteboard];
	NSData *bytes;

	if (strcmp(mode, "abandoned") == 0) {
		PasteboardRef promise = NULL;
		CHECK(PasteboardCreate(kPasteboardClipboard, &promise) == noErr);
		CHECK(PasteboardClear(promise) == noErr);
		CHECK(PasteboardSetPromiseKeeper(promise, refusePromise, NULL) == noErr);
		CHECK(PasteboardPutItemFlavor(promise, (PasteboardItemID)1, utf8Type, kPasteboardPromisedData, 0) == noErr);
		CFRelease(promise);
		return 0;
	}
	[board clearContents];
	if (strcmp(mode, "utf16") == 0) {
		const unsigned char utf16[] = { 0xfe, 0xff, 0, 'X', 0, 0xe9, 0, '\n', 0, 'Y' };
		return ![board setData:[NSData dataWithBytes:utf16 length:sizeof utf16] forType:@"public.utf16-external-plain-text"];
	}
	if (strcmp(mode, "large") == 0) {
		NSMutableData *large = [NSMutableData dataWithLength:80000];
		unsigned char *buffer = [large mutableBytes];

		for (Size i = 0; i < 40000; ++i) {
			buffer[2 * i] = 0xc3;
			buffer[2 * i + 1] = 0xa9;
		}
		bytes = large;
	} else if (strcmp(mode, "empty") == 0) {
		bytes = [NSData data];
	} else {
		// Put HTML first so reading text has to find the explicit plain text.
		CHECK([board setString:@"<p>Different text</p>" forType:NSPasteboardTypeHTML]);
		bytes = [NSData dataWithBytes:mixedUTF8 length:sizeof mixedUTF8 - 1];
	}
	CHECK([board setData:bytes forType:NSPasteboardTypeString]);
	return 0;
}

static int writeFromChild(char *self, char *mode)
{
	char *argv[] = { self, mode, NULL };
	pid_t child;
	int status;

	CHECK(posix_spawn(&child, self, NULL, NULL, argv, environ) == 0);
	CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
	return 0;
}

static int checkScrap(ScrapRef scrap, const unsigned char *expected, Size length)
{
	Size size = -1;
	ScrapFlavorFlags flags = 0;
	UInt32 count = 0;
	unsigned matches = 0;
	ScrapFlavorInfo info[16];

	CHECK(GetScrapFlavorFlags(scrap, 'TEXT', &flags) == noErr && (flags & kScrapFlavorMaskTranslated));
	CHECK(GetScrapFlavorCount(scrap, &count) == noErr && count <= 16);
	UInt32 capacity = count;
	CHECK(GetScrapFlavorInfoList(scrap, &count, info) == noErr && count == capacity);
	for (UInt32 i = 0; i < count; ++i) {
		if (info[i].flavorType == 'TEXT') {
			CHECK(info[i].flavorFlags & kScrapFlavorMaskTranslated);
			matches++;
		}
	}
	CHECK(matches == 1);
	CHECK(GetScrapFlavorSize(scrap, 'TEXT', &size) == noErr && size == length);
	NSMutableData *buffer = [NSMutableData dataWithLength:size + 1];
	unsigned char *actual = [buffer mutableBytes];

	actual[size] = 0x55;
	CHECK(GetScrapFlavorData(scrap, 'TEXT', &size, actual) == noErr && size == length);
	CHECK(actual[length] == 0x55 && memcmp(actual, expected, length) == 0);
	if (length > 1) {
		size = 1;
		actual[1] = 0x55;
		CHECK(GetScrapFlavorData(scrap, 'TEXT', &size, actual) == noErr && size == length);
		CHECK(actual[0] == expected[0] && actual[1] == 0x55);
	}
	return 0;
}

static int checkPasteboard(void)
{
	PasteboardRef board = NULL;
	PasteboardItemID item;
	PasteboardFlavorFlags flags;
	CFArrayRef types = NULL;
	CFDataRef bytes = NULL;

	CHECK(PasteboardCreate(kPasteboardClipboard, &board) == noErr);
	CHECK(PasteboardGetItemIdentifier(board, 1, &item) == noErr);
	CHECK(PasteboardCopyItemFlavors(board, item, &types) == noErr);
	CFRange range = CFRangeMake(0, CFArrayGetCount(types));
	CHECK(CFArrayGetCountOfValue(types, range, macType) == 1);
	CHECK(CFArrayGetCountOfValue(types, range, utf8Type) == 1);
	CHECK(CFArrayContainsValue(types, range, CFSTR("public.utf16-external-plain-text")));
	CFRelease(types);
	CHECK(PasteboardGetItemFlavorFlags(board, item, macType, &flags) == noErr && (flags & kPasteboardFlavorSystemTranslated));
	CHECK(PasteboardCopyItemFlavorData(board, item, utf8Type, &bytes) == noErr);
	CHECK([(NSData *)bytes isEqualToData:[NSData dataWithBytes:mixedUTF8 length:sizeof mixedUTF8 - 1]]);
	CFRelease(bytes);
	CFRelease(board);
	return 0;
}

static int checkPbpaste(void)
{
	FILE *pipe = popen("/usr/bin/pbpaste", "r");
	unsigned char buffer[sizeof modernUTF8];

	CHECK(pipe != NULL);
	size_t length = fread(buffer, 1, sizeof buffer, pipe);
	CHECK(pclose(pipe) == 0);
	CHECK(length == sizeof modernUTF8 - 1 && memcmp(buffer, modernUTF8, length) == 0);
	return 0;
}

static int checkReverse(void)
{
	ScrapRef scrap = NULL;
	ScrapFlavorFlags flags = 99;
	unsigned char buffer[sizeof legacyMac];
	Size length = sizeof buffer;

	CHECK(TEScrapHandle() != NULL);
	SetHandleSize(TEScrapHandle(), sizeof legacyMac - 1);
	CHECK(MemError() == noErr);
	memcpy(*TEScrapHandle(), legacyMac, sizeof legacyMac - 1);
	CHECK(TEToScrap() == noErr);
	CHECK(GetCurrentScrap(&scrap) == noErr);
	CHECK(GetScrapFlavorFlags(scrap, 'TEXT', &flags) == noErr && flags == 0);
	CHECK(GetScrapFlavorData(scrap, 'TEXT', &length, buffer) == noErr && length == sizeof legacyMac - 1);
	CHECK(memcmp(buffer, legacyMac, length) == 0);

	NSPasteboard *board = [NSPasteboard generalPasteboard];
	CHECK([[board types] containsObject:NSPasteboardTypeString]);
	CHECK([[board stringForType:NSPasteboardTypeString] isEqualToString:@"caf\u00e9\nnext"]);
	CHECK(checkPbpaste() == 0);

	// Explicit UTF-8 and TEXT can coexist. Synthesizing one cannot reserve it.
	CHECK(PutScrapFlavor(scrap, 'utf8', 0, 4, "keep") == noErr);
	CHECK([[board stringForType:NSPasteboardTypeString] isEqualToString:@"keep"]);
	return 0;
}

static OSStatus refusePromise(PasteboardRef board, PasteboardItemID item, CFStringRef type, void *context)
{
	CFDataRef bytes = NULL;
	unsigned *calls = context;
	if (calls != NULL && ++(*calls) == 1) {
		// Asking for the same flavor again must stop, even through the translated view.
		PasteboardCopyItemFlavorData(board, item, macType, &bytes);
		if (bytes)
			CFRelease(bytes);
	}
	(void)type;
	return badPasteboardFlavorErr;
}

static int checkFailedPromise(void)
{
	PasteboardRef board = NULL;
	CFDataRef bytes = NULL;
	unsigned calls = 0;

	CHECK(PasteboardCreate(kPasteboardUniqueName, &board) == noErr);
	CHECK(PasteboardClear(board) == noErr);
	CHECK(PasteboardSetPromiseKeeper(board, refusePromise, &calls) == noErr);
	CHECK(PasteboardPutItemFlavor(board, (PasteboardItemID)1, utf8Type, kPasteboardPromisedData, 0) == noErr);
	CHECK(PasteboardCopyItemFlavorData(board, (PasteboardItemID)1, macType, &bytes) == badPasteboardFlavorErr && bytes == NULL);
	CHECK(calls == 1);
	CHECK(PasteboardClear(board) == noErr);
	CFRelease(board);
	return 0;
}

static int test(char *self)
{
	ScrapRef scrap = NULL;
	const unsigned char utf16Mac[] = { 'X', 0x8e, '\r', 'Y' };

	CHECK(GetCurrentScrap(&scrap) == noErr);
	CHECK(writeFromChild(self, "mixed") == 0);
	CHECK(checkScrap(scrap, mixedMac, sizeof mixedMac - 1) == 0);
	CHECK(checkPasteboard() == 0);
	TEInit();
	CHECK(TEFromScrap() == noErr && TEGetScrapLength() == sizeof mixedMac - 1);
	CHECK(memcmp(*TEScrapHandle(), mixedMac, sizeof mixedMac - 1) == 0);
	CHECK(writeFromChild(self, "utf16") == 0);
	CHECK(checkScrap(scrap, utf16Mac, sizeof utf16Mac) == 0);
	CHECK(writeFromChild(self, "empty") == 0);
	CHECK(checkScrap(scrap, (const unsigned char *)"", 0) == 0);
	CHECK(writeFromChild(self, "large") == 0);
	NSMutableData *large = [NSMutableData dataWithLength:40000];
	memset([large mutableBytes], 0x8e, [large length]);
	CHECK(checkScrap(scrap, [large bytes], [large length]) == 0);
	CHECK(checkReverse() == 0);
	CHECK(checkFailedPromise() == 0);
	CHECK(writeFromChild(self, "abandoned") == 0);
	CHECK(GetCurrentScrap(&scrap) == noErr);
	Size size = -1;
	alarm(5);
	OSStatus status = GetScrapFlavorSize(scrap, 'TEXT', &size);
	alarm(0);
	CHECK(status == noTypeErr);
	CHECK(ClearCurrentScrap() == noErr);
	puts("PASS: foreign scrap");
	return 0;
}

int main(int argc, char **argv)
{
	NSAutoreleasePool *pool = [NSAutoreleasePool new];
	int result = argc == 2 ? writer(argv[1]) : test(argv[0]);
	[pool drain];
	return result;
}
