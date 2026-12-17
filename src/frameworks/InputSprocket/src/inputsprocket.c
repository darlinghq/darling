/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
/* InputSprocket for the PowerPC programs of the classic Mac OS: the API a game uses to get its input without knowing the devices.
   A program declares what it needs (ISpNeed: a button, an axis, a direction pad), gets a virtual element for each, and reads their
   state; the user binds the elements to the controls of the devices in a configuration dialog.

   The devices are the keyboard and the mouse, read through the Event Manager (GetKeys, GetGlobalMouse, Button), as the programs of the
   classic Mac OS read them. A device takes part once it is activated and the flow of data is running (not suspended). There is no
   configuration dialog (ISpConfigure returns at once); the elements are bound automatically by their label and kind (the rules are
   in the bind functions below). Needs the rules do not cover stay idle. The rest follows the documentation: the calls succeed as
   documented, hand out and dispose of the elements and lists, and a list reports the changes of the elements in it as events.

   Sources: "Inside Macintosh: Input Sprocket" / the Game Sprockets guide (public Apple documentation, constants and data formats),
   the InputSprocket Programmer's Guide. The version reported is 1.3, the first that programs ask for for the calls above. */
#include "InputSprocket.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

/* What the Event Manager and the display services of the system provide (declared here: the classic Toolbox headers are not
   part of the ppc slice's sources) */
typedef struct { short v, h; } ISpPoint;
extern void GetKeys(unsigned char theKeys[16]);
extern void GetGlobalMouse(ISpPoint *where);
extern unsigned char Button(void);
extern unsigned int CGMainDisplayID(void);
extern unsigned long CGDisplayPixelsWide(unsigned int display);
extern unsigned long CGDisplayPixelsHigh(unsigned int display);

/* The virtual key codes of the keys the bindings use */
enum { kKeyReturn = 0x24, kKeySpace = 0x31, kKeyEscape = 0x35, kKeyLeft = 0x7B, kKeyRight = 0x7C, kKeyDown = 0x7D, kKeyUp = 0x7E };

struct ISpElement {
	ISpElementKind kind;
	ISpElementLabel label;
	unsigned long flags;
	unsigned long lastState;   /* what the lists last reported */
};

struct ISpListEntry {
	ISpElementReference element;
	unsigned long refCon;
};

struct ISpElementList {
	unsigned long count, capacity;
	struct ISpListEntry *entries;
	unsigned long next;        /* where the next search for a change starts, so that no element starves the others */
};

struct ISpDevice {
	ISpDeviceClass deviceClass;
	int active;
};

enum { noErr = 0, paramErr = -50, notInitErr = -3, memFullErr = -108 };

static int started;
static int running = 1;   /* the flow of data: stopped by ISpSuspend, started by ISpResume */

static struct ISpDevice keyboard = { kISpDeviceClass_Keyboard, 0 };
static struct ISpDevice mouse = { kISpDeviceClass_Mouse, 0 };
static struct ISpDevice *const devices_all[] = { &keyboard, &mouse };

static unsigned long idleState(const struct ISpElement *e)
{
	return e->kind == kISpElementKind_Axis ? (unsigned long) kISpAxisMiddle : 0;
}

static int keyDown(const unsigned char *keys, int code)
{
	return (keys[code >> 3] >> (code & 7)) & 1;
}

/* The automatic binding of the keyboard (GUESS: the documentation says the devices are bound by the labels and kinds of the
   needs and leaves the choice of the controls to the device; these are the common ones): a fire button is the space bar, the
   start/quit button the escape key, the select button the return key; a direction pad of the labels "POV hat" or "move" and the
   x and y axes are the arrow keys (left/up is the minimum, right/down the maximum, no key the middle). */
