/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The calls of InputSprocket 1.3 (the input abstraction of Mac OS 8.6 and 9, for games) that Darling provides to PowerPC programs of the
   classic Mac OS, as the library "InputSprocketLib". Written for Darling from the InputSprocket documentation ("Inside Macintosh: Input
   Sprocket", and the InputSprocket Programmer's Guide); only the calls and constants that are implemented are declared. */
#ifndef DARLING_INPUTSPROCKET_H
#define DARLING_INPUTSPROCKET_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#pragma options align=mac68k

typedef short OSErr;
typedef struct ISpElement *ISpElementReference;
typedef struct ISpElementList *ISpElementListReference;
typedef struct ISpDevice *ISpDeviceReference;
typedef unsigned long ISpDeviceClass;
typedef unsigned long ISpElementKind;
typedef unsigned long ISpElementLabel;

/* The version of InputSprocket as a NumVersion: major revision, minor and bug fix revision (two BCD digits), stage, non-release revision */
typedef struct ISpNumVersion {
	unsigned char majorRev, minorAndBugRev, stage, nonRelRev;
} ISpNumVersion;

/* What a program needs (a button, an axis, a direction pad ...): the declaration of a virtual element */
typedef struct ISpNeed {
	unsigned char name[64];
	short iconSuiteResourceId;
	unsigned char playerNum;
	unsigned char group;
	ISpElementKind theKind;
	ISpElementLabel theLabel;
	unsigned long flags;
	unsigned long reserved1, reserved2, reserved3;
} ISpNeed;

/* The event of an element in an element list */
typedef struct ISpElementEvent {
	unsigned long when[2];
	ISpElementReference element;
	unsigned long refCon;
	unsigned long data;
} ISpElementEvent;

#pragma options align=reset

enum {
	kISpElementKind_Button = 0x6275746E,        /* 'butn' */
	kISpElementKind_DPad = 0x64706164,          /* 'dpad' */
	kISpElementKind_Axis = 0x61786973,          /* 'axis' */
	kISpElementKind_Delta = 0x646C7461,         /* 'dlta' */
	kISpElementKind_Movement = 0x6D6F7665,      /* 'move' */
	kISpElementKind_Virtual = 0x76697274        /* 'virt' */
};

enum { kISpButtonUp = 0, kISpButtonDown = 1 };
enum { kISpAxisMinimum = 0, kISpAxisMiddle = 0x7FFFFFFF, kISpAxisMaximum = 0xFFFFFFFFu };
/* The data of a direction pad: idle, then the eight directions clockwise from the left */
enum { kISpPadIdle = 0, kISpPadLeft, kISpPadUpLeft, kISpPadUp, kISpPadUpRight, kISpPadRight, kISpPadDownRight, kISpPadDown,
	kISpPadDownLeft };

/* The classes of the input devices */
enum {
	kISpDeviceClass_Mouse = 0x6D6F7573,         /* 'mous' */
	kISpDeviceClass_Keyboard = 0x6B657964       /* 'keyd' */
};

/* The labels of the needs: what an element is meant for, so that the devices can be bound to it without the user's help */
enum {
	kISpElementLabel_None = 0x6E6F6E65,         /* 'none' */
	kISpElementLabel_Axis_XAxis = 0x78617869,   /* 'xaxi' */
	kISpElementLabel_Axis_YAxis = 0x79617869,   /* 'yaxi' */
	kISpElementLabel_Pad_POV = 0x706F7668,      /* 'povh' */
	kISpElementLabel_Pad_Move = 0x6D6F7665,     /* 'move' */
	kISpElementLabel_Btn_Fire = 0x66697265,     /* 'fire' */
	kISpElementLabel_Btn_Start = 0x73747274,    /* 'strt' */
	kISpElementLabel_Btn_Quit = 0x73747274,     /* 'strt' */
	kISpElementLabel_Btn_Select = 0x6F70746E    /* 'optn' */
};

/* The flags of a need */
enum {
	kISpNeedFlag_NoMultiConfig = 0x01,
	kISpNeedFlag_Utility = 0x02,
	kISpNeedFlag_PolledOnly = 0x04,
	kISpNeedFlag_EventsOnly = 0x08,
	kISpNeedFlag_NoAutoConfig = 0x10,
	kISpNeedFlag_NoConfig = 0x20,
	kISpNeedFlag_Invisible = 0x40
};

#define kISpVersion130 0x01308000   /* 1.3 release */

ISpNumVersion ISpGetVersion(void);
OSErr ISpStartup(void);
OSErr ISpShutdown(void);
OSErr ISpInit(unsigned long count, ISpNeed *needs, ISpElementReference *elements, unsigned long appCreator,
	unsigned long subCreator, unsigned long resourceFileRefNum, short setListResourceId, unsigned long reserved);
OSErr ISpStop(void);
OSErr ISpSuspend(void);
OSErr ISpResume(void);
OSErr ISpConfigure(void *filter);
OSErr ISpDevices_ExtractByClass(ISpDeviceClass deviceClass, unsigned long buffersize, unsigned long *count,
	ISpDeviceReference *devices);
OSErr ISpDevices_Activate(unsigned long count, ISpDeviceReference *devices);
OSErr ISpDevices_Deactivate(unsigned long count, ISpDeviceReference *devices);
OSErr ISpElement_NewVirtualFromNeeds(unsigned long count, ISpNeed *needs, ISpElementReference *elements, unsigned long flags);
OSErr ISpElement_DisposeVirtual(unsigned long count, ISpElementReference *elements);
OSErr ISpElement_GetSimpleState(ISpElementReference element, unsigned long *state);
OSErr ISpElement_Flush(ISpElementReference element);
OSErr ISpElementList_New(unsigned long count, ISpElementReference *elements, ISpElementListReference *list, unsigned long flags);
OSErr ISpElementList_AddElements(ISpElementListReference list, unsigned long refCon, unsigned long count,
	ISpElementReference *elements);
OSErr ISpElementList_Dispose(ISpElementListReference list);
OSErr ISpElementList_GetNextEvent(ISpElementListReference list, unsigned long bufferSize, ISpElementEvent *event,
	unsigned char *wasEvent);

#ifdef __cplusplus
}
#endif

#endif
