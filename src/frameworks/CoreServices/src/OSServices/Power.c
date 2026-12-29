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

#include <CarbonCore/OSUtils.h>
#include <pthread.h>

#if !__LP64__
#include <CarbonCore/MixedModeCallable.h>
#include <IOKit/ps/IOPowerSources.h>
#include <IOKit/ps/IOPSKeys.h>
#include <dlfcn.h>
#include <limits.h>
#include <string.h>
#include <sys/sysctl.h>
#endif

static pthread_mutex_t powerLock = PTHREAD_MUTEX_INITIALIZER;
static UInt32 activityTicks[IdleActivity + 1];
static Boolean autoSleepEnabled = true;

// QUIRK: UpdateSystemActivity succeeds for every documented activity type (0 to 4) and fails with
// paramErr for any other value, whatever the system's power features.
// Evidence: black-box observation on macOS 10.14.4, i386 and x86_64 (tier 2),
// vd-upstream/mac-probes/v665-sm.c.
// Test: tests/src/script_manager_variables.c
OSErr UpdateSystemActivity(UInt8 activity)
{
	if (activity > IdleActivity)
		return paramErr;
	pthread_mutex_lock(&powerLock);
	activityTicks[activity] = activityTicks[OverallAct] = TickCount();
	pthread_mutex_unlock(&powerLock);
	return noErr;
}

void AutoSleepControl(Boolean enableSleep)
{
	pthread_mutex_lock(&powerLock);
	autoSleepEnabled = enableSleep != 0;
	pthread_mutex_unlock(&powerLock);
}

#ifndef __LP64__
// The number of the last selector of the Power Manager's dispatch: 0, for a Power Manager without the calls that a program looks up
// this way before it makes them (Power.h). Mojave 10.14.4 i386 gives 0 too.
short PMSelectorCount(void)
{
	return 0;
}

// These policies are visible to the guest. Host sleep and disk power stay under host control.
// GUESS: Start with zero timeouts, disabled dimming and disk spin-down, and enabled processor idling.
static struct {
	WakeupTime wakeup;
	StartupTime startup;
	UInt8 sleepTimeout;
	UInt8 diskTimeout;
	UInt8 dimmingTimeout;
	Boolean idleEnabled;
	Boolean spindownDisabled;
	Boolean dimmingDisabled;
	Boolean dimSuspend;
	SleepQRecPtr sleepQueue;
	HDQueueElement* diskQueue;
	PMgrQueueElement* stateQueue;
} power = { .idleEnabled = true, .spindownDisabled = true, .dimmingDisabled = true };

UInt32 PMFeatures(void) { return 0; }

OSErr DisableWUTime(void)
{
	pthread_mutex_lock(&powerLock);
	power.wakeup.wakeEnabled = false;
	pthread_mutex_unlock(&powerLock);
	return noErr;
}

OSErr SetWUTime(long wuTime)
{
	WakeupTime timer = { (unsigned long) wuTime, true, 0 };
	SetWakeupTimer(&timer);
	return noErr;
}

OSErr GetWUTime(long* wuTime, Byte* wuFlag)
{
	if (!wuTime || !wuFlag) {
		if (wuTime)
			*wuTime = 0;
		if (wuFlag)
			*wuFlag = false;
		return paramErr;
	}
	WakeupTime timer;
	GetWakeupTimer(&timer);
	*wuTime = (long) timer.wakeTime;
	*wuFlag = timer.wakeEnabled;
	return noErr;
}

typedef struct PowerSources {
	CFTypeRef (*copyInfo)(void);
	CFArrayRef (*copyList)(CFTypeRef);
	CFDictionaryRef (*getDescription)(CFTypeRef, CFTypeRef);
	CFStringRef (*getProvidingType)(CFTypeRef);
} PowerSources;

static PowerSources sources;

static void loadPowerSources(void)
{
	// The PowerPC IOKit slice may lack power-source calls.
	void* iokit = dlopen("/System/Library/Frameworks/IOKit.framework/IOKit", RTLD_LAZY | RTLD_LOCAL);
	if (!iokit)
		return;
	sources.copyInfo = dlsym(iokit, "IOPSCopyPowerSourcesInfo");
	sources.copyList = dlsym(iokit, "IOPSCopyPowerSourcesList");
	sources.getDescription = dlsym(iokit, "IOPSGetPowerSourceDescription");
	sources.getProvidingType = dlsym(iokit, "IOPSGetProvidingPowerSourceType");
}

