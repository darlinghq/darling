/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

/*
 * CMNotificationCenter: an in-process registry of (listener, callback, name, object) entries. Posting calls the
 * matching callbacks synchronously, on the posting thread, from a snapshot taken under the lock, so a callback
 * may add or remove listeners; a listener removed during a post can still receive that post.
 */

#include <CoreMedia/CoreMedia.h>
#include "CMClass.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

// GUESS: the error returned for a NULL center, callback or name, or an allocation failure; the real codes are unknown.
#define kBadArgument ((OSStatus)-50)

struct entry {
	const void *listener;
	CMNotificationCallback callback;
	CFStringRef name; // retained, or NULL for any
	const void *object; // not retained, or NULL for any
};

struct OpaqueCMNotificationCenter {
	CFRuntimeBase base;
	pthread_mutex_t lock;
	struct entry *entries;
	size_t count, capacity;
};

static void centerFinalize(CFTypeRef cf)
{
	struct OpaqueCMNotificationCenter *center = (struct OpaqueCMNotificationCenter *)cf;
	for (size_t i = 0; i < center->count; ++i)
		if (center->entries[i].name)
			CFRelease(center->entries[i].name);
	free(center->entries);
	pthread_mutex_destroy(&center->lock);
}

CM_CLASS(CMNotificationCenter_, "CMNotificationCenter", .finalize = centerFinalize)

CFTypeID CMNotificationCenterGetTypeID(void) { return CMNotificationCenter_GetTypeID(); }

OSStatus CMNotificationCenterCreate(CFAllocatorRef allocator, CMNotificationCenterRef *centerOut)
{
	if (centerOut == NULL)
		return kBadArgument;
	struct OpaqueCMNotificationCenter *center = CM_NEW(struct OpaqueCMNotificationCenter *, CMNotificationCenter_, allocator);
	if (center == NULL)
		return kBadArgument;
	pthread_mutex_init(&center->lock, NULL);
	*centerOut = center;
	return 0;
}

CMNotificationCenterRef CMNotificationCenterGetDefaultLocalCenter(void)
{
	static CMNotificationCenterRef center;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ CMNotificationCenterCreate(kCFAllocatorDefault, &center); });
	return center;
}

OSStatus CMNotificationCenterAddListener(CMNotificationCenterRef c, const void *listener,
	CMNotificationCallback callback, CFStringRef name, const void *object)
{
	struct OpaqueCMNotificationCenter *center = (struct OpaqueCMNotificationCenter *)c;
	if (center == NULL || callback == NULL)
		return kBadArgument;
	pthread_mutex_lock(&center->lock);
	if (center->count == center->capacity) {
		size_t capacity = center->capacity ? center->capacity * 2 : 8;
		struct entry *grown = realloc(center->entries, capacity * sizeof(*grown));
		if (grown == NULL) {
			pthread_mutex_unlock(&center->lock);
			return kBadArgument;
		}
		center->entries = grown;
		center->capacity = capacity;
	}
	center->entries[center->count++] = (struct entry){ listener, callback, name ? CFRetain(name) : NULL, object };
	pthread_mutex_unlock(&center->lock);
	return 0;
}

static Boolean sameName(CFStringRef a, CFStringRef b)
{
	return a == b || (a != NULL && b != NULL && CFEqual(a, b));
}

OSStatus CMNotificationCenterRemoveListener(CMNotificationCenterRef c, const void *listener,
	CMNotificationCallback callback, CFStringRef name, const void *object)
{
	struct OpaqueCMNotificationCenter *center = (struct OpaqueCMNotificationCenter *)c;
	if (center == NULL)
		return kBadArgument;
	CFStringRef released = NULL;
	pthread_mutex_lock(&center->lock);
	for (size_t i = 0; i < center->count; ++i) {
		struct entry *e = &center->entries[i];
		if (e->listener == listener && e->callback == callback && e->object == object && sameName(e->name, name)) {
			released = e->name;
			memmove(e, e + 1, (center->count - i - 1) * sizeof(*e));
			--center->count;
			break;
		}
	}
	pthread_mutex_unlock(&center->lock);
	if (released)
		CFRelease(released);
	return 0;
}

OSStatus CMNotificationCenterPostNotification(CMNotificationCenterRef c, CFStringRef name, const void *object,
	CFTypeRef payload)
{
	struct OpaqueCMNotificationCenter *center = (struct OpaqueCMNotificationCenter *)c;
	if (center == NULL || name == NULL)
		return kBadArgument;
	pthread_mutex_lock(&center->lock);
	struct entry *snapshot = malloc((center->count ? center->count : 1) * sizeof(*snapshot));
	size_t matched = 0;
	for (size_t i = 0; snapshot && i < center->count; ++i) {
		struct entry *e = &center->entries[i];
		if ((e->name == NULL || CFEqual(e->name, name)) && (e->object == NULL || e->object == object))
			snapshot[matched++] = *e;
	}
	pthread_mutex_unlock(&center->lock);
	if (snapshot == NULL)
		return kBadArgument;
	for (size_t i = 0; i < matched; ++i)
		snapshot[i].callback(c, snapshot[i].listener, name, object, payload);
	free(snapshot);
	return 0;
}

// Delivery is synchronous, so by the time a post returns there is nothing left for a barrier to wait for.
OSStatus CMNotificationCenterBarrier(CMNotificationCenterRef center) { return 0; }

// Nothing to register: barriers need no per-client state when delivery is synchronous.
OSStatus CMNotificationCenterRegisterForBarrierSupport(CMNotificationCenterRef center) { return 0; }
OSStatus CMNotificationCenterUnregisterForBarrierSupport(CMNotificationCenterRef center) { return 0; }
