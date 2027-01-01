// SPDX-License-Identifier: GPL-3.0-only
// HIToolbox _HIWaitForNewEvent (not an Apple API, for the classic launcher): it ends at its time, or early when an event is posted
// (also by the callback of a run loop source) or a quit is requested. It takes no event; a source that posts nothing and an event
// that was already queued do not end it.
// Build with -framework Carbon.

#include <Carbon/Carbon.h>
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

extern void _HIWaitForNewEvent(EventTime seconds);

static int g_failures;
#define CHECK(what) do { if (!(what)) { printf("FAIL line %d: %s\n", __LINE__, #what); g_failures++; } } while (0)

enum { kProbeClass = 'prob', kProbeKind = 'ping' };

static void post(EventQueueRef queue)
{
	EventRef event = NULL;

	CreateEvent(NULL, kProbeClass, kProbeKind, 0, 0, &event);
	PostEventToQueue(queue, event, kEventPriorityStandard);
	ReleaseEvent(event);
}

static void *postLater(void *queue)
{
	usleep(100000);
	post((EventQueueRef) queue);
	return NULL;
}

static void *quitLater(void *loop)
{
	usleep(100000);
	QuitEventLoop((EventLoopRef) loop);
	return NULL;
}

static int g_performed, g_postFromSource;
static CFRunLoopRef g_runLoop;

static void perform(void *info)
{
	g_performed++;
	if (g_postFromSource)
		post(GetCurrentEventQueue());
}

static void *signalLater(void *source)
{
	usleep(2000);
	CFRunLoopSourceSignal((CFRunLoopSourceRef) source);
	CFRunLoopWakeUp(g_runLoop);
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

	CFRunLoopSourceContext context = { .version = 0, .perform = perform };
	CFRunLoopSourceRef source = CFRunLoopSourceCreate(NULL, 0, &context);
	g_runLoop = CFRunLoopGetCurrent();
	CFRunLoopAddSource(g_runLoop, source, kCFRunLoopDefaultMode);

	// the event of before is still queued: neither it nor a source that posts nothing ends the wait
	CHECK(pthread_create(&thread, NULL, signalLater, source) == 0);
	took = waitFor(0.1);
	pthread_join(thread, NULL);
	CHECK(g_performed == 1);
	CHECK(took >= 0.095 && took < 2);

	g_postFromSource = 1;
	CHECK(pthread_create(&thread, NULL, signalLater, source) == 0);
	took = waitFor(5);
	pthread_join(thread, NULL);
	CHECK(g_performed == 2);
	CHECK(took < 4);
	CHECK(GetNumEventsInQueue(GetCurrentEventQueue()) == 2);
	CFRunLoopSourceInvalidate(source);
	CFRelease(source);

	CHECK(pthread_create(&thread, NULL, quitLater, GetCurrentEventLoop()) == 0);
	took = waitFor(5);
	CHECK(took >= 0.05 && took < 4);
	pthread_join(thread, NULL);

	waitFor(0.05); // takes a signal of the run loop that is still pending
	took = waitFor(0.3);
	CHECK(took >= 0.29 && took < 2);

	CHECK(ReceiveNextEvent(1, &probe, 0, true, &event) == noErr);
	if (event != NULL)
		ReleaseEvent(event);

	printf("%s\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}
