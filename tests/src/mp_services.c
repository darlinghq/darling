// Copyright (C) 2026 Lubos Dolezel
//
// Multiprocessing Services: tasks and their termination messages, queues, semaphores, critical regions,
// events, notifications, timers, task storage and the MP memory calls. The expected values were observed on
// macOS 10.14.4 (i386); the quirks are marked.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>

static int g_failures;
static volatile int g_line;
static void onAlarm(int sig)
{
	// write() only: the main thread may hold the stdio lock
	char text[64] = "TIMEOUT after line ";
	int n = (int) strlen(text), v = g_line, digits = 0, t = v;
	do { digits++; t /= 10; } while (t);
	for (int i = digits - 1; i >= 0; i--) { text[n + i] = '0' + v % 10; v /= 10; }
	text[n + digits] = '\n';
	write(1, text, n + digits + 1);
	_exit(2);
}
#define CHECK(cond) do { g_line = __LINE__; if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static MPSemaphoreID g_block;
static OSStatus entry(void* p) { return (OSStatus) (long) p + 1; }
static OSStatus blocker(void* p) { MPWaitOnSemaphore(g_block, kDurationForever); return 5; }
static OSStatus storageTask(void* p) { TaskStorageIndex i = (TaskStorageIndex) (long) p; MPSetTaskStorageValue(i, (void*) 99); return (OSStatus) (long) MPGetTaskStorageValue(i); }

