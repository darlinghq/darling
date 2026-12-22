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
 * matching callbacks synchronously, on the posting thread, without the lock held, so a callback may add or remove
 * listeners. Each entry is reference counted and carries a removed flag and a count of deliveries in flight, so
 * that a post skips an entry removed since the post began, and RemoveListener does not return while another thread
 * is still delivering to that entry (the caller may free the listener as soon as it returns). A thread never waits
 * for its own deliveries, so a callback can remove itself or its own listener without deadlocking.
 */

#include <CoreMedia/CoreMedia.h>
#include "CMClass.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

// GUESS: the error returned for a NULL center, callback or name; the real codes are unknown.
#define kBadArgument ((OSStatus)-50)
// GUESS: memFullErr is returned when an allocation fails; the real code is unknown.
#define kNoMemory ((OSStatus)-108)

struct OpaqueCMNotificationCenter;

struct entry {
	struct OpaqueCMNotificationCenter *center;
	const void *listener;
	CMNotificationCallback callback;
	CFStringRef name; // retained, or NULL for any
	const void *object; // not retained, or NULL for any
	int references; // the center's array plus every post that snapshotted it; guarded by the center lock
	Boolean removed;
	int inFlight; // deliveries running now, on any thread
};

struct OpaqueCMNotificationCenter {
	CFRuntimeBase base;
	pthread_mutex_t lock;
	pthread_cond_t idle; // signalled whenever a delivery ends
	struct entry **entries;
	size_t count, capacity;
	int posts; // posts running now, on any thread
};

// The deliveries and posts the current thread is inside, innermost first, so waits can leave them out.
struct frame {
	struct entry *entry;
	struct frame *next;
};
struct postFrame {
	const struct OpaqueCMNotificationCenter *center;
	struct postFrame *next;
};
static __thread struct frame *deliveries;
static __thread struct postFrame *posting;

static int ownDeliveries(const struct entry *entry)
{
	int n = 0;
	for (const struct frame *f = deliveries; f; f = f->next)
		n += f->entry == entry;
	return n;
}

static int ownPosts(const struct OpaqueCMNotificationCenter *center)
{
	int n = 0;
	for (const struct postFrame *f = posting; f; f = f->next)
		n += f->center == center;
	return n;
}

// Called with the lock held; drops a reference and reports whether the entry must now be freed.
static Boolean dropLocked(struct entry *entry) { return --entry->references == 0; }

static void freeEntry(struct entry *entry)
{
	if (entry->name)
		CFRelease(entry->name);
	free(entry);
}

static void centerFinalize(CFTypeRef cf)
{
	struct OpaqueCMNotificationCenter *center = (struct OpaqueCMNotificationCenter *)cf;
	for (size_t i = 0; i < center->count; ++i)
		if (dropLocked(center->entries[i]))
			freeEntry(center->entries[i]);
	free(center->entries);
	pthread_cond_destroy(&center->idle);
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
		return kNoMemory;
	pthread_mutex_init(&center->lock, NULL);
	pthread_cond_init(&center->idle, NULL);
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
	struct entry *entry = calloc(1, sizeof(*entry));
	if (entry == NULL)
		return kNoMemory;
	*entry = (struct entry){ center, listener, callback, name ? CFRetain(name) : NULL, object, 1, 0, 0 };
	pthread_mutex_lock(&center->lock);
	if (center->count == center->capacity) {
		size_t capacity = center->capacity ? center->capacity * 2 : 8;
		struct entry **grown = realloc(center->entries, capacity * sizeof(*grown));
		if (grown == NULL) {
			pthread_mutex_unlock(&center->lock);
			freeEntry(entry);
			return kNoMemory;
		}
		center->entries = grown;
		center->capacity = capacity;
	}
	center->entries[center->count++] = entry;
	pthread_mutex_unlock(&center->lock);
	return 0;
}

static Boolean sameName(CFStringRef a, CFStringRef b)
{
	return a == b || (a != NULL && b != NULL && CFEqual(a, b));
}

