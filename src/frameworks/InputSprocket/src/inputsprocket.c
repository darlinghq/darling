/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
/* InputSprocket for the PowerPC programs of the classic Mac OS: the API a game uses to get its input without knowing the devices.
   A program declares what it needs (ISpNeed: a button, an axis, a direction pad), gets a virtual element for each, and reads their
   state; the user binds the elements to the controls of the devices in a configuration dialog.

   This implementation is a system that has InputSprocket and no input devices: there are no devices of any class to extract and activate, the
   virtual elements keep their idle state (a button up, a direction pad idle, an axis in the middle) and an element list has no event. The
   rest is complete: the calls succeed as documented and hand out and dispose of the elements and lists. There is no configuration dialog
   (ISpConfigure returns at once), and binding the keyboard and the mouse to the elements is not done.

   Sources: "Inside Macintosh: Input Sprocket", the InputSprocket Programmer's Guide. The version reported is 1.3, the first that programs ask for
   for the calls above. */
#include "InputSprocket.h"

#include <stdlib.h>

struct ISpElement {
	ISpElementKind kind;
	int disposed;
};

struct ISpElementList {
	unsigned long count;
};

enum { noErr = 0, paramErr = -50, notInitErr = -3 };

static int started;

ISpNumVersion ISpGetVersion(void)
{
	ISpNumVersion v = { 1, 0x30, 0x80, 0 };

	return v;
}

OSErr ISpStartup(void)
{
	started = 1;
	return noErr;
}

OSErr ISpShutdown(void)
{
	started = 0;
	return noErr;
}

OSErr ISpInit(unsigned long count, ISpNeed *needs, ISpElementReference *elements, unsigned long appCreator,
	unsigned long subCreator, unsigned long resourceFileRefNum, short setListResourceId, unsigned long reserved)
{
	(void) appCreator; (void) subCreator; (void) resourceFileRefNum; (void) setListResourceId; (void) reserved;
	if (!started)
		return notInitErr;
	if (count != 0 && (needs == NULL || elements == NULL))
		return paramErr;
	return noErr;
}

OSErr ISpStop(void)
{
	return started ? noErr : notInitErr;
}

OSErr ISpSuspend(void)
{
	return started ? noErr : notInitErr;
}

OSErr ISpResume(void)
{
	return started ? noErr : notInitErr;
}

OSErr ISpConfigure(void *filter)
{
	(void) filter;
	return started ? noErr : notInitErr;
}

OSErr ISpDevices_ExtractByClass(ISpDeviceClass deviceClass, unsigned long buffersize, unsigned long *count,
	ISpDeviceReference *devices)
{
	(void) deviceClass; (void) buffersize; (void) devices;
	if (count == NULL)
		return paramErr;
	*count = 0;
	return noErr;
}

OSErr ISpDevices_Activate(unsigned long count, ISpDeviceReference *devices)
{
	return (count != 0 && devices == NULL) ? paramErr : noErr;
}

OSErr ISpDevices_Deactivate(unsigned long count, ISpDeviceReference *devices)
{
	return (count != 0 && devices == NULL) ? paramErr : noErr;
}

OSErr ISpElement_NewVirtualFromNeeds(unsigned long count, ISpNeed *needs, ISpElementReference *elements, unsigned long flags)
{
	unsigned long i;

	(void) flags;
	if (count != 0 && (needs == NULL || elements == NULL))
		return paramErr;
	for (i = 0; i < count; i++) {
		struct ISpElement *e = calloc(1, sizeof *e);

		if (e == NULL) {
			while (i > 0)
				free(elements[--i]);
			return -108;   /* memFullErr */
		}
		e->kind = needs[i].theKind;
		elements[i] = e;
	}
	return noErr;
}

OSErr ISpElement_DisposeVirtual(unsigned long count, ISpElementReference *elements)
{
	unsigned long i;

	if (count != 0 && elements == NULL)
		return paramErr;
	for (i = 0; i < count; i++) {
		free(elements[i]);
		elements[i] = NULL;
	}
	return noErr;
}

/* The state of an element with no device behind it: idle */
OSErr ISpElement_GetSimpleState(ISpElementReference element, unsigned long *state)
{
	if (element == NULL || state == NULL)
		return paramErr;
	*state = element->kind == kISpElementKind_Axis ? (unsigned long) kISpAxisMiddle : 0;
	return noErr;
}

OSErr ISpElement_Flush(ISpElementReference element)
{
	return element == NULL ? paramErr : noErr;
}

OSErr ISpElementList_New(unsigned long count, ISpElementReference *elements, ISpElementListReference *list, unsigned long flags)
{
	struct ISpElementList *l;

	(void) flags;
	if (list == NULL || (count != 0 && elements == NULL))
		return paramErr;
	l = calloc(1, sizeof *l);
	if (l == NULL)
		return -108;
	l->count = count;
	*list = l;
	return noErr;
}

OSErr ISpElementList_AddElements(ISpElementListReference list, unsigned long refCon, unsigned long count,
	ISpElementReference *elements)
{
	(void) refCon;
	if (list == NULL || (count != 0 && elements == NULL))
		return paramErr;
	list->count += count;
	return noErr;
}

OSErr ISpElementList_Dispose(ISpElementListReference list)
{
	free(list);
	return noErr;
}

/* Nothing happens to an element that no device drives, so the list has no event */
OSErr ISpElementList_GetNextEvent(ISpElementListReference list, unsigned long bufferSize, ISpElementEvent *event,
	unsigned char *wasEvent)
{
	(void) bufferSize; (void) event;
	if (list == NULL || wasEvent == NULL)
		return paramErr;
	*wasEvent = 0;
	return noErr;
}
