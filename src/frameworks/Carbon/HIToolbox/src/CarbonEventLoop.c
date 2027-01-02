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

// Event loops: the wait for events (ReceiveNextEvent, RunCurrentEventLoop), the loop that dispatches the
// events of the application (RunApplicationEventLoop) and the event loop timers.
//
// An event loop is built on the CFRunLoop of its thread. The wait runs the run loop, so its sources and
// timers (also the event loop timers, which are run loop timers) work while a thread waits for events. A
// post to the queue, and QuitEventLoop(), signal a run loop source that ends the wait.

#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/CarbonEvents.h>
#include "HIToolboxInternal.h"
#include "MenusInternal.h"
#include "HIToolboxPrivate.h"
#include <CarbonCore/MacErrors.h>
#include <CarbonCore/MixedModeCallable.h>
#include <AE/AE.h>
#include <AE/AEPrivate.h>
#include <HIServices/Processes.h>
#include <unistd.h>

#include <stdlib.h>
#include <string.h>

static pthread_once_t g_mainOnce = PTHREAD_ONCE_INIT;
static pthread_once_t g_keyOnce = PTHREAD_ONCE_INIT;
static pthread_key_t g_threadLoopKey;
static struct OpaqueEventLoopRef g_mainLoop;

static void wakeSourceNothing(void* info)
{
	// The signal only ends the wait of the run loop
}

static void initLoop(struct OpaqueEventLoopRef* loop, CFRunLoopRef runLoop)
{
	pthread_mutex_init(&loop->queue.lock, NULL);
	loop->queue.loop = loop;
	atomic_init(&loop->queue.posted, 0);
	atomic_init(&loop->quitRequested, false);
	loop->runLoop = (CFRunLoopRef) CFRetain(runLoop);

	CFRunLoopSourceContext context = { .version = 0, .perform = wakeSourceNothing };
	// Behind every other source: a wait ends after one source, and a program that posts an event on each turn and waits no time
	// would otherwise never get to the sources that bring the events of the window server
	loop->wakeSource = CFRunLoopSourceCreate(NULL, INT32_MAX, &context);
	CFRunLoopAddSource(runLoop, loop->wakeSource, kCFRunLoopCommonModes);
}

static void initMainLoop(void)
{
	initLoop(&g_mainLoop, CFRunLoopGetMain());
}

static void threadLoopDestructor(void* value)
{
	// The loop itself stays: other threads may hold its queue. Its events do not.
	if (value)
		_HIDiscardQueuedEvents(&((struct OpaqueEventLoopRef*) value)->queue);
}

static void makeThreadKey(void)
{
	pthread_key_create(&g_threadLoopKey, threadLoopDestructor);
}

struct OpaqueEventLoopRef* _HIMainEventLoop(void)
{
	pthread_once(&g_mainOnce, initMainLoop);
	return &g_mainLoop;
}

struct OpaqueEventLoopRef* _HIEventLoopForCurrentThread(void)
{
	if (pthread_main_np())
		return _HIMainEventLoop();

	pthread_once(&g_keyOnce, makeThreadKey);
	struct OpaqueEventLoopRef* loop = pthread_getspecific(g_threadLoopKey);
	if (!loop)
	{
		loop = calloc(1, sizeof(*loop));
		if (!loop)
			abort();
		initLoop(loop, CFRunLoopGetCurrent());
		pthread_setspecific(g_threadLoopKey, loop);
	}
	return loop;
}

void _HIWakeEventLoop(struct OpaqueEventLoopRef* loop)
{
	CFRunLoopSourceSignal(loop->wakeSource);
	CFRunLoopWakeUp(loop->runLoop);
}

EventLoopRef GetCurrentEventLoop(void)
{
	return _HIEventLoopForCurrentThread();
}

EventLoopRef GetMainEventLoop(void)
{
	return _HIMainEventLoop();
}

CFRunLoopRef GetCFRunLoopFromEventLoop(EventLoopRef inEventLoop)
{
	return inEventLoop ? inEventLoop->runLoop : NULL;
}

OSStatus QuitEventLoop(EventLoopRef inEventLoop)
{
	if (!inEventLoop)
		return paramErr;

	atomic_store(&inEventLoop->quitRequested, true);
	_HIWakeEventLoop(inEventLoop);
	return noErr;
}

