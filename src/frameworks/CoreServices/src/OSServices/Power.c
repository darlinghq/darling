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

#include <OSServices/Power.h>
#include <CarbonCore/MacErrors.h>

#if !__LP64__
#include <CarbonCore/MixedModeCallable.h>
#include <limits.h>
#include <string.h>
#include <sys/sysctl.h>
#endif

// QUIRK: UpdateSystemActivity succeeds for every documented activity type (0 to 4) and fails with
// paramErr for any other value, whatever the system's power features. Darling has no power
// management that idle timers could feed, so a valid call only validates the activity type.
// Evidence: black-box observation on macOS 10.14.4, i386 and x86_64 (tier 2),
// vd-upstream/mac-probes/v665-sm.c.
// Test: tests/src/script_manager_variables.c
OSErr UpdateSystemActivity(UInt8 activity)
{
	return (activity <= IdleActivity) ? noErr : paramErr;
}

void AutoSleepControl(Boolean enableSleep)
{
	// Darling does not expose the guest's idle-sleep policy to the Linux host.
	(void) enableSleep;
}

#ifndef __LP64__
// The number of the last selector of the Power Manager's dispatch: 0, for a Power Manager without the calls that a program looks up
// this way before it makes them (Power.h). Mojave 10.14.4 i386 gives 0 too.
short PMSelectorCount(void)
{
	return 0;
}

// Darling has no Power Manager hardware, timers, idle policies, or device notification queues.
UInt32 PMFeatures(void) { return 0; }

OSErr DisableWUTime(void) { return unimpErr; }
OSErr SetWUTime(long wuTime) { return unimpErr; }
OSErr GetWUTime(long* wuTime, Byte* wuFlag) { return wuTime && wuFlag ? unimpErr : paramErr; }
OSErr BatteryStatus(Byte* status, Byte* power) { return status && power ? unimpErr : paramErr; }
OSErr ModemStatus(Byte* status) { return status ? unimpErr : paramErr; }

long GetCPUSpeed(void)
{
	// GUESS: Report the available sysctl clock rate in MHz, the unit of the speed selectors.
	uint64_t hz = 0;
	size_t size = sizeof(hz);
	if (sysctlbyname("hw.cpufrequency", &hz, &size, NULL, 0) != 0)
		return 0;
	if (size == sizeof(UInt32)) {
		UInt32 hz32;
		memcpy(&hz32, &hz, sizeof(hz32));
		hz = hz32;
	} else if (size != sizeof(hz)) {
		return 0;
	}
	return hz / 1000000;
}

long IdleUpdate(void) { return 0; }
void EnableIdle(void) {}
void DisableIdle(void) {}
void SleepQInstall(SleepQRecPtr qRecPtr) {}
void SleepQRemove(SleepQRecPtr qRecPtr) {}
void AOn(void) {}
void AOnIgnoreModem(void) {}
void BOn(void) {}
void AOff(void) {}
void BOff(void) {}
UInt8 GetSleepTimeout(void) { return 0; }
void SetSleepTimeout(UInt8 timeout) {}
UInt8 GetHardDiskTimeout(void) { return 0; }
void SetHardDiskTimeout(UInt8 timeout) {}
Boolean HardDiskPowered(void) { return false; }
void SpinDownHardDisk(void) {}
Boolean IsSpindownDisabled(void) { return true; }
void SetSpindownDisable(Boolean setDisable) {}

OSErr HardDiskQInstall(HDQueueElement* theElement) { return theElement ? unimpErr : paramErr; }
OSErr HardDiskQRemove(HDQueueElement* theElement) { return theElement ? unimpErr : paramErr; }

void GetScaledBatteryInfo(short whichBattery, BatteryInfo* theInfo)
{
	if (theInfo)
		memset(theInfo, 0, sizeof(*theInfo));
}

UInt32 GetIntModemInfo(void) { return 0; }
void SetIntModemState(short theState) {}

