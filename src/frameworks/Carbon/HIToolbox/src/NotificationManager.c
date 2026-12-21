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

// The Notification Manager (Inside Macintosh: Processes, chapter 5, "Notification Manager"). NMInstall puts a request in the
// queue and returns; the notification is given later, from the main run loop, as the classic system gave it when the
// application next asked for events: the text of the request is shown as a notice of the user notification service of Core
// Foundation, and then the response procedure is called (or, for (NMUPP) -1, the request is removed). The mark in the
// Application menu, the icon and the sound are not shown.
#include <HIToolbox/Notification.h>
#include <CarbonCore/MixedModeCallable.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFUserNotification.h>
#include <pthread.h>
#include <stdbool.h>

NMUPP NewNMUPP(NMProcPtr userRoutine)
{
	return userRoutine;
}

void DisposeNMUPP(NMUPP userUPP)
{
	(void) userUPP;
}

void InvokeNMUPP(NMRecPtr nmReqPtr, NMUPP userUPP)
{
	if (userUPP)  // a program's UPP may be a transition vector (MixedModeCallable.h), as for nmResp in notify
		(*_MixedModeCallableProc(userUPP))(nmReqPtr);
}

#ifndef __LP64__

static pthread_mutex_t gLock = PTHREAD_MUTEX_INITIALIZER;
static QHdr gQueue;

static bool queued(NMRecPtr request)
{
	for (QElem* e = gQueue.qHead; e; e = e->qLink)
		if ((NMRecPtr) e == request)
			return true;
	return false;
}

// The text of a request as a notice; there is no wait for the user
static void showText(ConstStringPtr text)
{
	if (!text || text[0] == 0)
		return;

	CFStringRef message = CFStringCreateWithPascalString(kCFAllocatorDefault, text, kCFStringEncodingMacRoman);
	if (!message)
		return;

	CFStringRef header = NULL;
	CFBundleRef bundle = CFBundleGetMainBundle();
	if (bundle)
	{
		CFTypeRef name = CFBundleGetValueForInfoDictionaryKey(bundle, kCFBundleNameKey);
		if (name && CFGetTypeID(name) == CFStringGetTypeID())
			header = (CFStringRef) name;
	}
	CFUserNotificationDisplayNotice(0, kCFUserNotificationNoteAlertLevel, NULL, NULL, NULL, header, message, NULL);
	CFRelease(message);
}

// Gives the notification of a request that is still in the queue
static void notify(CFRunLoopTimerRef timer, void* info)
{
	NMRecPtr request = (NMRecPtr) info;
	(void) timer;

	pthread_mutex_lock(&gLock);
	bool present = queued(request);
	pthread_mutex_unlock(&gLock);
	if (!present)
		return;

	showText(request->nmStr);
	if (request->nmResp == (NMUPP) -1)
		NMRemove(request);
	else if (request->nmResp)  // a program's UPP: a PowerPC program's is a transition vector, a 68k program's an address (MixedModeCallable.h)
		(*_MixedModeCallableProc(request->nmResp))(request);
}

OSErr NMInstall(NMRecPtr nmReqPtr)
{
	if (!nmReqPtr || nmReqPtr->qType != nmType)
		return nmTypErr;

	pthread_mutex_lock(&gLock);
	bool already = queued(nmReqPtr);
	if (!already)
		Enqueue((QElemPtr) nmReqPtr, &gQueue);
	pthread_mutex_unlock(&gLock);
	if (already)
		return noErr;

	CFRunLoopTimerContext context = { 0, nmReqPtr, NULL, NULL, NULL };
	CFRunLoopTimerRef timer = CFRunLoopTimerCreate(kCFAllocatorDefault, CFAbsoluteTimeGetCurrent(), 0, 0, 0, notify, &context);
	if (timer)
	{
		CFRunLoopAddTimer(CFRunLoopGetMain(), timer, kCFRunLoopCommonModes);
		CFRelease(timer);
	}
	return noErr;
}

OSErr NMRemove(NMRecPtr nmReqPtr)
{
	if (!nmReqPtr || nmReqPtr->qType != nmType)
		return nmTypErr;

	pthread_mutex_lock(&gLock);
	OSErr err = Dequeue((QElemPtr) nmReqPtr, &gQueue);
	pthread_mutex_unlock(&gLock);
	return err;
}

#endif /* !__LP64__ */
