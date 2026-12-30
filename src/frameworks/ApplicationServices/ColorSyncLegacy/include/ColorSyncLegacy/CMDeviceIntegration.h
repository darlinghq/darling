/* Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef _ColorSyncLegacy_CMDeviceIntegration_H_
#define _ColorSyncLegacy_CMDeviceIntegration_H_

#include <ColorSyncLegacy/CMApplication.h>
#include <stddef.h>

#ifndef __LP64__
#ifdef __cplusplus
extern "C" {
#endif

typedef OSType CMDeviceClass;
typedef UInt32 CMDeviceID;
typedef UInt32 CMDeviceProfileID;
typedef UInt32 CMDeviceState;
enum {
	cmDeviceDBNotFoundErr = -4227,
	cmDeviceAlreadyRegistered = -4228,
	cmDeviceNotRegistered = -4229,
	cmDeviceProfilesNotFound = -4230,
	cmInternalCFErr = -4231,
	cmDeviceProfileInfoVersion1 = 0x00010000,
	cmDeviceProfileInfoVersion2 = 0x00020000,
	cmScannerDeviceClass = 'scnr', cmCameraDeviceClass = 'cmra', cmDisplayDeviceClass = 'mntr',
	cmPrinterDeviceClass = 'prtr', cmProofDeviceClass = 'pruf'
};
#pragma pack(push, 2)
typedef struct CMDeviceScope {
	CFStringRef deviceUser, deviceHost;
} CMDeviceScope, CMDeviceProfileScope;
typedef struct CMDeviceProfileInfo {
	UInt32 dataVersion;
	CMDeviceProfileID profileID;
	CMProfileLocation profileLoc;
	CFDictionaryRef profileName;
	UInt32 reserved;
} CMDeviceProfileInfo;
typedef struct CMDeviceProfileArray {
	UInt32 profileCount;
	CMDeviceProfileInfo profiles[1];
} CMDeviceProfileArray, *CMDeviceProfileArrayPtr;
#pragma pack(pop)

CMError CMSetDeviceProfiles(CMDeviceClass deviceClass, CMDeviceID deviceID, const CMDeviceProfileScope *profileScope, const CMDeviceProfileArray *deviceProfiles);
CMError CMGetDeviceProfiles(CMDeviceClass deviceClass, CMDeviceID deviceID, UInt32 *arraySize, CMDeviceProfileArray *deviceProfiles);

#ifdef __cplusplus
}
#endif
#endif
#endif
