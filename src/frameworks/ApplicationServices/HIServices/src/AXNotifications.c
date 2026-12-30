/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "AXTransport.h"
#include "AXUIElementInternal.h"
#include <CoreFoundation/CFPriv.h>
#include <HIServices/AXServer.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <unistd.h>

struct Subscription {
	struct Subscription *next;
	uint64_t token;
	CFStringRef name;
};

struct Subscriber {
	struct Subscriber *next;
	pid_t pid;
	UInt32 pidVersion;
	SInt64 identifier;
	struct Subscription *subscriptions;
	CFMutableArrayRef pending;
	unsigned count;
};

static pthread_mutex_t observerLock = PTHREAD_MUTEX_INITIALIZER;
static struct Subscriber *subscribers;
static unsigned subscriberCount;

static void freeSubscriber(struct Subscriber *subscriber)
{
	while (subscriber->subscriptions) {
		struct Subscription *entry = subscriber->subscriptions;
		subscriber->subscriptions = entry->next;
		CFRelease(entry->name);
		free(entry);
	}
	CFRelease(subscriber->pending);
	free(subscriber);
	subscriberCount--;
}

static struct Subscriber **subscriberLink(pid_t pid, UInt32 version, SInt64 id)
{
	struct Subscriber **link = &subscribers;
	while (*link) {
		struct Subscriber *entry = *link;
		if (entry->pid == pid && entry->pidVersion == version && entry->identifier == id)
			break;
		if ((entry->pid == pid && entry->pidVersion != version) ||
				(kill(entry->pid, 0) < 0 && errno == ESRCH)) {
			*link = entry->next;
			freeSubscriber(entry);
		} else {
			link = &entry->next;
		}
	}
	return link;
}

static AXError readNotifications(struct Subscriber *subscriber, CFTypeRef *result)
{
	CFArrayRef values = subscriber ? CFArrayCreateCopy(NULL, subscriber->pending) :
		CFArrayCreate(NULL, NULL, 0, &kCFTypeArrayCallBacks);
	if (!values)
		return kAXErrorFailure;
	if (subscriber)
		CFArrayRemoveAllValues(subscriber->pending);
	*result = values;
	return kAXErrorSuccess;
}

static AXError addNotification(struct Subscriber **link, pid_t pid, UInt32 version, SInt64 identifier,
	uint64_t token, CFStringRef name)
{
	struct Subscriber *subscriber = *link;
	if (subscriber && subscriber->count >= 64)
		return kAXErrorCannotComplete;
	struct Subscription *entry = malloc(sizeof(*entry));
	if (!entry)
		return kAXErrorFailure;
	if (!subscriber) {
		if (subscriberCount >= 1024) {
			free(entry);
			return kAXErrorCannotComplete;
		}
		subscriber = calloc(1, sizeof(*subscriber));
		if (subscriber)
			subscriber->pending = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		if (!subscriber || !subscriber->pending) {
			free(subscriber);
			free(entry);
			return kAXErrorFailure;
		}
		subscriber->pid = pid;
		subscriber->pidVersion = version;
		subscriber->identifier = identifier;
		*link = subscriber;
		subscriberCount++;
	}
	*entry = (struct Subscription) { subscriber->subscriptions, token, CFRetain(name) };
	subscriber->subscriptions = entry;
	subscriber->count++;
	return kAXErrorSuccess;
}

AXError axObserverRequest(AXOperation operation, pid_t pid, UInt32 pidVersion, uint64_t token,
	CFStringRef name, CFTypeRef argument, CFTypeRef *result)
{
	SInt64 identifier;
	*result = NULL;
	if (pid <= 0 || !argument || CFGetTypeID(argument) != CFNumberGetTypeID() ||
			!CFNumberGetValue(argument, kCFNumberSInt64Type, &identifier) || identifier <= 0)
		return kAXErrorIllegalArgument;
	if ((operation == kAXOperationObserverAdd || operation == kAXOperationObserverRemove) &&
			(!name || CFGetTypeID(name) != CFStringGetTypeID() || CFStringGetLength(name) == 0 ||
			CFStringGetLength(name) > 256))
		return kAXErrorIllegalArgument;

	pthread_mutex_lock(&observerLock);
	struct Subscriber **link = subscriberLink(pid, pidVersion, identifier);
	struct Subscriber *subscriber = *link;
	AXError error = kAXErrorSuccess;
	if (operation == kAXOperationObserverRead) {
		error = readNotifications(subscriber, result);
	} else if (operation == kAXOperationObserverClose) {
		if (subscriber) {
			*link = subscriber->next;
			freeSubscriber(subscriber);
		}
	} else {
		struct Subscription **subscription = subscriber ? &subscriber->subscriptions : NULL;
		while (subscription && *subscription &&
				((*subscription)->token != token || !CFEqual((*subscription)->name, name)))
			subscription = &(*subscription)->next;
		if (operation == kAXOperationObserverAdd) {
			error = subscription && *subscription ? kAXErrorNotificationAlreadyRegistered :
				addNotification(link, pid, pidVersion, identifier, token, name);
		} else if (subscription && *subscription) {
			struct Subscription *entry = *subscription;
			*subscription = entry->next;
			CFRelease(entry->name);
			free(entry);
			if (!--subscriber->count) {
				*link = subscriber->next;
				freeSubscriber(subscriber);
			}
		} else {
			error = kAXErrorNotificationNotRegistered;
		}
	}
	pthread_mutex_unlock(&observerLock);
	return error;
}

