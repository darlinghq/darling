/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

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

// Open Transport utilities: memory and string helpers, time stamps, atomic
// operations, lists, UPPs and the task calls.

#include "OTInternal.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sched.h>
#include <unistd.h>
#include <mach/mach_time.h>

#if !defined(__LP64__)

/* ---- UPPs: the procedure pointers are the UPPs ---- */

OTNotifyUPP NewOTNotifyUPP(OTNotifyProcPtr userRoutine) { return userRoutine; }
void DisposeOTNotifyUPP(OTNotifyUPP userUPP) { (void) userUPP; }
void InvokeOTNotifyUPP(void* contextPtr, OTEventCode code, OTResult result, void* cookie, OTNotifyUPP userUPP)
{
	userUPP(contextPtr, code, result, cookie);
}

OTProcessUPP NewOTProcessUPP(OTProcessProcPtr userRoutine) { return userRoutine; }
void DisposeOTProcessUPP(OTProcessUPP userUPP) { (void) userUPP; }
void InvokeOTProcessUPP(void* arg, OTProcessUPP userUPP) { userUPP(arg); }

OTListSearchUPP NewOTListSearchUPP(OTListSearchProcPtr userRoutine) { return userRoutine; }
void DisposeOTListSearchUPP(OTListSearchUPP userUPP) { (void) userUPP; }
Boolean InvokeOTListSearchUPP(const void* ref, OTLink* linkToCheck, OTListSearchUPP userUPP)
{
	return userUPP(ref, linkToCheck);
}

/* ---- Memory and strings ---- */

void* OTAllocMemInContext(OTByteCount size, OTClientContextPtr clientContext)
{
	(void) clientContext;
	return malloc(size ? size : 1);
}

void OTFreeMem(void* mem) { free(mem); }

void OTMemcpy(void* dest, const void* src, OTByteCount nBytes) { memcpy(dest, src, nBytes); }
void OTMemmove(void* dest, const void* src, OTByteCount nBytes) { memmove(dest, src, nBytes); }
void OTMemzero(void* dest, OTByteCount nBytes) { memset(dest, 0, nBytes); }
void OTMemset(void* dest, OTUInt8Param toSet, OTByteCount nBytes) { memset(dest, (int) toSet, nBytes); }
Boolean OTMemcmp(const void* mem1, const void* mem2, OTByteCount nBytes) { return memcmp(mem1, mem2, nBytes) == 0; }

OTByteCount OTStrLength(const char* str) { return strlen(str); }
void OTStrCopy(char* dest, const char* src) { strcpy(dest, src); }
void OTStrCat(char* dest, const char* src) { strcat(dest, src); }
Boolean OTStrEqual(const char* src1, const char* src2) { return strcmp(src1, src2) == 0; }

/* ---- Time stamps: nanoseconds of uptime ---- */

static uint64_t uptimeNanos(void)
{
	static mach_timebase_info_data_t tb;
	if (tb.denom == 0)
		mach_timebase_info(&tb);
	return mach_absolute_time() * tb.numer / tb.denom;
}

static uint64_t stampValue(const OTTimeStamp* s) { return ((uint64_t) s->hi << 32) | s->lo; }

static void setStamp(OTTimeStamp* s, uint64_t v)
{
	s->hi = (UInt32) (v >> 32);
	s->lo = (UInt32) v;
}

void OTGetTimeStamp(OTTimeStamp* currentTime) { setStamp(currentTime, uptimeNanos()); }

// OTSubtractTimeStamps stores end - start; a difference of 2^32 milliseconds or more (including
// the wrap-around of a negative one) converts to 0xFFFFFFFF (Open Transport Reference, Utilities;
// the unit of a time stamp, nanoseconds of uptime, was observed on macOS 10.14.4 i386,
// vd-upstream/mac-probes/rl1203-ot-utils.c, test: tests/src/open_transport_utilities.c).
OTTimeStamp* OTSubtractTimeStamps(OTTimeStamp* result, OTTimeStamp* startTime, OTTimeStamp* endEnd)
{
	setStamp(result, stampValue(endEnd) - stampValue(startTime));
	return result;
}

