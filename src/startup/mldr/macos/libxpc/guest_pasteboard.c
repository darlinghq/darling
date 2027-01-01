// SPDX-License-Identifier: GPL-3.0-only
// Guest test: CoreFoundation's CFPasteboard in one process, over libxpc's objects, with no pasteboard service (libxpc gives no connection).
// The requests are XPC dictionaries that CoreFoundation makes and its own store answers inside the program. Uses a unique board and the general one.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPasteboard_Private.h>
#include <stdio.h>
#include <string.h>

static int fails, total;
#define CHECK(what, cond) do { total++; if (cond) printf("ok   %s\n", what); else { printf("FAIL %s (line %d)\n", what, __LINE__); fails++; } } while (0)

static CFStringRef const kText = CFSTR("public.utf8-plain-text");

static void roundtrip(const char *label, CFPasteboardRef pb, const char *text)
{
	char what[160];
	CFIndex count = -1;
	snprintf(what, sizeof what, "%s: a board of this process starts with no items", label);
	CHECK(what, CFPasteboardGetItemCount(pb, &count) == kCFPasteboardSuccess && count == 0);
	CFIndex gen = DarlingPasteboardBeginGeneration(pb);
	snprintf(what, sizeof what, "%s: begin a generation", label); CHECK(what, gen > 0);
	CFPasteboardItemID item = 0;
	snprintf(what, sizeof what, "%s: add an item", label); CHECK(what, CFPasteboardAddItem(pb, &item) == kCFPasteboardSuccess);
	CFDataRef data = CFDataCreate(NULL, (const UInt8 *)text, (CFIndex)strlen(text));
	snprintf(what, sizeof what, "%s: set the text flavor", label);
	CHECK(what, DarlingPasteboardSetData(pb, item, kText, data, kCFPasteboardFlavorNoFlags) == kCFPasteboardSuccess);
	CFDataRef back = NULL;
	snprintf(what, sizeof what, "%s: read it back, the same bytes", label);
	CHECK(what, DarlingPasteboardCopyData(pb, item, kText, &back) == kCFPasteboardSuccess && back && CFEqual(back, data));
	CFArrayRef flavors = NULL;
	snprintf(what, sizeof what, "%s: the flavor list holds the type", label);
	CHECK(what, CFPasteboardCopyFlavorsForItem(pb, item, &flavors) == kCFPasteboardSuccess && flavors && CFArrayGetCount(flavors) == 1 && CFEqual(CFArrayGetValueAtIndex(flavors, 0), kText));
	CFPasteboardItemsAndFlavorsResult r = CFPasteboardCopyItemsAndFlavors(pb, -1);
	snprintf(what, sizeof what, "%s: items and flavors of the generation", label);
	CHECK(what, r.status == 0 && r.items && CFArrayGetCount(r.items) == 1);
	if (r.items) CFRelease(r.items);
	if (r.flavors) CFRelease(r.flavors);
	if (flavors) CFRelease(flavors);
	if (back) CFRelease(back);
	CFRelease(data);
}

int main(void)
{
	CFPasteboardRef u = CFPasteboardCreateUnique(NULL);
	CHECK("a unique board", u != NULL);
	roundtrip("unique board", u, "only inside this process");
	CFRelease(u);
	CFPasteboardRef g = CFPasteboardCreate(NULL, kCFPasteboardGeneral);
	CHECK("the general board", g != NULL);
	roundtrip("general board", g, "text of the guest, not of the Mac");
	CFRelease(g);
	printf("%d checks, %d failed\n", total, fails);
	return fails;
}
