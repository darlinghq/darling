/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
/* InputSprocket for the PowerPC programs of the classic Mac OS: the API a game uses to get its input without knowing the devices.
   A program declares what it needs (ISpNeed: a button, an axis, a direction pad ...), gets a virtual element for each, and reads
   their state and events; the devices feed the elements.

   The devices are the keyboard and the mouse, read through the Event Manager (GetKeys, GetGlobalMouse, Button), as programs of
   the classic Mac OS read them; there are no joysticks or gamepads. As documented, both are inactive until the program activates
   them. There is no configuration dialog (ISpConfigure returns at once); needs are bound automatically by their kind and label
   (the key tables below, GUESS: the documentation leaves the choice of the controls to the device). Input is sampled whenever the
   program calls ISpTickle or reads a state or an event, and a change since the previous sample is queued as an event of the
   element, so a press and release between two calls is not seen.

   Sources: Apple's "Inside Macintosh: Apple Game Sprockets Guide", chapter InputSprocket, and the public interface
   declarations (names, values, layouts). */
#include "InputSprocket.h"

#include <stdlib.h>
#include <string.h>

/* What the system provides (declared here: the classic Toolbox headers are not part of the ppc slice's sources) */
typedef struct { short v, h; } ISpPoint;
extern void GetKeys(unsigned char theKeys[16]);
extern void GetGlobalMouse(ISpPoint *where);
extern unsigned char Button(void);
extern int CGAssociateMouseAndMouseCursorPosition(unsigned int connected);
extern void CGGetLastMouseDelta(int *deltaX, int *deltaY);
extern unsigned int CGMainDisplayID(void);
extern unsigned long CGDisplayPixelsWide(unsigned int display);
extern unsigned long CGDisplayPixelsHigh(unsigned int display);
extern ISpAbsoluteTime UpTime(void);                          /* Driver Services */
extern ISpAbsoluteTime AbsoluteToNanoseconds(ISpAbsoluteTime time);

enum { noErr = 0, paramErr = -50, memFullErr = -108, unimpErr = -4 };
enum { kQueueLength = 32, kNoKey = -1 };

/* Virtual key codes */
enum {
	kKeyReturn = 0x24, kKeyTab = 0x30, kKeySpace = 0x31, kKeyEscape = 0x35, kKeyShift = 0x38, kKeyOption = 0x3A,
	kKeyControl = 0x3B, kKeyLeft = 0x7B, kKeyRight = 0x7C, kKeyDown = 0x7D, kKeyUp = 0x7E
};

/* The keys of the button labels (GUESS but for Quit, which the interface declarations say is escape) */
static const struct { ISpElementLabel label; int key; } buttonKeys[] = {
	{ kISpElementLabel_Btn_Fire, kKeySpace },
	{ kISpElementLabel_Btn_SecondaryFire, kKeyOption },
	{ kISpElementLabel_Btn_Jump, 0x08 /* C */ },
	{ kISpElementLabel_Btn_Quit, kKeyEscape },
	{ kISpElementLabel_Btn_StartPause, 0x23 /* P */ },
	{ kISpElementLabel_Btn_Select, kKeyReturn },
	{ kISpElementLabel_Btn_SlideLeft, 0x2B /* , */ },
	{ kISpElementLabel_Btn_SlideRight, 0x2F /* . */ },
	{ kISpElementLabel_Btn_MoveForward, kKeyUp },
	{ kISpElementLabel_Btn_MoveBackward, kKeyDown },
	{ kISpElementLabel_Btn_TurnLeft, kKeyLeft },
	{ kISpElementLabel_Btn_TurnRight, kKeyRight },
	{ kISpElementLabel_Btn_LookLeft, 0x56 /* keypad 4 */ },
	{ kISpElementLabel_Btn_LookRight, 0x58 /* keypad 6 */ },
	{ kISpElementLabel_Btn_LookUp, 0x5B /* keypad 8 */ },
	{ kISpElementLabel_Btn_LookDown, 0x54 /* keypad 2 */ },
	{ kISpElementLabel_Btn_Next, 0x1E /* ] */ },
	{ kISpElementLabel_Btn_Previous, 0x21 /* [ */ },
	{ kISpElementLabel_Btn_SideStep, kKeyTab },
	{ kISpElementLabel_Btn_Run, kKeyShift },
	{ kISpElementLabel_Btn_Look, kKeyControl },
	{ kISpElementLabel_Btn_Minimum, 0x73 /* home */ },
	{ kISpElementLabel_Btn_Maximum, 0x77 /* end */ },
	{ kISpElementLabel_Btn_Decrement, 0x1B /* - */ },
	{ kISpElementLabel_Btn_Increment, 0x18 /* = */ },
	{ kISpElementLabel_Btn_Center, 0x57 /* keypad 5 */ },
	{ kISpElementLabel_Btn_10Percent, 0x12 }, { kISpElementLabel_Btn_20Percent, 0x13 },
	{ kISpElementLabel_Btn_30Percent, 0x14 }, { kISpElementLabel_Btn_40Percent, 0x15 },
	{ kISpElementLabel_Btn_50Percent, 0x17 }, { kISpElementLabel_Btn_60Percent, 0x16 },
	{ kISpElementLabel_Btn_70Percent, 0x1A }, { kISpElementLabel_Btn_80Percent, 0x1C },
	{ kISpElementLabel_Btn_90Percent, 0x19 },
};