static UInt32 saturate(uint64_t v) { return v > 0xFFFFFFFFull ? 0xFFFFFFFFu : (UInt32) v; }

UInt32 OTTimeStampInMilliseconds(OTTimeStamp* delta) { return saturate(stampValue(delta) / 1000000ull); }
UInt32 OTTimeStampInMicroseconds(OTTimeStamp* delta) { return saturate(stampValue(delta) / 1000ull); }

UInt32 OTElapsedMilliseconds(OTTimeStamp* startTime)
{
	return saturate((uptimeNanos() - stampValue(startTime)) / 1000000ull);
}

UInt32 OTElapsedMicroseconds(OTTimeStamp* startTime)
{
	return saturate((uptimeNanos() - stampValue(startTime)) / 1000ull);
}

static uint64_t gInitNanos;

void OTRecordInitTime(void) { gInitNanos = uptimeNanos(); }

// seconds since Open Transport was initialized (Universal Interfaces 3.4.1, OpenTransport.h)
UInt32 OTGetClockTimeInSecs(void)
{
	return (UInt32) ((uptimeNanos() - gInitNanos) / 1000000000ull);
}

/* ---- Atomic operations ---- */

// The calls return the previous state of the bit, and the bit number is 0 to 7 with 0 the least
// significant bit (Open Transport Reference, Utilities).
// QUIRK: a bit number above 7, whose result the reference calls undefined, changes nothing and
// reports false. Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1203-ot-utils.c. Test: tests/src/open_transport_utilities.c
Boolean OTAtomicSetBit(UInt8* bytePtr, OTByteCount bitNumber)
{
	UInt8 bitValue = (UInt8) (1u << (bitNumber & 31));
	if (bitNumber > 7)
		return false;
	return (__sync_fetch_and_or(bytePtr, bitValue) & bitValue) != 0;
}

Boolean OTAtomicClearBit(UInt8* bytePtr, OTByteCount bitNumber)
{
	UInt8 bitValue = (UInt8) (1u << (bitNumber & 31));
	if (bitNumber > 7)
		return false;
	return (__sync_fetch_and_and(bytePtr, (UInt8) ~bitValue) & bitValue) != 0;
}

Boolean OTAtomicTestBit(UInt8* bytePtr, OTByteCount bitNumber)
{
	if (bitNumber > 7)
		return false;
	return (*(volatile UInt8*) bytePtr & (1u << bitNumber)) != 0;
}

Boolean OTCompareAndSwapPtr(void* oldValue, void* newValue, void** dest)
{
	return __sync_bool_compare_and_swap(dest, oldValue, newValue);
}

Boolean OTCompareAndSwap32(UInt32 oldValue, UInt32 newValue, UInt32* dest)
{
	return __sync_bool_compare_and_swap(dest, oldValue, newValue);
}

Boolean OTCompareAndSwap16(UInt32 oldValue, UInt32 newValue, UInt16* dest)
{
	return __sync_bool_compare_and_swap(dest, (UInt16) oldValue, (UInt16) newValue);
}

Boolean OTCompareAndSwap8(UInt32 oldValue, UInt32 newValue, UInt8* dest)
{
	return __sync_bool_compare_and_swap(dest, (UInt8) oldValue, (UInt8) newValue);
}

SInt32 OTAtomicAdd32(SInt32 toAdd, SInt32* dest) { return __sync_add_and_fetch(dest, toAdd); }
SInt16 OTAtomicAdd16(SInt32 toAdd, SInt16* dest) { return __sync_add_and_fetch(dest, (SInt16) toAdd); }
SInt8 OTAtomicAdd8(SInt32 toAdd, SInt8* dest) { return __sync_add_and_fetch(dest, (SInt8) toAdd); }

/* ---- Lists ---- */

static pthread_mutex_t gListLock = PTHREAD_MUTEX_INITIALIZER;