short MaximumProcessorSpeed(void)
{
	long mhz = GetCPUSpeed();
	return mhz > SHRT_MAX ? SHRT_MAX : (short) mhz;
}

short MinimumProcessorSpeed(void) { return MaximumProcessorSpeed(); }
short CurrentProcessorSpeed(void) { return MaximumProcessorSpeed(); }
Boolean FullProcessorSpeed(void) { return true; }
Boolean SetProcessorSpeed(Boolean fullSpeed) { return false; }

short GetSCSIDiskModeAddress(void) { return -1; }
void SetSCSIDiskModeAddress(short scsiAddress) {}

void GetWakeupTimer(WakeupTime* theTime)
{
	if (theTime)
		memset(theTime, 0, sizeof(*theTime));
}

void SetWakeupTimer(WakeupTime* theTime) {}
Boolean IsProcessorCyclingEnabled(void) { return false; }
void EnableProcessorCycling(Boolean enable) {}
short BatteryCount(void) { return 0; }
Fixed GetBatteryVoltage(short whichBattery) { return 0; }

void GetBatteryTimes(short whichBattery, BatteryTimeRec* theTimes)
{
	if (theTimes) {
		// GUESS: With no battery, all estimates are unknown.
		theTimes->expectedBatteryTime = ULONG_MAX;
		theTimes->minimumBatteryTime = ULONG_MAX;
		theTimes->maximumBatteryTime = ULONG_MAX;
		theTimes->timeUntilCharged = ULONG_MAX;
	}
}

UInt8 GetDimmingTimeout(void) { return 0; }
void SetDimmingTimeout(UInt8 timeout) {}
void DimmingControl(Boolean enableSleep) {}
Boolean IsDimmingControlDisabled(void) { return true; }
Boolean IsAutoSlpControlDisabled(void) { return true; }
OSErr PMgrStateQInstall(PMgrQueueElement* theElement) { return theElement ? unimpErr : paramErr; }
OSErr PMgrStateQRemove(PMgrQueueElement* theElement) { return theElement ? unimpErr : paramErr; }
OSErr DelaySystemIdle(void) { return unimpErr; }
OSErr GetStartupTimer(StartupTime* theTime) { return theTime ? unimpErr : paramErr; }
OSErr SetStartupTimer(StartupTime* theTime) { return theTime ? unimpErr : paramErr; }
OSErr GetLastActivity(ActivityInfo* theActivity) { return theActivity ? unimpErr : paramErr; }
OSErr GetSoundMixerState(SoundMixerByte* mixer) { return mixer ? unimpErr : paramErr; }
OSErr SetSoundMixerState(SoundMixerByte* mixer) { return mixer ? unimpErr : paramErr; }
Boolean GetDimSuspendState(void) { return false; }
void SetDimSuspendState(Boolean dimSuspendState) {}

SleepQUPP NewSleepQUPP(SleepQProcPtr userRoutine) { return userRoutine; }
HDSpindownUPP NewHDSpindownUPP(HDSpindownProcPtr userRoutine) { return userRoutine; }
PMgrStateChangeUPP NewPMgrStateChangeUPP(PMgrStateChangeProcPtr userRoutine) { return userRoutine; }

void DisposeSleepQUPP(SleepQUPP userUPP) {}
void DisposeHDSpindownUPP(HDSpindownUPP userUPP) {}
void DisposePMgrStateChangeUPP(PMgrStateChangeUPP userUPP) {}

long InvokeSleepQUPP(long message, SleepQRecPtr qRecPtr, SleepQUPP userUPP)
{
	return _MixedModeCallableProc(userUPP)(message, qRecPtr);
}

void InvokeHDSpindownUPP(HDQueueElement* theElement, HDSpindownUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(theElement);
}

void InvokePMgrStateChangeUPP(PMgrQueueElement* theElement, long stateBits, PMgrStateChangeUPP userUPP)
{
	_MixedModeCallableProc(userUPP)(theElement, stateBits);
}
#endif
