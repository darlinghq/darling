// Copyright (C) 2026 Lubos Dolezel
//
// The Scrap Manager (32-bit): the current scrap, flavors put and read back, sizes, flags, the list of flavors, clearing,
// named scraps, invalid references. The scrap is the clipboard
// of the Pasteboard Manager, which is checked through its own API as well. Contract: Scrap Manager Reference
// (Not Recommended), Pasteboard Manager Reference.
#include <Carbon/Carbon.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void test_flavors(void)
{
	ScrapRef scrap = NULL, again = NULL;
	Size size = 0;
	char buffer[16];
	ScrapFlavorFlags flags = 99;

	CHECK(GetCurrentScrap(&scrap) == noErr && scrap != kScrapRefNone);
	CHECK(GetCurrentScrap(&again) == noErr && again == scrap);
	CHECK(GetCurrentScrap(NULL) == paramErr);
	CHECK(GetScrapByName(kScrapClipboardScrap, kScrapGetNamedScrap, &again) == noErr && again == scrap);

	// An empty scrap has no flavors
	CHECK(ClearCurrentScrap() == noErr);
	// QUIRK (see ClearScrap): clearing gives the scrap a new reference, and the old one is refused
	CHECK(GetScrapFlavorSize(scrap, kScrapFlavorTypeText, &size) == badScrapRefErr);
	CHECK(PutScrapFlavor(scrap, kScrapFlavorTypeText, kScrapFlavorMaskNone, 5, "hello") == badScrapRefErr);
	CHECK(GetCurrentScrap(&again) == noErr && again != scrap);
	scrap = again;
	CHECK(GetScrapFlavorSize(scrap, kScrapFlavorTypeText, &size) == noTypeErr);
	CHECK(GetScrapFlavorFlags(scrap, kScrapFlavorTypeText, &flags) == noTypeErr);
	{
		UInt32 count = 99;
		CHECK(GetScrapFlavorCount(scrap, &count) == noErr && count == 0);
	}

	// Data put in comes back; a flavor can be put once
	CHECK(PutScrapFlavor(scrap, kScrapFlavorTypeText, kScrapFlavorMaskNone, 5, "hello") == noErr);
	CHECK(PutScrapFlavor(scrap, kScrapFlavorTypeText, kScrapFlavorMaskNone, 3, "abc") == duplicateScrapFlavorErr);
	CHECK(GetScrapFlavorSize(scrap, kScrapFlavorTypeText, &size) == noErr && size == 5);
	memset(buffer, 0, sizeof(buffer));
	size = sizeof(buffer);
	CHECK(GetScrapFlavorData(scrap, kScrapFlavorTypeText, &size, buffer) == noErr && size == 5 && memcmp(buffer, "hello", 5) == 0);
	// A buffer that is too small gets the beginning, and the size says how much there is
	memset(buffer, 0, sizeof(buffer));
	size = 2;
	CHECK(GetScrapFlavorData(scrap, kScrapFlavorTypeText, &size, buffer) == noErr && size == 5 && memcmp(buffer, "he", 2) == 0 && buffer[2] == 0);
	CHECK(GetScrapFlavorFlags(scrap, kScrapFlavorTypeText, &flags) == noErr && flags == kScrapFlavorMaskNone);
	CHECK(GetScrapFlavorSize(scrap, 'abcd', &size) == noTypeErr);
	CHECK(GetScrapFlavorData(scrap, 'abcd', &size, buffer) == noTypeErr);

	// A second flavor, sender only
	CHECK(PutScrapFlavor(scrap, 'tstf', kScrapFlavorMaskSenderOnly, 4, "\1\2\3\4") == noErr);
	CHECK(GetScrapFlavorFlags(scrap, 'tstf', &flags) == noErr && (flags & kScrapFlavorMaskSenderOnly));
	{
		UInt32 count = 0;
		ScrapFlavorInfo info[8];
		bool text = false, custom = false;

		CHECK(GetScrapFlavorCount(scrap, &count) == noErr && count >= 2);
		if (count > 8)
			count = 8;
		CHECK(GetScrapFlavorInfoList(scrap, &count, info) == noErr && count >= 2);
		for (UInt32 i = 0; i < count; i++) {
			text |= info[i].flavorType == kScrapFlavorTypeText;
			custom |= info[i].flavorType == 'tstf';
		}
		CHECK(text && custom);
	}

	// The same scrap through the Pasteboard Manager: the flavor is the uniform type identifier of the type
	{
		PasteboardRef clipboard = NULL;
		PasteboardItemID item;
		CFDataRef data = NULL;
		CFStringRef flavor = UTTypeCreatePreferredIdentifierForTag(kUTTagClassOSType, CFSTR("TEXT"), NULL);

		CHECK(PasteboardCreate(kPasteboardClipboard, &clipboard) == noErr);
		PasteboardSynchronize(clipboard);
		CHECK(PasteboardGetItemIdentifier(clipboard, 1, &item) == noErr);
		CHECK(flavor && PasteboardCopyItemFlavorData(clipboard, item, flavor, &data) == noErr && data && CFDataGetLength(data) == 5 &&
			memcmp(CFDataGetBytePtr(data), "hello", 5) == 0);
		if (data)
			CFRelease(data);
		if (flavor)
			CFRelease(flavor);
		if (clipboard)
			CFRelease(clipboard);
	}

	// Clearing the scrap removes the flavors
	CHECK(ClearScrap(&scrap) == noErr);
	CHECK(GetScrapFlavorSize(scrap, kScrapFlavorTypeText, &size) == noTypeErr);

	// A promise is accepted; a size below the unknown size is -4999
	CHECK(PutScrapFlavor(scrap, 'prom', kScrapFlavorMaskNone, kScrapFlavorSizeUnknown, NULL) == noErr);
	CHECK(PutScrapFlavor(scrap, kScrapFlavorTypeText, kScrapFlavorMaskNone, -5, "x") == -4999);
	// Nothing at all is a flavor of no data
	CHECK(PutScrapFlavor(scrap, 'nuld', kScrapFlavorMaskNone, 0, NULL) == noErr);
	CHECK(GetScrapFlavorSize(scrap, 'nuld', &size) == noErr && size == 0);
	ClearCurrentScrap();
}

