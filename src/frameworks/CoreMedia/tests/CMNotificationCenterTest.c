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

#include <CoreMedia/CoreMedia.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL: cmnotificationcenter line %d: %s\n", __LINE__, #c); return 1; } } while (0)

static int countA, countB, countAny, lastWasCenter;
static const void *lastObject;

static void onA(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	countA++;
	lastObject = object;
	lastWasCenter = center == CMNotificationCenterGetDefaultLocalCenter() && listener == &countA;
}
static void onB(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	countB++;
}
// Removes itself and adds another listener from inside a callback.
static void onAny(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	countAny++;
	CMNotificationCenterRemoveListener(center, listener, onAny, NULL, NULL);
	CMNotificationCenterAddListener(center, &countB, onB, CFSTR("Other"), NULL);
}

static int victimCalls, killerCalls;
static void onVictim(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	victimCalls++;
}
// Removes the victim, which has not been called yet in this post, from inside a callback.
static void onKiller(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	killerCalls++;
	CMNotificationCenterRemoveListener(center, &victimCalls, onVictim, NULL, NULL);
}

static CMNotificationCenterRef sharedCenter;
static int slowListener;
static volatile int inSlow, releaseSlow, removeReturned, usedAfterRemove;
static void onSlow(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	inSlow = 1;
	while (!releaseSlow)
		usleep(200);
	// the callback is still running when Remove would let the owner free the listener
	usleep(20000);
	if (removeReturned)
		usedAfterRemove = 1;
}
static void *postFromThread(void *unused)
{
	CMNotificationCenterPostNotification(sharedCenter, CFSTR("Slow"), NULL, NULL);
	return NULL;
}
static void *removeFromThread(void *unused)
{
	CMNotificationCenterRemoveListener(sharedCenter, &slowListener, onSlow, NULL, NULL);
	removeReturned = 1;
	return NULL;
}

static int testNamesDuplicatesAndLifetimes(void)
{
	CMNotificationCenterRef c = NULL;
	CHECK(CMNotificationCenterCreate(kCFAllocatorDefault, &c) == 0);
	int L = 0;

	// Remove matches the name: removing for one name leaves the listener registered for another.
	victimCalls = 0;
	CHECK(CMNotificationCenterAddListener(c, &L, onVictim, CFSTR("B"), NULL) == 0);
	CHECK(CMNotificationCenterAddListener(c, &L, onVictim, CFSTR("A"), NULL) == 0);
	CHECK(CMNotificationCenterRemoveListener(c, &L, onVictim, CFSTR("A"), NULL) == 0);
	CMNotificationCenterPostNotification(c, CFSTR("A"), NULL, NULL);
	CHECK(victimCalls == 0);
	CMNotificationCenterPostNotification(c, CFSTR("B"), NULL, NULL);
	CHECK(victimCalls == 1);
	CHECK(CMNotificationCenterRemoveListener(c, &L, onVictim, CFSTR("B"), NULL) == 0);

	// A duplicate Add is two entries (here with another listener between them) and one Remove takes away one.
	victimCalls = 0;
	int other = 0;
	CMNotificationCenterAddListener(c, &L, onVictim, NULL, NULL);
	CMNotificationCenterAddListener(c, &other, onVictim, NULL, NULL);
	CMNotificationCenterAddListener(c, &L, onVictim, NULL, NULL);
	CMNotificationCenterPostNotification(c, CFSTR("D"), NULL, NULL);
	CHECK(victimCalls == 3);
	CMNotificationCenterRemoveListener(c, &L, onVictim, NULL, NULL);
	CMNotificationCenterPostNotification(c, CFSTR("D"), NULL, NULL);
	CHECK(victimCalls == 5);
	CMNotificationCenterRemoveListener(c, &L, onVictim, NULL, NULL);
	CMNotificationCenterRemoveListener(c, &other, onVictim, NULL, NULL);
	CMNotificationCenterPostNotification(c, CFSTR("D"), NULL, NULL);
	CHECK(victimCalls == 5);

	// A listener removed by an earlier callback of the same post is not called.
	victimCalls = killerCalls = 0;
	CMNotificationCenterAddListener(c, &killerCalls, onKiller, NULL, NULL);
	CMNotificationCenterAddListener(c, &victimCalls, onVictim, NULL, NULL);
	CMNotificationCenterPostNotification(c, CFSTR("K"), NULL, NULL);
	CHECK(killerCalls == 1 && victimCalls == 0);
	CMNotificationCenterRemoveListener(c, &killerCalls, onKiller, NULL, NULL);

	// The center keeps its own reference to the name: none leaks on Remove or on release of the center.
	CFStringRef name = CFStringCreateWithCString(kCFAllocatorDefault, "Retained", kCFStringEncodingUTF8);
	CFIndex before = CFGetRetainCount(name);
	CMNotificationCenterAddListener(c, &L, onVictim, name, NULL);
	CHECK(CFGetRetainCount(name) == before + 1);
	CMNotificationCenterRemoveListener(c, &L, onVictim, name, NULL);
	CHECK(CFGetRetainCount(name) == before);
	CMNotificationCenterAddListener(c, &L, onVictim, name, NULL);
	CFRelease(c);
	CHECK(CFGetRetainCount(name) == before);
	CFRelease(name);
	return 0;
}

