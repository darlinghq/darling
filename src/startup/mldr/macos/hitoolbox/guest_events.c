// SPDX-License-Identifier: GPL-3.0-only
// A C guest for HIToolbox's event part: makes a mouse CGEvent, turns it into a Carbon event, posts it to the main queue, takes it back, sends it
// through the dispatcher and checks class, kind and the CGEvent inside. Needs CoreFoundation (run loop) and CoreGraphics (CGEvent) as libraries.
// Prints "ok <check>" or "FAIL <check>"; the exit status is the number of failures.
#include <stdio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CGEvent.h>
#include <HIToolbox/CarbonEvents.h>

static int failed;
#define CHECK(name, cond) do { if (cond) printf("ok   %s\n", name); else { printf("FAIL %s\n", name); failed++; } } while (0)

static int g_dispatched;
static OSStatus onMouse(EventHandlerCallRef next, EventRef event, void *refcon)
{
	(void) next; (void) refcon;
	g_dispatched++;
	return eventNotHandledErr; // the guest only watches
}

int main(void)
{
	CGEventRef cg = CGEventCreateMouseEvent(NULL, kCGEventLeftMouseDown, CGPointMake(10, 20), kCGMouseButtonLeft);
	CHECK("a CGEvent for a mouse down", cg != NULL);
	EventRef ev = NULL;
	OSStatus rc = CreateEventWithCGEvent(NULL, cg, kEventAttributeNone, &ev);
	CHECK("CreateEventWithCGEvent", rc == noErr && ev);
	CHECK("its class is mouse", GetEventClass(ev) == kEventClassMouse);
	CHECK("its kind is mouse down", GetEventKind(ev) == kEventMouseDown);
	CGEventRef back = CopyEventCGEvent(ev);
	CHECK("CopyEventCGEvent gives the CGEvent back", back && CGEventGetLocation(back).x == 10 && CGEventGetLocation(back).y == 20);
	if (back) CFRelease(back);

	EventTypeSpec spec = { kEventClassMouse, kEventMouseDown };
	EventHandlerRef handler = NULL;
	rc = InstallEventHandler(GetApplicationEventTarget(), NewEventHandlerUPP(onMouse), 1, &spec, NULL, &handler);
	CHECK("a handler on the application target", rc == noErr);

	rc = PostEventToQueue(GetMainEventQueue(), ev, kEventPriorityStandard);
	CHECK("post to the main queue", rc == noErr);
	EventRef got = NULL;
	rc = ReceiveNextEvent(0, NULL, 1.0, true, &got);
	CHECK("the event comes back from the queue", rc == noErr && got == ev);
	rc = SendEventToEventTarget(got, GetEventDispatcherTarget());
	CHECK("the dispatcher runs the handler, nothing handled it", g_dispatched == 1 && rc == eventNotHandledErr);
	CHECK("a second wait finds the queue empty", ReceiveNextEvent(0, NULL, 0.0, true, &got) == eventLoopTimedOutErr);
	ReleaseEvent(ev);
	CFRelease(cg);
	printf("%d failed\n", failed);
	return failed;
}