struct ISpDevice {
	ISpDeviceClass deviceClass;
	const char *name;
	int active;
};

/* In the order of the system's list: the mouse next to last, the keyboard last */
static struct ISpDevice devices[2] = {
	{ kISpDeviceClass_Mouse, "Mouse", 0 },
	{ kISpDeviceClass_Keyboard, "Keyboard", 0 }
};
#define MOUSE (&devices[0])
#define KEYBOARD (&devices[1])
#define DEVICES 2

struct ISpQueued {
	ISpAbsoluteTime when;
	unsigned long data, order;
};

struct ISpElement {
	ISpElementKind kind;
	ISpElementLabel label;
	unsigned long flags, group;
	unsigned char name[64];
	struct ISpDevice *device;          /* NULL for a virtual element */
	int unbound;                       /* set by ISpStop until ISpInit */
	unsigned long dataSize;
	unsigned long last;                /* the state at the previous sample */
	long pendingMotion;                      /* mouse movement not yet read (delta elements) */
	struct ISpQueued queue[kQueueLength];
	unsigned head, count;
	struct ISpElement *next;
};

struct ISpListEntry {
	ISpElementReference element;
	unsigned long refCon;
};

struct ISpElementList {
	unsigned long count, capacity;
	struct ISpListEntry *entries;
	int readOnly;
	struct ISpElementList *next;
};

static struct ISpElement *allElements;
static struct ISpElementList *allLists;
static int running = 1;                    /* the flow of data: stopped by ISpSuspend, started by ISpResume */
static unsigned long eventOrder;
static ISpPoint lastMouse;

struct ISpInput {
	unsigned char keys[16];
	int button;
	ISpPoint mouse;
	int dx, dy;                        /* movement of the mouse since the previous sample */
};

static int keyDown(const struct ISpInput *in, int code)
{
	return code != kNoKey && ((in->keys[code >> 3] >> (code & 7)) & 1);
}

static int isAsymmetric(const struct ISpElement *e)
{
	return (e->flags & kISpNeedFlag_Axis_Asymetric) || e->label == kISpElementLabel_Axis_Gas
		|| e->label == kISpElementLabel_Axis_Brake || e->label == kISpElementLabel_Axis_Clutch
		|| e->label == kISpElementLabel_Axis_Throttle || e->label == kISpElementLabel_Axis_ToeBrake;
}

static unsigned long idleState(const struct ISpElement *e)
{
	if (e->kind == kISpElementKind_Axis)
		return isAsymmetric(e) ? (unsigned long) kISpAxisMinimum : (unsigned long) kISpAxisMiddle;
	return 0;
}

static unsigned long arrowPad(const struct ISpInput *in)
{
	int h = keyDown(in, kKeyRight) - keyDown(in, kKeyLeft), v = keyDown(in, kKeyDown) - keyDown(in, kKeyUp);

	if (h < 0) return v < 0 ? kISpPadUpLeft : v > 0 ? kISpPadDownLeft : kISpPadLeft;
	if (h > 0) return v < 0 ? kISpPadUpRight : v > 0 ? kISpPadDownRight : kISpPadRight;
	return v < 0 ? kISpPadUp : v > 0 ? kISpPadDown : kISpPadIdle;
}

static unsigned long arrowAxis(const struct ISpInput *in, int horizontal)
{
	int neg = keyDown(in, horizontal ? kKeyLeft : kKeyUp), pos = keyDown(in, horizontal ? kKeyRight : kKeyDown);

	return neg == pos ? (unsigned long) kISpAxisMiddle : neg ? (unsigned long) kISpAxisMinimum : (unsigned long) kISpAxisMaximum;
}

static unsigned long keyboardState(const struct ISpElement *e, const struct ISpInput *in)
{
	size_t i;

	switch (e->kind) {
	case kISpElementKind_Button:
		for (i = 0; i < sizeof buttonKeys / sizeof *buttonKeys; i++)
			if (buttonKeys[i].label == e->label)
				return keyDown(in, buttonKeys[i].key);
		break;
	case kISpElementKind_DPad:
		if (e->label == kISpElementLabel_Pad_POV || e->label == kISpElementLabel_Pad_Move
				|| e->label == kISpElementLabel_Pad_POV_Horiz || e->label == kISpElementLabel_Pad_Move_Horiz)
			return arrowPad(in);
		break;
	case kISpElementKind_Movement:
		return arrowPad(in);       /* the direction of the movement */
	case kISpElementKind_Axis:
		if (e->label == kISpElementLabel_Axis_XAxis || e->label == kISpElementLabel_Axis_YAxis)
			return arrowAxis(in, e->label == kISpElementLabel_Axis_XAxis);
		if (e->label == kISpElementLabel_Axis_Gas || e->label == kISpElementLabel_Axis_Brake)
			return keyDown(in, e->label == kISpElementLabel_Axis_Gas ? kKeyUp : kKeyDown)
				? (unsigned long) kISpAxisMaximum : (unsigned long) kISpAxisMinimum;
		break;
	}
	return idleState(e);
}