struct Observation {
	struct Observation *next;
	AXUIElementRef element;
	CFStringRef name;
	void *refcon;
};

struct ScheduledLoop {
	struct ScheduledLoop *next;
	CFRunLoopRef loop;
	CFStringRef mode;
	CFRunLoopTimerRef timer;
};

struct __AXObserver {
	CFRuntimeBase base;
	struct __AXObserver *next;
	pid_t pid;
	CFNumberRef identifier;
	AXObserverCallback callback;
	AXObserverCallbackWithInfo infoCallback;
	CFRunLoopSourceRef source;
	struct Observation *observations;
	struct ScheduledLoop *loops;
};

static AXObserverRef observers;
static SInt64 nextObserver;
static CFTypeID observerType;
static pthread_once_t registration = PTHREAD_ONCE_INIT;

static AXObserverRef copyObserver(CFNumberRef identifier)
{
	AXObserverRef result = NULL;
	pthread_mutex_lock(&observerLock);
	for (AXObserverRef observer = observers; observer; observer = observer->next) {
		if (observer->identifier == identifier) {
			result = (AXObserverRef) _CFTryRetain(observer);
			break;
		}
	}
	pthread_mutex_unlock(&observerLock);
	return result;
}

static struct Observation **observationLink(AXObserverRef observer, AXUIElementRef element, CFStringRef name)
{
	struct Observation **link = &observer->observations;
	while (*link && (!CFEqual((*link)->element, element) || !CFEqual((*link)->name, name)))
		link = &(*link)->next;
	return link;
}

static void freeObservation(struct Observation *observation)
{
	CFRelease(observation->element);
	CFRelease(observation->name);
	free(observation);
}

static AXError observerRemoteRequest(AXObserverRef observer, AXOperation operation, CFTypeRef *result)
{
	AXUIElementRef application = AXUIElementCreateApplication(observer->pid);
	if (!application)
		return kAXErrorFailure;
	AXUIElementSetMessagingTimeout(application, 0.1);
	AXError error = axRequest(application, operation, NULL, observer->identifier, result);
	CFRelease(application);
	return error;
}