void OTLIFOEnqueue(OTLIFO* list, OTLink* link)
{
	OTLink* head;
	do {
		head = list->fHead;
		link->fNext = head;
	} while (!__sync_bool_compare_and_swap(&list->fHead, head, link));
}

OTLink* OTLIFOStealList(OTLIFO* list)
{
	OTLink* head;
	do {
		head = list->fHead;
	} while (!__sync_bool_compare_and_swap(&list->fHead, head, (OTLink*) NULL));
	return head;
}

OTLink* OTReverseList(OTLink* theList)
{
	OTLink* prev = NULL;
	while (theList)
	{
		OTLink* next = theList->fNext;
		theList->fNext = prev;
		prev = theList;
		theList = next;
	}
	return prev;
}

// The object holds its link to the next one at linkOffset; the list head points to the newest.
void OTEnqueue(void** listHead, void* object, OTByteCount linkOffset)
{
	void* head;
	do {
		head = *listHead;
		*(void**) ((char*) object + linkOffset) = head;
	} while (!__sync_bool_compare_and_swap(listHead, head, object));
}

void* OTDequeue(void** listHead, OTByteCount linkOffset)
{
	pthread_mutex_lock(&gListLock);
	void* head = *listHead;
	if (head)
		*listHead = *(void**) ((char*) head + linkOffset);
	pthread_mutex_unlock(&gListLock);
	return head;
}

OTLink* OTLIFODequeue(OTLIFO* list)
{
	pthread_mutex_lock(&gListLock);
	OTLink* head = list->fHead;
	if (head)
	{
		list->fHead = head->fNext;
		head->fNext = NULL;
	}
	pthread_mutex_unlock(&gListLock);
	return head;
}

OTLink* OTGetFirst(OTList* list) { return list->fHead; }

OTLink* OTGetLast(OTList* list)
{
	OTLink* l = list->fHead;
	while (l && l->fNext)
		l = l->fNext;
	return l;
}

OTLink* OTGetIndexedLink(OTList* list, OTItemCount index)
{
	OTLink* l = list->fHead;
	while (l && index--)
		l = l->fNext;
	return l;
}

OTLink* OTFindAndRemoveLink(OTList* list, OTListSearchUPP proc, const void* refPtr)
{
	OTLink* l = OTFindLink(list, proc, refPtr);
	if (l)
		OTRemoveLink(list, l);
	return l;
}

Boolean OTIsInList(OTList* list, OTLink* link)
{
	for (OTLink* l = list->fHead; l; l = l->fNext)
		if (l == link)
			return true;
	return false;
}

OTLink* OTFindLink(OTList* list, OTListSearchUPP proc, const void* refPtr)
{
	for (OTLink* l = list->fHead; l; l = l->fNext)
		if (proc(refPtr, l))
			return l;
	return NULL;
}

Boolean OTRemoveLink(OTList* list, OTLink* link)
{
	for (OTLink** l = &list->fHead; *l; l = &(*l)->fNext)
	{
		if (*l == link)
		{
			*l = link->fNext;
			link->fNext = NULL;
			return true;
		}
	}
	return false;
}

OTLink* OTRemoveFirst(OTList* list)
{
	OTLink* l = list->fHead;
	if (l)
	{
		list->fHead = l->fNext;
		l->fNext = NULL;
	}
	return l;
}

OTLink* OTRemoveLast(OTList* list)
{
	OTLink** l = &list->fHead;
	if (!*l)
		return NULL;
	while ((*l)->fNext)
		l = &(*l)->fNext;
	OTLink* last = *l;
	*l = NULL;
	return last;
}

void OTAddFirst(OTList* list, OTLink* link)
{
	link->fNext = list->fHead;
	list->fHead = link;
}

void OTAddLast(OTList* list, OTLink* link)
{
	OTLink** l = &list->fHead;
	while (*l)
		l = &(*l)->fNext;
	link->fNext = NULL;
	*l = link;
}

/* ---- Tasks (deferred, timer and system tasks all run on the Open Transport thread) ---- */