void _HIClearEventLoopQuit(void)
{
	atomic_store(&_HIEventLoopForCurrentThread()->quitRequested, false);
}

// Event poll functions

struct PollProc
{
	HIEventPollProc proc;
	void* info;
};

static pthread_mutex_t g_pollLock = PTHREAD_MUTEX_INITIALIZER;
static struct PollProc* g_pollProcs;
static size_t g_pollProcCount;

OSStatus _HIAddEventPollProc(HIEventPollProc proc, void* info)
{
	if (!proc)
		return paramErr;

	pthread_mutex_lock(&g_pollLock);
	struct PollProc* procs = realloc(g_pollProcs, (g_pollProcCount + 1) * sizeof(*procs));
	if (!procs)
	{
		pthread_mutex_unlock(&g_pollLock);
		return memFullErr;
	}
	g_pollProcs = procs;
	g_pollProcs[g_pollProcCount].proc = proc;
	g_pollProcs[g_pollProcCount].info = info;
	g_pollProcCount++;
	pthread_mutex_unlock(&g_pollLock);
	return noErr;
}

OSStatus _HIRemoveEventPollProc(HIEventPollProc proc, void* info)
{
	OSStatus result = paramErr;

	pthread_mutex_lock(&g_pollLock);
	for (size_t i = 0; i < g_pollProcCount; i++)
	{
		if (g_pollProcs[i].proc == proc && g_pollProcs[i].info == info)
		{
			memmove(&g_pollProcs[i], &g_pollProcs[i + 1], (g_pollProcCount - i - 1) * sizeof(*g_pollProcs));
			g_pollProcCount--;
			result = noErr;
			break;
		}
	}
	pthread_mutex_unlock(&g_pollLock);
	return result;
}

void _HIRunEventPollProcs(EventQueueRef queue)
{
	// The window system events of CoreGraphics come first: they arrived before whatever the poll
	// functions find
	_HIDrainEventStream(queue);

	// Without any poll function, which is the usual case, this takes the lock once
	pthread_mutex_lock(&g_pollLock);
	size_t count = g_pollProcCount;
	struct PollProc* copy = NULL;

	if (count && (copy = malloc(count * sizeof(*copy))) != NULL)
		memcpy(copy, g_pollProcs, count * sizeof(*copy));
	pthread_mutex_unlock(&g_pollLock);

	for (size_t i = 0; copy && i < count; i++)
		copy[i].proc(queue, copy[i].info);
	free(copy);
}

// Waiting for events

static Boolean matchNothing(EventRef event, void* info)
{
	return false;
}

// Waits until the filter matches an event of the queue, the loop is told to quit or the timeout
// is over, whichever is first. A timeout of zero checks once; a negative one never ends.
static OSStatus waitForEvent(Boolean (*match)(EventRef, void*), void* info, bool pure, CFStringRef mode, EventTimeout timeout, Boolean pull, EventRef* outEvent)
{
	struct OpaqueEventLoopRef* loop = _HIEventLoopForCurrentThread();
	EventTime deadline = timeout < 0 ? 0 : _HICurrentTime() + timeout;
	bool waited = false;
	// Each run of the run loop serves one source. A program that never waits still has all of those served that are due, or what
	// they hold (a window that was disposed of, say) would pile up when more than one becomes due for each call. Not without an
	// end, as a source may signal itself again. GUESS: the number.
	int furtherRuns = 32;
	bool handled = false;

	if (!mode)
		mode = kCFRunLoopDefaultMode;
	else if (!CFEqual(mode, kCFRunLoopDefaultMode))
		CFRunLoopAddSource(loop->runLoop, loop->wakeSource, mode);
	_HIEventStreamWillWait(loop, mode);

	if (outEvent)
		*outEvent = NULL;

	for (;;)
	{
		// The back buffers of the windows are shown each time through the event loop (the documentation of
		// QDFlushPortBuffer says so); a buffer that was put off for being flushed a moment ago is shown soon after
		bool flushPending = _HIWindowsFlushPorts();

		_HIRunEventPollProcs(&loop->queue);

		EventRef event = _HIQueueTakeMatching(&loop->queue, match, info, pure, outEvent != NULL && pull);
		if (event)
		{
			if (outEvent)
				*outEvent = event;
			return noErr;
		}
		if (atomic_exchange(&loop->quitRequested, false))
			return eventLoopQuitErr;

		EventTime remaining = 0;
		if (timeout >= 0)
		{
			remaining = deadline - _HICurrentTime();
			if (remaining <= 0 && waited && (!handled || furtherRuns-- == 0))
				return eventLoopTimedOutErr;
			if (remaining < 0)
				remaining = 0;
		}
		else
			remaining = 1e9;
		if (flushPending && remaining > 0.02)
			remaining = 0.02;

		// Returns after a source was handled, which includes the signal of a post or a quit. A
		// timer that fires does not end the wait, but its function can post or quit.
		handled = CFRunLoopRunInMode(mode, remaining, true) == kCFRunLoopRunHandledSource;
		waited = true;
	}
}