// For the registration of the element "observed", if there is one
static void callObserver(AXObserverRef observer, AXUIElementRef observed, AXUIElementRef element, CFStringRef name,
	CFDictionaryRef userInfo)
{
	pthread_mutex_lock(&observerLock);
	struct Observation *entry = *observationLink(observer, observed, name);
	void *refcon = entry ? entry->refcon : NULL;
	pthread_mutex_unlock(&observerLock);
	if (!entry)
		return;
	if (observer->callback) {
		observer->callback(observer, element, name, refcon);
		return;
	}
	// QUIRK: a notification without user info has an empty dictionary, not NULL.
	// Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). It was NULL there for AXUIElementDestroyed
	// only; here it is never NULL.
	// Test: accessibility_observers, "without user info"
	CFDictionaryRef info = userInfo ? CFRetain(userInfo) : CFDictionaryCreate(NULL, NULL, NULL, 0,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	observer->infoCallback(observer, element, name, info, refcon);
	if (info)
		CFRelease(info);
}

static void deliver(void *info)
{
	AXObserverRef observer = copyObserver(info);
	if (!observer)
		return;
	pthread_mutex_lock(&observerLock);
	Boolean observing = observer->observations != NULL;
	pthread_mutex_unlock(&observerLock);
	CFTypeRef result = NULL;
	if (observing && observerRemoteRequest(observer, kAXOperationObserverRead, &result) == kAXErrorSuccess) {
		for (CFIndex i = 0; result && i < CFArrayGetCount(result); i++) {
			// Only the reference of copyObserver is left: a callback has released the observer, and must not be called again
			// with a refcon that may be gone
			if (CFGetRetainCount(observer) == 1)
				break;
			CFArrayRef pair = CFArrayGetValueAtIndex(result, i);
			if (!pair || CFGetTypeID(pair) != CFArrayGetTypeID() || (CFArrayGetCount(pair) != 2 && CFArrayGetCount(pair) != 3))
				continue;
			AXUIElementRef element = CFArrayGetValueAtIndex(pair, 0);
			CFStringRef name = CFArrayGetValueAtIndex(pair, 1);
			CFDictionaryRef userInfo = CFArrayGetCount(pair) == 3 ? CFArrayGetValueAtIndex(pair, 2) : NULL;
			if (!element || CFGetTypeID(element) != AXUIElementGetTypeID() || element->pid != observer->pid ||
					!name || CFGetTypeID(name) != CFStringGetTypeID() ||
					(userInfo && CFGetTypeID(userInfo) != CFDictionaryGetTypeID()))
				continue;
			// If the element and its application are both observed, each registration gets a call
			AXUIElementRef application = element->token ? AXUIElementCreateApplication(element->pid) : NULL;
			callObserver(observer, element, element, name, userInfo);
			if (application) {
				if (CFGetRetainCount(observer) > 1)
					callObserver(observer, application, element, name, userInfo);
				CFRelease(application);
			}
		}
	}
	if (result)
		CFRelease(result);
	CFRelease(observer);
}

static void pollObserver(CFRunLoopTimerRef timer, void *info)
{
	deliver(info);
}

static void scheduleObserver(void *info, CFRunLoopRef loop, CFStringRef mode)
{
	AXObserverRef observer = copyObserver(info);
	if (!observer)
		return;
	struct ScheduledLoop *entry = calloc(1, sizeof(*entry));
	if (entry) {
		entry->loop = (CFRunLoopRef) CFRetain(loop);
		entry->mode = CFRetain(mode);
		if (observer->pid != getpid()) {
			CFRunLoopTimerContext context = { 0, (void *) observer->identifier, CFRetain, CFRelease, NULL };
			entry->timer = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent(), 0.25, 0, 0, pollObserver, &context);
		}
		pthread_mutex_lock(&observerLock);
		entry->next = observer->loops;
		observer->loops = entry;
		pthread_mutex_unlock(&observerLock);
		if (entry->timer)
			CFRunLoopAddTimer(loop, entry->timer, mode);
		else
			CFRunLoopSourceSignal(observer->source);
	}
	CFRelease(observer);
}

static void freeLoop(struct ScheduledLoop *loop)
{
	if (loop->timer) {
		CFRunLoopTimerInvalidate(loop->timer);
		CFRelease(loop->timer);
	}
	CFRelease(loop->loop);
	CFRelease(loop->mode);
	free(loop);
}

static void cancelObserver(void *info, CFRunLoopRef loop, CFStringRef mode)
{
	AXObserverRef observer = copyObserver(info);
	if (!observer)
		return;
	pthread_mutex_lock(&observerLock);
	struct ScheduledLoop **link = &observer->loops;
	while (*link && ((*link)->loop != loop || !CFEqual((*link)->mode, mode)))
		link = &(*link)->next;
	struct ScheduledLoop *entry = *link;
	if (entry)
		*link = entry->next;
	pthread_mutex_unlock(&observerLock);
	if (entry)
		freeLoop(entry);
	CFRelease(observer);
}

static void finalizeObserver(CFTypeRef value)
{
	AXObserverRef observer = (AXObserverRef) value;
	pthread_mutex_lock(&observerLock);
	AXObserverRef *link = &observers;
	while (*link && *link != observer)
		link = &(*link)->next;
	if (*link)
		*link = observer->next;
	pthread_mutex_unlock(&observerLock);

	if (observer->observations) {
		CFTypeRef result;
		observerRemoteRequest(observer, kAXOperationObserverClose, &result);
		if (result)
			CFRelease(result);
	}
	while (observer->observations) {
		struct Observation *entry = observer->observations;
		observer->observations = entry->next;
		freeObservation(entry);
	}
	if (observer->source) {
		CFRunLoopSourceInvalidate(observer->source);
		CFRelease(observer->source);
	}
	while (observer->loops) {
		struct ScheduledLoop *entry = observer->loops;
		observer->loops = entry->next;
		freeLoop(entry);
	}
	if (observer->identifier)
		CFRelease(observer->identifier);
}

