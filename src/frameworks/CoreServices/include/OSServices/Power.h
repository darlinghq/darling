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

#ifndef _OSSERVICES_POWER_H
#define _OSSERVICES_POWER_H
#include <CoreServices/MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

// Types of activity UpdateSystemActivity can be told about (deprecated API).
enum {
	OverallAct = 0,
	UsrActivity = 1,
	NetActivity = 2,
	HDActivity = 3,
	IdleActivity = 4
};

OSErr UpdateSystemActivity(UInt8 activity);
void AutoSleepControl(Boolean enableSleep);
#if !__LP64__

#pragma options align=mac68k
typedef struct ActivityInfo {
	short ActivityType;
	unsigned long ActivityTime;
} ActivityInfo;

typedef struct BatteryInfo {
	UInt8 flags;
	UInt8 warningLevel;
	UInt8 reserved;
	UInt8 batteryLevel;
} BatteryInfo;

typedef SInt8 SoundMixerByte;

typedef struct SleepQRec SleepQRec;
typedef SleepQRec *SleepQRecPtr;
typedef struct HDQueueElement HDQueueElement;
typedef struct PMgrQueueElement PMgrQueueElement;

typedef long (*SleepQProcPtr)(long message, SleepQRecPtr qRecPtr);
typedef void (*HDSpindownProcPtr)(HDQueueElement *theElement);
typedef void (*PMgrStateChangeProcPtr)(PMgrQueueElement *theElement, long stateBits);
typedef SleepQProcPtr SleepQUPP;
typedef HDSpindownProcPtr HDSpindownUPP;
typedef PMgrStateChangeProcPtr PMgrStateChangeUPP;

struct SleepQRec {
	SleepQRecPtr sleepQLink;
	short sleepQType;
	SleepQUPP sleepQProc;
	short sleepQFlags;
};

struct HDQueueElement {
	HDQueueElement *hdQLink;
	short hdQType;
	short hdFlags;
	HDSpindownUPP hdProc;
	long hdUser;
};

struct PMgrQueueElement {
	PMgrQueueElement *pmQLink;
	short pmQType;
	short pmFlags;
	long pmNotifyBits;
	PMgrStateChangeUPP pmProc;
	long pmUser;
};

typedef struct BatteryTimeRec {
	unsigned long expectedBatteryTime;
	unsigned long minimumBatteryTime;
	unsigned long maximumBatteryTime;
	unsigned long timeUntilCharged;
} BatteryTimeRec;

typedef struct WakeupTime {
	unsigned long wakeTime;
	Boolean wakeEnabled;
	SInt8 filler;
} WakeupTime;

typedef struct StartupTime {
	unsigned long startTime;
	Boolean startEnabled;
	SInt8 filler;
} StartupTime;
#pragma options align=reset

enum {
	hasWakeupTimer = 0,
	hasSharedModemPort = 1,
	hasProcessorCycling = 2,
	mustProcessorCycle = 3,
	hasReducedSpeed = 4,
	dynamicSpeedChange = 5,
	hasSCSIDiskMode = 6,
	canGetBatteryTime = 7,
	canWakeupOnRing = 8,
	hasDimmingSupport = 9,
	hasStartupTimer = 10,
	hasChargeNotification = 11,
	hasDimSuspendSupport = 12,
	hasWakeOnNetActivity = 13,
	hasWakeOnLid = 14,
	canPowerOffPCIBus = 15,
	hasDeepSleep = 16,
	hasSleep = 17,
	supportsServerModeAPIs = 18,
	supportsUPSIntegration = 19,
	hasAggressiveIdling = 20,
	supportsIdleQueue = 21,
};

enum {
	noCalls = 1,
	noRequest = 2,
	slpQType = 16,
	sleepQType = 16,
	HDPwrQType = 0x4844,
	PMgrStateQType = 0x504d,
	batteryInstalled = 7,
	batteryCharging = 6,
	chargerConnected = 5,
	upsConnected = 4,
	upsIsPowerSource = 3,
};

enum {
	chargerConnBit = 0,
	hiChargeBit = 1,
	chargeOverFlowBit = 2,
	batteryDeadBit = 3,
	batteryLowBit = 4,
	connChangedBit = 5,
	chargerConnMask = 1 << chargerConnBit,
	hiChargeMask = 1 << hiChargeBit,
	chargeOverFlowMask = 1 << chargeOverFlowBit,
	batteryDeadMask = 1 << batteryDeadBit,
	batteryLowMask = 1 << batteryLowBit,
	connChangedMask = 1 << connChangedBit,
	modemOnBit = 0,
	ringWakeUpBit = 2,
	modemInstalledBit = 3,
	ringDetectBit = 4,
	modemOnHookBit = 5,
	modemOnMask = 1 << modemOnBit,
	ringWakeUpMask = 1 << ringWakeUpBit,
	modemInstalledMask = 1 << modemInstalledBit,
	ringDetectMask = 1 << ringDetectBit,
	modemOnHookMask = 1 << modemOnHookBit,
};

