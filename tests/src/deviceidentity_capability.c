// Copyright (C) 2026 Lubos Dolezel
#include <DeviceIdentity/DeviceIdentity.h>
#include <stdio.h>

int main(void)
{
    if (DeviceIdentityIsSupported() || DeviceIdentityIsSupported()) {
        fputs("DeviceIdentity unexpectedly reported support\n", stderr);
        return 1;
    }

    const struct { CFStringRef value, expected; } options[] = {
        { kMAOptionsBAAAccessControls, CFSTR("AccessControls") },
        { kMAOptionsBAADeleteExistingKeysAndCerts, CFSTR("DeleteExistingKeysAndCerts") },
        { kMAOptionsBAAIgnoreExistingKeychainItems, CFSTR("IgnoreExistingKeychainItems") },
        { kMAOptionsBAAKeychainAccessGroup, CFSTR("KeychainAccessGroup") },
        { kMAOptionsBAAKeychainLabel, CFSTR("KeychainLabel") },
        { kMAOptionsBAANetworkTimeoutInterval, CFSTR("NetworkTimeoutInterval") },
        { kMAOptionsBAAOIDAccessControls, CFSTR("1.2.840.113635.100.8.6") },
        { kMAOptionsBAAOIDDeviceOSInformation, CFSTR("1.2.840.113635.100.8.7") },
        { kMAOptionsBAAOIDHardwareProperties, CFSTR("1.2.840.113635.100.8.4") },
        { kMAOptionsBAAOIDKeyUsageProperties, CFSTR("1.2.840.113635.100.8.5") },
        { kMAOptionsBAAOIDSToInclude, CFSTR("OIDSToInclude") },
        { kMAOptionsBAASCRTAttestation, CFSTR("scrtAttestation") },
        { kMAOptionsBAAValidity, CFSTR("Validity") },
        { kMAOptionsResuseExistingKey, CFSTR("reuseExistingKey") },
    };
    for (size_t i = 0; i < sizeof(options) / sizeof(*options); ++i) {
        if (!options[i].value || CFGetTypeID(options[i].value) != CFStringGetTypeID() ||
                !CFEqual(options[i].value, options[i].expected)) {
            fprintf(stderr, "DeviceIdentity option %zu does not match\n", i);
            return 1;
        }
    }

    puts("PASS DeviceIdentity capability and 14 option constants");
    return 0;
}