OSStatus _HIReceiveNextEventMatching(HIEventMatchProc match, void* info, CFStringRef runLoopMode, EventTimeout timeout, Boolean pull, EventRef* outEvent)
{
	if (!outEvent)
		return paramErr;
	return waitForEvent(match, info, false, runLoopMode, timeout, pull, outEvent);
}

// One run of the run loop between two looks at the queue (kHIReceiveNextEventSinglePass)
static OSStatus waitOnce(Boolean (*match)(EventRef, void*), void* info, bool pure, CFStringRef mode, EventTimeout timeout, Boolean pull, EventRef* outEvent)
{
	struct OpaqueEventLoopRef* loop = _HIEventLoopForCurrentThread();

	if (!mode)
		mode = kCFRunLoopDefaultMode;
	else if (!CFEqual(mode, kCFRunLoopDefaultMode))
		CFRunLoopAddSource(loop->runLoop, loop->wakeSource, mode);
	_HIEventStreamWillWait(loop, mode);

	*outEvent = NULL;

	// The run loop runs even when an event is waiting, without blocking then, so that its timers
	// and sources are not held up by a stream of events
	bool flushPending = _HIWindowsFlushPorts();

	_HIRunEventPollProcs(&loop->queue);
	bool waiting = _HIQueueTakeMatching(&loop->queue, match, info, pure, false) != NULL;
	CFTimeInterval limit = 0;
	if (!waiting && !atomic_load(&loop->quitRequested))
		limit = timeout < 0 ? 1e9 : timeout;
	if (flushPending && limit > 0.02)
		limit = 0.02;
	CFRunLoopRunInMode(mode, limit, true);

	_HIRunEventPollProcs(&loop->queue);
	EventRef event = _HIQueueTakeMatching(&loop->queue, match, info, pure, pull);
	if (event)
	{
		*outEvent = event;
		return noErr;
	}
	if (atomic_exchange(&loop->quitRequested, false))
		return eventLoopQuitErr;
	return eventLoopTimedOutErr;
}

// For the classic launcher (not an Apple API): waits this long, ending early only when an event is posted to the queue or a quit is
// requested. It takes no event, and those already queued do not end it. A source that was handled does not end it: the reply to a
// question to the window server fires the source of its connection without any event.
void _HIWaitForNewEvent(EventTimeout seconds)
{
	struct OpaqueEventLoopRef* loop = _HIEventLoopForCurrentThread();
	unsigned int posted = atomic_load(&loop->queue.posted);
	EventTime deadline = _HICurrentTime() + seconds;
	EventTime remaining = seconds;

	_HIEventStreamWillWait(loop, kCFRunLoopDefaultMode);

	do
	{
		bool flushPending = _HIWindowsFlushPorts();

		_HIRunEventPollProcs(&loop->queue);
		CFTimeInterval limit = remaining;
		if (atomic_load(&loop->queue.posted) != posted || atomic_load(&loop->quitRequested))
			limit = 0;
		if (flushPending && limit > 0.02)
			limit = 0.02;
		CFRunLoopRunInMode(kCFRunLoopDefaultMode, limit, true);
		_HIRunEventPollProcs(&loop->queue);

		if (atomic_load(&loop->queue.posted) != posted || atomic_exchange(&loop->quitRequested, false))
			return;
		remaining = deadline - _HICurrentTime();
	} while (remaining > 0);
}