typedef struct OTTask {
	struct OTTask* next;
	OTProcessUPP proc;
	void* arg;
	int scheduled;
	int running;
	int destroyed;
	int queued;
	unsigned gen;
} OTTask;

typedef struct OTTaskEntry {
	OTTask* task;
	unsigned gen;
} OTTaskEntry;

static OTTask* gTasks;
static pthread_mutex_t gTaskLock = PTHREAD_MUTEX_INITIALIZER;

static OTTask* newTask(OTProcessUPP upp, void* arg)
{
	OTTask* t = calloc(1, sizeof(OTTask));
	if (!t)
		return NULL;
	t->proc = upp;
	t->arg = arg;
	pthread_mutex_lock(&gTaskLock);
	t->next = gTasks;
	gTasks = t;
	pthread_mutex_unlock(&gTaskLock);
	return t;
}

static int taskKnown(OTTask* task)
{
	for (OTTask* t = gTasks; t; t = t->next)
		if (t == task && !t->destroyed)
			return 1;
	return 0;
}

// called with gTaskLock held: frees a destroyed task nothing refers to any more
static void reapIfDone(OTTask* t)
{
	if (!t->destroyed || t->queued || t->running)
		return;
	for (OTTask** l = &gTasks; *l; l = &(*l)->next)
	{
		if (*l == t)
		{
			*l = t->next;
			break;
		}
	}
	free(t);
}

static void runTask(void* arg)
{
	OTTaskEntry* e = arg;
	OTTask* t = e->task;
	pthread_mutex_lock(&gTaskLock);
	t->queued--;
	if (t->scheduled && !t->destroyed && e->gen == t->gen)
	{
		t->scheduled = 0;
		t->running = 1;
		OTProcessUPP proc = t->proc;
		void* a = t->arg;
		pthread_mutex_unlock(&gTaskLock);
		proc(a);
		pthread_mutex_lock(&gTaskLock);
		t->running = 0;
	}
	reapIfDone(t);
	pthread_mutex_unlock(&gTaskLock);
	free(e);
}

static Boolean scheduleTask(OTTask* t, uint64_t delayNanos)
{
	OTTaskEntry* e = malloc(sizeof(OTTaskEntry));
	pthread_mutex_lock(&gTaskLock);
	if (!e || !taskKnown(t) || t->scheduled)
	{
		pthread_mutex_unlock(&gTaskLock);
		free(e);
		return false;
	}
	t->scheduled = 1;
	t->queued++;
	e->task = t;
	e->gen = ++t->gen;
	pthread_mutex_unlock(&gTaskLock);
	OTScheduleOnEngine(runTask, e, delayNanos);
	return true;
}

static void destroyTask(OTTask* t)
{
	pthread_mutex_lock(&gTaskLock);
	if (taskKnown(t))
	{
		t->destroyed = 1;
		t->scheduled = 0;
		reapIfDone(t);
	}
	pthread_mutex_unlock(&gTaskLock);
}

long OTCreateDeferredTaskInContext(OTProcessUPP upp, void* arg, OTClientContextPtr clientContext)
{
	(void) clientContext;
	return (long) newTask(upp, arg);
}

Boolean OTScheduleDeferredTask(OTDeferredTaskRef dtCookie) { return dtCookie ? scheduleTask((OTTask*) dtCookie, 0) : false; }
OSStatus OTDestroyDeferredTask(OTDeferredTaskRef dtCookie)
{
	if (!dtCookie)
		return kOTBadReferenceErr;
	destroyTask((OTTask*) dtCookie);
	return kOTNoError;
}

long OTCreateTimerTaskInContext(OTProcessUPP upp, void* arg, OTClientContextPtr clientContext)
{
	(void) clientContext;
	return (long) newTask(upp, arg);
}

Boolean OTScheduleTimerTask(OTTimerTask timerTask, OTTimeout milliSeconds)
{
	return timerTask ? scheduleTask((OTTask*) timerTask, (uint64_t) milliSeconds * 1000000ull) : false;
}

