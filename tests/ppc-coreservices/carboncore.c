/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * CarbonCore (CoreServices) of the ppc slice: Gestalt, the File Manager and its change notifications, byte order
 * flipping, text encoding conversion and Unicode collation (ICU through libc++). Built by build.sh in this directory; run it in the guest:
 * `darling shell <output>` prints a line for each check and "PASS".
 */

#include <CarbonCore/CarbonCore.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond, ...) do { \
		int passed_ = (cond); \
		printf("%s: ", passed_ ? "ok" : "FAIL"); printf(__VA_ARGS__); printf("\n"); \
		if (!passed_) failures++; \
	} while (0)

static int notified;
static FNMessage notifiedMessage;
static void directoryChanged(FNMessage message, OptionBits flags, void* refcon, FNSubscriptionRef subscription)
{
	notified++;
	notifiedMessage = message;
	*(int*) refcon = 1;
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);

	SInt32 version = 0;
	OSErr err = Gestalt(gestaltSystemVersion, &version);
	CHECK(err == noErr && version >= 0x1000, "Gestalt(gestaltSystemVersion): %d, 0x%x", (int) err, (unsigned) version);

	FSRef ref;
	Boolean isDirectory = false;
	OSStatus status = FSPathMakeRef((const UInt8*) "/usr/lib", &ref, &isDirectory);
	CHECK(status == noErr && isDirectory, "FSPathMakeRef(/usr/lib): %d, a directory", (int) status);
	UInt8 path[1024] = { 0 };
	status = FSRefMakePath(&ref, path, sizeof(path));
	CHECK(status == noErr && strcmp((const char*) path, "/usr/lib") == 0, "FSRefMakePath: %s", (const char*) path);

	// A change notification is delivered on the run loop of the thread that subscribed
	FNSubscriptionRef subscription = NULL;
	int seen = 0;
	status = FNSubscribeByPath((const UInt8*) "/usr/lib", NewFNSubscriptionUPP(directoryChanged), &seen, 0, &subscription);
	if (status == noErr)
		status = FNNotifyByPath((const UInt8*) "/usr/lib", kFNDirectoryModifiedMessage, 0);
	CHECK(status == noErr && notified == 0, "FNSubscribeByPath and FNNotifyByPath: %d, not delivered yet", (int) status);
	for (int i = 0; i < 20 && !seen; i++)
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true);
	CHECK(notified == 1 && notifiedMessage == kFNDirectoryModifiedMessage, "the notification on the run loop (%d)",
	      notified);
	if (subscription != NULL)
		FNUnsubscribe(subscription);

	CHECK(EndianU32_BtoN(0x01020304) == 0x01020304 && EndianU32_LtoN(0x01020304) == 0x04030201,
	      "EndianU32_BtoN and EndianU32_LtoN on a big-endian CPU");

	// UTF-8 "é" to Mac OS Roman, where it is 0x8E
	TECObjectRef converter = NULL;
	status = TECCreateConverter(&converter,
	                            CreateTextEncoding(kTextEncodingUnicodeDefault, kTextEncodingDefaultVariant, kUnicodeUTF8Format),
	                            CreateTextEncoding(kTextEncodingMacRoman, kTextEncodingDefaultVariant, kTextEncodingDefaultFormat));
	unsigned char out[8] = { 0 };
	ByteCount read = 0, written = 0;
	if (status == noErr)
		status = TECConvertText(converter, (ConstTextPtr) "\xc3\xa9", 2, &read, out, sizeof(out), &written);
	CHECK(status == noErr && written == 1 && out[0] == 0x8e, "TECConvertText UTF-8 to Mac Roman: %d, %d bytes, 0x%02x",
	      (int) status, (int) written, out[0]);
	if (converter != NULL)
		TECDisposeConverter(converter);

	// Collation (ICU's collator, through libc++): "apple" before "banana", and, in the root locale (the default one
	// follows the environment), "apple" equal to "APPLE" when case is ignored
	UniChar a[] = { 'a', 'p', 'p', 'l', 'e' }, b[] = { 'b', 'a', 'n', 'a', 'n', 'a' }, A[] = { 'A', 'P', 'P', 'L', 'E' };
	Boolean equivalent = true;
	int32_t order = 0;
	status = UCCompareTextDefault(0, a, 5, b, 6, &equivalent, &order);
	CHECK(status == noErr && !equivalent && order < 0, "UCCompareTextDefault: apple < banana (%d, %d)", (int) status,
	      (int) order);
	equivalent = false;
	status = UCCompareTextNoLocale(kUCCollateCaseInsensitiveMask, a, 5, A, 5, &equivalent, &order);
	CHECK(status == noErr && equivalent && order == 0, "UCCompareTextNoLocale, case insensitive: apple = APPLE (%d, %d)",
	      (int) status, (int) order);

	if (failures == 0)
		printf("PASS\n");
	else
		printf("FAIL (%d failures)\n", failures);
	return failures != 0;
}