short PMSelectorCount(void);
OSErr DisableWUTime(void);
OSErr SetWUTime(long wuTime);
OSErr GetWUTime(long *wuTime, Byte *wuFlag);
OSErr BatteryStatus(Byte *status, Byte *power);
OSErr ModemStatus(Byte *status);
long GetCPUSpeed(void);
long IdleUpdate(void);
void EnableIdle(void);
void DisableIdle(void);
void SleepQInstall(SleepQRecPtr qRecPtr);
void SleepQRemove(SleepQRecPtr qRecPtr);
void AOn(void);
void AOnIgnoreModem(void);
void BOn(void);
void AOff(void);
void BOff(void);
UInt32 PMFeatures(void);
UInt8 GetSleepTimeout(void);
void SetSleepTimeout(UInt8 timeout);
UInt8 GetHardDiskTimeout(void);
void SetHardDiskTimeout(UInt8 timeout);
Boolean HardDiskPowered(void);
void SpinDownHardDisk(void);
Boolean IsSpindownDisabled(void);
void SetSpindownDisable(Boolean setDisable);
OSErr HardDiskQInstall(HDQueueElement *theElement);
OSErr HardDiskQRemove(HDQueueElement *theElement);
void GetScaledBatteryInfo(short whichBattery, BatteryInfo *theInfo);
UInt32 GetIntModemInfo(void);
void SetIntModemState(short theState);
short MaximumProcessorSpeed(void);
short MinimumProcessorSpeed(void);
short CurrentProcessorSpeed(void);
Boolean FullProcessorSpeed(void);
Boolean SetProcessorSpeed(Boolean fullSpeed);
short GetSCSIDiskModeAddress(void);
void SetSCSIDiskModeAddress(short scsiAddress);
void GetWakeupTimer(WakeupTime *theTime);
void SetWakeupTimer(WakeupTime *theTime);
Boolean IsProcessorCyclingEnabled(void);
void EnableProcessorCycling(Boolean enable);
short BatteryCount(void);
Fixed GetBatteryVoltage(short whichBattery);
void GetBatteryTimes(short whichBattery, BatteryTimeRec *theTimes);
UInt8 GetDimmingTimeout(void);
void SetDimmingTimeout(UInt8 timeout);
void DimmingControl(Boolean enableSleep);
Boolean IsDimmingControlDisabled(void);
Boolean IsAutoSlpControlDisabled(void);
OSErr PMgrStateQInstall(PMgrQueueElement *theElement);
OSErr PMgrStateQRemove(PMgrQueueElement *theElement);
OSErr DelaySystemIdle(void);
OSErr GetStartupTimer(StartupTime *theTime);
OSErr SetStartupTimer(StartupTime *theTime);
OSErr GetLastActivity(ActivityInfo *theActivity);
OSErr GetSoundMixerState(SoundMixerByte *theSoundMixerByte);
OSErr SetSoundMixerState(SoundMixerByte *theSoundMixerByte);
Boolean GetDimSuspendState(void);
void SetDimSuspendState(Boolean dimSuspendState);
SleepQUPP NewSleepQUPP(SleepQProcPtr userRoutine);
HDSpindownUPP NewHDSpindownUPP(HDSpindownProcPtr userRoutine);
PMgrStateChangeUPP NewPMgrStateChangeUPP(PMgrStateChangeProcPtr userRoutine);
void DisposeSleepQUPP(SleepQUPP userUPP);
void DisposeHDSpindownUPP(HDSpindownUPP userUPP);
void DisposePMgrStateChangeUPP(PMgrStateChangeUPP userUPP);
long InvokeSleepQUPP(long message, SleepQRecPtr qRecPtr, SleepQUPP userUPP);
void InvokeHDSpindownUPP(HDQueueElement *theElement, HDSpindownUPP userUPP);
void InvokePMgrStateChangeUPP(PMgrQueueElement *theElement, long stateBits, PMgrStateChangeUPP userUPP);
#endif

#ifdef __cplusplus
}
#endif

#endif