Boolean OTCancelTimerTask(OTTimerTask timerTask)
{
	OTTask* t = (OTTask*) timerTask;
	Boolean was = false;
	pthread_mutex_lock(&gTaskLock);
	if (t && taskKnown(t) && t->scheduled)
	{
		t->scheduled = 0;
		t->gen++;
		was = true;
	}
	pthread_mutex_unlock(&gTaskLock);
	return was;
}

void OTDestroyTimerTask(OTTimerTask timerTask) { if (timerTask) destroyTask((OTTask*) timerTask); }

/* ---- Ports: there are no Open Transport hardware ports ---- */

// QUIRK: OTGetIndexedPort reports no port for any index, as the Open Transport of macOS 10.14.4 does.
// Evidence: black-box observation on macOS 10.14.4 i386 (tier 2),
// vd-upstream/mac-probes/rl1203-ot-utils.c. Test: tests/src/open_transport_utilities.c
Boolean OTGetIndexedPort(OTPortRecord* record, OTItemCount index)
{
	(void) record;
	(void) index;
	return false;
}

// GUESS: Use a marked 30-bit encoding for constructed references. Hardware port enumeration stays empty.
#define OT_PORT_TAG UINT32_C(0x80000000)
#define OT_PORT_TAG_MASK UINT32_C(0xc0000000)

static Boolean constructedPort(OTPortRef ref)
{
	return (ref & OT_PORT_TAG_MASK) == OT_PORT_TAG;
}

OTPortRef OTCreatePortRef(OTBusType busType, OTDeviceType devType, OTSlotNumber slot, UInt16 other)
{
	if (busType > kOTLastBusIndex || devType > kOTPseudoDevice || slot > kOTLastSlotNumber || other > kOTLastOtherNumber)
		return kOTInvalidPortRef;
	return OT_PORT_TAG | ((UInt32) busType << 26) | ((UInt32) devType << 16) | ((UInt32) slot << 8) | other;
}

UInt16 OTGetBusTypeFromPortRef(OTPortRef ref)
{
	return constructedPort(ref) ? (ref >> 26) & 15 : kOTUnknownBusPort;
}

OTSlotNumber OTGetSlotFromPortRef(OTPortRef ref, UInt16* other)
{
	Boolean valid = constructedPort(ref);
	if (other)
		*other = valid ? ref & 255 : 0;
	return valid ? (ref >> 8) & 255 : 0;
}

OTPortRef OTSetDeviceTypeInPortRef(OTPortRef ref, OTDeviceType devType)
{
	if (!constructedPort(ref) || devType > kOTPseudoDevice)
		return kOTInvalidPortRef;
	return (ref & ~UINT32_C(0x03ff0000)) | ((UInt32) devType << 16);
}

OTPortRef OTSetBusTypeInPortRef(OTPortRef ref, OTBusType busType)
{
	if (!constructedPort(ref) || busType > kOTLastBusIndex)
		return kOTInvalidPortRef;
	return (ref & ~UINT32_C(0x3c000000)) | ((UInt32) busType << 26);
}

// A reference made by OTCreatePortRef gives back its parts, as documented. Any other reference has no device type,
// as every reference has on 10.14.4 (tier 2 black-box observation, vd-upstream/mac-probes/rl1203-ot-utils.c).
// Test: tests/src/open_transport_utilities.c
OTDeviceType OTGetDeviceTypeFromPortRef(OTPortRef ref)
{
	return constructedPort(ref) ? (ref >> 16) & 1023 : kOTNoDeviceType;
}

Boolean OTFindPort(OTPortRecord* portRecord, const char* portName)
{
	// The same port list is empty for both indexed and named lookups.
	return false;
}

Boolean OTFindPortByRef(OTPortRecord* portRecord, OTPortRef ref)
{
	return false;
}

/* ---- Locks and the remaining run-time queries ---- */

void OTIdle(void) { sched_yield(); }
void OTDelay(UInt32 seconds) { sleep(seconds); }
Boolean OTCanMakeSyncCall(void) { return true; }

#endif
