/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef _DeviceIdentity_H_
#define _DeviceIdentity_H_

#include <stdbool.h>
#include <CoreFoundation/CFString.h>

#ifdef __BLOCKS__
#include <CoreFoundation/CFArray.h>
#include <CoreFoundation/CFDictionary.h>
#include <CoreFoundation/CFError.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

bool DeviceIdentityIsSupported(void);

#ifdef __BLOCKS__
struct __SecKey;
typedef void (^DeviceIdentityCertificateCompletion)(struct __SecKey *key,
    CFArrayRef certificates, CFErrorRef error);

void DeviceIdentityIssueClientCertificateWithCompletion(CFTypeRef request,
    CFDictionaryRef options, DeviceIdentityCertificateCompletion completion);
#endif

extern const CFStringRef kMAOptionsBAAAccessControls;
extern const CFStringRef kMAOptionsBAADeleteExistingKeysAndCerts;
extern const CFStringRef kMAOptionsBAAIgnoreExistingKeychainItems;
extern const CFStringRef kMAOptionsBAAKeychainAccessGroup;
extern const CFStringRef kMAOptionsBAAKeychainLabel;
extern const CFStringRef kMAOptionsBAANetworkTimeoutInterval;
extern const CFStringRef kMAOptionsBAAOIDAccessControls;
extern const CFStringRef kMAOptionsBAAOIDDeviceOSInformation;
extern const CFStringRef kMAOptionsBAAOIDHardwareProperties;
extern const CFStringRef kMAOptionsBAAOIDKeyUsageProperties;
extern const CFStringRef kMAOptionsBAAOIDSToInclude;
extern const CFStringRef kMAOptionsBAASCRTAttestation;
extern const CFStringRef kMAOptionsBAAValidity;
extern const CFStringRef kMAOptionsResuseExistingKey;

#ifdef __cplusplus
}
#endif

#endif
