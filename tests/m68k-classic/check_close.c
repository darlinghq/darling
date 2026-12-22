/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* What the classic screen does when the window system asks to close it (HIToolbox ClassicClose.h): a program that takes Apple
   events is sent the quit Apple event and given kHIClassicCloseWait seconds; one that takes none, or is still there after the wait,
   is asked whether to force it to quit; a request while one is pending does not stack another. */
#include <stdio.h>


static int checks, failures;

#define CHECK(name, cond) do { checks++; if (!(cond)) { printf("FAIL: %s\n", name); failures++; } } while (0)

#include "../../src/frameworks/Carbon/HIToolbox/src/ClassicClose.h"

int main(void)
{
	struct HIClassicClose s = { .aware = true };

	/* a program that takes Apple events */
	CHECK("aware: the first close sends the quit event", HIClassicCloseRequest(&s, 100.0) == kHIClassicCloseSendQuit);
	CHECK("aware: a second close at once changes nothing", HIClassicCloseRequest(&s, 101.0) == kHIClassicCloseNothing);
	CHECK("aware: the wait is not over before the time", !HIClassicCloseWaitOver(&s, 100.0 + kHIClassicCloseWait - 0.5));
	CHECK("aware: the wait is over", HIClassicCloseWaitOver(&s, 100.0 + kHIClassicCloseWait));
	CHECK("aware: the question is asked once", !HIClassicCloseWaitOver(&s, 200.0));
	CHECK("aware: a close while asking does not stack", HIClassicCloseRequest(&s, 201.0) == kHIClassicCloseNothing);
	HIClassicCloseCancelled(&s);
	CHECK("aware: after Cancel the program is asked again", HIClassicCloseRequest(&s, 300.0) == kHIClassicCloseSendQuit);

	/* the user closes again after the wait, before the timer ran */
	CHECK("aware: a close after the wait asks", HIClassicCloseRequest(&s, 300.0 + kHIClassicCloseWait + 1) == kHIClassicCloseAsk);
	CHECK("aware: and the timer then does not ask again", !HIClassicCloseWaitOver(&s, 400.0));
	HIClassicCloseCancelled(&s);

	/* the event could not be sent */
	CHECK("aware: sends", HIClassicCloseRequest(&s, 500.0) == kHIClassicCloseSendQuit);
	HIClassicCloseQuitNotSent(&s);
	CHECK("aware: not sent: asking, no stacking", HIClassicCloseRequest(&s, 501.0) == kHIClassicCloseNothing);
	HIClassicCloseCancelled(&s);

	/* a program that takes no Apple events */
	struct HIClassicClose n = { .aware = false };

	CHECK("unaware: the first close asks", HIClassicCloseRequest(&n, 10.0) == kHIClassicCloseAsk);
	CHECK("unaware: a second close does not stack", HIClassicCloseRequest(&n, 10.5) == kHIClassicCloseNothing);
	CHECK("unaware: no wait runs", !HIClassicCloseWaitOver(&n, 1000.0));
	HIClassicCloseCancelled(&n);
	CHECK("unaware: after Cancel it asks again", HIClassicCloseRequest(&n, 20.0) == kHIClassicCloseAsk);

	printf("%d checks, %d failures\n", checks, failures);
	return failures != 0;
}
