/* Copyright (C) 2026 Lubos Dolezel */
/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The calls of InputSprocket 1.3 (the input abstraction of Mac OS 8.6 and 9, for games) that Darling provides to PowerPC programs of the
   classic Mac OS, as the library "InputSprocketLib". Written for Darling from the InputSprocket documentation ("Inside Macintosh: Input
   Sprocket", and the InputSprocket Programmer's Guide, and the public interface declarations); the driver calls (the ones a device
   driver makes) are not here. Callback parameters are declared as void pointers: none of them is ever called. */
#ifndef DARLING_INPUTSPROCKET_H
#define DARLING_INPUTSPROCKET_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#pragma options align=power

typedef short OSErr;
typedef int OSStatus;
typedef unsigned char ISpBoolean;
typedef unsigned long ISpDeviceIdentifier;
typedef unsigned long ISpADBDeferRef;

/* AbsoluteTime and UnsignedWide: two 32-bit words, high word first */
typedef struct ISpAbsoluteTime {
	unsigned int hi, lo;
} ISpAbsoluteTime;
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
	ISpAbsoluteTime when;
	ISpElementReference element;
	unsigned long refCon;
	unsigned long data;
} ISpElementEvent;

typedef struct ISpDeviceDefinition {
	unsigned char deviceName[64];
	ISpDeviceClass theDeviceClass;
	ISpDeviceIdentifier theDeviceIdentifier;
	unsigned long permanentID;
	unsigned long flags;
	unsigned long permanentIDExtend;
	unsigned long reserved2, reserved3;
} ISpDeviceDefinition;

typedef struct ISpElementInfo {
	ISpElementLabel theLabel;
	ISpElementKind theKind;
	unsigned char theString[64];
	unsigned long reserved1, reserved2;
} ISpElementInfo;

/* The data of a movement element */
typedef struct ISpMovementData {
	unsigned long xAxis, yAxis, direction;
} ISpMovementData;

