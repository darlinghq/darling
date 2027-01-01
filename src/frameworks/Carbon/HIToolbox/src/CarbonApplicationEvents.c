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

// The application events about the front process. The front process is state of the window system
// layer: CoreGraphics keeps it, and calls back when it changes, whichever process changed it (the
// process itself, another process through SetFrontProcess(), or the input focus moving). This turns
// each change into the Carbon events of the application class:
//   - kEventAppFrontSwitched, for every process, with kEventParamProcessID the new front process
//     (not sent when no process is known to be in front);
//   - kEventAppActivated for the process that becomes the front process and kEventAppDeactivated for
//     the one that stops being it, after the front switch.
// The events are sent to the application target on the thread that runs the main run loop, from the
// run loop, so that handlers run whether the program waits in RunApplicationEventLoop() or in
// another run loop (an AppKit application); when the change is made by this process itself the events
// are sent before the call that made it returns.

#include <HIToolbox/CarbonEventsCore.h>
#include <HIToolbox/CarbonEvents.h>
#include <ApplicationServices/ApplicationServices.h>
#include <CoreGraphics/CoreGraphicsPrivate.h>
#include <pthread.h>
#include <unistd.h>
#include "HIToolboxInternal.h"
#include "MenusInternal.h"

#ifndef __LP64__
static UInt32 suspendedClipboard;

static Boolean prepareSuspendResume(EventRef event, UInt32 kind)
{
	if (!_HIClassicEventsEnabled() || !_HIClassicAcceptsSuspendResume())
		return false;
	if (kind == kEventAppDeactivated)
		suspendedClipboard = _HIScrapClipboardGeneration();
	else if (kind == kEventAppActivated)
	{
		UInt32 current = _HIScrapClipboardGeneration();
		Boolean convert = current != 0 && suspendedClipboard != 0 && current != suspendedClipboard;

		SetEventParameter(event, kHIParamConvertClipboard, typeBoolean, sizeof(convert), &convert);
		suspendedClipboard = 0;
	}
	else
		return false;
	return true;
}
#endif

static void sendApplicationEvent(UInt32 kind, pid_t front)
{
	EventRef event;

	if (CreateEvent(NULL, kEventClassApplication, kind, 0, kEventAttributeNone, &event) != noErr)
		return;
	if (front > 0)
	{
		ProcessSerialNumber psn;

		if (GetProcessForPID(front, &psn) != noErr)
		{
			ReleaseEvent(event);
			return;
		}
		SetEventParameter(event, kEventParamProcessID, typeProcessSerialNumber, sizeof(psn), &psn);
	}
#ifndef __LP64__
	Boolean classic = prepareSuspendResume(event, kind);
#endif
	SendEventToEventTarget(event, _HIApplicationEventTarget());
#ifndef __LP64__
	if (classic)
		PostEventToQueue(GetMainEventQueue(), event, kEventPriorityStandard);
#endif
	ReleaseEvent(event);
}

static void frontProcessChanged(pid_t previous, pid_t current, void* info)
{
	pid_t self = getpid();

	if (current > 0)
		sendApplicationEvent(kEventAppFrontSwitched, current);
	if (current == self)
	{
		_HIMenuBarActivated();
		sendApplicationEvent(kEventAppActivated, 0);
	}
	else if (previous == self)
		sendApplicationEvent(kEventAppDeactivated, 0);
}

static void observeFrontProcess(void)
{
	_CGSAddFrontProcessObserver(frontProcessChanged, NULL);
}

void _HIObserveFrontProcess(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;

	pthread_once(&once, observeFrontProcess);
}