/* The position of the pointer on the main display, from its left/top edge (minimum) to its right/bottom edge (maximum) */
static unsigned long pointerAxis(const struct ISpInput *in, int horizontal)
{
	unsigned int display = CGMainDisplayID();
	int at = horizontal ? in->mouse.h : in->mouse.v;
	unsigned long pos = at < 0 ? 0 : (unsigned long) at;
	unsigned long size = horizontal ? CGDisplayPixelsWide(display) : CGDisplayPixelsHigh(display);

	if (size < 2)
		return (unsigned long) kISpAxisMiddle;
	if (pos > size - 1)
		pos = size - 1;
	return (unsigned long) (((unsigned long long) pos * kISpAxisMaximum) / (size - 1));
}

/* QUIRK: the mouse leaves an axis need that is flagged kISpNeedFlag_Axis_AlreadyDelta to other devices, since the program reads the same
   movement through a delta need, and a mouse that fed both would move the program twice. An inference from the flag's description in the
   Universal Interfaces header (approved by the maintainer on 2026-12-28); no documentation says what a driver does with it.
   Test: tests/ppc-inputsprocket/bindings.c */
static int mouseLeavesOut(const struct ISpElement *e)
{
	return e->device == NULL && e->kind == kISpElementKind_Axis && (e->flags & kISpNeedFlag_Axis_AlreadyDelta);
}

static unsigned long mouseState(const struct ISpElement *e, const struct ISpInput *in)
{
	if (e->kind == kISpElementKind_Button && (e->label == kISpElementLabel_Btn_Fire || e->label == kISpElementLabel_Btn_MouseOne))
		return in->button ? kISpButtonDown : kISpButtonUp;
	if (e->kind == kISpElementKind_Axis && (e->label == kISpElementLabel_Axis_XAxis || e->label == kISpElementLabel_Axis_YAxis)
			&& !mouseLeavesOut(e))
		return pointerAxis(in, e->label == kISpElementLabel_Axis_XAxis);
	return idleState(e);
}

/* The mouse movement that a delta element takes, or 0. Delta data is the distance moved in inches as a Fixed ("Inside InputSprocket",
   MacTech 15.01). GUESS: a unit of pointer movement is one count of a mouse of 400 counts per inch, the resolution of the classic
   mice. X is positive to the right. */
#define MOUSE_COUNTS_PER_INCH 400
static long mouseMotion(const struct ISpElement *e, const struct ISpInput *in)
{
	if (e->label == kISpElementLabel_Delta_X || e->label == kISpElementLabel_Delta_Cursor_X)
		return (long) in->dx * 65536 / MOUSE_COUNTS_PER_INCH;
	if (e->label == kISpElementLabel_Delta_Y || e->label == kISpElementLabel_Delta_Cursor_Y)
		/* QUIRK: a Y delta is positive away from the user (up), against the screen's direction. Neither Apple's Game Sprockets Guide
		   nor the MacTech article gives a sign. Evidence: two independent programs written for Mac OS InputSprocket agree (the
		   published driver of one turns the value's sign round for its screen direction; the default, not inverted mouse look of the
		   other follows the mouse only with this sign); an inference about InputSprocket from its users. Absolute axis elements are
		   left as they were: nothing states or shows their direction. Test: tests/ppc-inputsprocket/bindings.c */
		return -(long) in->dy * 65536 / MOUSE_COUNTS_PER_INCH;
	return 0;
}

static int feeds(const struct ISpElement *e, const struct ISpDevice *d)
{
	if (!d->active)
		return 0;
	if (e->device != NULL)
		return e->device == d;
	if (e->unbound || (e->flags & kISpNeedFlag_NoAutoConfig))
		return 0;
	return !((e->flags & kISpNeedFlag_Utility) && d == MOUSE);
}

/* The state of a non-delta element: that of the first activated device that is not idle for it; with NoMultiConfig only the
   first activated device that feeds it is used (GUESS: the keyboard first) */
static unsigned long elementState(const struct ISpElement *e, const struct ISpInput *in)
{
	unsigned long idle = idleState(e), s;

	if (feeds(e, KEYBOARD)) {
		s = keyboardState(e, in);
		if (s != idle || (e->device == NULL && (e->flags & kISpNeedFlag_NoMultiConfig)))
			return s;
	}
	if (feeds(e, MOUSE) && (s = mouseState(e, in)) != idle)
		return s;
	return idle;
}

/* An activated mouse no longer moves the cursor ("Inside InputSprocket", MacTech 15.01), so it is not stopped by the edges of the
   screen. While ISpSuspend is in effect it moves the cursor again. */
static int mouseDisconnected;

static void updateCursor(void)
{
	int disconnect = MOUSE->active && running;
	int dx, dy;

	if (disconnect == mouseDisconnected)
		return;
	mouseDisconnected = disconnect;
	if (disconnect) {
		CGAssociateMouseAndMouseCursorPosition(0);
		CGGetLastMouseDelta(&dx, &dy);     /* what moved before is not reported */
		GetGlobalMouse(&lastMouse);        /* where the absolute elements continue from */
	} else
		CGAssociateMouseAndMouseCursorPosition(1);
}

/* 'at' moved by 'by', kept on a screen of 'size' pixels */
static short moved(short at, int by, unsigned long size)
{
	long to = (long) at + by;

	return to < 0 ? 0 : to >= (long) size ? (short) (size - 1) : (short) to;
}