OSStatus _HIReceiveNextEventMatchingWithOptions(HIEventMatchProc match, void* info, CFStringRef runLoopMode, EventTimeout timeout, OptionBits options, EventRef* outEvent)
{
	if (!outEvent)
		return paramErr;

	bool pure = (options & kHIReceiveNextEventFilterIsPure) != 0;
	Boolean pull = (options & kHIReceiveNextEventPull) != 0;
	if (options & kHIReceiveNextEventSinglePass)
		return waitOnce(match, info, pure, runLoopMode, timeout, pull, outEvent);
	return waitForEvent(match, info, pure, runLoopMode, timeout, pull, outEvent);
}

OSStatus ReceiveNextEvent(ItemCount inNumTypes, const EventTypeSpec* inList, EventTimeout inTimeout, Boolean inPullEvent, EventRef* outEvent)
{
	if (!outEvent || (inNumTypes != 0 && !inList))
		return paramErr;

	struct HIEventTypeList list = { inNumTypes, inList };
	return waitForEvent(_HIMatchesEventTypes, &list, true, NULL, inTimeout, inPullEvent, outEvent);
}

OSStatus RunCurrentEventLoop(EventTimeout inTimeout)
{
	// The events stay in the queue: only RunApplicationEventLoop() and callers of
	// ReceiveNextEvent() take them
	return waitForEvent(matchNothing, NULL, true, NULL, inTimeout, false, NULL);
}

// The application event loop

static atomic_int g_applicationLoopsRunning;
static atomic_bool g_applicationQuitRequested;

void QuitApplicationEventLoop(void)
{
	// Without a loop running, this is a quit of the main event loop that its next wait sees
	if (atomic_load(&g_applicationLoopsRunning) > 0)
		atomic_store(&g_applicationQuitRequested, true);
	QuitEventLoop(_HIMainEventLoop());
}

// The quit command: the standard application handler hands it to the quit Apple event, which an
// application that handles it receives (Carbon Event Manager documentation: "the standard application
// event handler calls the default Quit Apple event handler"). The default handler ends the application
// event loop.
OSStatus _HISendQuitAppleEvent(Boolean fromOutside)
{
	AEDesc target;
	AppleEvent event;
	SInt32 pid = (SInt32) getpid();
	OSStatus status = AECreateDesc(typeKernelProcessID, &pid, sizeof(pid), &target);

	if (status == noErr)
	{
		status = AECreateAppleEvent(kCoreEventClass, kAEQuitApplication, &target, kAutoGenerateReturnID, kAnyTransactionID, &event);
		AEDisposeDesc(&target);
	}
	if (status == noErr)
	{
		// A request from outside (the window system's close button) reaches the program the way the quit event of the
		// Finder does: through its event loop. The own quit command runs the handler at once, as AESendMessage does.
		if (fromOutside)
			status = _AEReceiveEvent(&event);
		else
			status = AESendMessage(&event, NULL, kAENoReply, kAEDefaultTimeout);
		AEDisposeDesc(&event);
	}
	return status;
}

void _HIQuitApplication(void)
{
	if (_HISendQuitAppleEvent(false) != noErr)
		QuitApplicationEventLoop();
}

// The processes other than this one that can be hidden and shown, the applications of the Process Manager: moves
// psn (kNoProcess to start) on to the next one, false when there is none
static bool nextOtherProcess(ProcessSerialNumber* psn)
{
	ProcessSerialNumber self;

	GetCurrentProcess(&self);
	while (GetNextProcess(psn) == noErr)
	{
		Boolean same = false;

		SameProcess(psn, &self, &same);
		if (!same)
			return true;
	}
	return false;
}

