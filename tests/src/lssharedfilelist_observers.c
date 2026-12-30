// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers
//
// LSSharedFileListAddObserver / LSSharedFileListRemoveObserver (public macOS 10.5
// SharedFileList API): run-loop delivery on in-process list changes, deduplication,
// removal before and after mutations (incl. ABA remove+re-add), re-entrancy,
// kCFRunLoopCommonModes, context discrimination, and NULL argument safety.
#include <CoreFoundation/CoreFoundation.h>
#include <CoreServices/CoreServices.h>
#include <stdio.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL: %s (line %d)\n", #cond, __LINE__); failures++; } } while (0)

struct ObserverState {
	int count;
	LSSharedFileListRef lastList;
	void *lastContext;
	CFRunLoopRef removeSelfRL;
	CFStringRef removeSelfMode;
	CFIndex snapshotCount;
};

static void onListChanged(LSSharedFileListRef inList, void *context)
{
	struct ObserverState *state = (struct ObserverState *)context;
	state->count++;
	state->lastList = inList;
	state->lastContext = context;
	if (state->removeSelfRL) {
		CFArrayRef snap = LSSharedFileListCopySnapshot(inList, NULL);
		state->snapshotCount = snap ? CFArrayGetCount(snap) : -1;
		if (snap)
			CFRelease(snap);
		LSSharedFileListRemoveObserver(inList, state->removeSelfRL, state->removeSelfMode, onListChanged, context);
	}
}

static void drainRunLoop(void)
{
	while (CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, true) == kCFRunLoopRunHandledSource) {
	}
}

static CFURLRef makeURL(const char *path)
{
	CFStringRef s = CFStringCreateWithCString(NULL, path, kCFStringEncodingUTF8);
	CFURLRef url = CFURLCreateWithFileSystemPath(NULL, s, kCFURLPOSIXPathStyle, true);
	CFRelease(s);
	return url;
}