typedef struct BatterySnapshot {
	short count;
	Boolean onMains;
	Boolean charging;
	Boolean depleted;
	UInt8 level;
	SInt32 millivolts;
	SInt32 minutesToEmpty;
	SInt32 minutesToFull;
} BatterySnapshot;

static Boolean fieldEquals(CFDictionaryRef dictionary, CFStringRef key, CFTypeRef expected)
{
	CFTypeRef value = CFDictionaryGetValue(dictionary, key);
	return value && CFEqual(value, expected);
}

static SInt32 batteryNumber(CFDictionaryRef description, CFStringRef key)
{
	CFTypeRef value = CFDictionaryGetValue(description, key);
	SInt32 result;
	return value && CFGetTypeID(value) == CFNumberGetTypeID() &&
		CFNumberGetValue(value, kCFNumberSInt32Type, &result) ? result : -1;
}

static BatterySnapshot readBattery(short index)
{
	BatterySnapshot result = { .onMains = true, .minutesToEmpty = -1, .minutesToFull = -1 };
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, loadPowerSources);
	if (!sources.copyInfo || !sources.copyList || !sources.getDescription)
		return result;

	CFTypeRef snapshot = sources.copyInfo();
	if (!snapshot)
		return result;
	CFStringRef provider = sources.getProvidingType ? sources.getProvidingType(snapshot) : NULL;
	if (provider)
		result.onMains = CFEqual(provider, CFSTR(kIOPSACPowerValue));
	CFArrayRef list = sources.copyList(snapshot);
	for (CFIndex i = 0; list && i < CFArrayGetCount(list) && result.count < SHRT_MAX; ++i) {
		CFDictionaryRef description = sources.getDescription(snapshot, CFArrayGetValueAtIndex(list, i));
		if (!description || !fieldEquals(description, CFSTR(kIOPSTypeKey), CFSTR(kIOPSInternalBatteryType)) ||
			fieldEquals(description, CFSTR(kIOPSIsPresentKey), kCFBooleanFalse))
			continue;
		if (result.count++ != index)
			continue;
		result.charging = fieldEquals(description, CFSTR(kIOPSIsChargingKey), kCFBooleanTrue);
		SInt32 capacity = batteryNumber(description, CFSTR(kIOPSCurrentCapacityKey));
		SInt32 maximum = batteryNumber(description, CFSTR(kIOPSMaxCapacityKey));
		if (capacity > 0 && maximum > 0)
			result.level = capacity >= maximum ? 255 : (UInt8) ((int64_t) capacity * 255 / maximum);
		result.depleted = capacity == 0 && maximum > 0;
		result.millivolts = batteryNumber(description, CFSTR(kIOPSVoltageKey));
		result.minutesToEmpty = batteryNumber(description, CFSTR(kIOPSTimeToEmptyKey));
		result.minutesToFull = batteryNumber(description, CFSTR(kIOPSTimeToFullChargeKey));
		if (!provider && fieldEquals(description, CFSTR(kIOPSPowerSourceStateKey), CFSTR(kIOPSBatteryPowerValue)))
			result.onMains = false;
	}
	if (list)
		CFRelease(list);
	CFRelease(snapshot);
	return result;
}

OSErr BatteryStatus(Byte* status, Byte* level)
{
	if (!status || !level) {
		if (status)
			*status = 0;
		if (level)
			*level = 0;
		return paramErr;
	}
	BatterySnapshot battery = readBattery(0);
	*status = (battery.onMains ? chargerConnMask : 0) | (battery.charging ? hiChargeMask : 0) |
		(battery.depleted ? batteryDeadMask : 0);
	*level = battery.level;
	return noErr;
}

OSErr ModemStatus(Byte* status)
{
	if (!status)
		return paramErr;
	*status = 0;
	return noErr;
}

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

long IdleUpdate(void)
{
	pthread_mutex_lock(&powerLock);
	// GUESS: Report elapsed idle ticks while processor idling is enabled.
	UInt32 elapsed = power.idleEnabled ? TickCount() - activityTicks[OverallAct] : 0;
	pthread_mutex_unlock(&powerLock);
	return elapsed > LONG_MAX ? LONG_MAX : (long) elapsed;
}

