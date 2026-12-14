#include <CoreServices/MDQuery.h>
#include <CoreFoundation/CFRuntime.h>
#include <CoreFoundation/CFNotificationCenter.h>

// Darling has no Spotlight index, so every query behaves like one against an empty index: it
// starts, delivers no results and posts kMDQueryDidFinishNotification (on the dispatch queue if
// one was set, otherwise on the executing thread's run loop, inline for synchronous queries).
// Notification names follow the existing "k"-less convention; kMDQueryProgressNotification,
// kMDQueryResultContentRelevance and the kMDQueryScope* values are inferred from it, not observed.

const CFStringRef kMDQueryProgressNotification = CFSTR("MDQueryProgressNotification");
const CFStringRef kMDQueryDidFinishNotification = CFSTR("MDQueryDidFinishNotification");
const CFStringRef kMDQueryDidUpdateNotification = CFSTR("MDQueryDidUpdateNotification");
const CFStringRef kMDQueryUpdateAddedItems = CFSTR("MDQueryUpdateAddedItems");
const CFStringRef kMDQueryUpdateChangedItems = CFSTR("MDQueryUpdateChangedItems");
const CFStringRef kMDQueryUpdateRemovedItems = CFSTR("MDQueryUpdateRemovedItems");
const CFStringRef kMDQueryResultContentRelevance = CFSTR("kMDQueryResultContentRelevance");

const CFStringRef kMDQueryScopeHome = CFSTR("kMDQueryScopeHome");
const CFStringRef kMDQueryScopeComputer = CFSTR("kMDQueryScopeComputer");
const CFStringRef kMDQueryScopeNetwork = CFSTR("kMDQueryScopeNetwork");
const CFStringRef kMDQueryScopeAllIndexed = CFSTR("kMDQueryScopeAllIndexed");
const CFStringRef kMDQueryScopeComputerIndexed = CFSTR("kMDQueryScopeComputerIndexed");
const CFStringRef kMDQueryScopeNetworkIndexed = CFSTR("kMDQueryScopeNetworkIndexed");

struct __MDQuery {
	CFRuntimeBase _base;
	CFStringRef queryString;
	CFArrayRef valueListAttrs;
	CFArrayRef sortingAttrs;
	CFArrayRef scope;
	dispatch_queue_t queue;
	MDQueryBatchingParams batching;
	CFMutableDictionaryRef sortFlags;
	// Written from the executing thread and the delivery queue, so accessed atomically.
	uint8_t executed;
	uint8_t stopped;
	uint8_t finished;
};

static void __MDQueryDeinit(CFTypeRef cf) {
	struct __MDQuery *q = (struct __MDQuery *)cf;
	if (q->queryString) CFRelease(q->queryString);
	if (q->valueListAttrs) CFRelease(q->valueListAttrs);
	if (q->sortingAttrs) CFRelease(q->sortingAttrs);
	if (q->scope) CFRelease(q->scope);
	if (q->sortFlags) CFRelease(q->sortFlags);
	if (q->queue) dispatch_release(q->queue);
}

static CFStringRef __MDQueryCopyDescription(CFTypeRef cf) {
	struct __MDQuery *q = (struct __MDQuery *)cf;
	return CFStringCreateWithFormat(kCFAllocatorSystemDefault, NULL, CFSTR("<MDQuery %p>{query = %@}"), cf, q->queryString);
}

static const CFRuntimeClass __MDQueryClass = {
	0,                          // version
	"MDQuery",                  // class name
	NULL,                       // init
	NULL,                       // copy
	__MDQueryDeinit,            // finalize
	NULL,                       // equal
	NULL,                       // hash
	NULL,                       // formatting description
	__MDQueryCopyDescription,   // debug description
};

CFTypeID MDQueryGetTypeID(void) {
	static CFTypeID typeID;
	static dispatch_once_t initOnce;
	dispatch_once(&initOnce, ^{
		typeID = _CFRuntimeRegisterClass(&__MDQueryClass);
	});
	return typeID;
}