int main(void)
{
	setbuf(stdout, NULL);
	signal(SIGALRM, onAlarm);
	alarm(60);
	MPQueueID q;
	void *a = 0, *b = 0, *c = 0;
	MPTaskID task;

	CHECK(MPProcessors() >= 1);
	CHECK(MPCurrentTaskID() != NULL);

	// Queues are first in, first out; an empty queue times out
	CHECK(MPCreateQueue(&q) == noErr);
	CHECK(MPWaitOnQueue(q, &a, &b, &c, kDurationImmediate) == kMPTimeoutErr);
	CHECK(MPWaitOnQueue(q, &a, &b, &c, 30) == kMPTimeoutErr);
	CHECK(MPNotifyQueue(q, (void*) 1, (void*) 2, (void*) 3) == noErr);
	CHECK(MPNotifyQueue(q, (void*) 4, (void*) 5, (void*) 6) == noErr);
	CHECK(MPWaitOnQueue(q, &a, &b, &c, 0) == noErr && a == (void*) 1 && b == (void*) 2 && c == (void*) 3);
	CHECK(MPWaitOnQueue(q, &a, &b, &c, 0) == noErr && a == (void*) 4 && b == (void*) 5 && c == (void*) 6);

	// A task that ends sends its two termination parameters and its status to the queue
	CHECK(MPCreateTask(entry, (void*) 10, 0, q, (void*) 0xaa, (void*) 0xbb, 0, &task) == noErr);
	CHECK(MPWaitOnQueue(q, &a, &b, &c, 5000) == noErr && a == (void*) 0xaa && b == (void*) 0xbb && c == (void*) 11);
	CHECK(MPCreateTask(entry, NULL, 0, NULL, NULL, NULL, 0, &task) == noErr);

	// Semaphores: counted, with a maximum; waits time out; signalling past the maximum fails
	MPSemaphoreID s;
	CHECK(MPCreateSemaphore(1, 2, &s) == paramErr);
	CHECK(MPCreateSemaphore(2, 1, &s) == noErr);
	CHECK(MPWaitOnSemaphore(s, 0) == noErr);
	CHECK(MPWaitOnSemaphore(s, 0) == kMPTimeoutErr);
	CHECK(MPWaitOnSemaphore(s, 20) == kMPTimeoutErr);
	CHECK(MPWaitOnSemaphore(s, -1000) == kMPTimeoutErr);
	CHECK(MPSignalSemaphore(s) == noErr && MPSignalSemaphore(s) == noErr);
	CHECK(MPSignalSemaphore(s) == kMPInsufficientResourcesErr);
	CHECK(MPSignalSemaphore((MPSemaphoreID) 0x1234) == kMPInvalidIDErr);
	// QUIRK mp_quirk_wait_on_null_semaphore: a wait on the null ID succeeds at once
	CHECK(MPWaitOnSemaphore(NULL, 0) == noErr);
	CHECK(MPWaitOnSemaphore(s, 0) == noErr && MPWaitOnSemaphore(s, 0) == noErr);

	// Deleting a semaphore wakes its waiters with kMPDeletedErr, and the task's status shows it
	MPQueueID q2;
	CHECK(MPCreateQueue(&q2) == noErr);
	g_block = s;
	CHECK(MPCreateTask(blocker, NULL, 0, q2, (void*) 1, (void*) 2, 0, &task) == noErr);
	usleep(100000);
	CHECK(MPDeleteSemaphore(s) == noErr);
	CHECK(MPWaitOnQueue(q2, &a, &b, &c, 5000) == noErr && a == (void*) 1 && b == (void*) 2 && c == (void*) 5);
	CHECK(MPDeleteSemaphore(s) == kMPInvalidIDErr);

	// A task that waits can be terminated; the message comes with the termination parameters
	MPSemaphoreID s2;
	CHECK(MPCreateSemaphore(1, 0, &s2) == noErr);
	g_block = s2;
	CHECK(MPCreateTask(blocker, NULL, 0, q2, (void*) 3, (void*) 4, 0, &task) == noErr);
	usleep(100000);
	CHECK(MPTerminateTask(task, 77) == noErr);
	CHECK(MPWaitOnQueue(q2, &a, &b, &c, 5000) == noErr && a == (void*) 3 && b == (void*) 4);
	CHECK(MPDeleteSemaphore(s2) == noErr);

	// Task storage: an index is given out once; a value is per task; an index that is not in use fails
	TaskStorageIndex i1, i2;
	CHECK(MPAllocateTaskStorageIndex(&i1) == noErr && MPAllocateTaskStorageIndex(&i2) == noErr && i1 != i2);
	CHECK(MPGetTaskStorageValue(i1) == NULL);
	CHECK(MPSetTaskStorageValue(i1, (void*) 5) == noErr && MPGetTaskStorageValue(i1) == (void*) 5);
	CHECK(MPSetTaskStorageValue(77777, (void*) 5) == kMPInsufficientResourcesErr);
	CHECK(MPCreateTask(storageTask, (void*) (long) i1, 0, q, NULL, NULL, 0, &task) == noErr);
	CHECK(MPWaitOnQueue(q, &a, &b, &c, 5000) == noErr && c == (void*) 99);
	CHECK(MPGetTaskStorageValue(i1) == (void*) 5);
	CHECK(MPDeallocateTaskStorageIndex(i2) == noErr);
	CHECK(MPDeallocateTaskStorageIndex(i2) == kMPInsufficientResourcesErr);
	CHECK(MPDeallocateTaskStorageIndex(i1) == noErr);

	// Events collect flags
	MPEventID ev;
	MPEventFlags flags = 0;
	CHECK(MPCreateEvent(&ev) == noErr);
	CHECK(MPWaitForEvent(ev, &flags, 0) == kMPTimeoutErr);
	CHECK(MPSetEvent(ev, 3) == noErr && MPSetEvent(ev, 4) == noErr);
	CHECK(MPWaitForEvent(ev, &flags, 0) == noErr && flags == 7);
	CHECK(MPWaitForEvent(ev, &flags, 10) == kMPTimeoutErr);
	CHECK(MPDeleteEvent(ev) == noErr);

	// A timer notifies a queue once and is gone unless armed to keep its ID
	MPTimerID tm;
	MPQueueID q3;
	AbsoluteTime delay;
	CHECK(MPCreateQueue(&q3) == noErr && MPCreateTimer(&tm) == noErr);
	CHECK(MPSetTimerNotify(tm, (MPOpaqueID) q3, (void*) 1, (void*) 2, (void*) 3) == noErr);
	delay.lo = 100; delay.hi = 0; // a Duration of 100 ms
	CHECK(MPArmTimer(tm, &delay, kMPTimeIsDeltaMask | kMPTimeIsDurationMask) == noErr);
	CHECK(MPWaitOnQueue(q3, &a, &b, &c, 2000) == noErr && a == (void*) 1 && b == (void*) 2 && c == (void*) 3);
	usleep(20000);
	AbsoluteTime remaining;
	CHECK(MPCancelTimer(tm, &remaining) == kMPInvalidIDErr);
	CHECK(MPCreateTimer(&tm) == noErr && MPSetTimerNotify(tm, (MPOpaqueID) q3, (void*) 7, 0, 0) == noErr);
	delay.lo = 5000;
	CHECK(MPArmTimer(tm, &delay, kMPPreserveTimerIDMask | kMPTimeIsDeltaMask | kMPTimeIsDurationMask) == noErr);
	CHECK(MPCancelTimer(tm, &remaining) == noErr);
	CHECK(MPWaitOnQueue(q3, &a, &b, &c, 50) == kMPTimeoutErr);
	CHECK(MPDeleteTimer(tm) == noErr);

	// Notifications forward to another object
	MPNotificationID n;
	CHECK(MPCreateNotification(&n) == noErr && MPCauseNotification(n) == noErr);
	CHECK(MPModifyNotification(n, (MPOpaqueID) q3, (void*) 8, (void*) 9, (void*) 10) == noErr && MPCauseNotification(n) == noErr);
	CHECK(MPWaitOnQueue(q3, &a, &b, &c, 1000) == noErr && a == (void*) 8 && c == (void*) 10);
	CHECK(MPDeleteNotification(n) == noErr);

	// Critical regions can be entered again by their owner; leaving more often than entering fails
	MPCriticalRegionID cr;
	CHECK(MPCreateCriticalRegion(&cr) == noErr);
	CHECK(MPEnterCriticalRegion(cr, 0) == noErr && MPEnterCriticalRegion(cr, 0) == noErr);
	CHECK(MPExitCriticalRegion(cr) == noErr && MPExitCriticalRegion(cr) == noErr);
	CHECK(MPExitCriticalRegion(cr) == kMPInsufficientResourcesErr);
	CHECK(MPDeleteCriticalRegion(cr) == noErr);

	// Memory
	void* m = MPAllocateAligned(10, kMPAllocate4096ByteAligned, kMPAllocateClearMask);
	CHECK(m && ((unsigned long) m & 4095) == 0 && *(char*) m == 0);
	MPFree(m);
	m = MPAllocateAligned(10, kMPAllocateVMPageAligned, 0);
	CHECK(m && ((unsigned long) m & 4095) == 0);
	MPFree(m);
	// QUIRK: mp_quirk_block_size_rounded_to_unit: the size of a block is reported rounded up to a multiple of 8 (i386) or 16
	// (x86_64) bytes, and 512 at least for a block aligned to 4096
	m = MPAllocate(100);
	CHECK(m && MPGetAllocatedBlockSize(m) == (sizeof(void*) == 8 ? 112 : 104));
	MPFree(m);
	m = MPAllocateAligned(10, kMPAllocate4096ByteAligned, 0);
	CHECK(m && MPGetAllocatedBlockSize(m) == 512);
	MPFree(m);
	CHECK(MPAllocate(0) != NULL);

	CHECK(MPDeleteQueue(q) == noErr && MPDeleteQueue(q) == kMPInvalidIDErr && MPNotifyQueue(q, 0, 0, 0) == kMPInvalidIDErr);

	printf(g_failures ? "FAILED %d checks\n" : "PASS mp_services\n", g_failures);
	return g_failures != 0;
}