typedef struct ISpButtonConfigurationInfo { unsigned long id; } ISpButtonConfigurationInfo;
typedef struct ISpDPadConfigurationInfo { unsigned long id; ISpBoolean fourWayPad; } ISpDPadConfigurationInfo;
typedef struct ISpAxisConfigurationInfo { ISpBoolean symetricAxis; } ISpAxisConfigurationInfo;
typedef struct ISpDeltaConfigurationInfo { unsigned long reserved1, reserved2; } ISpDeltaConfigurationInfo;
typedef struct ISpMovementConfigurationInfo { unsigned long reserved1, reserved2; } ISpMovementConfigurationInfo;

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
	kISpDeviceClass_Keyboard = 0x6B657964,      /* 'keyd' */
	kISpDeviceClass_SpeechRecognition = 0x74616C6B, /* 'talk' */
	kISpDeviceClass_Joystick = 0x6A6F7973,      /* 'joys' */
	kISpDeviceClass_Gamepad = 0x676D7064,       /* 'gmpd' */
	kISpDeviceClass_Wheel = 0x7768656C,         /* 'whel' */
	kISpDeviceClass_Pedals = 0x7065646C,        /* 'pedl' */
	kISpDeviceClass_Levers = 0x6C657672,        /* 'levr' */
	kISpDeviceClass_Tickle = 0x74636B6C,        /* 'tckl' */
	kISpDeviceClass_Unknown = 0x3F3F3F3F        /* '????' */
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
	kISpElementLabel_Btn_Select = 0x6F70746E    /* 'optn' */,
	kISpElementLabel_Axis_ZAxis = 0x7A617869 /* 'zaxi' */,
	kISpElementLabel_Axis_Rx = 0x72786178 /* 'rxax' */,
	kISpElementLabel_Axis_Ry = 0x72796178 /* 'ryax' */,
	kISpElementLabel_Axis_Rz = 0x727A6178 /* 'rzax' */,
	kISpElementLabel_Axis_RollTrim = 0x7278746D /* 'rxtm' */,
	kISpElementLabel_Axis_PitchTrim = 0x7472696D /* 'trim' */,
	kISpElementLabel_Axis_YawTrim = 0x7279746D /* 'rytm' */,
	kISpElementLabel_Axis_Gas = 0x67617370 /* 'gasp' */,
	kISpElementLabel_Axis_Brake = 0x6272616B /* 'brak' */,
	kISpElementLabel_Axis_Clutch = 0x636C7463 /* 'cltc' */,
	kISpElementLabel_Axis_Throttle = 0x74687274 /* 'thrt' */,
	kISpElementLabel_Axis_Rudder = 0x72756464 /* 'rudd' */,
	kISpElementLabel_Axis_ToeBrake = 0x746F6562 /* 'toeb' */,
	kISpElementLabel_Delta_X = 0x78646C74 /* 'xdlt' */,
	kISpElementLabel_Delta_Y = 0x79646C74 /* 'ydlt' */,
	kISpElementLabel_Delta_Z = 0x7A646C74 /* 'zdlt' */,
	kISpElementLabel_Delta_Rx = 0x7278646C /* 'rxdl' */,
	kISpElementLabel_Delta_Ry = 0x7279646C /* 'rydl' */,
	kISpElementLabel_Delta_Rz = 0x727A646C /* 'rzdl' */,
	kISpElementLabel_Delta_Cursor_X = 0x63757278 /* 'curx' */,
	kISpElementLabel_Delta_Cursor_Y = 0x63757279 /* 'cury' */,
	kISpElementLabel_Pad_POV_Horiz = 0x68706F76 /* 'hpov' */,
	kISpElementLabel_Pad_Move_Horiz = 0x686D6F76 /* 'hmov' */,
	kISpElementLabel_Btn_SecondaryFire = 0x73666972 /* 'sfir' */,
	kISpElementLabel_Btn_Jump = 0x6A756D70 /* 'jump' */,
	kISpElementLabel_Btn_StartPause = 0x70617573 /* 'paus' */,
	kISpElementLabel_Btn_SlideLeft = 0x626C6674 /* 'blft' */,
	kISpElementLabel_Btn_SlideRight = 0x62726774 /* 'brgt' */,
	kISpElementLabel_Btn_MoveForward = 0x62746D66 /* 'btmf' */,
	kISpElementLabel_Btn_MoveBackward = 0x62746D62 /* 'btmb' */,
	kISpElementLabel_Btn_TurnLeft = 0x6274746C /* 'bttl' */,
	kISpElementLabel_Btn_TurnRight = 0x62747472 /* 'bttr' */,
	kISpElementLabel_Btn_LookLeft = 0x62746C6C /* 'btll' */,
	kISpElementLabel_Btn_LookRight = 0x62746C72 /* 'btlr' */,
	kISpElementLabel_Btn_LookUp = 0x62746C75 /* 'btlu' */,
	kISpElementLabel_Btn_LookDown = 0x62746C64 /* 'btld' */,
	kISpElementLabel_Btn_Next = 0x62746E78 /* 'btnx' */,
	kISpElementLabel_Btn_Previous = 0x62747076 /* 'btpv' */,
	kISpElementLabel_Btn_SideStep = 0x73696465 /* 'side' */,
	kISpElementLabel_Btn_Run = 0x7175696B /* 'quik' */,
	kISpElementLabel_Btn_Look = 0x626C6F6B /* 'blok' */,
	kISpElementLabel_Btn_Minimum = 0x6D696E20 /* 'min ' */,
	kISpElementLabel_Btn_Decrement = 0x64656372 /* 'decr' */,
	kISpElementLabel_Btn_Center = 0x63656E74 /* 'cent' */,
	kISpElementLabel_Btn_Increment = 0x696E6372 /* 'incr' */,
	kISpElementLabel_Btn_Maximum = 0x6D617820 /* 'max ' */,
	kISpElementLabel_Btn_10Percent = 0x20313020 /* ' 10 ' */,
	kISpElementLabel_Btn_20Percent = 0x20323020 /* ' 20 ' */,
	kISpElementLabel_Btn_30Percent = 0x20333020 /* ' 30 ' */,
	kISpElementLabel_Btn_40Percent = 0x20343020 /* ' 40 ' */,
	kISpElementLabel_Btn_50Percent = 0x20353020 /* ' 50 ' */,
	kISpElementLabel_Btn_60Percent = 0x20363020 /* ' 60 ' */,
	kISpElementLabel_Btn_70Percent = 0x20373020 /* ' 70 ' */,
	kISpElementLabel_Btn_80Percent = 0x20383020 /* ' 80 ' */,
	kISpElementLabel_Btn_90Percent = 0x20393020 /* ' 90 ' */,
	kISpElementLabel_Btn_MouseOne = 0x6D6F7531 /* 'mou1' */,
	kISpElementLabel_Btn_MouseTwo = 0x6D6F7532 /* 'mou2' */,
	kISpElementLabel_Btn_MouseThree = 0x6D6F7533 /* 'mou3' */
};

/* The flags of a need */
enum {
	kISpNeedFlag_NoMultiConfig = 0x01,
	kISpNeedFlag_Utility = 0x02,
	kISpNeedFlag_PolledOnly = 0x04,
	kISpNeedFlag_EventsOnly = 0x08,
	kISpNeedFlag_NoAutoConfig = 0x10,
	kISpNeedFlag_NoConfig = 0x20,
	kISpNeedFlag_Invisible = 0x40,
	kISpNeedFlag_Axis_Asymetric = 0x20000000,
	kISpNeedFlag_Axis_AlreadyDelta = 0x40000000   /* there is a delta version of this axis need */
};

#define kISpVersion130 0x01308000   /* 1.3 release */