MDQueryRef MDQueryCreate(CFAllocatorRef allocator, CFStringRef queryString, CFArrayRef valueListAttrs, CFArrayRef sortingAttrs) {
	// Only the documented "empty" failure is detected; the expression syntax is not parsed
	// because there is nothing to evaluate it against.
	if (!queryString || CFStringGetLength(queryString) == 0) {
		return NULL;
	}
	struct __MDQuery *q = (struct __MDQuery *)_CFRuntimeCreateInstance(allocator, MDQueryGetTypeID(), sizeof(struct __MDQuery) - sizeof(CFRuntimeBase), NULL);
	if (!q) {
		return NULL;
	}
	q->queryString = CFStringCreateCopy(allocator, queryString);
	q->valueListAttrs = valueListAttrs ? CFArrayCreateCopy(allocator, valueListAttrs) : NULL;
	q->sortingAttrs = sortingAttrs ? CFArrayCreateCopy(allocator, sortingAttrs) : NULL;
	return q;
}

MDQueryRef MDQueryCreateSubset(CFAllocatorRef allocator, MDQueryRef query, CFStringRef queryString, CFArrayRef valueListAttrs, CFArrayRef sortingAttrs) {
	return MDQueryCreate(allocator, queryString, valueListAttrs, sortingAttrs);
}

MDQueryRef MDQueryCreateForItems(CFAllocatorRef allocator, CFStringRef queryString, CFArrayRef valueListAttrs, CFArrayRef sortingAttrs, CFArrayRef items) {
	return MDQueryCreate(allocator, queryString, valueListAttrs, sortingAttrs);
}

CFStringRef MDQueryCopyQueryString(MDQueryRef query) {
	return CFRetain(query->queryString);
}

CFArrayRef MDQueryCopyValueListAttributes(MDQueryRef query) {
	return query->valueListAttrs ? CFRetain(query->valueListAttrs) : NULL;
}

CFArrayRef MDQueryCopySortingAttributes(MDQueryRef query) {
	return query->sortingAttrs ? CFRetain(query->sortingAttrs) : NULL;
}

MDQueryBatchingParams MDQueryGetBatchingParameters(MDQueryRef query) {
	return query->batching;
}

void MDQuerySetBatchingParameters(MDQueryRef query, MDQueryBatchingParams params) {
	query->batching = params;
}

// No results are ever produced, so the result and value factories are never called.
void MDQuerySetCreateResultFunction(MDQueryRef query, MDQueryCreateResultFunction func, void *context, const CFArrayCallBacks *cb) {
}

void MDQuerySetCreateValueFunction(MDQueryRef query, MDQueryCreateValueFunction func, void *context, const CFArrayCallBacks *cb) {
}

void MDQuerySetDispatchQueue(MDQueryRef query, dispatch_queue_t queue) {
	if (queue) dispatch_retain(queue);
	dispatch_queue_t old = query->queue;
	query->queue = queue;
	if (old) dispatch_release(old);
}

void MDQuerySetSearchScope(MDQueryRef query, CFArrayRef scopeDirectories, OptionBits scopeOptions) {
	CFArrayRef old = query->scope;
	query->scope = scopeDirectories ? CFArrayCreateCopy(kCFAllocatorSystemDefault, scopeDirectories) : NULL;
	if (old) CFRelease(old);
}

void MDQuerySetMaxCount(MDQueryRef query, CFIndex size) {
	// Nothing is ever returned, so the limit cannot be exceeded.
}

static void __MDQueryFinishGathering(MDQueryRef query) {
	if (__atomic_load_n(&query->stopped, __ATOMIC_ACQUIRE)) {
		return;
	}
	__atomic_store_n(&query->finished, 1, __ATOMIC_RELEASE);
	CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(), kMDQueryDidFinishNotification, query, NULL, true);
}

