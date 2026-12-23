// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// Quitting event loops from inside nested ones. Expectations observed on Mac OS X 10.14.4 (i386).
// Build with -framework Carbon (32-bit: the window calls of the modal cases).

#include <Carbon/Carbon.h>
#include <stdio.h>
#include <unistd.h>

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

static int g_failures;
#define CHECK_EQ(a, b) do { long long _a = (long long) (a), _b = (long long) (b); if (_a != _b) { printf("FAIL line %d: %s = %lld, expected %lld\n", __LINE__, #a, _a, _b); g_failures++; } } while (0)

#ifndef __LP64__

enum { kProbeClass = 'prob', kEndOuter = 'endo', kEndModal = 'endm' };

static WindowRef g_window;
static int g_step, g_modalReturned, g_outerReturned;
static OSStatus g_nestedStatus;

static void post(UInt32 kind)
{
	EventRef event = NULL;

	CreateEvent(NULL, kProbeClass, kind, 0, 0, &event);
	PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard);
	ReleaseEvent(event);
}

static void addTimer(EventTimerInterval delay, EventLoopTimerProcPtr proc)
{
	EventLoopTimerRef timer;

	InstallEventLoopTimer(GetMainEventLoop(), delay, 0, NewEventLoopTimerUPP(proc), NULL, &timer);
}

static void quitApplication(EventLoopTimerRef timer, void* userData) { QuitApplicationEventLoop(); }
static void quitModal(EventLoopTimerRef timer, void* userData)
{
	// the application's loop was quit, the modal loop still runs
	CHECK_EQ(g_modalReturned, 0);
	g_step = 1;
	QuitAppModalLoopForWindow(g_window);
}
static void endOuter(EventLoopTimerRef timer, void* userData)
{
	CHECK_EQ(g_outerReturned, 0);
	post(kEndOuter);
}
static void endAfterPreviousQuit(EventLoopTimerRef timer, void* userData)
{
	// the loop still runs, although a quit was requested before it started
	g_step = 3;
	QuitApplicationEventLoop();
}
static void sendEndModal(EventLoopTimerRef timer, void* userData) { post(kEndModal); }
static void quitFromTest(EventLoopTimerRef timer, void* userData)
{
	// reached only when the application loop did not end by itself
	g_step = 2;
	QuitApplicationEventLoop();
	post(kEndOuter);
}

static OSStatus handler(EventHandlerCallRef call, EventRef event, void* userData)
{
	if (GetEventKind(event) == kEndModal)
		QuitAppModalLoopForWindow(g_window);
	return noErr;
}

// A wait nested in a timer of the application loop returns at once when the application loop is quit
static void nestedWait(EventLoopTimerRef timer, void* userData)
{
	EventTime start = GetCurrentEventTime();

	addTimer(0.2, quitApplication);
	g_nestedStatus = RunCurrentEventLoop(5.0);
	CHECK_EQ(GetCurrentEventTime() - start < 3.0, 1);
	// the application loop notices at its next event, not before
	addTimer(0.3, endOuter);
}

static void quitDuringModal(EventLoopTimerRef timer, void* userData)
{
	addTimer(0.2, quitApplication);
	addTimer(0.6, quitModal);
	CHECK_EQ(RunAppModalLoopForWindow(g_window), noErr);
	g_modalReturned = 1;
	CHECK_EQ(g_step, 1);
	addTimer(0.3, endOuter);
}

// QuitAppModalLoopForWindow() from a handler leaves the application loop running
static void modalQuitByHandler(EventLoopTimerRef timer, void* userData)
{
	addTimer(0.2, sendEndModal);
	CHECK_EQ(RunAppModalLoopForWindow(g_window), noErr);
	g_modalReturned = 1;
	addTimer(1.0, quitFromTest);
}

static void runApplicationLoop(EventLoopTimerProcPtr first)
{
	g_step = g_modalReturned = g_outerReturned = 0;
	addTimer(0.1, first);
	RunApplicationEventLoop();
	g_outerReturned = 1;
}

int main(void)
{
	Rect bounds = { 100, 100, 200, 300 };
	EventTypeSpec types[] = { { kProbeClass, kEndOuter }, { kProbeClass, kEndModal } };
	ProcessSerialNumber psn = { 0, kCurrentProcess };

	alarm(30);
	TransformProcessType(&psn, kProcessTransformToForegroundApplication);
	CHECK_EQ(CreateNewWindow(kDocumentWindowClass, kWindowStandardHandlerAttribute, &bounds, &g_window), noErr);
	ShowWindow(g_window);
	InstallApplicationEventHandler(NewEventHandlerUPP(handler), 2, types, NULL, NULL);

	// A quit requested before the loop starts does not end it
	QuitApplicationEventLoop();
	runApplicationLoop(endAfterPreviousQuit);
	CHECK_EQ(g_step, 3);
	CHECK_EQ(QuitEventLoop(GetMainEventLoop()), noErr);
	runApplicationLoop(endAfterPreviousQuit);
	CHECK_EQ(g_step, 3);

	// ...but a wait that is not the application loop sees it, once
	QuitApplicationEventLoop();
	CHECK_EQ(RunCurrentEventLoop(0.1), eventLoopQuitErr);
	CHECK_EQ(RunCurrentEventLoop(0.1), eventLoopTimedOutErr);

	runApplicationLoop(nestedWait);
	CHECK_EQ(g_nestedStatus, eventLoopQuitErr);
	runApplicationLoop(quitDuringModal);
	CHECK_EQ(g_modalReturned, 1);
	runApplicationLoop(modalQuitByHandler);
	CHECK_EQ(g_modalReturned, 1);
	CHECK_EQ(g_step, 2);

	DisposeWindow(g_window);
	printf("%s carbon_event_loop_quit\n", g_failures ? "FAIL" : "PASS");
	return g_failures != 0;
}

#else

int main(void)
{
	printf("SKIP carbon_event_loop_quit: 32-bit only\n");
	return 0;
}

#endif