static void sample(struct ISpInput *in)
{
	memset(in, 0, sizeof *in);
	if (KEYBOARD->active)
		GetKeys(in->keys);
	if (MOUSE->active) {
		in->button = Button() != 0;
		/* sampled only while running, so the mouse is disconnected from the cursor here */
		CGGetLastMouseDelta(&in->dx, &in->dy);
		lastMouse.h = moved(lastMouse.h, in->dx, CGDisplayPixelsWide(CGMainDisplayID()));
		lastMouse.v = moved(lastMouse.v, in->dy, CGDisplayPixelsHigh(CGMainDisplayID()));
		in->mouse = lastMouse;
	}
}

static void push(struct ISpElement *e, ISpAbsoluteTime when, unsigned long data)
{
	struct ISpQueued *q;

	if (e->flags & kISpNeedFlag_PolledOnly)
		return;
	if (e->count == kQueueLength) {          /* the oldest goes */
		e->head = (e->head + 1) % kQueueLength;
		e->count--;
	}
	q = &e->queue[(e->head + e->count++) % kQueueLength];
	q->when = when;
	q->data = data;
	q->order = ++eventOrder;
}

/* Take a sample of the input and record what changed */
static void pump(void)
{
	struct ISpInput in;
	struct ISpElement *e;
	ISpAbsoluteTime now;

	if (!running)
		return;
	sample(&in);
	now = UpTime();
	for (e = allElements; e != NULL; e = e->next) {
		if (e->kind == kISpElementKind_Delta) {
			long motion = feeds(e, MOUSE) ? mouseMotion(e, &in) : 0;

			if (motion != 0) {
				e->pendingMotion += motion;
				push(e, now, (unsigned long) motion);
			}
		} else {
			unsigned long state = elementState(e, &in);

			if (state != e->last) {
				e->last = state;
				push(e, now, state);
			}
		}
	}
}

static void pascalString(unsigned char out[64], const char *s)
{
	size_t n = strlen(s);

	out[0] = n > 63 ? 63 : (unsigned char) n;
	memcpy(out + 1, s, out[0]);
}

static struct ISpElement *newElement(struct ISpDevice *device, ISpElementKind kind, ISpElementLabel label, const char *name)
{
	struct ISpElement *e = calloc(1, sizeof *e);

	if (e == NULL)
		return NULL;
	e->device = device;
	e->kind = kind;
	e->label = label;
	e->dataSize = kind == kISpElementKind_Movement ? sizeof(ISpMovementData) : sizeof(unsigned long);
	if (name != NULL)
		pascalString(e->name, name);
	e->last = idleState(e);
	e->next = allElements;
	allElements = e;
	return e;
}

static void applyNeed(struct ISpElement *e, const ISpNeed *need)
{
	e->kind = need->theKind;
	e->label = need->theLabel;
	e->flags = need->flags;
	e->group = need->group;
	memcpy(e->name, need->name, sizeof e->name);
	e->dataSize = e->kind == kISpElementKind_Movement ? sizeof(ISpMovementData) : sizeof(unsigned long);
	e->unbound = 0;
	e->last = idleState(e);
}

static void freeElement(struct ISpElement *e)
{
	struct ISpElement **p;
	struct ISpElementList *l;

	for (p = &allElements; *p != NULL; p = &(*p)->next)
		if (*p == e) {
			*p = e->next;
			break;
		}
	for (l = allLists; l != NULL; l = l->next) {
		unsigned long i, n = 0;

		for (i = 0; i < l->count; i++)
			if (l->entries[i].element != e)
				l->entries[n++] = l->entries[i];
		l->count = n;
	}
	free(e);
}

/* ---------------------------------------------------------------- the layer */

ISpNumVersion ISpGetVersion(void)
{
	ISpNumVersion v = { 1, 0x30, 0x80, 0 };

	return v;
}

OSStatus ISpStartup(void)
{
	running = 1;
	return noErr;
}

OSStatus ISpShutdown(void)
{
	size_t i;

	for (i = 0; i < DEVICES; i++)
		devices[i].active = 0;
	running = 1;
	updateCursor();
	return noErr;
}

OSStatus ISpTickle(void)
{
	pump();
	return noErr;
}

/* The virtual elements were made by the program; what they are for is in the needs, in the same order */
OSStatus ISpInit(unsigned long count, ISpNeed *needs, ISpElementReference *elements, unsigned long appCreator,
	unsigned long subCreator, unsigned long flags, short setListResourceId, unsigned long version)
{
	unsigned long i;

	(void) appCreator; (void) subCreator; (void) flags; (void) setListResourceId; (void) version;
	if (count != 0 && (needs == NULL || elements == NULL))
		return paramErr;
	for (i = 0; i < count; i++)
		if (elements[i] != NULL && elements[i]->device == NULL)
			applyNeed(elements[i], &needs[i]);
	running = 1;
	updateCursor();
	return noErr;
}

OSStatus ISpStop(void)
{
	struct ISpElement *e;

	for (e = allElements; e != NULL; e = e->next)
		if (e->device == NULL) {
			e->unbound = 1;
			e->last = idleState(e);
			e->count = 0;
			e->pendingMotion = 0;
		}
	return noErr;
}

OSStatus ISpSuspend(void)
{
	running = 0;
	updateCursor();
	return noErr;
}

OSStatus ISpResume(void)
{
	running = 1;
	updateCursor();
	return noErr;
}

OSStatus ISpConfigure(void *eventProc)
{
	(void) eventProc;
	return noErr;
}

