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
enum { kISpAxisMinimum = 0, kISpAxisMiddle = 0x80000000u, kISpAxisMaximum = 0xFFFFFFFFu };
enum { kISpPadIdle = 0 };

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
