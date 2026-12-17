// Copyright (C) 2026 Lubos Dolezel
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#ifdef DARLING_GUEST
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
        NSUUID *parsed = [[NSUUID alloc] initWithUUIDString:value];

#ifdef DARLING_GUEST
        if (!parsed)
            return fail("Darling guest identifier is not a UUID");
        uint8_t bytes[16];
        [parsed getUUIDBytes:bytes];
        const BOOL separate = memcmp(bytes, identity.platform_uuid, sizeof(bytes)) != 0;
        const BOOL customUUID = (bytes[6] & 0xf0) == 0x80 && (bytes[8] & 0xc0) == 0x80;
        if (!separate || !customUUID)
            return fail("Darling returned the platform UUID or an invalid custom UUID");
        puts("PASS: MobileGestalt returns a stable, distinct Darling guest UUID");
#else
        NSCharacterSet *nonHex = [[NSCharacterSet characterSetWithCharactersInString:@"0123456789ABCDEFabcdef"]
            invertedSet];
        printf("PASS: native local handles agree, length=%lu uuid=%d plain_hex=%d\n",
            (unsigned long)value.length, parsed != nil,
            [value rangeOfCharacterFromSet:nonHex].location == NSNotFound);
#endif
        [parsed release];
    }
    return 0;
}