static void registerObserver(void)
{
	static const CFRuntimeClass cls = { .className = "AXObserver", .finalize = finalizeObserver };
	observerType = _CFRuntimeRegisterClass(&cls);
}

CFTypeID AXObserverGetTypeID(void)
{
	pthread_once(&registration, registerObserver);
	return observerType;
}

static AXError createObserver(pid_t pid, AXObserverCallback callback, AXObserverCallbackWithInfo infoCallback,
	AXObserverRef *result)
{
	if (!result || (!callback && !infoCallback) || pid <= 0)
		return kAXErrorIllegalArgument;
	*result = NULL;
	AXObserverRef observer = (AXObserverRef) _CFRuntimeCreateInstance(NULL, AXObserverGetTypeID(),
		sizeof(*observer) - sizeof(CFRuntimeBase), NULL);
	if (!observer)
		return kAXErrorFailure;
	observer->pid = pid;
	observer->callback = callback;
	observer->infoCallback = infoCallback;
	pthread_mutex_lock(&observerLock);
	SInt64 identifier = ++nextObserver;
	pthread_mutex_unlock(&observerLock);
	observer->identifier = CFNumberCreate(NULL, kCFNumberSInt64Type, &identifier);
	if (observer->identifier) {
		CFRunLoopSourceContext context = { 0, (void *) observer->identifier, CFRetain, CFRelease, NULL,
			NULL, NULL, scheduleObserver, cancelObserver, deliver };
		observer->source = CFRunLoopSourceCreate(NULL, 0, &context);
	}
	if (!observer->source) {
		CFRelease(observer);
		return kAXErrorFailure;
	}
	pthread_mutex_lock(&observerLock);
	observer->next = observers;
	observers = observer;
	pthread_mutex_unlock(&observerLock);
	*result = observer;
	return kAXErrorSuccess;
}

AXError AXObserverCreate(pid_t application, AXObserverCallback callback, AXObserverRef *observer)
{
	return createObserver(application, callback, NULL, observer);
}

AXError AXObserverCreateWithInfoCallback(pid_t application, AXObserverCallbackWithInfo callback, AXObserverRef *observer)
{
	return createObserver(application, NULL, callback, observer);
}

CFRunLoopSourceRef AXObserverGetRunLoopSource(AXObserverRef observer)
{
	return observer && CFGetTypeID(observer) == AXObserverGetTypeID() ? observer->source : NULL;
}

static AXError changeNotification(AXObserverRef observer, AXUIElementRef element, CFStringRef name, void *refcon,
	Boolean add)
{
	if (!observer || !element || !name)
		return kAXErrorIllegalArgument;
	if (CFGetTypeID(observer) != AXObserverGetTypeID())
		return kAXErrorInvalidUIElementObserver;
	if (CFGetTypeID(element) != AXUIElementGetTypeID() || element->systemWide)
		return kAXErrorInvalidUIElement;
	if (element->pid != observer->pid || CFGetTypeID(name) != CFStringGetTypeID() || CFStringGetLength(name) == 0)
		return kAXErrorIllegalArgument;
	struct Observation *newEntry = add ? malloc(sizeof(*newEntry)) : NULL;
	if (add && !newEntry)
		return kAXErrorFailure;
	CFTypeRef result = NULL;
	AXError error = axRequest(element, add ? kAXOperationObserverAdd : kAXOperationObserverRemove,
		name, observer->identifier, &result);
	if (result)
		CFRelease(result);
	if (error == kAXErrorSuccess) {
		pthread_mutex_lock(&observerLock);
		struct Observation **link = observationLink(observer, element, name);
		if (add) {
			*newEntry = (struct Observation) { *link, CFRetain(element), CFRetain(name), refcon };
			*link = newEntry;
			newEntry = NULL;
		} else if (*link) {
			newEntry = *link;
			*link = newEntry->next;
		}
		pthread_mutex_unlock(&observerLock);
		if (newEntry) {
			freeObservation(newEntry);
			newEntry = NULL;
		}
	}
	free(newEntry);
	return error;
}

AXError AXObserverAddNotification(AXObserverRef observer, AXUIElementRef element, CFStringRef notification, void *refcon)
{
	return changeNotification(observer, element, notification, refcon, true);
}

AXError AXObserverRemoveNotification(AXObserverRef observer, AXUIElementRef element, CFStringRef notification)
{
	return changeNotification(observer, element, notification, NULL, false);
}

