// SPDX-License-Identifier: GPL-3.0-only
// HIToolbox _HIWaitForNewEvent (not an Apple API, for the classic launcher): it ends at its time or early when an event arrives, takes
// no event, and an event that was already queued does not end it.
// Build with -framework Carbon.

#include <Carbon/Carbon.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

extern void _HIWaitForNewEvent(EventTime seconds);

static int g_failures;
#define CHECK(what) do { if (!(what)) { printf("FAIL line %d: %s\n", __LINE__, #what); g_failures++; } } while (0)

enum { kProbeClass = 'prob', kProbeKind = 'ping' };

static void *postLater(void *queue)
{
	EventRef event = NULL;

	usleep(100000);
	CreateEvent(NULL, kProbeClass, kProbeKind, 0, 0, &event);
	PostEventToQueue((EventQueueRef) queue, event, kEventPriorityStandard);
	ReleaseEvent(event);
	return NULL;
}

static double waitFor(double seconds)
{
	EventTime start = GetCurrentEventTime();

	_HIWaitForNewEvent(seconds);
	return GetCurrentEventTime() - start;
}

int main(void)
{
	static const EventTypeSpec probe = { kProbeClass, kProbeKind };
	EventRef event = NULL;
	pthread_t thread;
	double took;

	FlushEventQueue(GetCurrentEventQueue());
	waitFor(0.05); // whatever the start of the program left in the run loop

	took = waitFor(0.3);
	CHECK(took >= 0.29 && took < 2);

	CHECK(pthread_create(&thread, NULL, postLater, GetCurrentEventQueue()) == 0);
	took = waitFor(5);
	CHECK(took >= 0.05 && took < 4);
	pthread_join(thread, NULL);
	CHECK(GetNumEventsInQueue(GetCurrentEventQueue()) == 1);

	waitFor(0.05); // takes a signal of the run loop that is still pending
	took = waitFor(0.3);
	CHECK(took >= 0.29 && took < 2);

	CHECK(ReceiveNextEvent(1, &probe, 0, true, &event) == noErr);
	if (event != NULL)
		ReleaseEvent(event);

	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}
