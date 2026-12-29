/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_HIVIEW_PRIVATE_H
#define DARLING_HIVIEW_PRIVATE_H

#include <HIToolbox/HIView.h>
#include <HIToolbox/CarbonEvents.h>
#include <CarbonCore/MacErrors.h>
#include <math.h>
#include <stdlib.h>
#include "ControlsInternal.h"

#if !__LP64__
static inline OSStatus hiConstructStorage(EventRef event, size_t size, void** out, HIViewRef* view)
{
	HIObjectRef object;
	OSStatus status = GetEventParameter(event, kEventParamHIObjectInstance, typeHIObjectRef, NULL,
		sizeof(object), NULL, &object);
	if (status != noErr)
		return status;
	void* storage = calloc(1, size);
	if (!storage)
		return memFullErr;
	status = SetEventParameter(event, kEventParamHIObjectInstance, typeVoidPtr, sizeof(storage), &storage);
	if (status != noErr)
		free(storage);
	else
	{
		*out = storage;
		*view = (HIViewRef) object;
	}
	return status;
}

static inline OSStatus hiCreateView(CFStringRef cls, OSType kind, const HIRect* bounds, HIViewRef* result)
{
	if (!result)
		return paramErr;
	*result = NULL;
	if (bounds && (!isfinite(bounds->origin.x) || !isfinite(bounds->origin.y) ||
		!isfinite(bounds->size.width) || !isfinite(bounds->size.height) ||
		bounds->size.width < 0 || bounds->size.height < 0))
		return paramErr;
	HIObjectRef object;
	OSStatus status = HIObjectCreate(cls, NULL, &object);
	if (status != noErr)
		return status;
	HIViewRef view = (HIViewRef) object;
	_HIControlSetKind(view, kind);
	if (bounds)
		status = HIViewSetFrame(view, bounds);
	if (status != noErr)
		CFRelease(object);
	else
		*result = view;
	return status;
}

static inline OSStatus hiSetPart(EventRef event, ControlPartCode part)
{
	return SetEventParameter(event, kEventParamControlPart, typeControlPartCode, sizeof(part), &part);
}

static inline OSStatus hiGetPoint(EventRef event, HIPoint* point)
{
	return GetEventParameter(event, kEventParamMouseLocation, typeHIPoint, NULL, sizeof(*point), NULL, point);
}

static inline OSStatus hiSendCommand(HIViewRef view, UInt32 commandID, Boolean userFocus)
{
	if (!commandID)
		return eventNotHandledErr;
	HICommand command = { 0 };
	command.commandID = commandID;
	command.attributes = kHICommandFromControl;
	EventRef event;
	OSStatus status = CreateEvent(NULL, kEventClassCommand, kEventCommandProcess, GetCurrentEventTime(), 0, &event);
	if (status == noErr)
	{
		status = SetEventParameter(event, kEventParamDirectObject, typeHICommand, sizeof(command), &command);
		if (status == noErr)
			status = SendEventToEventTarget(event, userFocus ? GetEventDispatcherTarget() : HIViewGetEventTarget(view));
		ReleaseEvent(event);
	}
	return status;
}
#endif
#endif