// Remove from another thread waits for a callback running on a third one, so the listener is safe to free after it.
static int testRemoveWaitsForDelivery(void)
{
	CMNotificationCenterCreate(kCFAllocatorDefault, &sharedCenter);
	CMNotificationCenterAddListener(sharedCenter, &slowListener, onSlow, NULL, NULL);
	pthread_t poster, remover;
	pthread_create(&poster, NULL, postFromThread, NULL);
	while (!inSlow)
		usleep(200);
	pthread_create(&remover, NULL, removeFromThread, NULL);
	usleep(50000);
	CHECK(!removeReturned);
	releaseSlow = 1;
	pthread_join(poster, NULL);
	pthread_join(remover, NULL);
	CHECK(removeReturned && !usedAfterRemove);
	CHECK(CMNotificationCenterBarrier(sharedCenter) == 0);
	CFRelease(sharedCenter);
	return 0;
}

// Barrier must wait for a post running on another thread, and its result must not depend on it having finished.
static volatile int barrierReturned;
static void *barrierFromThread(void *unused)
{
	CMNotificationCenterBarrier(sharedCenter);
	barrierReturned = 1;
	return NULL;
}
static int testBarrierWaitsForPost(void)
{
	inSlow = releaseSlow = removeReturned = 0;
	CMNotificationCenterCreate(kCFAllocatorDefault, &sharedCenter);
	CMNotificationCenterAddListener(sharedCenter, &slowListener, onSlow, NULL, NULL);
	pthread_t poster, barrier;
	pthread_create(&poster, NULL, postFromThread, NULL);
	while (!inSlow)
		usleep(200);
	pthread_create(&barrier, NULL, barrierFromThread, NULL);
	usleep(50000);
	CHECK(!barrierReturned);
	releaseSlow = 1;
	pthread_join(poster, NULL);
	pthread_join(barrier, NULL);
	CHECK(barrierReturned);
	CFRelease(sharedCenter);
	return 0;
}

// A callback drops the last outside reference to the center; the post holds its own, so later callbacks still
// see a live center and it is freed only after the post.
static int aliveInLaterCallback;
static void onReleaser(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	CFRelease(center);
}
static void onAfterRelease(CMNotificationCenterRef center, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
{
	aliveInLaterCallback = CFGetTypeID(center) == CMNotificationCenterGetTypeID();
}
static int testCenterOutlivesPost(void)
{
	CMNotificationCenterRef c = NULL;
	CMNotificationCenterCreate(kCFAllocatorDefault, &c);
	int L = 0;
	CMNotificationCenterAddListener(c, &L, onReleaser, NULL, NULL);
	CMNotificationCenterAddListener(c, &L, onAfterRelease, NULL, NULL);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("R"), NULL, NULL) == 0);
	CHECK(aliveInLaterCallback);
	return 0;
}

int main(void)
{
	if (testNamesDuplicatesAndLifetimes() || testRemoveWaitsForDelivery() || testBarrierWaitsForPost() || testCenterOutlivesPost())
		return 1;
	CMNotificationCenterRef c = CMNotificationCenterGetDefaultLocalCenter();
	CHECK(c != NULL);
	CHECK(c == CMNotificationCenterGetDefaultLocalCenter());
	CHECK(CFGetTypeID(c) == CMNotificationCenterGetTypeID());

	int obj = 0;
	CHECK(CMNotificationCenterAddListener(c, &countA, onA, CFSTR("Ping"), &obj) == 0);
	CHECK(CMNotificationCenterAddListener(c, &countB, onB, CFSTR("Ping"), NULL) == 0);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Ping"), &obj, NULL) == 0);
	CHECK(countA == 1 && countB == 1 && lastObject == &obj && lastWasCenter);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Ping"), &countA, NULL) == 0);
	CHECK(countA == 1 && countB == 2);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Pong"), &obj, NULL) == 0);
	CHECK(countA == 1 && countB == 2);

	CHECK(CMNotificationCenterRemoveListener(c, &countA, onA, CFSTR("Ping"), &obj) == 0);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Ping"), &obj, NULL) == 0);
	CHECK(countA == 1 && countB == 3);

	CHECK(CMNotificationCenterAddListener(c, &countAny, onAny, NULL, NULL) == 0);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Whatever"), NULL, NULL) == 0);
	CHECK(countAny == 1);
	CHECK(CMNotificationCenterPostNotification(c, CFSTR("Other"), NULL, NULL) == 0);
	CHECK(countAny == 1 && countB == 4);

	CMNotificationCenterRef own = NULL;
	CHECK(CMNotificationCenterCreate(kCFAllocatorDefault, &own) == 0 && own != NULL && own != c);
	CFRelease(own);
	CHECK(CMNotificationCenterPostNotification(NULL, CFSTR("Ping"), NULL, NULL) != 0);
	CHECK(CMNotificationCenterBarrier(c) == 0);

	puts("PASS: cmnotificationcenter");
	return 0;
}
