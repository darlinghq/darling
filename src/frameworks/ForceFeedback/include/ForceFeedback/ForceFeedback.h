/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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


#ifndef _ForceFeedback_H_
#define _ForceFeedback_H_

#include <CoreFoundation/CoreFoundation.h>
#include <CoreFoundation/CFPlugInCOM.h>
#include <MacTypes.h>
#include <IOKit/IOTypes.h>
#include <ForceFeedback/ForceFeedbackConstants.h>

enum
{
	kFFAPIMajorRev = 1,
	kFFAPIMinorAndBugRev = 0,
	kFFAPIStage = finalStage,
	kFFAPINonRelRev = 0
};

typedef struct FFCONSTANTFORCE
{
	LONG lMagnitude;
} FFCONSTANTFORCE, *PFFCONSTANTFORCE;

typedef struct FFRAMPFORCE
{
	LONG lStart;
	LONG lEnd;
} FFRAMPFORCE, *PFFRAMPFORCE;

typedef struct FFPERIODIC
{
	DWORD dwMagnitude;
	LONG lOffset;
	DWORD dwPhase;
	DWORD dwPeriod;
} FFPERIODIC, *PFFPERIODIC;

typedef struct FFCONDITION
{
	LONG lOffset;
	LONG lPositiveCoefficient;
	LONG lNegativeCoefficient;
	DWORD dwPositiveSaturation;
	DWORD dwNegativeSaturation;
	LONG lDeadBand;
} FFCONDITION, *PFFCONDITION;

typedef struct FFCUSTOMFORCE
{
	DWORD cChannels;
	DWORD dwSamplePeriod;
	DWORD cSamples;
	LPLONG rglForceData;
} FFCUSTOMFORCE, *PFFCUSTOMFORCE;

typedef struct FFENVELOPE
{
	DWORD dwSize;
	DWORD dwAttackLevel;
	DWORD dwAttackTime;
	DWORD dwFadeLevel;
	DWORD dwFadeTime;
} FFENVELOPE, *PFFENVELOPE;

typedef struct FFEFFECT
{
	DWORD dwSize;
	DWORD dwFlags;
	DWORD dwDuration;
	DWORD dwSamplePeriod;
	DWORD dwGain;
	DWORD dwTriggerButton;
	DWORD dwTriggerRepeatInterval;
	DWORD cAxes;
	LPDWORD rgdwAxes;
	LPLONG rglDirection;
	PFFENVELOPE lpEnvelope;
	DWORD cbTypeSpecificParams;
	void *lpvTypeSpecificParams;
	DWORD dwStartDelay;
} FFEFFECT, *PFFEFFECT;

typedef struct FFEFFESCAPE
{
	DWORD dwSize;
	DWORD dwCommand;
	void *lpvInBuffer;
	DWORD cbInBuffer;
	void *lpvOutBuffer;
	DWORD cbOutBuffer;
} FFEFFESCAPE, *PFFEFFESCAPE;

typedef struct FFCAPABILITIES
{
	NumVersion ffSpecVer;
	UInt32 supportedEffects;
	UInt32 emulatedEffects;
	UInt32 subType;
	UInt32 numFfAxes;
	UInt8 ffAxes[32];
	UInt32 storageCapacity;
	UInt32 playbackCapacity;
	NumVersion firmwareVer;
	NumVersion hardwareVer;
	NumVersion driverVer;
} FFCAPABILITIES, *PFFCAPABILITIES;

typedef struct __FFDHIDDEN *FFDeviceObjectReference;
typedef struct __FFEHIDDEN *FFEffectObjectReference;

void* FFCreateDevice(void);
void* FFDeviceCreateEffect(void);
void* FFDeviceEscape(void);
void* FFDeviceGetForceFeedbackCapabilities(void);
void* FFDeviceGetForceFeedbackProperty(void);
void* FFDeviceGetForceFeedbackState(void);
void* FFDeviceReleaseEffect(void);
void* FFDeviceSendForceFeedbackCommand(void);
void* FFDeviceSetCooperativeLevel(void);
void* FFDeviceSetForceFeedbackProperty(void);
void* FFEffectDownload(void);
void* FFEffectEscape(void);
void* FFEffectGetEffectStatus(void);
void* FFEffectGetParameters(void);
void* FFEffectSetParameters(void);
void* FFEffectStart(void);
void* FFEffectStop(void);
void* FFEffectUnload(void);
void* FFIsForceFeedback(void);
void* FFReleaseDevice(void);

#endif
