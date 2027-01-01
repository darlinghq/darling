/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef __LP64__
#include "CMLegacyPrivate.h"
#include <ColorSyncLegacy/CMDeviceIntegration.h>
#include <limits.h>
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct DeviceProfiles {
	CMDeviceID device;
	CMDeviceProfileArray *profiles;
	CMProfileRef *objects;
	struct DeviceProfiles *next;
};

static pthread_mutex_t gDeviceLock = PTHREAD_MUTEX_INITIALIZER;
static struct DeviceProfiles *gDeviceProfiles;

static Boolean registeredDisplay(CMDeviceClass deviceClass, CMDeviceID device)
{
	if (deviceClass != cmDisplayDeviceClass || !device)
		return false;
	CFUUIDRef uuid = CGDisplayCreateUUIDFromDisplayID(device);
	if (!uuid)
		return false;
	Boolean found = CGDisplayGetDisplayIDFromUUID(uuid) == device;
	CFRelease(uuid);
	return found;
}

static struct DeviceProfiles **deviceSlot(CMDeviceID device)
{
	struct DeviceProfiles **link = &gDeviceProfiles;
	while (*link && (*link)->device != device)
		link = &(*link)->next;
	return link;
}

static void freeProfiles(struct DeviceProfiles *record)
{
	if (!record)
		return;
	for (UInt32 i = 0; i < record->profiles->profileCount; i++) {
		if (record->objects[i])
			CMCloseProfile(record->objects[i]);
		if (record->profiles->profiles[i].profileName)
			CFRelease(record->profiles->profiles[i].profileName);
	}
	free(record->objects);
	free(record->profiles);
	free(record);
}

CMError CMSetDeviceProfiles(CMDeviceClass deviceClass, CMDeviceID deviceID,
		const CMDeviceProfileScope *profileScope, const CMDeviceProfileArray *deviceProfiles)
{
	if (!deviceProfiles)
		return paramErr;
	// Only displays are registered by the host. There are no other device providers.
	if (!registeredDisplay(deviceClass, deviceID))
		return cmDeviceNotRegistered;
	// GUESS: the display provider has a single active scope for each display.
	if (profileScope && (profileScope->deviceHost || profileScope->deviceUser))
		return cmDeviceDBNotFoundErr;
	UInt32 count = deviceProfiles->profileCount;
	if (count > (SIZE_MAX - offsetof(CMDeviceProfileArray, profiles)) / sizeof(CMDeviceProfileInfo))
		return cmRangeOverFlow;
	size_t size = offsetof(CMDeviceProfileArray, profiles) + count * sizeof(CMDeviceProfileInfo);
	struct DeviceProfiles *record = NULL;
	if (count) {
		record = calloc(1, sizeof(*record));
		if (!record)
			return memFullErr;
		record->device = deviceID;
		record->profiles = calloc(1, size);
		record->objects = calloc(count, sizeof(*record->objects));
		if (!record->profiles || !record->objects) {
			free(record->profiles);
			free(record->objects);
			free(record);
			return memFullErr;
		}
		for (UInt32 i = 0; i < count; i++) {
			const CMDeviceProfileInfo *item = &deviceProfiles->profiles[i];
			if (item->dataVersion != cmDeviceProfileInfoVersion1 ||
				(item->profileName && CFGetTypeID(item->profileName) != CFDictionaryGetTypeID())) {
				freeProfiles(record);
				return paramErr;
			}
			CMError status = CMOpenProfile(&record->objects[i], &item->profileLoc);
			if (status != noErr) {
				freeProfiles(record);
				return status;
			}
			record->profiles->profiles[i] = *item;
			if (item->profileName)
				CFRetain(item->profileName);
			// Memory locations aren't valid after their caller releases the storage.
			if (item->profileLoc.locType != cmFileBasedProfile && item->profileLoc.locType != cmPathBasedProfile)
				record->profiles->profiles[i].profileLoc = (CMProfileLocation) { .locType = cmNoProfileBase };
			record->profiles->profileCount++;
		}
	}
	extern bool _ColorSyncSetDisplayProfile(UInt32 display, ColorSyncProfileRef profile);
	pthread_mutex_lock(&gDeviceLock);
	if (!_ColorSyncSetDisplayProfile(deviceID, record ? (ColorSyncProfileRef) record->objects[0] : NULL)) {
		pthread_mutex_unlock(&gDeviceLock);
		freeProfiles(record);
		return memFullErr;
	}
	struct DeviceProfiles **slot = deviceSlot(deviceID);
	struct DeviceProfiles *old = *slot;
	if (record) {
		record->next = old ? old->next : NULL;
		*slot = record;
	} else if (old)
		*slot = old->next;
	pthread_mutex_unlock(&gDeviceLock);
	freeProfiles(old);
	CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(),
		kColorSyncDisplayDeviceProfilesNotification, NULL, NULL, true);
	return noErr;
}

CMError CMGetDeviceProfiles(CMDeviceClass deviceClass, CMDeviceID deviceID, UInt32 *arraySize,
		CMDeviceProfileArray *deviceProfiles)
{
	if (!arraySize)
		return paramErr;
	if (!registeredDisplay(deviceClass, deviceID))
		return cmDeviceNotRegistered;
	pthread_mutex_lock(&gDeviceLock);
	struct DeviceProfiles *record = *deviceSlot(deviceID);
	if (!record) {
		pthread_mutex_unlock(&gDeviceLock);
		*arraySize = 0;
		return cmDeviceProfilesNotFound;
	}
	UInt32 needed = offsetof(CMDeviceProfileArray, profiles) +
		record->profiles->profileCount * sizeof(CMDeviceProfileInfo);
	UInt32 capacity = *arraySize;
	*arraySize = needed;
	if (deviceProfiles && capacity >= needed) {
		memcpy(deviceProfiles, record->profiles, needed);
		for (UInt32 i = 0; i < deviceProfiles->profileCount; i++)
			if (deviceProfiles->profiles[i].profileName)
				CFRetain(deviceProfiles->profiles[i].profileName);
	}
	pthread_mutex_unlock(&gDeviceLock);
	return deviceProfiles && capacity < needed ? cmRangeOverFlow : noErr;
}
#endif