int main(void)
{
	CFStringRef listType = CFSTR("org.darlinghq.test.observers");
	LSSharedFileListRef list = LSSharedFileListCreate(NULL, listType, NULL);
	CHECK(list != NULL);
	if (!list)
		return 1;
	LSSharedFileListRemoveAllItems(list);

	CFRunLoopRef rl = CFRunLoopGetCurrent();
	struct ObserverState stateA = { 0, NULL, NULL, NULL, NULL, -1 };
	struct ObserverState stateB = { 0, NULL, NULL, NULL, NULL, -1 };
	struct ObserverState stateCommon = { 0, NULL, NULL, NULL, NULL, -1 };

	// NULL arguments are safe no-ops
	LSSharedFileListAddObserver(NULL, rl, kCFRunLoopDefaultMode, onListChanged, &stateA);
	LSSharedFileListAddObserver(list, NULL, kCFRunLoopDefaultMode, onListChanged, &stateA);
	LSSharedFileListAddObserver(list, rl, NULL, onListChanged, &stateA);
	LSSharedFileListAddObserver(list, rl, kCFRunLoopDefaultMode, NULL, &stateA);
	LSSharedFileListRemoveObserver(NULL, rl, kCFRunLoopDefaultMode, onListChanged, &stateA);
	LSSharedFileListRemoveObserver(list, NULL, kCFRunLoopDefaultMode, onListChanged, &stateA);
	LSSharedFileListRemoveObserver(list, rl, NULL, onListChanged, &stateA);
	LSSharedFileListRemoveObserver(list, rl, kCFRunLoopDefaultMode, NULL, &stateA);

	// Register A twice (deduplicated), B with distinct context, and common-modes observer
	LSSharedFileListAddObserver(list, rl, kCFRunLoopDefaultMode, onListChanged, &stateA);
	LSSharedFileListAddObserver(list, rl, kCFRunLoopDefaultMode, onListChanged, &stateA);
	LSSharedFileListAddObserver(list, rl, kCFRunLoopDefaultMode, onListChanged, &stateB);
	LSSharedFileListAddObserver(list, rl, kCFRunLoopCommonModes, onListChanged, &stateCommon);

	// Insert fires A (once), B (once), and common-modes observer (once)
	CFURLRef url = makeURL("/tmp/lssfl-obs-a");
	LSSharedFileListItemRef item = LSSharedFileListInsertItemURL(
		list, kLSSharedFileListItemLast, CFSTR("ObsA"), NULL, url, NULL, NULL);
	CHECK(item != NULL);
	drainRunLoop();
	CHECK(stateA.count == 1 && stateA.lastList == list && stateA.lastContext == &stateA);
	CHECK(stateB.count == 1 && stateB.lastList == list && stateB.lastContext == &stateB);
	CHECK(stateCommon.count == 1 && stateCommon.lastList == list);

	// Remove B and common-modes observer; only A receives subsequent mutations
	LSSharedFileListRemoveObserver(list, rl, kCFRunLoopDefaultMode, onListChanged, &stateB);
	LSSharedFileListRemoveObserver(list, rl, kCFRunLoopCommonModes, onListChanged, &stateCommon);
	CHECK(LSSharedFileListItemSetProperty(item, kLSSharedFileListItemHidden, kCFBooleanTrue) == noErr);
	drainRunLoop();
	CHECK(stateA.count == 2 && stateB.count == 1 && stateCommon.count == 1);

	CHECK(LSSharedFileListSetProperty(list, kLSSharedFileListRecentItemsMaxAmount, CFSTR("5")) == noErr);
	drainRunLoop();
	CHECK(stateA.count == 3 && stateB.count == 1);

	// RemoveAllItems on a non-empty list fires A; repeating on empty list does not
	CHECK(LSSharedFileListRemoveAllItems(list) == noErr);
	drainRunLoop();
	CHECK(stateA.count == 4);
	CHECK(LSSharedFileListRemoveAllItems(list) == noErr);
	drainRunLoop();
	CHECK(stateA.count == 4);

	// Removing an observer before drain suppresses its pending callback, even if re-added (ABA)
	LSSharedFileListItemRef item2 = LSSharedFileListInsertItemURL(
		list, kLSSharedFileListItemLast, CFSTR("ObsB"), NULL, url, NULL, NULL);
	CHECK(item2 != NULL);
	LSSharedFileListRemoveObserver(list, rl, kCFRunLoopDefaultMode, onListChanged, &stateA);
	LSSharedFileListAddObserver(list, rl, kCFRunLoopDefaultMode, onListChanged, &stateA);
	drainRunLoop();
	CHECK(stateA.count == 4);

	// Re-entrant callback: CopySnapshot + RemoveObserver inside onListChanged
	stateA.removeSelfRL = rl;
	stateA.removeSelfMode = kCFRunLoopDefaultMode;
	CHECK(LSSharedFileListItemRemove(list, item2) == noErr);
	drainRunLoop();
	CHECK(stateA.count == 5 && stateA.snapshotCount == 0);

	// Subsequent mutation must not fire A because it removed itself inside callback
	CHECK(LSSharedFileListSetProperty(list, kLSSharedFileListRecentItemsMaxAmount, CFSTR("6")) == noErr);
	drainRunLoop();
	CHECK(stateA.count == 5);

	// Removing an unregistered observer is a safe no-op
	LSSharedFileListRemoveObserver(list, rl, kCFRunLoopDefaultMode, onListChanged, &stateA);

	// Releasing a list with a still-registered observer must not crash
	stateA.removeSelfRL = NULL;
	LSSharedFileListAddObserver(list, rl, kCFRunLoopDefaultMode, onListChanged, &stateA);
	CFRelease(item);
	CFRelease(item2);
	CFRelease(url);
	CFRelease(list);

	puts(failures ? "FAILED" : "PASS");
	return failures != 0;
}