/* ---------------------------------------------------------------- devices */

static int isDevice(ISpDeviceReference d)
{
	return d == MOUSE || d == KEYBOARD;
}

/* GUESS: the devices' identifiers are their classes */
static OSStatus extract(ISpDeviceClass match, unsigned long bufferCount, unsigned long *count, ISpDeviceReference *buffer)
{
	unsigned long n = 0;
	size_t i;

	if (count == NULL || (bufferCount != 0 && buffer == NULL))
		return paramErr;
	for (i = 0; i < DEVICES; i++) {
		if (match != 0 && devices[i].deviceClass != match)
			continue;
		if (n < bufferCount)
			buffer[n] = &devices[i];
		n++;
	}
	*count = n;
	return noErr;
}

OSStatus ISpDevices_Extract(unsigned long bufferCount, unsigned long *count, ISpDeviceReference *buffer)
{
	return extract(0, bufferCount, count, buffer);
}

OSStatus ISpDevices_ExtractByClass(ISpDeviceClass deviceClass, unsigned long bufferCount, unsigned long *count,
	ISpDeviceReference *buffer)
{
	return extract(deviceClass != 0 ? deviceClass : kISpDeviceClass_Unknown, bufferCount, count, buffer);
}

OSStatus ISpDevices_ExtractByIdentifier(ISpDeviceIdentifier identifier, unsigned long bufferCount, unsigned long *count,
	ISpDeviceReference *buffer)
{
	return extract(identifier != 0 ? identifier : kISpDeviceClass_Unknown, bufferCount, count, buffer);
}

static void setActive(struct ISpDevice *d, int active)
{
	d->active = active;
	if (d == MOUSE)
		updateCursor();
}

static OSStatus setDevices(unsigned long count, ISpDeviceReference *list, int active)
{
	unsigned long i;

	if (count != 0 && list == NULL)
		return paramErr;
	for (i = 0; i < count; i++)
		if (!isDevice(list[i]))
			return paramErr;
	for (i = 0; i < count; i++)
		setActive(list[i], active);
	return noErr;
}

OSStatus ISpDevices_Activate(unsigned long count, ISpDeviceReference *list)
{
	return setDevices(count, list, 1);
}

OSStatus ISpDevices_Deactivate(unsigned long count, ISpDeviceReference *list)
{
	return setDevices(count, list, 0);
}

static OSStatus setClass(ISpDeviceClass deviceClass, int active)
{
	size_t i;

	for (i = 0; i < DEVICES; i++)
		if (devices[i].deviceClass == deviceClass)
			setActive(&devices[i], active);
	return noErr;
}

OSStatus ISpDevices_ActivateClass(ISpDeviceClass deviceClass)
{
	return setClass(deviceClass, 1);
}

OSStatus ISpDevices_DeactivateClass(ISpDeviceClass deviceClass)
{
	return setClass(deviceClass, 0);
}

OSStatus ISpDevice_IsActive(ISpDeviceReference device, ISpBoolean *isActive)
{
	if (!isDevice(device) || isActive == NULL)
		return paramErr;
	*isActive = device->active != 0;
	return noErr;
}

OSStatus ISpDevice_GetDefinition(ISpDeviceReference device, unsigned long length, ISpDeviceDefinition *definition)
{
	ISpDeviceDefinition d;

	if (!isDevice(device) || definition == NULL)
		return paramErr;
	memset(&d, 0, sizeof d);
	pascalString(d.deviceName, device->name);
	d.theDeviceClass = device->deviceClass;
	d.theDeviceIdentifier = device->deviceClass;
	memcpy(definition, &d, length < sizeof d ? length : sizeof d);
	return noErr;
}

/* ---------------------------------------------------------------- elements */

OSStatus ISpElement_NewVirtual(unsigned long dataSize, ISpElementReference *element, unsigned long flags)
{
	(void) flags;
	if (element == NULL)
		return paramErr;
	*element = newElement(NULL, kISpElementKind_Virtual, kISpElementLabel_None, NULL);
	if (*element == NULL)
		return memFullErr;
	(*element)->dataSize = dataSize;
	return noErr;
}

OSStatus ISpElement_NewVirtualFromNeeds(unsigned long count, ISpNeed *needs, ISpElementReference *elements, unsigned long flags)
{
	unsigned long i;

	(void) flags;
	if (count != 0 && (needs == NULL || elements == NULL))
		return paramErr;
	for (i = 0; i < count; i++) {
		struct ISpElement *e = newElement(NULL, needs[i].theKind, needs[i].theLabel, NULL);

		if (e == NULL) {
			while (i > 0)
				freeElement(elements[--i]);
			return memFullErr;
		}
		applyNeed(e, &needs[i]);
		elements[i] = e;
	}
	return noErr;
}

OSStatus ISpElement_DisposeVirtual(unsigned long count, ISpElementReference *elements)
{
	unsigned long i;

	if (count != 0 && elements == NULL)
		return paramErr;
	for (i = 0; i < count; i++) {
		if (elements[i] != NULL && elements[i]->device == NULL)
			freeElement(elements[i]);
		elements[i] = NULL;
	}
	return noErr;
}

OSStatus ISpElement_GetInfo(ISpElementReference element, ISpElementInfo *info)
{
	if (element == NULL || info == NULL)
		return paramErr;
	memset(info, 0, sizeof *info);
	info->theLabel = element->label;
	info->theKind = element->kind;
	memcpy(info->theString, element->name, sizeof info->theString);
	return noErr;
}

