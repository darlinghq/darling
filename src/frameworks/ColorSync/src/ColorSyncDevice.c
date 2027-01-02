/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

#include <ColorSync/ColorSync.h>
#include <CoreFoundation/CFRuntime.h>
#include <pthread.h>
#include <stdlib.h>

// This module is built into ColorSync and has no separate bundle.
struct __ColorSyncCMM
{
	CFRuntimeBase base;
};

static const CFRuntimeClass cmmClass = { .className = "ColorSyncCMM" };
static CFTypeID cmmType;
static pthread_once_t cmmOnce = PTHREAD_ONCE_INIT;

static void registerCMM(void)
{
	cmmType = _CFRuntimeRegisterClass(&cmmClass);
}

CFTypeID ColorSyncCMMGetTypeID(void)
{
	pthread_once(&cmmOnce, registerCMM);
	return cmmType;
}

ColorSyncCMMRef ColorSyncCMMCreate(CFBundleRef bundle)
{
	// A bundle is required, as observed on macOS 27.3. Plug-in bundles are unsupported.
	(void)bundle;
	return NULL;
}

static bool isCMM(ColorSyncCMMRef cmm)
{
	return cmm && CFGetTypeID(cmm) == ColorSyncCMMGetTypeID();
}

CFBundleRef ColorSyncCMMGetBundle(ColorSyncCMMRef cmm)
{
	(void)cmm; // A built-in CMM has no plug-in bundle.
	return NULL;
}

CFStringRef ColorSyncCMMCopyCMMIdentifier(ColorSyncCMMRef cmm)
{
	// Built-in module identifier observed on macOS 27.3.
	return isCMM(cmm) ? CFRetain(CFSTR("com.apple.cmm")) : NULL;
}

CFStringRef ColorSyncCMMCopyLocalizedName(ColorSyncCMMRef cmm)
{
	// Built-in display name observed on macOS 27.3.
	return isCMM(cmm) ? CFRetain(CFSTR("Apple CMM")) : NULL;
}

void ColorSyncIterateInstalledCMMs(ColorSyncCMMIterateCallback callback, void* userInfo)
{
	if (!callback)
		return;
	ColorSyncCMMRef cmm = (ColorSyncCMMRef)_CFRuntimeCreateInstance(NULL, ColorSyncCMMGetTypeID(),
		sizeof(struct __ColorSyncCMM) - sizeof(CFRuntimeBase), NULL);
	if (cmm)
	{
		callback(cmm, userInfo);
		CFRelease(cmm);
	}
}

static pthread_mutex_t devicesLock = PTHREAD_MUTEX_INITIALIZER;
static CFMutableDictionaryRef devices;

static bool validDevice(CFStringRef deviceClass, CFUUIDRef id)
{
	return deviceClass && CFGetTypeID(deviceClass) == CFStringGetTypeID() &&
		id && CFGetTypeID(id) == CFUUIDGetTypeID() &&
		(CFEqual(deviceClass, kColorSyncCameraDeviceClass) ||
		 CFEqual(deviceClass, kColorSyncDisplayDeviceClass) ||
		 CFEqual(deviceClass, kColorSyncPrinterDeviceClass) ||
		 CFEqual(deviceClass, kColorSyncScannerDeviceClass));
}

static bool dictionary(CFTypeRef object)
{
	return object && CFGetTypeID(object) == CFDictionaryGetTypeID();
}

static CFMutableDictionaryRef classEntries(CFStringRef deviceClass)
{
	return devices ? (CFMutableDictionaryRef)CFDictionaryGetValue(devices, deviceClass) : NULL;
}

static CFMutableDictionaryRef newDictionary(void)
{
	return CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
}