// What the standard application handler does with the system's commands of the menus. Returns whether it
// handled the command.
static OSStatus standardCommand(const HICommand* command, bool update)
{
	switch (command->commandID)
	{
		case kHICommandClose:
		case kHICommandMinimizeWindow:
		case kHICommandMinimizeAll:
		case kHICommandZoomWindow:
		case kHICommandBringAllToFront:
		case kHICommandArrangeInFront:
		case kHICommandRotateWindowsForward:
		case kHICommandRotateWindowsBackward:
			if (update)
			{
				if (command->menu.menuRef)
				{
					if (_HIWindowCommandEnabled(command->commandID))
						EnableMenuItem(command->menu.menuRef, command->menu.menuItemIndex);
					else
						DisableMenuItem(command->menu.menuRef, command->menu.menuItemIndex);
				}
				return noErr;
			}
			return _HIWindowCommand(command->commandID, NULL);
		case kHICommandSelectWindow:
		{
			WindowRef window = NULL;
			ByteCount actual = 0;

			if (update)
			{
				if (command->menu.menuRef)
					EnableMenuItem(command->menu.menuRef, command->menu.menuItemIndex);
				return noErr;
			}
			if (!command->menu.menuRef ||
				GetMenuItemProperty(command->menu.menuRef, command->menu.menuItemIndex, 'dlng', 'wind', sizeof(window), &actual, &window) != noErr ||
				!IsValidWindowPtr(window))
				return eventNotHandledErr;
			return _HIWindowCommand(command->commandID, window);
		}
		case kHICommandHide:
		case kHICommandHideOthers:
		case kHICommandShowAll:
		{
			ProcessSerialNumber self;

			if (update)
				return noErr;
			if (command->commandID == kHICommandHide)
			{
				GetCurrentProcess(&self);
				ShowHideProcess(&self, false);
			}
			else
			{
				Boolean show = command->commandID == kHICommandShowAll;
				ProcessSerialNumber psn = { 0, kNoProcess };

				while (nextOtherProcess(&psn))
				{
					if (show != IsProcessVisible(&psn))
						ShowHideProcess(&psn, show);
				}
			}
			return noErr;
		}
	}
	return eventNotHandledErr;
}

OSStatus _HIStandardApplicationHandler(EventHandlerCallRef call, EventRef event, void* userData)
{
	HICommand command;

	// An Apple event that a classic event loop (or this one) got: its handler is run, and whatever the handler
	// answers goes to the sender of the event, not to the dispatch
	if (event->eventClass == kEventClassAppleEvent && event->kind == kEventAppleEvent)
	{
		AEProcessEvent(event);
		return noErr;
	}

	// Command-key equivalents of the menu bar and a click in the menu bar window, which no
	// handler of the application took
	if (event->eventClass == kEventClassKeyboard && (event->kind == kEventRawKeyDown || event->kind == kEventRawKeyRepeat))
		return _HIHandleKeyEquivalent(event);
	if (event->eventClass == kEventClassMouse && event->kind == kEventMouseDown)
		return _HIHandleMenuBarMouseDown(event);
	if (event->eventClass != kEventClassCommand || (event->kind != kEventCommandProcess && event->kind != kEventCommandUpdateStatus))
		return eventNotHandledErr;
	if (GetEventParameter(event, kEventParamDirectObject, typeHICommand, NULL, sizeof(command), NULL, &command) != noErr)
		return eventNotHandledErr;
	if (command.commandID != kHICommandQuit)
		return standardCommand(&command, event->kind == kEventCommandUpdateStatus);
	if (event->kind == kEventCommandUpdateStatus)
		return eventNotHandledErr;

	// Quit goes to the quit Apple event; an application that has no handler for it and runs an application
	// event loop ends that loop, any other application decides what quitting means.
	if (atomic_load(&g_applicationLoopsRunning) == 0)
	{
		AEEventHandlerUPP handler;
		SRefCon refcon;

		if (AEGetEventHandler(kCoreEventClass, kAEQuitApplication, &handler, &refcon, false) != noErr)
			return eventNotHandledErr;
	}
	_HIQuitApplication();
	return noErr;
}

void RunApplicationEventLoop(void)
{
	atomic_fetch_add(&g_applicationLoopsRunning, 1);
	atomic_store(&g_applicationQuitRequested, false);
	// QUIRK: a quit requested before the loop started (QuitApplicationEventLoop() or QuitEventLoop()) does not end it,
	// although a RunCurrentEventLoop() or ReceiveNextEvent() call made instead would report it. Not documented.
	// Evidence: black-box observation on Mac OS X 10.14.4 (i386) (tier 2).
	// Test: tests/src/carbon_event_loop_quit.c
	_HIClearEventLoopQuit();

	while (!atomic_load(&g_applicationQuitRequested))
	{
		EventRef event = NULL;
		OSStatus status = ReceiveNextEvent(0, NULL, kEventDurationForever, true, &event);

		if (status == eventLoopQuitErr)
			break;
		if (status != noErr)
			continue;

		// An event made from a CGEvent is the current event while its handlers run
		EventRef previous = _HISetCurrentEvent(event->cgEvent ? event : NULL);
		SendEventToEventTarget(event, GetEventDispatcherTarget());
		_HISetCurrentEvent(previous);
		ReleaseEvent(event);
	}

	atomic_store(&g_applicationQuitRequested, false);
	atomic_fetch_sub(&g_applicationLoopsRunning, 1);
}