static unsigned long keyboardState(const struct ISpElement *e)
{
	unsigned char keys[16];

	GetKeys(keys);
	switch (e->kind) {
	case kISpElementKind_Button:
		switch (e->label) {
		case kISpElementLabel_Btn_Fire: return keyDown(keys, kKeySpace);
		case kISpElementLabel_Btn_Start: return keyDown(keys, kKeyEscape);
		case kISpElementLabel_Btn_Select: return keyDown(keys, kKeyReturn);
		}
		break;
	case kISpElementKind_DPad:
		if (e->label == kISpElementLabel_Pad_POV || e->label == kISpElementLabel_Pad_Move) {
			int l = keyDown(keys, kKeyLeft), r = keyDown(keys, kKeyRight), u = keyDown(keys, kKeyUp), d = keyDown(keys, kKeyDown);
			int h = r - l, v = d - u;   /* v > 0: down */

			if (h < 0) return v < 0 ? kISpPadUpLeft : v > 0 ? kISpPadDownLeft : kISpPadLeft;
			if (h > 0) return v < 0 ? kISpPadUpRight : v > 0 ? kISpPadDownRight : kISpPadRight;
			return v < 0 ? kISpPadUp : v > 0 ? kISpPadDown : kISpPadIdle;
		}
		break;
	case kISpElementKind_Axis:
		if (e->label == kISpElementLabel_Axis_XAxis || e->label == kISpElementLabel_Axis_YAxis) {
			int neg = keyDown(keys, e->label == kISpElementLabel_Axis_XAxis ? kKeyLeft : kKeyUp);
			int pos = keyDown(keys, e->label == kISpElementLabel_Axis_XAxis ? kKeyRight : kKeyDown);

			return neg == pos ? (unsigned long) kISpAxisMiddle : neg ? (unsigned long) kISpAxisMinimum : (unsigned long) kISpAxisMaximum;
		}
		break;
	}
	return idleState(e);
}

/* The automatic binding of the mouse (GUESS, as above): a fire button is the mouse button; the x and y axes are the position
   of the pointer on the main display, from its left/top edge (minimum) to its right/bottom edge (maximum). */
static unsigned long mouseState(const struct ISpElement *e)
{
	if (e->kind == kISpElementKind_Button && e->label == kISpElementLabel_Btn_Fire)
		return Button() ? kISpButtonDown : kISpButtonUp;
	if (e->kind == kISpElementKind_Axis && (e->label == kISpElementLabel_Axis_XAxis || e->label == kISpElementLabel_Axis_YAxis)) {
		ISpPoint p;
		unsigned int display = CGMainDisplayID();
		unsigned long pos, size;
		int horizontal = e->label == kISpElementLabel_Axis_XAxis;

		GetGlobalMouse(&p);
		pos = horizontal ? (p.h < 0 ? 0 : (unsigned long) p.h) : (p.v < 0 ? 0 : (unsigned long) p.v);
		size = horizontal ? CGDisplayPixelsWide(display) : CGDisplayPixelsHigh(display);
		if (size < 2)
			return kISpAxisMiddle;
		if (pos > size - 1)
			pos = size - 1;
		return (unsigned long) (((unsigned long long) pos * kISpAxisMaximum) / (size - 1));
	}
	return idleState(e);
}

/* The state of an element: that of the first activated device that has a control bound to it and is not idle; idle while
   the flow of data is stopped or the need is one that asks not to be bound automatically */
static unsigned long elementState(const struct ISpElement *e)
{
	unsigned long idle = idleState(e), s;

	if (!started || !running || (e->flags & kISpNeedFlag_NoAutoConfig))
		return idle;
	if (keyboard.active && (s = keyboardState(e)) != idle)
		return s;
	if (mouse.active && (s = mouseState(e)) != idle)
		return s;
	return idle;
}

ISpNumVersion ISpGetVersion(void)
{
	ISpNumVersion v = { 1, 0x30, 0x80, 0 };

	return v;
}

OSErr ISpStartup(void)
{
	started = 1;
	running = 1;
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
	(void) needs; (void) elements; (void) appCreator; (void) subCreator; (void) resourceFileRefNum; (void) setListResourceId;
	(void) reserved;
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
	if (!started)
		return notInitErr;
	running = 0;
	return noErr;
}

OSErr ISpResume(void)
{
	if (!started)
		return notInitErr;
	running = 1;
	return noErr;
}

OSErr ISpConfigure(void *filter)
{
	(void) filter;
	return started ? noErr : notInitErr;
}

OSErr ISpDevices_ExtractByClass(ISpDeviceClass deviceClass, unsigned long buffersize, unsigned long *count,
	ISpDeviceReference *devices)
{
	unsigned long n = 0;
	size_t i;

	if (count == NULL || (buffersize != 0 && devices == NULL))
		return paramErr;
	for (i = 0; i < sizeof devices_all / sizeof *devices_all; i++) {
		if (devices_all[i]->deviceClass != deviceClass)
			continue;
		if (n < buffersize)
			devices[n] = devices_all[i];
		n++;
	}
	*count = n < buffersize ? n : buffersize;
	return noErr;
}