void EnableIdle(void)
{
	pthread_mutex_lock(&powerLock);
	power.idleEnabled = true;
	pthread_mutex_unlock(&powerLock);
}

void DisableIdle(void)
{
	pthread_mutex_lock(&powerLock);
	power.idleEnabled = false;
	pthread_mutex_unlock(&powerLock);
}

// The records are packed. Access their link members directly so the compiler handles their alignment.
// GUESS: Duplicate insertion and removal of a missing element use the OS queue error.
#define POWER_QUEUE_OPERATIONS(name, type, queue, link, typeField, expectedType) \
static OSErr change##name(type* record, Boolean install) \
{ \
	if (!record || record->typeField != expectedType) \
		return paramErr; \
	pthread_mutex_lock(&powerLock); \
	type* previous = NULL; \
	type* entry = power.queue; \
	while (entry && entry != record) { \
		previous = entry; \
		entry = entry->link; \
	} \
	OSErr status = qErr; \
	if (install && !entry) { \
		if (previous) \
			previous->link = record; \
		else \
			power.queue = record; \
		record->link = NULL; \
		status = noErr; \
	} else if (!install && entry) { \
		if (previous) \
			previous->link = entry->link; \
		else \
			power.queue = entry->link; \
		entry->link = NULL; \
		status = noErr; \
	} \
	pthread_mutex_unlock(&powerLock); \
	return status; \
}

POWER_QUEUE_OPERATIONS(SleepQueue, SleepQRec, sleepQueue, sleepQLink, sleepQType, slpQType)
POWER_QUEUE_OPERATIONS(DiskQueue, HDQueueElement, diskQueue, hdQLink, hdQType, HDPwrQType)
POWER_QUEUE_OPERATIONS(StateQueue, PMgrQueueElement, stateQueue, pmQLink, pmQType, PMgrStateQType)

void SleepQInstall(SleepQRecPtr record) { changeSleepQueue(record, true); }
void SleepQRemove(SleepQRecPtr record) { changeSleepQueue(record, false); }
OSErr HardDiskQInstall(HDQueueElement* record) { return changeDiskQueue(record, true); }
OSErr HardDiskQRemove(HDQueueElement* record) { return changeDiskQueue(record, false); }
OSErr PMgrStateQInstall(PMgrQueueElement* record) { return changeStateQueue(record, true); }
OSErr PMgrStateQRemove(PMgrQueueElement* record) { return changeStateQueue(record, false); }

// Darling has no modem or host hard disk power control.
void AOn(void) {}
void AOnIgnoreModem(void) {}
void BOn(void) {}
void AOff(void) {}
void BOff(void) {}
Boolean HardDiskPowered(void) { return false; }
void SpinDownHardDisk(void) {}

static UInt8 readSetting(const UInt8* setting)
{
	pthread_mutex_lock(&powerLock);
	UInt8 value = *setting;
	pthread_mutex_unlock(&powerLock);
	return value;
}

static void writeSetting(UInt8* setting, UInt8 value)
{
	pthread_mutex_lock(&powerLock);
	*setting = value;
	pthread_mutex_unlock(&powerLock);
}

UInt8 GetSleepTimeout(void) { return readSetting(&power.sleepTimeout); }
void SetSleepTimeout(UInt8 value) { writeSetting(&power.sleepTimeout, value); }
UInt8 GetHardDiskTimeout(void) { return readSetting(&power.diskTimeout); }
void SetHardDiskTimeout(UInt8 value) { writeSetting(&power.diskTimeout, value); }
UInt8 GetDimmingTimeout(void) { return readSetting(&power.dimmingTimeout); }
void SetDimmingTimeout(UInt8 value) { writeSetting(&power.dimmingTimeout, value); }
Boolean IsSpindownDisabled(void) { return readSetting(&power.spindownDisabled); }
void SetSpindownDisable(Boolean disabled) { writeSetting(&power.spindownDisabled, disabled != 0); }
Boolean GetDimSuspendState(void) { return readSetting(&power.dimSuspend); }
void SetDimSuspendState(Boolean suspended) { writeSetting(&power.dimSuspend, suspended != 0); }