Boolean MDQueryExecute(MDQueryRef query, CFOptionFlags optionFlags) {
	if (__atomic_exchange_n(&query->executed, 1, __ATOMIC_ACQ_REL)) {
		return false;
	}
	if (optionFlags & kMDQuerySynchronous) {
		__MDQueryFinishGathering(query);
		return true;
	}
	CFRetain(query);
	void (^deliver)(void) = ^{
		__MDQueryFinishGathering(query);
		CFRelease(query);
	};
	if (query->queue) {
		dispatch_async(query->queue, deliver);
	} else {
		CFRunLoopRef rl = CFRunLoopGetCurrent();
		CFRunLoopPerformBlock(rl, kCFRunLoopCommonModes, deliver);
		CFRunLoopWakeUp(rl);
	}
	return true;
}

void MDQueryStop(MDQueryRef query) {
	__atomic_store_n(&query->stopped, 1, __ATOMIC_RELEASE);
}

// There are never any updates to hold back.
void MDQueryDisableUpdates(MDQueryRef query) {
}

void MDQueryEnableUpdates(MDQueryRef query) {
}

Boolean MDQueryIsGatheringComplete(MDQueryRef query) {
	return __atomic_load_n(&query->finished, __ATOMIC_ACQUIRE);
}

CFIndex MDQueryGetResultCount(MDQueryRef query) {
	return 0;
}

const void * MDQueryGetResultAtIndex(MDQueryRef query, CFIndex idx) {
	return NULL;
}

CFIndex MDQueryGetIndexOfResult(MDQueryRef query, const void *result) {
	return kCFNotFound;
}

void * MDQueryGetAttributeValueOfResultAtIndex(MDQueryRef query, CFStringRef name, CFIndex idx) {
	return NULL;
}

CFArrayRef MDQueryCopyValuesOfAttribute(MDQueryRef query, CFStringRef name) {
	if (!query->valueListAttrs || !CFArrayContainsValue(query->valueListAttrs, CFRangeMake(0, CFArrayGetCount(query->valueListAttrs)), name)) {
		return NULL;
	}
	return CFArrayCreate(kCFAllocatorSystemDefault, NULL, 0, &kCFTypeArrayCallBacks);
}

CFIndex MDQueryGetCountOfResultsWithAttributeValue(MDQueryRef query, CFStringRef name, CFTypeRef value) {
	return 0;
}

Boolean MDQuerySetSortOrder(MDQueryRef query, CFArrayRef sortingAttrs) {
	CFArrayRef old = query->sortingAttrs;
	query->sortingAttrs = sortingAttrs ? CFArrayCreateCopy(kCFAllocatorSystemDefault, sortingAttrs) : NULL;
	if (old) CFRelease(old);
	return true;
}

Boolean MDQuerySetSortOptionFlagsForAttribute(MDQueryRef query, CFStringRef fieldName, uint32_t flags) {
	if (!query->sortFlags) {
		query->sortFlags = CFDictionaryCreateMutable(kCFAllocatorSystemDefault, 0, &kCFTypeDictionaryKeyCallBacks, NULL);
	}
	CFDictionarySetValue(query->sortFlags, fieldName, (const void *)(uintptr_t)flags);
	return true;
}

uint32_t MDQueryGetSortOptionFlagsForAttribute(MDQueryRef query, CFStringRef fieldName) {
	return query->sortFlags ? (uint32_t)(uintptr_t)CFDictionaryGetValue(query->sortFlags, fieldName) : 0;
}

// Nothing to sort.
void MDQuerySetSortComparator(MDQueryRef query, MDQuerySortComparatorFunction comparator, void *context) {
}

void MDQuerySetSortComparatorBlock(MDQueryRef query, CFComparisonResult (^comparator)(const CFTypeRef attrs1[], const CFTypeRef attrs2[])) {
}