static int knownDevices(unsigned long count, ISpDeviceReference *devices)
{
	unsigned long i;

	for (i = 0; i < count; i++)
		if (devices[i] != &keyboard && devices[i] != &mouse)
			return 0;
	return 1;
}

OSErr ISpDevices_Activate(unsigned long count, ISpDeviceReference *devices)
{
	unsigned long i;

	if (count != 0 && devices == NULL)
		return paramErr;
	if (!knownDevices(count, devices))
		return paramErr;
	for (i = 0; i < count; i++)
		devices[i]->active = 1;
	return noErr;
}

OSErr ISpDevices_Deactivate(unsigned long count, ISpDeviceReference *devices)
{
	unsigned long i;

	if (count != 0 && devices == NULL)
		return paramErr;
	if (!knownDevices(count, devices))
		return paramErr;
	for (i = 0; i < count; i++)
		devices[i]->active = 0;
	return noErr;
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
			return memFullErr;
		}
		e->kind = needs[i].theKind;
		e->label = needs[i].theLabel;
		e->flags = needs[i].flags;
		e->lastState = idleState(e);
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

OSErr ISpElement_GetSimpleState(ISpElementReference element, unsigned long *state)
{
	if (element == NULL || state == NULL)
		return paramErr;
	*state = elementState(element);
	return noErr;
}

/* Flushing an element discards the changes that have not been reported: what the element is now is the baseline */
OSErr ISpElement_Flush(ISpElementReference element)
{
	if (element == NULL)
		return paramErr;
	element->lastState = elementState(element);
	return noErr;
}

static OSErr listAdd(ISpElementListReference list, unsigned long refCon, unsigned long count, ISpElementReference *elements)
{
	if (list->count + count > list->capacity) {
		unsigned long capacity = (list->count + count) * 2;
		struct ISpListEntry *entries = realloc(list->entries, capacity * sizeof *entries);

		if (entries == NULL)
			return memFullErr;
		list->entries = entries;
		list->capacity = capacity;
	}
	while (count-- > 0) {
		list->entries[list->count].element = *elements++;
		list->entries[list->count].refCon = refCon;
		list->count++;
	}
	return noErr;
}

OSErr ISpElementList_New(unsigned long count, ISpElementReference *elements, ISpElementListReference *list, unsigned long flags)
{
	struct ISpElementList *l;

	(void) flags;
	if (list == NULL || (count != 0 && elements == NULL))
		return paramErr;
	l = calloc(1, sizeof *l);
	if (l == NULL)
		return memFullErr;
	if (count != 0 && listAdd(l, 0, count, elements) != noErr) {
		free(l);
		return memFullErr;
	}
	*list = l;
	return noErr;
}

OSErr ISpElementList_AddElements(ISpElementListReference list, unsigned long refCon, unsigned long count,
	ISpElementReference *elements)
{
	if (list == NULL || (count != 0 && elements == NULL))
		return paramErr;
	return listAdd(list, refCon, count, elements);
}

OSErr ISpElementList_Dispose(ISpElementListReference list)
{
	if (list != NULL)
		free(list->entries);
	free(list);
	return noErr;
}

/* The next element of the list whose state differs from what was last reported, if any, with its new state */
OSErr ISpElementList_GetNextEvent(ISpElementListReference list, unsigned long bufferSize, ISpElementEvent *event,
	unsigned char *wasEvent)
{
	unsigned long i;

	if (list == NULL || wasEvent == NULL || (bufferSize != 0 && event == NULL))
		return paramErr;
	*wasEvent = 0;
	if (!started || !running)
		return noErr;
	for (i = 0; i < list->count; i++) {
		unsigned long at = (list->next + i) % list->count;
		struct ISpElement *e = list->entries[at].element;
		unsigned long state = elementState(e);

		if (state == e->lastState)
			continue;
		e->lastState = state;
		list->next = (at + 1) % list->count;
		if (bufferSize >= sizeof *event) {
			struct timespec ts;
			unsigned long long us;

			clock_gettime(CLOCK_REALTIME, &ts);
			us = (unsigned long long) ts.tv_sec * 1000000ull + ts.tv_nsec / 1000;
			event->when[0] = (unsigned long) (us >> 32);
			event->when[1] = (unsigned long) us;
			event->element = e;
			event->refCon = list->entries[at].refCon;
			event->data = state;
		}
		*wasEvent = 1;
		return noErr;
	}
	return noErr;
}
