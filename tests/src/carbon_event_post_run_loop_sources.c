/* Copyright (C) 2027 Lubos Dolezel */
/* A program that posts an event to itself on each turn of its event loop and asks for events without waiting: the other
   sources of its run loop (the connection to the window server is one) are served all the same, also when several are due. */
#include <Carbon/Carbon.h>
#include <stdio.h>

static int performed;

static void perform(void *info)
{
	performed++;
}

int main(void)
{
	enum { TURNS = 50, SOURCES = 4, kMine = 'mine' };
	CFRunLoopSourceContext context = { 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, perform };
	CFRunLoopSourceRef sources[SOURCES];
	int i, k, received = 0;
	EventRef first;

	/* the event loop has its own source in the run loop first */
	if (ReceiveNextEvent(0, NULL, 0, true, &first) == noErr)
		ReleaseEvent(first);
	for (k = 0; k < SOURCES; k++) {
		/* with an info of its own, as equal sources are one in the sets of the run loop */
		context.info = &sources[k];
		sources[k] = CFRunLoopSourceCreate(NULL, 0, &context);
		CFRunLoopAddSource(CFRunLoopGetMain(), sources[k], kCFRunLoopCommonModes);
	}
	for (i = 0; i < TURNS; i++) {
		EventTypeSpec type = { kMine, 1 };
		EventRef event = NULL;

		if (CreateEvent(NULL, kMine, 1, GetCurrentEventTime(), kEventAttributeNone, &event) != noErr)
			return 1;
		PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard);
		ReleaseEvent(event);
		for (k = 0; k < SOURCES; k++)
			CFRunLoopSourceSignal(sources[k]);
		/* takes the event that is there without a wait, and then there is none */
		while (ReceiveNextEvent(1, &type, 0, true, &event) == noErr) {
			received++;
			ReleaseEvent(event);
		}
	}
	if (received != TURNS) {
		printf("FAIL: %d of %d events received\n", received, TURNS);
		return 1;
	}
	if (performed < TURNS * SOURCES) {
		printf("FAIL: the %d sources ran %d times in %d turns\n", SOURCES, performed, TURNS);
		return 1;
	}
	printf("PASS carbon_event_post_run_loop_sources (%d times in %d turns)\n", performed, TURNS);
	return 0;
}