/* A buffer too small gets what fits and an error */
OSStatus ISpElement_GetConfigurationInfo(ISpElementReference element, unsigned long length, void *info)
{
	union {
		ISpButtonConfigurationInfo button;
		ISpDPadConfigurationInfo dpad;
		ISpAxisConfigurationInfo axis;
		ISpDeltaConfigurationInfo delta;
		ISpMovementConfigurationInfo movement;
	} c;
	size_t size;

	if (element == NULL || info == NULL)
		return paramErr;
	memset(&c, 0, sizeof c);
	switch (element->kind) {
	case kISpElementKind_Button: size = sizeof c.button; break;
	case kISpElementKind_DPad: size = sizeof c.dpad; break;
	case kISpElementKind_Axis: c.axis.symetricAxis = !isAsymmetric(element); size = sizeof c.axis; break;
	case kISpElementKind_Delta: size = sizeof c.delta; break;
	case kISpElementKind_Movement: size = sizeof c.movement; break;
	default: return paramErr;
	}
	memcpy(info, &c, length < size ? length : size);
	return length < size ? paramErr : noErr;
}

OSStatus ISpElement_GetGroup(ISpElementReference element, unsigned long *group)
{
	if (element == NULL || group == NULL)
		return paramErr;
	*group = element->group;
	return noErr;
}

/* A virtual element belongs to no device (GUESS: NULL) */
OSStatus ISpElement_GetDevice(ISpElementReference element, ISpDeviceReference *device)
{
	if (element == NULL || device == NULL)
		return paramErr;
	*device = element->device;
	return noErr;
}

/* The current value: for a delta the movement not yet read, which the read consumes */
static unsigned long readValue(struct ISpElement *e)
{
	long motion;

	pump();
	if (!running)
		return idleState(e);
	if (e->kind != kISpElementKind_Delta)
		return e->last;
	motion = e->pendingMotion;
	e->pendingMotion = 0;
	return (unsigned long) motion;
}

static void movementData(struct ISpElement *e, ISpMovementData *m)
{
	struct ISpInput in;

	memset(&in, 0, sizeof in);
	m->direction = readValue(e);
	m->xAxis = m->yAxis = (unsigned long) kISpAxisMiddle;
	if (running && feeds(e, KEYBOARD)) {
		GetKeys(in.keys);
		m->xAxis = arrowAxis(&in, 1);
		m->yAxis = arrowAxis(&in, 0);
	}
}

OSStatus ISpElement_GetSimpleState(ISpElementReference element, unsigned long *state)
{
	if (element == NULL || state == NULL)
		return paramErr;
	*state = readValue(element);
	return noErr;
}

OSStatus ISpElement_GetComplexState(ISpElementReference element, unsigned long length, void *state)
{
	if (element == NULL || state == NULL)
		return paramErr;
	if (element->kind == kISpElementKind_Movement) {
		ISpMovementData m;

		movementData(element, &m);
		memcpy(state, &m, length < sizeof m ? length : sizeof m);
	} else if (element->kind == kISpElementKind_Virtual) {
		memset(state, 0, length < element->dataSize ? length : element->dataSize);
	} else {
		unsigned long value = readValue(element);

		memcpy(state, &value, length < sizeof value ? length : sizeof value);
	}
	return noErr;
}

/* Take the oldest queued event of the element off its queue and write it out. A buffer too small for the event gets what
   fits and an error, and the event is gone, as documented. */
static OSStatus deliver(struct ISpElement *e, unsigned long refCon, unsigned long bufferSize, ISpElementEvent *event,
	ISpBoolean *wasEvent)
{
	ISpElementEvent out;
	struct ISpQueued *q = &e->queue[e->head];

	memset(&out, 0, sizeof out);
	out.when = q->when;
	out.element = e;
	out.refCon = refCon;
	out.data = q->data;
	e->head = (e->head + 1) % kQueueLength;
	e->count--;
	*wasEvent = 1;
	if (bufferSize != 0)
		memcpy(event, &out, bufferSize < sizeof out ? bufferSize : sizeof out);
	return bufferSize < sizeof out ? paramErr : noErr;
}

OSStatus ISpElement_GetNextEvent(ISpElementReference element, unsigned long bufferSize, ISpElementEvent *event,
	ISpBoolean *wasEvent)
{
	if (element == NULL || wasEvent == NULL || (bufferSize != 0 && event == NULL))
		return paramErr;
	*wasEvent = 0;
	pump();
	if (!running || element->count == 0)
		return noErr;
	return deliver(element, 0, bufferSize, event, wasEvent);
}

static void flush(struct ISpElement *e)
{
	e->count = 0;
	e->pendingMotion = 0;
}

OSStatus ISpElement_Flush(ISpElementReference element)
{
	if (element == NULL)
		return paramErr;
	pump();
	flush(element);
	return noErr;
}

/* ---------------------------------------------------------------- element lists */

