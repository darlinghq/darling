#include <CoreServices/MDQuery.h>
#include <CoreFoundation/CFRuntime.h>
#include <CoreFoundation/CFNotificationCenter.h>
#include <dlfcn.h>
#include <pthread.h>

// Darling has no Spotlight index, so every query behaves like one against an empty index: it
// starts, delivers no results and posts kMDQueryDidFinishNotification (on the dispatch queue if
// one was set, otherwise on the executing thread's run loop, inline for synchronous queries).
// Observed on macOS 26.1 (X23): every notification and scope constant is a CFString whose text equals
// its symbol name (including the leading "k"); the first execute returns true and the finish
// notification is posted once, with the query as object, on the dispatch queue that was set. The
// kMDQueryUpdate* keys were not probed and keep their earlier values.

const CFStringRef kMDQueryProgressNotification = CFSTR("kMDQueryProgressNotification");
const CFStringRef kMDQueryDidFinishNotification = CFSTR("kMDQueryDidFinishNotification");
const CFStringRef kMDQueryDidUpdateNotification = CFSTR("kMDQueryDidUpdateNotification");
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
#if __BLOCKS__
	if (q->queue) dispatch_release(q->queue);
#endif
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

static CFTypeID typeID;

// A function rather than a block: the ppc slice is built by a compiler without blocks.
static void __MDQueryRegisterClass(void) {
	typeID = _CFRuntimeRegisterClass(&__MDQueryClass);
}

CFTypeID MDQueryGetTypeID(void) {
	static pthread_once_t initOnce = PTHREAD_ONCE_INIT;
	pthread_once(&initOnce, __MDQueryRegisterClass);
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
#if __BLOCKS__
	// The ppc slice has no libdispatch: there the queue is only remembered, never retained, and delivery is synchronous.
	if (queue) dispatch_retain(queue);
	dispatch_queue_t old = query->queue;
	query->queue = queue;
	if (old) dispatch_release(old);
#else
	query->queue = queue;
#endif
}

void MDQuerySetSearchScope(MDQueryRef query, CFArrayRef scopeDirectories, OptionBits scopeOptions) {
	CFArrayRef old = query->scope;
	query->scope = scopeDirectories ? CFArrayCreateCopy(kCFAllocatorSystemDefault, scopeDirectories) : NULL;
	if (old) CFRelease(old);
}

void MDQuerySetMaxCount(MDQueryRef query, CFIndex size) {
	// Nothing is ever returned, so the limit cannot be exceeded.
}

// On macOS CFNotificationCenterGetLocalCenter() and +[NSNotificationCenter defaultCenter] are the
// same center. Darling's are not bridged (CFNotificationCenter.c vs NSNotificationCenter), so
// observers added through Foundation would never hear a CF-posted notification; post to both.
// Foundation is looked up at runtime so Metadata gains no link dependency on it. When the centers
// are bridged, drop the second post.
static void __MDQueryPostNotification(MDQueryRef query, CFStringRef name) {
	CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(), name, query, NULL, true);

	void *(*getClass)(const char *) = dlsym(RTLD_DEFAULT, "objc_getClass");
	void *(*lookup)(const char *) = dlsym(RTLD_DEFAULT, "sel_registerName");
	void *msgSend = dlsym(RTLD_DEFAULT, "objc_msgSend");
	if (!getClass || !lookup || !msgSend) {
		return;
	}
	void *center = getClass("NSNotificationCenter");
	if (!center) {
		return;
	}
	center = ((void *(*)(void *, void *))msgSend)(center, lookup("defaultCenter"));
	((void (*)(void *, void *, CFStringRef, void *, void *))msgSend)(center, lookup("postNotificationName:object:userInfo:"), name, query, NULL);
}

static void __MDQueryFinishGathering(MDQueryRef query) {
	if (__atomic_load_n(&query->stopped, __ATOMIC_ACQUIRE)) {
		return;
	}
	__atomic_store_n(&query->finished, 1, __ATOMIC_RELEASE);
	__MDQueryPostNotification(query, kMDQueryDidFinishNotification);
}

Boolean MDQueryExecute(MDQueryRef query, CFOptionFlags optionFlags) {
	// A stopped query cannot be restarted (MDQuery.h; not observed). A second execute returns true
	// on macOS 26.1 (X23); whether it posts again was not observed, so it posts nothing here.
	if (__atomic_load_n(&query->stopped, __ATOMIC_ACQUIRE)) {
		return false;
	}
	if (__atomic_exchange_n(&query->executed, 1, __ATOMIC_ACQ_REL)) {
		return true;
	}
	if (optionFlags & kMDQuerySynchronous) {
		__MDQueryFinishGathering(query);
		return true;
	}
#if !__BLOCKS__
	// No blocks (the ppc slice): there is no asynchronous delivery to schedule, so the query finishes before the call returns.
	__MDQueryFinishGathering(query);
	return true;
#else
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
#endif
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

#if __BLOCKS__
void MDQuerySetSortComparatorBlock(MDQueryRef query, CFComparisonResult (^comparator)(const CFTypeRef attrs1[], const CFTypeRef attrs2[])) {
}
#endif
