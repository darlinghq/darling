// Copyright (C) 2026 Lubos Dolezel
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#ifdef DARLING_GUEST
#include <CommonCrypto/CommonDigest.h>
#include <CommonCrypto/CommonHMAC.h>
#include <darling/emulation/linux_premigration/ext/for-platform-identity.h>
#endif

static int fail(const char *reason)
{
    fprintf(stderr, "FAIL: %s\n", reason);
    return 1;
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc > 2)
            return 2;
        const char *path = argc == 2 ? argv[1] : "/usr/lib/libMobileGestalt.dylib";
        void *library = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!library)
            return fail("MobileGestalt did not load");
        id (*currentDevice)(void) = dlsym(library, "MobileGestalt_get_current_device");
        NSString *(*identifier)(id) = dlsym(library, "MobileGestalt_copy_uniqueDeviceID_obj");
        if (!currentDevice || !identifier)
            return fail("missing device handle or identifier entry point");
        id first = currentDevice(), second = currentDevice();
        if (!first || !second)
            return fail("local handles unavailable");

#ifdef DARLING_GUEST
        dserver_platform_identity_t identity;
        static const uint8_t zeroUUID[16] = {0};
        if (__darling_get_platform_identity(&identity) != 0)
            return fail("Darlingserver platform identity unavailable");
        if (identifier(@42))
            return fail("unrelated device handle returned an identifier");
        if ((identity.present & DSERVER_PLATFORM_IDENTITY_HAS_PLATFORM_UUID) ||
            memcmp(identity.platform_uuid, zeroUUID, sizeof(zeroUUID)) == 0) {
            if (identifier(first) || identifier(second) || identifier(nil))
                return fail("an overridden or absent platform UUID was accepted");
            puts("PASS: MobileGestalt excludes an overridden or absent guest UUID");
            return 0;
        }
#endif

        NSString *value = identifier(first);
        if (![value isKindOfClass:[NSString class]] || !value.length ||
            ![value isEqualToString:identifier(second)] || ![value isEqualToString:identifier(nil)])
            return fail("identifier is empty, mistyped, or unstable across local handles");
        const char *encoded = value.UTF8String;
        if (!encoded || strlen(encoded) != 40 ||
            strspn(encoded, "0123456789abcdef") != 40)
            return fail("identifier does not have 40 lowercase hexadecimal bytes");

#ifdef DARLING_GUEST
        static const char domain[] = "org.darlinghq.mobilegestalt.local-device-id:v1";
        uint8_t digest[CC_SHA256_DIGEST_LENGTH];
        CCHmac(kCCHmacAlgSHA256, identity.platform_uuid, sizeof(identity.platform_uuid),
            domain, sizeof(domain) - 1, digest);
        char expected[41];
        for (size_t i = 0; i < 20; ++i)
            snprintf(expected + 2 * i, 3, "%02x", (unsigned int)digest[i]);
        if (strcmp(encoded, expected) != 0 ||
            memcmp(digest, identity.platform_uuid, sizeof(identity.platform_uuid)) == 0)
            return fail("Darling identifier differs from the scoped hexadecimal digest");
        puts("PASS: MobileGestalt returns the stable, distinct 40-hex Darling device identifier");
#else
        puts("PASS: native local handles agree on a 40-hex lowercase identifier");
#endif
    }
    return 0;
}