static OSStatus listAdd(ISpElementListReference list, unsigned long refCon, unsigned long count, ISpElementReference *elements)
{
	unsigned long i, j;

	for (i = 0; i < count; i++)
		if (elements[i] == NULL)
			return paramErr;
	if (list->count + count > list->capacity) {
		unsigned long capacity = (list->count + count) * 2;
		struct ISpListEntry *entries = realloc(list->entries, capacity * sizeof *entries);

		if (entries == NULL)
			return memFullErr;
		list->entries = entries;
		list->capacity = capacity;
	}
	for (i = 0; i < count; i++) {
		for (j = 0; j < list->count && list->entries[j].element != elements[i]; j++)
			;
		list->entries[j].element = elements[i];
		list->entries[j].refCon = refCon;
		if (j == list->count)
			list->count++;
	}
	return noErr;
}

static struct ISpElementList *newList(void)
{
	struct ISpElementList *l = calloc(1, sizeof *l);

	if (l != NULL) {
		l->next = allLists;
		allLists = l;
	}
	return l;
}

static void freeList(struct ISpElementList *list)
{
	struct ISpElementList **p;

	for (p = &allLists; *p != NULL; p = &(*p)->next)
		if (*p == list) {
			*p = list->next;
			break;
		}
	free(list->entries);
	free(list);
}

OSStatus ISpElementList_New(unsigned long count, ISpElementReference *elements, ISpElementListReference *list, unsigned long flags)
{
	struct ISpElementList *l;
	OSStatus err = noErr;

	(void) flags;
	if (list == NULL || (count != 0 && elements == NULL))
		return paramErr;
	*list = NULL;
	l = newList();
	if (l == NULL)
		return memFullErr;
	if (count != 0)
		err = listAdd(l, 0, count, elements);
	if (err != noErr) {
		freeList(l);
		return err;
	}
	*list = l;
	return noErr;
}

OSStatus ISpElementList_Dispose(ISpElementListReference list)
{
	if (list == NULL || list->readOnly)
		return paramErr;
	freeList(list);
	return noErr;
}

OSStatus ISpElementList_AddElements(ISpElementListReference list, unsigned long refCon, unsigned long count,
	ISpElementReference *elements)
{
	if (list == NULL || list->readOnly || (count != 0 && elements == NULL))
		return paramErr;
	return listAdd(list, refCon, count, elements);
}

OSStatus ISpElementList_RemoveElements(ISpElementListReference list, unsigned long count, ISpElementReference *elements)
{
	unsigned long i, j, n = 0;

	if (list == NULL || list->readOnly || (count != 0 && elements == NULL))
		return paramErr;
	for (i = 0; i < list->count; i++) {
		for (j = 0; j < count && elements[j] != list->entries[i].element; j++)
			;
		if (j == count)
			list->entries[n++] = list->entries[i];
	}
	list->count = n;
	return noErr;
}

/* The elements of a list that have the kind and label asked for (0: any) */
static OSStatus listExtract(ISpElementListReference list, ISpElementKind kind, ISpElementLabel label, unsigned long bufferCount,
	unsigned long *count, ISpElementReference *elements)
{
	unsigned long i, n = 0;

	if (list == NULL || count == NULL || (bufferCount != 0 && elements == NULL))
		return paramErr;
	for (i = 0; i < list->count; i++) {
		struct ISpElement *e = list->entries[i].element;

		if ((kind != 0 && e->kind != kind) || (label != 0 && e->label != label))
			continue;
		if (n < bufferCount)
			elements[n] = e;
		n++;
	}
	*count = n;
	return noErr;
}

OSStatus ISpElementList_Extract(ISpElementListReference list, unsigned long bufferCount, unsigned long *count,
	ISpElementReference *elements)
{
	return listExtract(list, 0, 0, bufferCount, count, elements);
}

OSStatus ISpElementList_ExtractByKind(ISpElementListReference list, ISpElementKind kind, unsigned long bufferCount,
	unsigned long *count, ISpElementReference *elements)
{
	return listExtract(list, kind, 0, bufferCount, count, elements);
}

OSStatus ISpElementList_ExtractByLabel(ISpElementListReference list, ISpElementLabel label, unsigned long bufferCount,
	unsigned long *count, ISpElementReference *elements)
{
	return listExtract(list, 0, label, bufferCount, count, elements);
}

/* The oldest event of the elements in the list */
OSStatus ISpElementList_GetNextEvent(ISpElementListReference list, unsigned long bufferSize, ISpElementEvent *event,
	ISpBoolean *wasEvent)
{
	unsigned long i, at = 0;
	struct ISpElement *oldest = NULL;

	if (list == NULL || wasEvent == NULL || (bufferSize != 0 && event == NULL))
		return paramErr;
	*wasEvent = 0;
	pump();
	if (!running)
		return noErr;
	for (i = 0; i < list->count; i++) {
		struct ISpElement *e = list->entries[i].element;

		if (e->count != 0 && (oldest == NULL || e->queue[e->head].order < oldest->queue[oldest->head].order)) {
			oldest = e;
			at = i;
		}
	}
	if (oldest == NULL)
		return noErr;
	return deliver(oldest, list->entries[at].refCon, bufferSize, event, wasEvent);
}

OSStatus ISpElementList_Flush(ISpElementListReference list)
{
	unsigned long i;

	if (list == NULL)
		return paramErr;
	pump();
	for (i = 0; i < list->count; i++)
		flush(list->entries[i].element);
	return noErr;
}

/* ---------------------------------------------------------------- the elements of the devices */

