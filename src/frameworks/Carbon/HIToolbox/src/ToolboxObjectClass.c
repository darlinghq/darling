/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
// Toolbox object classes (Handling Carbon Events, "Registering a toolbox object class"; CarbonEvents.h): a class is a list of
// events and the handler of the objects of the class. A class can have a base class, whose handler gets the events the
// class does not handle. 32-bit only, as on macOS.
#ifndef __LP64__

#include <HIToolbox/CarbonEvents.h>
#include <HIToolbox/HIObject.h>
#include <CarbonCore/MacErrors.h>
#include <CoreFoundation/CoreFoundation.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include "HIToolboxInternal.h"

// Each reference is a class that was registered: its base classes, itself, or an object that is being made
struct OpaqueToolboxObjectClassRef
{
	struct OpaqueToolboxObjectClassRef* next;   // of the registered classes
	struct OpaqueToolboxObjectClassRef* base;
	CFStringRef identifier;
	EventHandlerUPP handler;
	void* userData;
	ItemCount eventCount;
	EventTypeSpec* events;
	unsigned references;
};

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static ToolboxObjectClassRef g_classes;

static void releaseClass(ToolboxObjectClassRef cls)
{
	while (cls && --cls->references == 0)
	{
		ToolboxObjectClassRef base = cls->base;

		CFRelease(cls->identifier);
		free(cls->events);
		free(cls);
		cls = base;
	}
}

static bool isRegistered(ToolboxObjectClassRef cls)
{
	for (ToolboxObjectClassRef c = g_classes; c; c = c->next)
	{
		if (c == cls)
			return true;
	}
	return false;
}

// An identifier that is taken gives hiObjectClassExistsErr, and a missing handler is no error (Mojave 10.14.4 i386)
OSStatus RegisterToolboxObjectClass(CFStringRef inClassID, ToolboxObjectClassRef inBaseClass, ItemCount inNumEvents,
	const EventTypeSpec* inEventList, EventHandlerUPP inEventHandler, void* inEventHandlerData, ToolboxObjectClassRef* outClassRef)
{
	if (!outClassRef)
		return paramErr;
	*outClassRef = NULL;
	if (!inClassID || (inNumEvents && !inEventList) || inNumEvents > SIZE_MAX / sizeof(EventTypeSpec))
		return paramErr;

	ToolboxObjectClassRef cls = calloc(1, sizeof(*cls));
	EventTypeSpec* events = malloc(inNumEvents ? inNumEvents * sizeof(EventTypeSpec) : 1);
	OSStatus status = cls && events ? noErr : memFullErr;

	pthread_mutex_lock(&g_lock);
	if (status == noErr && inBaseClass && !isRegistered(inBaseClass))
		status = paramErr;
	for (ToolboxObjectClassRef c = g_classes; c && status == noErr; c = c->next)
	{
		if (CFEqual(c->identifier, inClassID))
			status = hiObjectClassExistsErr;
	}
	if (status == noErr)
	{
		if (inNumEvents)
			memcpy(events, inEventList, inNumEvents * sizeof(EventTypeSpec));
		cls->identifier = CFStringCreateCopy(NULL, inClassID);
		cls->handler = inEventHandler;
		cls->userData = inEventHandlerData;
		cls->eventCount = inNumEvents;
		cls->events = events;
		cls->references = 1;
		cls->base = inBaseClass;
		if (inBaseClass)
			inBaseClass->references++;
		cls->next = g_classes;
		g_classes = cls;
		*outClassRef = cls;
	}
	pthread_mutex_unlock(&g_lock);
	if (status != noErr)
	{
		free(events);
		free(cls);
	}
	return status;
}

// The objects that were made keep the handler
OSStatus UnregisterToolboxObjectClass(ToolboxObjectClassRef inClassRef)
{
	OSStatus status = paramErr;

	pthread_mutex_lock(&g_lock);
	for (ToolboxObjectClassRef* link = &g_classes; *link; link = &(*link)->next)
	{
		if (*link == inClassRef)
		{
			*link = inClassRef->next;
			releaseClass(inClassRef);
			status = noErr;
			break;
		}
	}
	pthread_mutex_unlock(&g_lock);
	return status;
}

// The handler that was installed last is called first, so the ones of the base classes come first
static OSStatus installHandlers(ToolboxObjectClassRef cls, EventTargetRef target)
{
	OSStatus status = cls->base ? installHandlers(cls->base, target) : noErr;

	if (status == noErr && cls->handler && cls->eventCount)
		status = InstallEventHandler(target, cls->handler, cls->eventCount, cls->events, cls->userData, NULL);
	return status;
}

OSStatus _HIToolboxObjectClassAttach(ToolboxObjectClassRef cls, EventTargetRef target)
{
	pthread_mutex_lock(&g_lock);
	bool known = cls && isRegistered(cls);
	if (known)
		cls->references++;
	pthread_mutex_unlock(&g_lock);
	if (!known)
		return paramErr;

	OSStatus status = installHandlers(cls, target);

	pthread_mutex_lock(&g_lock);
	releaseClass(cls);
	pthread_mutex_unlock(&g_lock);
	return status;
}

#endif