// Removes one matching entry (the oldest) and returns once no other thread is delivering to it.
OSStatus CMNotificationCenterRemoveListener(CMNotificationCenterRef c, const void *listener,
	CMNotificationCallback callback, CFStringRef name, const void *object)
{
	struct OpaqueCMNotificationCenter *center = (struct OpaqueCMNotificationCenter *)c;
	if (center == NULL)
		return kBadArgument;
	pthread_mutex_lock(&center->lock);
	for (size_t i = 0; i < center->count; ++i) {
		struct entry *e = center->entries[i];
		if (e->listener == listener && e->callback == callback && e->object == object && sameName(e->name, name)) {
			e->removed = 1;
			memmove(&center->entries[i], &center->entries[i + 1], (center->count - i - 1) * sizeof(*center->entries));
			--center->count;
			int own = ownDeliveries(e);
			while (e->inFlight > own)
				pthread_cond_wait(&center->idle, &center->lock);
			Boolean last = dropLocked(e);
			pthread_mutex_unlock(&center->lock);
			if (last)
				freeEntry(e);
			return 0;
		}
	}
	pthread_mutex_unlock(&center->lock);
	return 0;
}

OSStatus CMNotificationCenterPostNotification(CMNotificationCenterRef c, CFStringRef name, const void *object,
	CFTypeRef payload)
{
	struct OpaqueCMNotificationCenter *center = (struct OpaqueCMNotificationCenter *)c;
	if (center == NULL || name == NULL)
		return kBadArgument;
	struct postFrame postFrame = { center, posting };
	pthread_mutex_lock(&center->lock);
	struct entry **snapshot = malloc((center->count ? center->count : 1) * sizeof(*snapshot));
	size_t matched = 0;
	for (size_t i = 0; snapshot && i < center->count; ++i) {
		struct entry *e = center->entries[i];
		if ((e->name == NULL || CFEqual(e->name, name)) && (e->object == NULL || e->object == object)) {
			e->references++;
			snapshot[matched++] = e;
		}
	}
	if (snapshot)
		center->posts++;
	pthread_mutex_unlock(&center->lock);
	if (snapshot == NULL)
		return kNoMemory;
	posting = &postFrame;
	for (size_t i = 0; i < matched; ++i) {
		struct entry *e = snapshot[i];
		pthread_mutex_lock(&center->lock);
		Boolean deliver = !e->removed;
		if (deliver) {
			e->inFlight++;
		}
		pthread_mutex_unlock(&center->lock);
		if (deliver) {
			struct frame frame = { e, deliveries };
			deliveries = &frame;
			e->callback(c, e->listener, name, object, payload);
			deliveries = frame.next;
			pthread_mutex_lock(&center->lock);
			e->inFlight--;
			pthread_cond_broadcast(&center->idle);
			pthread_mutex_unlock(&center->lock);
		}
		pthread_mutex_lock(&center->lock);
		Boolean last = dropLocked(e);
		pthread_mutex_unlock(&center->lock);
		if (last)
			freeEntry(e);
	}
	free(snapshot);
	posting = postFrame.next;
	pthread_mutex_lock(&center->lock);
	center->posts--;
	pthread_cond_broadcast(&center->idle);
	pthread_mutex_unlock(&center->lock);
	return 0;
}

// Returns once every post running on other threads has finished; this thread's own posts (a barrier called from a
// callback) are left out, and two threads that barrier from inside callbacks wait on each other.
OSStatus CMNotificationCenterBarrier(CMNotificationCenterRef c)
{
	struct OpaqueCMNotificationCenter *center = (struct OpaqueCMNotificationCenter *)c;
	if (center == NULL)
		return kBadArgument;
	int own = ownPosts(center);
	pthread_mutex_lock(&center->lock);
	while (center->posts > own)
		pthread_cond_wait(&center->idle, &center->lock);
	pthread_mutex_unlock(&center->lock);
	return 0;
}

// Nothing to register: the barrier needs no per-client state.
OSStatus CMNotificationCenterRegisterForBarrierSupport(CMNotificationCenterRef center) { return 0; }
OSStatus CMNotificationCenterUnregisterForBarrierSupport(CMNotificationCenterRef center) { return 0; }
