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
	expect(dispatch_semaphore_wait(finished, dispatch_time(DISPATCH_TIME_NOW, 5 * NSEC_PER_SEC)) == 0, "finish notification arrives within 5s");
	expect(isComplete(q), "gathering is complete after the notification");
	expect(count(q) == 0, "no results");
	expect(!execute(q, 0), "a query cannot be executed twice");
	stop(q);

	// Synchronous query: finished when MDQueryExecute returns.
	Q s = create(NULL, CFSTR("kMDItemFSName == \"y\""), NULL, NULL);
	int before = notifications;
	expect(execute(s, 1 /* kMDQuerySynchronous */), "synchronous execute succeeds");
	expect(isComplete(s) && notifications == before + 1, "synchronous query finished and notified");

	checkConst(h, "kMDQueryProgressNotification", "MDQueryProgressNotification");
	checkConst(h, "kMDQueryScopeHome", "kMDQueryScopeHome");
	checkConst(h, "kMDQueryScopeComputer", "kMDQueryScopeComputer");
	checkConst(h, "kMDQueryScopeNetwork", "kMDQueryScopeNetwork");
	checkConst(h, "kMDQueryScopeAllIndexed", "kMDQueryScopeAllIndexed");
	checkConst(h, "kMDQueryScopeComputerIndexed", "kMDQueryScopeComputerIndexed");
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