// Event loop timers

struct __EventLoopTimer
{
	struct __EventLoopTimer* next;
	struct OpaqueEventLoopRef* loop;
	CFRunLoopTimerRef timer;   // NULL while the timer is not scheduled
	EventLoopTimerProcPtr proc;
	EventLoopIdleTimerProcPtr idleProc;
	void* userData;
	EventTimerInterval interval;
	EventTimerInterval idleDelay;
	bool idling;
	bool stopIdling;
	atomic_uint references;
};

static pthread_mutex_t g_timerLock = PTHREAD_MUTEX_INITIALIZER;
static struct __EventLoopTimer* g_timers;
// GUESS: report zero until an input event has arrived in this process.
static EventTime g_lastUserEventTime;

static OSStatus scheduleTimer(struct __EventLoopTimer* timer, EventTimerInterval delay);

static const void* retainTimer(const void* info)
{
	struct __EventLoopTimer* timer = (struct __EventLoopTimer*) info;
	atomic_fetch_add(&timer->references, 1);
	return info;
}

static void releaseTimer(const void* info)
{
	struct __EventLoopTimer* timer = (struct __EventLoopTimer*) info;
	if (atomic_fetch_sub(&timer->references, 1) == 1)
		free(timer);
}

EventTime GetLastUserEventTime(void)
{
	pthread_mutex_lock(&g_timerLock);
	EventTime time = g_lastUserEventTime;
	pthread_mutex_unlock(&g_timerLock);
	return time;
}

void _HINoteUserEvent(EventRef event)
{
	if (!(event->attributes & kEventAttributeUserEvent) &&
		(!event->cgEvent || (event->eventClass != kEventClassMouse && event->eventClass != kEventClassKeyboard)))
		return;

	pthread_mutex_lock(&g_timerLock);
	if (event->time > g_lastUserEventTime)
	{
		g_lastUserEventTime = event->time;
		for (struct __EventLoopTimer* timer = g_timers; timer; timer = timer->next)
		{
			if (!timer->idleProc)
				continue;
			timer->stopIdling |= timer->idling;
			scheduleTimer(timer, timer->stopIdling ? 0 : timer->idleDelay);
		}
	}
	pthread_mutex_unlock(&g_timerLock);
}

static bool timerIsLive(struct __EventLoopTimer* timer)
{
	for (struct __EventLoopTimer* other = g_timers; other; other = other->next)
	{
		if (other == timer)
			return true;
	}
	return false;
}

static void timerFired(CFRunLoopTimerRef cfTimer, void* info)
{
	struct __EventLoopTimer* timer = info;
	EventLoopIdleTimerMessage message = 0;

	pthread_mutex_lock(&g_timerLock);
	if (cfTimer != timer->timer)
	{
		pthread_mutex_unlock(&g_timerLock);
		return;
	}
	if (timer->idleProc)
	{
		EventTimerInterval next;
		if (timer->stopIdling)
		{
			message = kEventLoopIdleTimerStopped;
			timer->stopIdling = timer->idling = false;
			next = timer->idleDelay;
		}
		else
		{
			message = timer->idling ? kEventLoopIdleTimerIdling : kEventLoopIdleTimerStarted;
			timer->idling = true;
			next = timer->interval > 0 ? timer->interval : -1;
		}
		scheduleTimer(timer, next);
	}
	pthread_mutex_unlock(&g_timerLock);

	if (timer->idleProc)
		InvokeEventLoopIdleTimerUPP(timer, message, timer->userData, timer->idleProc);
	else
		InvokeEventLoopTimerUPP(timer, timer->userData, timer->proc);
}

