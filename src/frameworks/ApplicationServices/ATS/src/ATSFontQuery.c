/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "ATSInternal.h"
#include <CarbonCore/MixedModeCallable.h>
#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>

struct QuerySource {
	struct QuerySource *next;
	CFRunLoopSourceRef source;
	CFMutableArrayRef loops, requests;
	ATSFontQueryCallback callback;
	void *refCon;
	CFAllocatorReleaseCallBack release;
	CFIndex queryOrder;
};

static pthread_mutex_t gQueryLock = PTHREAD_MUTEX_INITIALIZER;
static struct QuerySource *gQueries;

static void querySchedule(void *info, CFRunLoopRef loop, CFStringRef mode)
{
	struct QuerySource *query = info;
	pthread_mutex_lock(&gQueryLock);
	if (!CFArrayGetCount(query->loops)) {
		struct QuerySource **link = &gQueries;
		while (*link && (*link)->queryOrder <= query->queryOrder)
			link = &(*link)->next;
		query->next = *link;
		*link = query;
	}
	CFArrayAppendValue(query->loops, loop);
	pthread_mutex_unlock(&gQueryLock);
}

static void queryCancel(void *info, CFRunLoopRef loop, CFStringRef mode)
{
	struct QuerySource *query = info;
	pthread_mutex_lock(&gQueryLock);
	CFIndex size = CFArrayGetCount(query->loops);
	CFIndex index = CFArrayGetFirstIndexOfValue(query->loops, CFRangeMake(0, size), loop);
	if (index != kCFNotFound)
		CFArrayRemoveValueAtIndex(query->loops, index);
	if (!CFArrayGetCount(query->loops)) {
		struct QuerySource **link = &gQueries;
		while (*link && *link != query)
			link = &(*link)->next;
		if (*link)
			*link = query->next;
		CFArrayRemoveAllValues(query->requests);
	}
	pthread_mutex_unlock(&gQueryLock);
}

static void queryRelease(const void *info)
{
	struct QuerySource *query = (struct QuerySource *) info;
	if (query->release)
		_MixedModeCallableProc(query->release)(query->refCon);
	CFRelease(query->requests);
	CFRelease(query->loops);
	free(query);
}

static void queryPerform(void *info)
{
	struct QuerySource *query = info;
	pthread_mutex_lock(&gQueryLock);
	CFArrayRef requests = CFArrayCreateCopy(NULL, query->requests);
	if (requests)
		CFArrayRemoveAllValues(query->requests);
	pthread_mutex_unlock(&gQueryLock);
	if (!requests)
		return;
	for (CFIndex i = 0; i < CFArrayGetCount(requests); i++) {
		CFPropertyListRef reply = _MixedModeCallableProc(query->callback)(kATSQueryActivateFontMessage,
			CFArrayGetValueAtIndex(requests, i), query->refCon);
		if (reply)
			CFRelease(reply);
	}
	CFRelease(requests);
}

CFRunLoopSourceRef ATSCreateFontQueryRunLoopSource(CFIndex queryOrder, CFIndex sourceOrder,
		ATSFontQueryCallback callout, const ATSFontQuerySourceContext *context)
{
	if (!callout || (context && context->version != 0))
		return NULL;
	struct QuerySource *query = calloc(1, sizeof(*query));
	if (!query)
		return NULL;
	query->loops = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	query->requests = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!query->loops || !query->requests) {
		if (query->loops) CFRelease(query->loops);
		if (query->requests) CFRelease(query->requests);
		free(query);
		return NULL;
	}
	query->queryOrder = queryOrder;
	query->callback = callout;
	if (context) {
		query->refCon = context->retain ? (void *) _MixedModeCallableProc(context->retain)(context->refCon) : context->refCon;
		query->release = context->release;
	}
	CFRunLoopSourceContext source = {
		.info = query, .release = queryRelease, .schedule = querySchedule,
		.cancel = queryCancel, .perform = queryPerform
	};
	CFRunLoopSourceRef result = CFRunLoopSourceCreate(NULL, sourceOrder, &source);
	if (result)
		query->source = result;
	else
		queryRelease(query);
	return result;
}

void ATSQueueFontQuery(CFStringRef key, CFStringRef name)
{
	if (!name)
		return;
	int pid = getpid();
	CFNumberRef id = CFNumberCreate(NULL, kCFNumberIntType, &pid);
	if (!id)
		return;
	const void *keys[] = { key, kATSQueryClientPID };
	const void *values[] = { name, id };
	CFDictionaryRef request = CFDictionaryCreate(NULL, keys, values, 2, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	CFRelease(id);
	if (!request)
		return;

	// GUESS: a lookup never waits for a source on another run loop. A repeat lookup sees any activated face.
	pthread_mutex_lock(&gQueryLock);
	for (struct QuerySource *q = gQueries; q; q = q->next) {
		CFRange pending = CFRangeMake(0, CFArrayGetCount(q->requests));
		if (!CFArrayContainsValue(q->requests, pending, request))
			CFArrayAppendValue(q->requests, request);
		CFRunLoopSourceSignal(q->source);
		for (CFIndex i = 0; i < CFArrayGetCount(q->loops); i++)
			CFRunLoopWakeUp((CFRunLoopRef) CFArrayGetValueAtIndex(q->loops, i));
	}
	pthread_mutex_unlock(&gQueryLock);
	CFRelease(request);
}
#endif