bool ColorSyncRegisterDevice(CFStringRef deviceClass, CFUUIDRef id, CFDictionaryRef info)
{
	if (!validDevice(deviceClass, id) || !dictionary(info))
		return false;
	CFMutableDictionaryRef entry = CFDictionaryCreateMutableCopy(NULL, 0, info);
	if (!entry)
		return false;
	CFDictionarySetValue(entry, kColorSyncDeviceClass, deviceClass);
	CFDictionarySetValue(entry, kColorSyncDeviceID, id);
	pthread_mutex_lock(&devicesLock);
	if (!devices)
		devices = newDictionary();
	CFMutableDictionaryRef entries = classEntries(deviceClass);
	if (devices && !entries)
	{
		entries = newDictionary();
		if (entries)
		{
			CFDictionarySetValue(devices, deviceClass, entries);
			CFRelease(entries);
		}
	}
	bool registered = entries && !CFDictionaryContainsKey(entries, id);
	if (registered)
		CFDictionarySetValue(entries, id, entry);
	pthread_mutex_unlock(&devicesLock);
	CFRelease(entry);
	return registered;
}

bool ColorSyncUnregisterDevice(CFStringRef deviceClass, CFUUIDRef id)
{
	if (!validDevice(deviceClass, id))
		return false;
	pthread_mutex_lock(&devicesLock);
	CFMutableDictionaryRef entries = classEntries(deviceClass);
	bool existed = entries && CFDictionaryContainsKey(entries, id);
	if (existed)
	{
		CFDictionaryRemoveValue(entries, id);
		if (!CFDictionaryGetCount(entries))
			CFDictionaryRemoveValue(devices, deviceClass);
		if (!CFDictionaryGetCount(devices))
		{
			CFRelease(devices);
			devices = NULL;
		}
	}
	pthread_mutex_unlock(&devicesLock);
	return existed;
}

CFDictionaryRef ColorSyncDeviceCopyDeviceInfo(CFStringRef deviceClass, CFUUIDRef id)
{
	if (!validDevice(deviceClass, id))
		return NULL;
	pthread_mutex_lock(&devicesLock);
	CFMutableDictionaryRef entries = classEntries(deviceClass);
	CFDictionaryRef entry = entries ? CFDictionaryGetValue(entries, id) : NULL;
	CFDictionaryRef copy = entry ? CFDictionaryCreateCopy(NULL, entry) : NULL;
	pthread_mutex_unlock(&devicesLock);
	return copy;
}

bool ColorSyncDeviceSetCustomProfiles(CFStringRef deviceClass, CFUUIDRef id, CFDictionaryRef profiles)
{
	if (!validDevice(deviceClass, id) || (profiles && !dictionary(profiles)))
		return false;
	CFDictionaryRef copy = profiles ? CFDictionaryCreateCopy(NULL, profiles) : NULL;
	if (profiles && !copy)
		return false;
	pthread_mutex_lock(&devicesLock);
	CFMutableDictionaryRef entries = classEntries(deviceClass);
	CFMutableDictionaryRef entry = entries ? (CFMutableDictionaryRef)CFDictionaryGetValue(entries, id) : NULL;
	bool changed = entry != NULL;
	if (changed)
	{
		if (copy)
			CFDictionarySetValue(entry, kColorSyncCustomProfiles, copy);
		else
			CFDictionaryRemoveValue(entry, kColorSyncCustomProfiles);
	}
	pthread_mutex_unlock(&devicesLock);
	if (copy)
		CFRelease(copy);
	return changed;
}

static CFURLRef profileURL(CFDictionaryRef info, CFTypeRef id)
{
	CFDictionaryRef profiles = CFDictionaryGetValue(info, kColorSyncCustomProfiles);
	CFTypeRef profile = dictionary(profiles) ? CFDictionaryGetValue(profiles, id) : NULL;
	if (!profile)
	{
		profiles = CFDictionaryGetValue(info, kColorSyncFactoryProfiles);
		profile = dictionary(profiles) ? CFDictionaryGetValue(profiles, id) : NULL;
	}
	CFTypeRef url = dictionary(profile) ? CFDictionaryGetValue(profile, kColorSyncDeviceProfileURL) : profile;
	return url && CFGetTypeID(url) == CFURLGetTypeID() ? url : NULL;
}