// With g_timerLock held. Build the new schedule before invalidating the old one.
static OSStatus scheduleTimer(struct __EventLoopTimer* timer, EventTimerInterval delay)
{
	CFRunLoopTimerRef next = NULL;
	if (delay >= 0)
	{
		CFRunLoopTimerContext context = {
			.version = 0, .info = timer, .retain = retainTimer, .release = releaseTimer,
		};
		next = CFRunLoopTimerCreate(NULL, CFAbsoluteTimeGetCurrent() + delay,
			timer->idleProc ? 0 : timer->interval, 0, 0, timerFired, &context);
		if (!next)
			return memFullErr;
	}
	if (timer->timer)
	{
		CFRunLoopTimerInvalidate(timer->timer);
		CFRelease(timer->timer);
	}
	timer->timer = next;
	if (next)
	{
		CFRunLoopAddTimer(timer->loop->runLoop, next, kCFRunLoopCommonModes);
		CFRunLoopWakeUp(timer->loop->runLoop);
	}
	return noErr;
}

static OSStatus installTimer(EventLoopRef loop, EventTimerInterval delay, EventTimerInterval interval,
	EventLoopTimerUPP proc, EventLoopIdleTimerUPP idleProc, void* data, EventLoopTimerRef* outTimer)
{
	if (!outTimer)
		return paramErr;
	*outTimer = NULL;
	if (!loop || (!proc && !idleProc) || interval < 0 || (idleProc && delay < 0))
		return paramErr;

	struct __EventLoopTimer* timer = calloc(1, sizeof(*timer));
	if (!timer)
		return memFullErr;
	atomic_init(&timer->references, 1);
	timer->loop = loop;
	timer->proc = proc;
	timer->idleProc = idleProc;
	timer->userData = data;
	timer->interval = interval;
	timer->idleDelay = delay;

	pthread_mutex_lock(&g_timerLock);
	OSStatus status = scheduleTimer(timer, delay);
	if (status == noErr)
	{
		timer->next = g_timers;
		g_timers = timer;
		*outTimer = timer;
	}
	pthread_mutex_unlock(&g_timerLock);
	if (status != noErr)
		releaseTimer(timer);
	return status;
}

OSStatus InstallEventLoopTimer(EventLoopRef inEventLoop, EventTimerInterval inFireDelay, EventTimerInterval inInterval, EventLoopTimerUPP inTimerProc, void* inTimerData, EventLoopTimerRef* outTimer)
{
	return installTimer(inEventLoop, inFireDelay, inInterval, inTimerProc, NULL, inTimerData, outTimer);
}

OSStatus InstallEventLoopIdleTimer(EventLoopRef inEventLoop, EventTimerInterval inDelay, EventTimerInterval inInterval,
	EventLoopIdleTimerUPP inTimerProc, void* inTimerData, EventLoopTimerRef* outTimer)
{
	return installTimer(inEventLoop, inDelay, inInterval, NULL, inTimerProc, inTimerData, outTimer);
}

OSStatus RemoveEventLoopTimer(EventLoopTimerRef inTimer)
{
	OSStatus result = paramErr;

	pthread_mutex_lock(&g_timerLock);
	for (struct __EventLoopTimer** link = &g_timers; *link; link = &(*link)->next)
	{
		if (*link != inTimer)
			continue;

		*link = inTimer->next;
		scheduleTimer(inTimer, -1);
		releaseTimer(inTimer);
		result = noErr;
		break;
	}
	pthread_mutex_unlock(&g_timerLock);
	return result;
}

OSStatus SetEventLoopTimerNextFireTime(EventLoopTimerRef inTimer, EventTimerInterval inNextFire)
{
	OSStatus result = paramErr;

	pthread_mutex_lock(&g_timerLock);
	if (inTimer && timerIsLive(inTimer))
		result = scheduleTimer(inTimer, inNextFire);
	pthread_mutex_unlock(&g_timerLock);
	return result;
}

EventLoopTimerUPP NewEventLoopTimerUPP(EventLoopTimerProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeEventLoopTimerUPP(EventLoopTimerUPP userUPP)
{
}


void InvokeEventLoopTimerUPP(EventLoopTimerRef inTimer, void* inUserData, EventLoopTimerUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(inTimer, inUserData);
}

EventLoopIdleTimerUPP NewEventLoopIdleTimerUPP(EventLoopIdleTimerProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeEventLoopIdleTimerUPP(EventLoopIdleTimerUPP userUPP)
{
}

void InvokeEventLoopIdleTimerUPP(EventLoopTimerRef inTimer, EventLoopIdleTimerMessage inState,
	void* inUserData, EventLoopIdleTimerUPP userUPP)
{
	if (userUPP)
		_MixedModeCallableProc(userUPP)(inTimer, inState, inUserData);
}
