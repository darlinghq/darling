/* Copyright (C) 2026 Lubos Dolezel */

#import "operations.h"
#import <Foundation/NSError.h>
#include <errno.h>

int cryptex_mount(CryptexImage * __attribute__((ns_consumed)) image,
    CryptexAttributes *attributes, const char **mountPoint, NSError **error)
{
    (void)attributes;
    // QUIRK: the native failure controls return zero and deliver the error
    // through NSError. No mountpoint is published without authentication and
    // mounting support. Test: tests/cryptex-metadata.m.
    if (mountPoint)
        *mountPoint = NULL;
    if (error) {
        NSInteger code = image.personalizedManifest ? ENOTSUP : ENOENT;
        *error = [NSError errorWithDomain:@"com.apple.security.cryptex" code:code userInfo:nil];
    }
    return 0;
}

int cryptex_unmount(CryptexImage * __attribute__((ns_consumed)) image,
    CryptexAttributes *attributes, NSError **error)
{
    (void)image;
    (void)attributes;
    if (error)
        *error = [NSError errorWithDomain:@"com.apple.security.cryptex" code:ENOTSUP userInfo:nil];
    return ENOTSUP;
}

/* Return an immediate error until the asynchronous personalization service is implemented. */
int cryptex_personalize2(CryptexImage *image, CryptexAttributes *attributes, ...)
{
    (void)image;
    (void)attributes;
    return ENOTSUP;
}