static void test_invalid(void)
{
	Size size;
	ScrapRef bad = (ScrapRef) 0x1234;

	CHECK(GetScrapFlavorSize(bad, 'TEXT', &size) == badScrapRefErr);
	CHECK(GetScrapFlavorData(bad, 'TEXT', &size, NULL) == badScrapRefErr);
	CHECK(PutScrapFlavor(bad, 'TEXT', 0, 1, "a") == badScrapRefErr);
	CHECK(ClearScrap(&bad) == badScrapRefErr);
	CHECK(ClearScrap(NULL) == paramErr);
	CHECK(GetScrapByName(NULL, 0, &bad) == paramErr);
}

static void test_named_scrap(void)
{
	ScrapRef named = NULL, clipboard = NULL, again = NULL;
	Size size = 0;

	CHECK(GetScrapByName(CFSTR("org.example.scrap-test"), kScrapGetNamedScrap, &named) == noErr && named);
	CHECK(GetCurrentScrap(&clipboard) == noErr && named != clipboard);
	CHECK(GetScrapByName(CFSTR("org.example.scrap-test"), kScrapGetNamedScrap, &again) == noErr && again == named);
	// Flavors are put into a scrap that was cleared by the program
	CHECK(PutScrapFlavor(named, 'TEXT', 0, 2, "ab") == noScrapErr);
	CHECK(ClearScrap(&named) == noErr);
	CHECK(PutScrapFlavor(named, 'TEXT', 0, 2, "ab") == noErr);
	CHECK(GetScrapFlavorSize(named, 'TEXT', &size) == noErr && size == 2);
	// Getting it for clearing acquires it, with a new reference: what was in it is gone
	CHECK(GetScrapByName(CFSTR("org.example.scrap-test"), kScrapClearNamedScrap, &again) == noErr && again != named);
	CHECK(GetScrapFlavorSize(again, 'TEXT', &size) == noTypeErr);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	test_flavors();
	test_invalid();
	test_named_scrap();
	if (g_failures == 0)
		printf("PASS\n");
	return g_failures != 0;
}
