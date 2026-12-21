// Copyright (C) 2026 Lubos Dolezel
//
// An MDQuery behaves like a query against an empty Spotlight index: it can be created, takes a
// dispatch queue, starts, delivers no results and posts kMDQueryDidFinishNotification. Also checks
// that the public Metadata constants and SPI Xcode imports are exported. Everything is resolved
// with dlsym, so the same binary runs against the old and the new library.
//   clang -arch arm64 -framework CoreFoundation -o metadata-mdquery-finish metadata-mdquery-finish.c
//   (run inside Darling; exits non-zero on failure)
#include <CoreFoundation/CoreFoundation.h>
#include <dispatch/dispatch.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

typedef void *Q;
static int fail;
static dispatch_semaphore_t finished;
static int notifications;
static const void *lastObject;
static char lastName[128];

// CoreServices re-exports Metadata; fall back to the global namespace if the handle misses it.
static void *sym(void *h, const char *name)
{
	void *p = dlsym(h, name);
	return p ? p : dlsym(RTLD_DEFAULT, name);
}

static void expect(int ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

static void observer(CFNotificationCenterRef c, void *o, CFNotificationName n, const void *obj, CFDictionaryRef u)
{
	notifications++;
	lastObject = obj;
	CFStringGetCString(n, lastName, sizeof lastName, kCFStringEncodingUTF8);
	dispatch_semaphore_signal(finished);
}

static void checkConst(void *h, const char *name, const char *value)
{
	CFStringRef *p = sym(h, name);
	char buf[128] = "";
	if (p && *p)
		CFStringGetCString(*p, buf, sizeof buf, kCFStringEncodingUTF8);
	char what[200];
	snprintf(what, sizeof what, "%s == \"%s\"", name, value);
	expect(p && *p && !strcmp(buf, value), what);
}

int main(void)
{
	void *h = dlopen("/System/Library/Frameworks/CoreServices.framework/CoreServices", RTLD_NOW);
	expect(h != NULL, "CoreServices loads");
	if (!h)
		return 1;

	Q (*create)(CFAllocatorRef, CFStringRef, CFArrayRef, CFArrayRef) = sym(h, "MDQueryCreate");
	void (*setQueue)(Q, dispatch_queue_t) = sym(h, "MDQuerySetDispatchQueue");
	Boolean (*execute)(Q, CFOptionFlags) = sym(h, "MDQueryExecute");
	Boolean (*isComplete)(Q) = sym(h, "MDQueryIsGatheringComplete");
	CFIndex (*count)(Q) = sym(h, "MDQueryGetResultCount");
	void (*stop)(Q) = sym(h, "MDQueryStop");
	expect(create && setQueue && execute && isComplete && count && stop, "MDQuery functions are exported");
	if (!(create && setQueue && execute && isComplete && count && stop))
		return 1;

	expect(create(NULL, CFSTR(""), NULL, NULL) == NULL, "empty query string gives NULL");

	CFStringRef *didFinish = sym(h, "kMDQueryDidFinishNotification");
	expect(didFinish && *didFinish, "kMDQueryDidFinishNotification exported");
	if (!didFinish)
		return 1;

	finished = dispatch_semaphore_create(0);
	CFNotificationCenterAddObserver(CFNotificationCenterGetLocalCenter(), &finished, observer, *didFinish, NULL, CFNotificationSuspensionBehaviorDeliverImmediately);

	// Asynchronous query with a dispatch queue (what IDEKit does).
	Q q = create(NULL, CFSTR("kMDItemFSName == \"x.xcodeproj\""), NULL, NULL);
	expect(q != NULL, "MDQueryCreate returns a query");
	if (!q)
		return 1;
	dispatch_queue_t dq = dispatch_queue_create("metadata-test", NULL);
	setQueue(q, dq);
	expect(!isComplete(q), "not complete before execute");
	expect(execute(q, 0), "MDQueryExecute starts the query");
	// The caller drops its reference at once: delivery must keep the query alive.
	const void *qptr = q;
	CFRelease(q);
	expect(dispatch_semaphore_wait(finished, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0, "finish notification arrives within 5s");
	expect(lastObject == qptr, "notification object is the query");
	expect(!strcmp(lastName, "kMDQueryDidFinishNotification"), "notification name is kMDQueryDidFinishNotification");
	dispatch_release(dq);

	// Asynchronous query without a dispatch queue: delivered by the run loop.
	int before;
	Q r = create(NULL, CFSTR("kMDItemFSName == \"r\""), NULL, NULL);
	before = notifications;
	expect(execute(r, 0), "run loop query starts");
	expect(!isComplete(r), "run loop query is not complete before the run loop runs");
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 5, true);
	expect(isComplete(r) && notifications == before + 1 && lastObject == r, "run loop query finished and notified");
	expect(count(r) == 0, "no results");
	before = notifications;
	expect(execute(r, 0), "a second execute returns true (observed on macOS 26.1)");
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.2, false);
	expect(notifications == before, "a second execute posts nothing");

	// A stopped query cannot be executed.
	Q st = create(NULL, CFSTR("kMDItemFSName == \"s\""), NULL, NULL);
	stop(st);
	before = notifications;
	expect(!execute(st, 0), "a stopped query cannot be executed");
	CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.2, false);
	expect(notifications == before, "a stopped query posts nothing");

	// Synchronous query: finished when MDQueryExecute returns.
	Q s = create(NULL, CFSTR("kMDItemFSName == \"y\""), NULL, NULL);
	before = notifications;
	expect(execute(s, 1 /* kMDQuerySynchronous */), "synchronous execute succeeds");
	expect(isComplete(s) && notifications == before + 1, "synchronous query finished and notified");

	// One entry per item (XPC null for every item without a cache file).
	void (*getFds)(CFArrayRef, void (^)(CFArrayRef)) = sym(h, "MDItemGetCacheFileDescriptors");
	if (getFds) {
		CFStringRef strs[3] = {CFSTR("a"), CFSTR("b"), CFSTR("c")};
		CFArrayRef items = CFArrayCreate(NULL, (const void **)strs, 3, &kCFTypeArrayCallBacks);
		__block CFIndex got = -1;
		dispatch_semaphore_t done = dispatch_semaphore_create(0);
		getFds(items, ^(CFArrayRef a) {
			got = a ? CFArrayGetCount(a) : -2;
			dispatch_semaphore_signal(done);
		});
		expect(dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0, "cache descriptor handler is called");
		expect(got == 3, "one cache descriptor entry per item");
		getFds(NULL, ^(CFArrayRef a) {
			got = a ? CFArrayGetCount(a) : -2;
			dispatch_semaphore_signal(done);
		});
		dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC));
		expect(got == 0, "NULL items gives an empty array");
	}

	checkConst(h, "kMDQueryProgressNotification", "kMDQueryProgressNotification");
	checkConst(h, "kMDQueryScopeHome", "kMDQueryScopeHome");
	checkConst(h, "kMDQueryScopeComputer", "kMDQueryScopeComputer");
	checkConst(h, "kMDQueryScopeNetwork", "kMDQueryScopeNetwork");
	checkConst(h, "kMDQueryScopeAllIndexed", "kMDQueryScopeAllIndexed");
	checkConst(h, "kMDQueryScopeComputerIndexed", "kMDQueryScopeComputerIndexed");
	checkConst(h, "kMDQueryDidUpdateNotification", "kMDQueryDidUpdateNotification");
	checkConst(h, "kMDIndexingNotificationCurrentlyIndexing", "CurrentlyIndexing");
	checkConst(h, "kMDServerPortName", "com.apple.metadata.mds.legacy");
	checkConst(h, "kMDSPreferencesName", "com.apple.SpotlightServer");
	checkConst(h, "kMDQueryHasUpdateNotification", "kMDQueryHasUpdateNotification");
	{
		long long *t = sym(h, "kMDSTimeoutLong");
		expect(t && *t == 10000, "kMDSTimeoutLong == 10000 (integer)");
	}
	checkConst(h, "kMDQueryResultContentRelevance", "kMDQueryResultContentRelevance");
	checkConst(h, "kMDItemXMPCredit", "kMDItemXMPCredit");
	checkConst(h, "kMDItemXMPDigitalSourceType", "kMDItemXMPDigitalSourceType");
	checkConst(h, "kMDLabelDisplayName", "kMDLabelDisplayName");
	checkConst(h, "kMDLabelKind", "kMDLabelKind");
	checkConst(h, "kMDLabelUUID", "kMDLabelUUID");
	checkConst(h, "kMDPublicVisibility", "Public");
	checkConst(h, "kMDAttributeType", "kMDAttributeType");
	checkConst(h, "kMDAttributeDisplayValues", "kMDAttributeDisplayValues");
	checkConst(h, "kMDAttributeMultiValued", "kMDAttributeMultiValued");

	const char *fns[] = {"MDQueryGetIndexOfResult", "MDQueryCopyQueryString", "MDQueryCopyValueListAttributes",
		"MDQueryCopyValuesOfAttribute", "MDQueryGetCountOfResultsWithAttributeValue", "MDQueryGetTypeID",
		"MDQuerySetBatchingParameters", "MDQuerySetCreateResultFunction", "MDQuerySetCreateValueFunction",
		"MDQuerySetMaxCount", "MDQuerySetSortComparator", "MDQuerySetSortOptionFlagsForAttribute",
		"MDItemGetCacheFileDescriptors", "MDSchemaCopyAllAttributes", "MDSchemaCopyAttributesForContentType",
		"MDSchemaCopyMetaAttributesForAttribute", "MDSchemaCopyDisplayNameForAttribute",
		"MDSchemaCopyDisplayDescriptionForAttribute", "MDCopyLabelsMatchingExpression", "MDCopyLabelWithUUID",
		"MDLabelCopyAttribute", "MDLabelCopyAttributeName", "_MDQuerySetNoProgress", "_MDItemMarkAsUsed", NULL};
	for (int i = 0; fns[i]; i++) {
		char what[100];
		snprintf(what, sizeof what, "%s exported", fns[i]);
		expect(sym(h, fns[i]) != NULL, what);
	}

	printf(fail ? "FAILED\n" : "ALL PASSED\n");
	return fail;
}