void GetScaledBatteryInfo(short whichBattery, BatteryInfo* theInfo)
{
	if (!theInfo)
		return;
	BatterySnapshot battery = readBattery(whichBattery);
	memset(theInfo, 0, sizeof(*theInfo));
	if (whichBattery >= 0 && whichBattery < battery.count) {
		theInfo->flags = (1 << batteryInstalled) | (battery.charging ? (1 << batteryCharging) : 0);
		theInfo->batteryLevel = battery.level;
	}
	if (battery.onMains)
		theInfo->flags |= 1 << chargerConnected;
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
	if (theTime) {
		pthread_mutex_lock(&powerLock);
		*theTime = power.wakeup;
		pthread_mutex_unlock(&powerLock);
	}
}

void SetWakeupTimer(WakeupTime* theTime)
{
	if (theTime) {
		pthread_mutex_lock(&powerLock);
		power.wakeup = (WakeupTime) { theTime->wakeTime, theTime->wakeEnabled != 0, 0 };
		pthread_mutex_unlock(&powerLock);
	}
}

Boolean IsProcessorCyclingEnabled(void) { return false; }
void EnableProcessorCycling(Boolean enable) {}
short BatteryCount(void) { return readBattery(-1).count; }
Fixed GetBatteryVoltage(short whichBattery)
{
	BatterySnapshot battery = readBattery(whichBattery);
	if (battery.millivolts <= 0)
		return 0;
	int64_t volts = (int64_t) battery.millivolts * 65536 / 1000;
	return volts <= INT32_MAX ? (Fixed) volts : 0;
}

static unsigned long batterySeconds(SInt32 minutes)
{
	return minutes >= 0 && (unsigned long) minutes < ULONG_MAX / 60 ? (unsigned long) minutes * 60 : ULONG_MAX;
}

void GetBatteryTimes(short whichBattery, BatteryTimeRec* theTimes)
{
	if (theTimes) {
		BatterySnapshot battery = readBattery(whichBattery);
		// GUESS: Use the unknown value where IOKit supplies no estimate or range.
		theTimes->expectedBatteryTime = batterySeconds(battery.minutesToEmpty);
		theTimes->minimumBatteryTime = ULONG_MAX;
		theTimes->maximumBatteryTime = ULONG_MAX;
		theTimes->timeUntilCharged = batterySeconds(battery.minutesToFull);
	}
}

void DimmingControl(Boolean enable)
{
	pthread_mutex_lock(&powerLock);
	power.dimmingDisabled = !enable;
	pthread_mutex_unlock(&powerLock);
}

Boolean IsDimmingControlDisabled(void)
{
	pthread_mutex_lock(&powerLock);
	Boolean disabled = power.dimmingDisabled;
	pthread_mutex_unlock(&powerLock);
	return disabled;
}

Boolean IsAutoSlpControlDisabled(void)
{
	pthread_mutex_lock(&powerLock);
	Boolean disabled = !autoSleepEnabled;
	pthread_mutex_unlock(&powerLock);
	return disabled;
}

OSErr DelaySystemIdle(void) { return UpdateSystemActivity(IdleActivity); }

OSErr GetStartupTimer(StartupTime* theTime)
{
	if (!theTime)
		return paramErr;
	pthread_mutex_lock(&powerLock);
	*theTime = power.startup;
	pthread_mutex_unlock(&powerLock);
	return noErr;
}

OSErr SetStartupTimer(StartupTime* theTime)
{
	if (!theTime)
		return paramErr;
	pthread_mutex_lock(&powerLock);
	power.startup = (StartupTime) { theTime->startTime, theTime->startEnabled != 0, 0 };
	pthread_mutex_unlock(&powerLock);
	return noErr;
}

OSErr GetLastActivity(ActivityInfo* activity)
{
	if (!activity)
		return paramErr;
	activity->ActivityTime = 0;
	if (activity->ActivityType < OverallAct || activity->ActivityType > IdleActivity)
		return paramErr;
	pthread_mutex_lock(&powerLock);
	activity->ActivityTime = activityTicks[activity->ActivityType];
	pthread_mutex_unlock(&powerLock);
	return noErr;
}

OSErr GetSoundMixerState(SoundMixerByte* mixer)
{
	if (!mixer)
		return paramErr;
	*mixer = 0;
	return unimpErr;
}

OSErr SetSoundMixerState(SoundMixerByte* mixer) { return mixer ? unimpErr : paramErr; }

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