ColorSyncProfileRef ColorSyncProfileCreateDeviceProfile(CFStringRef deviceClass, CFUUIDRef id, CFTypeRef profileID)
{
	CFDictionaryRef info = ColorSyncDeviceCopyDeviceInfo(deviceClass, id);
	if (!info)
		return NULL;
	if (!profileID)
		profileID = CFDictionaryGetValue(info, kColorSyncDeviceDefaultProfileID);
	CFURLRef url = profileID ? profileURL(info, profileID) : NULL;
	ColorSyncProfileRef profile = url ? ColorSyncProfileCreateWithURL(url, NULL) : NULL;
	CFRelease(info);
	return profile;
}

static void appendEntry(const void* key, const void* value, void* context)
{
	(void)key;
	CFDictionaryRef copy = CFDictionaryCreateCopy(NULL, value);
	if (copy)
	{
		CFArrayAppendValue(context, copy);
		CFRelease(copy);
	}
}

static void appendClass(const void* key, const void* value, void* context)
{
	(void)key;
	CFDictionaryApplyFunction(value, appendEntry, context);
}

struct Iteration
{
	CFDictionaryRef entry;
	ColorSyncDeviceProfileIterateCallback callback;
	void* userInfo;
	bool more;
};

static void iterateProfile(const void* key, const void* value, void* context)
{
	(void)value;
	struct Iteration* it = context;
	if (!it->more)
		return;
	CFURLRef url = profileURL(it->entry, key);
	if (!url)
		return;
	const void* defaultID = CFDictionaryGetValue(it->entry, kColorSyncDeviceDefaultProfileID);
	CFDictionaryRef custom = CFDictionaryGetValue(it->entry, kColorSyncCustomProfiles);
	CFMutableDictionaryRef info = CFDictionaryCreateMutableCopy(NULL, 0, it->entry);
	if (info)
	{
		CFDictionarySetValue(info, kColorSyncDeviceProfileID, key);
		CFDictionarySetValue(info, kColorSyncDeviceProfileURL, url);
		CFDictionarySetValue(info, kColorSyncDeviceProfileIsDefault,
			defaultID && CFEqual(defaultID, key) ? kCFBooleanTrue : kCFBooleanFalse);
		CFDictionarySetValue(info, kColorSyncDeviceProfileIsFactory,
			dictionary(custom) && CFDictionaryContainsKey(custom, key) ? kCFBooleanFalse : kCFBooleanTrue);
		it->more = it->callback(info, it->userInfo);
		CFRelease(info);
	}
}

static void iterateCustomProfile(const void* key, const void* value, void* context)
{
	struct Iteration* it = context;
	CFDictionaryRef factory = CFDictionaryGetValue(it->entry, kColorSyncFactoryProfiles);
	if (!dictionary(factory) || !CFDictionaryContainsKey(factory, key))
		iterateProfile(key, value, context);
}

void ColorSyncIterateDeviceProfiles(ColorSyncDeviceProfileIterateCallback callback, void* userInfo)
{
	if (!callback)
		return;
	CFMutableArrayRef snapshot = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	if (!snapshot)
		return;
	pthread_mutex_lock(&devicesLock);
	if (devices)
		CFDictionaryApplyFunction(devices, appendClass, snapshot);
	pthread_mutex_unlock(&devicesLock);
	// The callback can change the registry or start a nested iteration.
	struct Iteration it = { .callback = callback, .userInfo = userInfo, .more = true };
	CFIndex count = CFArrayGetCount(snapshot);
	for (CFIndex i = 0; it.more && i < count; i++)
	{
		it.entry = CFArrayGetValueAtIndex(snapshot, i);
		CFDictionaryRef factory = CFDictionaryGetValue(it.entry, kColorSyncFactoryProfiles);
		CFDictionaryRef custom = CFDictionaryGetValue(it.entry, kColorSyncCustomProfiles);
		if (dictionary(factory))
			CFDictionaryApplyFunction(factory, iterateProfile, &it);
		if (dictionary(custom))
			CFDictionaryApplyFunction(custom, iterateCustomProfile, &it);
	}
	CFRelease(snapshot);
}