static const struct {
	int device;                  /* index into devices[] */
	ISpElementKind kind;
	ISpElementLabel label;
	const char *name;
} deviceElements[] = {
	/* QUIRK: the mouse's elements are in the order X movement, Y movement, button, pointer position: a program may read a device's elements
	   by their place in its list. An inference from how programs written for Mac OS read them (approved by the maintainer on 2026-12-28);
	   no documentation gives an order. Test: tests/ppc-inputsprocket/bindings.c */
	{ 0, kISpElementKind_Delta, kISpElementLabel_Delta_X, "Mouse X Movement" },
	{ 0, kISpElementKind_Delta, kISpElementLabel_Delta_Y, "Mouse Y Movement" },
	{ 0, kISpElementKind_Button, kISpElementLabel_Btn_Fire, "Mouse Button" },
	{ 0, kISpElementKind_Axis, kISpElementLabel_Axis_XAxis, "Pointer X" },
	{ 0, kISpElementKind_Axis, kISpElementLabel_Axis_YAxis, "Pointer Y" },
	{ 1, kISpElementKind_DPad, kISpElementLabel_Pad_Move, "Arrow Keys" },
	{ 1, kISpElementKind_Axis, kISpElementLabel_Axis_XAxis, "Left and Right Arrows" },
	{ 1, kISpElementKind_Axis, kISpElementLabel_Axis_YAxis, "Up and Down Arrows" },
	{ 1, kISpElementKind_Button, kISpElementLabel_Btn_Fire, "Space" },
	{ 1, kISpElementKind_Button, kISpElementLabel_Btn_SecondaryFire, "Option" },
	{ 1, kISpElementKind_Button, kISpElementLabel_Btn_Jump, "C" },
	{ 1, kISpElementKind_Button, kISpElementLabel_Btn_Quit, "Escape" },
	{ 1, kISpElementKind_Button, kISpElementLabel_Btn_StartPause, "P" },
	{ 1, kISpElementKind_Button, kISpElementLabel_Btn_Select, "Return" },
};

/* The read-only lists of the devices and the global one, built at the first use */
static struct ISpElementList *deviceLists[DEVICES], *globalList;

static int buildDeviceElements(void)
{
	size_t i;

	if (globalList != NULL)
		return 1;
	for (i = 0; i < DEVICES; i++)
		if (deviceLists[i] == NULL && (deviceLists[i] = newList()) == NULL)
			return 0;
	globalList = newList();
	if (globalList == NULL)
		return 0;
	for (i = 0; i < sizeof deviceElements / sizeof *deviceElements; i++) {
		struct ISpElement *e = newElement(&devices[deviceElements[i].device], deviceElements[i].kind, deviceElements[i].label,
			deviceElements[i].name);

		if (e == NULL || listAdd(deviceLists[deviceElements[i].device], 0, 1, &e) != noErr || listAdd(globalList, 0, 1, &e) != noErr)
			return 0;
	}
	for (i = 0; i < DEVICES; i++)
		deviceLists[i]->readOnly = 1;
	globalList->readOnly = 1;
	return 1;
}

OSStatus ISpDevice_GetElementList(ISpDeviceReference device, ISpElementListReference *list)
{
	if (!isDevice(device) || list == NULL)
		return paramErr;
	if (!buildDeviceElements())
		return memFullErr;
	*list = deviceLists[device - devices];
	return noErr;
}

OSStatus ISpGetGlobalElementList(ISpElementListReference *list)
{
	if (list == NULL)
		return paramErr;
	if (!buildDeviceElements())
		return memFullErr;
	*list = globalList;
	return noErr;
}

/* ---------------------------------------------------------------- time */

ISpAbsoluteTime ISpUptime(void)
{
	return UpTime();
}

OSStatus ISpTimeToMicroseconds(const ISpAbsoluteTime *time, ISpAbsoluteTime *microseconds)
{
	ISpAbsoluteTime ns;
	unsigned long long us;

	if (time == NULL || microseconds == NULL)
		return paramErr;
	ns = AbsoluteToNanoseconds(*time);
	us = (((unsigned long long) ns.hi << 32) | ns.lo) / 1000;
	microseconds->hi = (unsigned int) (us >> 32);
	microseconds->lo = (unsigned int) us;
	return noErr;
}

/* ---------------------------------------------------------------- what Mac OS X does not have */

/* There is no ADB: a block can be had, but no service routine is installed on it */
OSErr ISpAllocateADBDeferBlock(ISpADBDeferRef *block)
{
	if (block == NULL)
		return paramErr;
	*block = 1;
	return noErr;
}

OSErr ISpDisposeADBDeferBlock(ISpADBDeferRef block)
{
	(void) block;
	return noErr;
}

OSErr ISpInstallADBDefer(ISpADBDeferRef block, signed char address, void *installProc, unsigned long refCon,
	void **previousRoutine, void **previousData)
{
	(void) block; (void) address; (void) installProc; (void) refCon; (void) previousRoutine; (void) previousData;
	return unimpErr;
}

OSErr ISpRemoveADBDefer(ISpADBDeferRef block)
{
	(void) block;
	return noErr;
}

/* The icons of the needs are for the configuration dialog, which is not there (GUESS: nothing is drawn) */
OSErr ISpPlotAppIconSuite(const void *rect, short align, short transform, short iconSuiteResourceId)
{
	(void) rect; (void) align; (void) transform; (void) iconSuiteResourceId;
	return noErr;
}