Boolean AXServerIsObserved(CFStringRef notification)
{
	Boolean result = false;
	if (__atomic_load_n(&subscriberCount, __ATOMIC_RELAXED) == 0)
		return false;
	pthread_mutex_lock(&observerLock);
	for (struct Subscriber *subscriber = subscribers; subscriber && !result; subscriber = subscriber->next)
		for (struct Subscription *entry = subscriber->subscriptions; entry && !result; entry = entry->next)
			result = CFEqual(entry->name, notification);
	pthread_mutex_unlock(&observerLock);
	return result;
}

void AXServerElementDestroyed(AXServerToken token)
{
	if (__atomic_load_n(&subscriberCount, __ATOMIC_RELAXED) == 0)
		return;
	AXUIElementRef element = AXServerCreateElement(token);
	if (element) {
		AXServerPostNotification(element, CFSTR("AXUIElementDestroyed"));
		CFRelease(element);
	}
	pthread_mutex_lock(&observerLock);
	for (struct Subscriber *subscriber = subscribers; subscriber; subscriber = subscriber->next) {
		struct Subscription **link = &subscriber->subscriptions;
		while (*link) {
			struct Subscription *entry = *link;
			if (entry->token == token) {
				// A subscriber without subscriptions stays: it has yet to read the notification
				*link = entry->next;
				CFRelease(entry->name);
				free(entry);
				subscriber->count--;
			} else {
				link = &entry->next;
			}
		}
	}
	pthread_mutex_unlock(&observerLock);
}

void AXServerPostNotification(AXUIElementRef element, CFStringRef notification)
{
	AXServerPostNotificationWithUserInfo(element, notification, NULL);
}

void AXServerPostNotificationWithUserInfo(AXUIElementRef element, CFStringRef notification, CFDictionaryRef userInfo)
{
	AXServerToken token;
	if (!AXServerGetToken(element, &token) || !notification || CFGetTypeID(notification) != CFStringGetTypeID() ||
			CFStringGetLength(notification) > 256)
		return;
	if (userInfo && !AXServerIsObserved(notification))
		userInfo = NULL;
	// Keep queued elements independent of the lifetime of the exporting object's local reference.
	AXUIElementRef queued = AXServerCreateElement(token);
	if (!queued)
		return;
	const void *values[] = { queued, notification, userInfo };
	CFArrayRef pair = CFArrayCreate(NULL, values, userInfo ? 3 : 2, &kCFTypeArrayCallBacks);
	// The observer gets all that wait in one answer, so one that cannot be sent would take the others with it. Without
	// the user info it still has a meaning.
	if (userInfo && pair && !axCanBeListed(pair, kAXCodecMaxLength / 256)) {
		CFRelease(pair);
		pair = CFArrayCreate(NULL, values, 2, &kCFTypeArrayCallBacks);
	}
	CFRelease(queued);
	if (!pair)
		return;
	CFMutableArrayRef local = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	pthread_mutex_lock(&observerLock);
	for (struct Subscriber *subscriber = subscribers; subscriber; subscriber = subscriber->next) {
		for (struct Subscription *entry = subscriber->subscriptions; entry; entry = entry->next) {
			if ((entry->token == 0 || entry->token == token) && CFEqual(entry->name, notification)) {
				// GUESS: bound the queue when an observer has stopped draining its source.
				if (CFArrayGetCount(subscriber->pending) == 128)
					CFArrayRemoveValueAtIndex(subscriber->pending, 0);
				CFArrayAppendValue(subscriber->pending, pair);
				break;
			}
		}
	}
	if (local) {
		for (AXObserverRef observer = observers; observer; observer = observer->next) {
			if (observer->pid == getpid() && observer->observations) {
				AXObserverRef retained = (AXObserverRef) _CFTryRetain(observer);
				if (retained) {
					CFArrayAppendValue(local, retained);
					CFRelease(retained);
				}
			}
		}
	}
	pthread_mutex_unlock(&observerLock);
	if (local) {
		for (CFIndex i = 0; i < CFArrayGetCount(local); i++) {
			AXObserverRef observer = (AXObserverRef) CFArrayGetValueAtIndex(local, i);
			CFRunLoopSourceSignal(observer->source);
			pthread_mutex_lock(&observerLock);
			for (struct ScheduledLoop *loop = observer->loops; loop; loop = loop->next)
				CFRunLoopWakeUp(loop->loop);
			pthread_mutex_unlock(&observerLock);
		}
		CFRelease(local);
	}
	CFRelease(pair);
}
