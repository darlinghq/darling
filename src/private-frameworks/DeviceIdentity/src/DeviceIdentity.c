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

#include <DeviceIdentity/DeviceIdentity.h>
#include <dispatch/dispatch.h>

// QUIRK: exported option spellings and values follow native macOS 26.7.3.
// Evidence: standalone black-box CFString comparison. Test: deviceidentity_capability.
const CFStringRef kMAOptionsBAAAccessControls = CFSTR("AccessControls");
const CFStringRef kMAOptionsBAADeleteExistingKeysAndCerts = CFSTR("DeleteExistingKeysAndCerts");
const CFStringRef kMAOptionsBAAIgnoreExistingKeychainItems = CFSTR("IgnoreExistingKeychainItems");
const CFStringRef kMAOptionsBAAKeychainAccessGroup = CFSTR("KeychainAccessGroup");
const CFStringRef kMAOptionsBAAKeychainLabel = CFSTR("KeychainLabel");
const CFStringRef kMAOptionsBAANetworkTimeoutInterval = CFSTR("NetworkTimeoutInterval");
const CFStringRef kMAOptionsBAAOIDAccessControls = CFSTR("1.2.840.113635.100.8.6");
const CFStringRef kMAOptionsBAAOIDDeviceOSInformation = CFSTR("1.2.840.113635.100.8.7");
const CFStringRef kMAOptionsBAAOIDHardwareProperties = CFSTR("1.2.840.113635.100.8.4");
const CFStringRef kMAOptionsBAAOIDKeyUsageProperties = CFSTR("1.2.840.113635.100.8.5");
const CFStringRef kMAOptionsBAAOIDSToInclude = CFSTR("OIDSToInclude");
const CFStringRef kMAOptionsBAASCRTAttestation = CFSTR("scrtAttestation");
const CFStringRef kMAOptionsBAAValidity = CFSTR("Validity");
const CFStringRef kMAOptionsResuseExistingKey = CFSTR("reuseExistingKey");

bool DeviceIdentityIsSupported(void)
{
    // Darling has no DeviceIdentity certificate backend. libaks provides software key storage.
    return false;
}

void DeviceIdentityIssueClientCertificateWithCompletion(CFTypeRef request,
    CFDictionaryRef options, DeviceIdentityCertificateCompletion completion)
{
    (void)request;
    (void)options;
    if (!completion)
        return;

    // Intel macOS 26.7.3 completes unsupported requests asynchronously with error -25.
    // Darling has no certificate backend and cannot issue a key or certificates.
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        CFErrorRef error = CFErrorCreate(kCFAllocatorDefault,
            CFSTR("com.apple.MobileActivation.ErrorDomain"), -25, NULL);
        completion(NULL, NULL, error);
        if (error)
            CFRelease(error);
    });
}