ISpNumVersion ISpGetVersion(void);
OSStatus ISpStartup(void);
OSStatus ISpShutdown(void);
OSStatus ISpTickle(void);
OSStatus ISpInit(unsigned long count, ISpNeed *needs, ISpElementReference *elements, unsigned long appCreator,
	unsigned long subCreator, unsigned long flags, short setListResourceId, unsigned long version);
OSStatus ISpStop(void);
OSStatus ISpSuspend(void);
OSStatus ISpResume(void);
OSStatus ISpConfigure(void *eventProc);

OSStatus ISpDevices_Extract(unsigned long bufferCount, unsigned long *count, ISpDeviceReference *devices);
OSStatus ISpDevices_ExtractByClass(ISpDeviceClass deviceClass, unsigned long bufferCount, unsigned long *count,
	ISpDeviceReference *devices);
OSStatus ISpDevices_ExtractByIdentifier(ISpDeviceIdentifier identifier, unsigned long bufferCount, unsigned long *count,
	ISpDeviceReference *devices);
OSStatus ISpDevices_Activate(unsigned long count, ISpDeviceReference *devices);
OSStatus ISpDevices_Deactivate(unsigned long count, ISpDeviceReference *devices);
OSStatus ISpDevices_ActivateClass(ISpDeviceClass deviceClass);
OSStatus ISpDevices_DeactivateClass(ISpDeviceClass deviceClass);
OSStatus ISpDevice_IsActive(ISpDeviceReference device, ISpBoolean *isActive);
OSStatus ISpDevice_GetDefinition(ISpDeviceReference device, unsigned long length, ISpDeviceDefinition *definition);
OSStatus ISpDevice_GetElementList(ISpDeviceReference device, ISpElementListReference *list);

OSStatus ISpElement_NewVirtual(unsigned long dataSize, ISpElementReference *element, unsigned long flags);
OSStatus ISpElement_NewVirtualFromNeeds(unsigned long count, ISpNeed *needs, ISpElementReference *elements,
	unsigned long flags);
OSStatus ISpElement_DisposeVirtual(unsigned long count, ISpElementReference *elements);
OSStatus ISpElement_GetInfo(ISpElementReference element, ISpElementInfo *info);
OSStatus ISpElement_GetConfigurationInfo(ISpElementReference element, unsigned long length, void *info);
OSStatus ISpElement_GetGroup(ISpElementReference element, unsigned long *group);
OSStatus ISpElement_GetDevice(ISpElementReference element, ISpDeviceReference *device);
OSStatus ISpElement_GetSimpleState(ISpElementReference element, unsigned long *state);
OSStatus ISpElement_GetComplexState(ISpElementReference element, unsigned long length, void *state);
OSStatus ISpElement_GetNextEvent(ISpElementReference element, unsigned long bufferSize, ISpElementEvent *event,
	ISpBoolean *wasEvent);
OSStatus ISpElement_Flush(ISpElementReference element);

OSStatus ISpElementList_New(unsigned long count, ISpElementReference *elements, ISpElementListReference *list,
	unsigned long flags);
OSStatus ISpElementList_Dispose(ISpElementListReference list);
OSStatus ISpGetGlobalElementList(ISpElementListReference *list);
OSStatus ISpElementList_AddElements(ISpElementListReference list, unsigned long refCon, unsigned long count,
	ISpElementReference *elements);
OSStatus ISpElementList_RemoveElements(ISpElementListReference list, unsigned long count,
	ISpElementReference *elements);
OSStatus ISpElementList_Extract(ISpElementListReference list, unsigned long bufferCount, unsigned long *count,
	ISpElementReference *elements);
OSStatus ISpElementList_ExtractByKind(ISpElementListReference list, ISpElementKind kind, unsigned long bufferCount,
	unsigned long *count, ISpElementReference *elements);
OSStatus ISpElementList_ExtractByLabel(ISpElementListReference list, ISpElementLabel label, unsigned long bufferCount,
	unsigned long *count, ISpElementReference *elements);
OSStatus ISpElementList_GetNextEvent(ISpElementListReference list, unsigned long bufferSize, ISpElementEvent *event,
	ISpBoolean *wasEvent);
OSStatus ISpElementList_Flush(ISpElementListReference list);

ISpAbsoluteTime ISpUptime(void);
OSStatus ISpTimeToMicroseconds(const ISpAbsoluteTime *time, ISpAbsoluteTime *microseconds);

/* Mac OS X has no ADB and no configuration dialog of InputSprocket: these do nothing */
OSErr ISpAllocateADBDeferBlock(ISpADBDeferRef *block);
OSErr ISpDisposeADBDeferBlock(ISpADBDeferRef block);
OSErr ISpInstallADBDefer(ISpADBDeferRef block, signed char address, void *installProc, unsigned long refCon,
	void **previousRoutine, void **previousData);
OSErr ISpRemoveADBDefer(ISpADBDeferRef block);
OSErr ISpPlotAppIconSuite(const void *rect, short align, short transform, short iconSuiteResourceId);

#ifdef __cplusplus
}
#endif

#endif
