/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* What generator/guard.py makes every member of a class call first. The layout of class metadata read here is the
 * public one of the Swift runtime (include/swift/ABI/Metadata.h of the Swift sources). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#if __APPLE__
#include <CoreFoundation/CoreFoundation.h>
#include <objc/runtime.h>
/* isa, superclass, two words of cache, data; the descriptor after the sizes. */
enum { DATA = 4, DESCRIPTION = 8 };
#else
/* Without Objective-C: kind, superclass, and the descriptor after the sizes. */
enum { DESCRIPTION = 5 };
#endif

__attribute__((visibility("hidden")))
void ask_guard(const void *self, const void *descriptor, int on_the_class, const char *what) {
    const uintptr_t *type;
#if __APPLE__
    type = on_the_class ? self : (const void *)object_getClass((id)self);
#else
    type = on_the_class ? self : *(const uintptr_t *const *)self;
#endif
    for (; type; type = (const uintptr_t *)type[1]) {
#if __APPLE__
        /* Objective-C classes in the chain have no Swift descriptor. */
        if (!(type[DATA] & 3)) {
            continue;
        }
#endif
        if ((const void *)type[DESCRIPTION] == descriptor) {
            return;
        }
    }
#if __APPLE__
    CFStringRef message = CFStringCreateWithFormat(NULL, NULL, CFSTR("%s"), what);
    extern void NSLog(CFStringRef, ...);
    NSLog(CFSTR("AppStoreKit: %@ was called on an object of another class. Darling does not know the superclasses of "
                "AppStoreKit, so the program stops here."), message);
#else
    fprintf(stderr, "AppStoreKit: %s was called on an object of another class. Darling does not know the superclasses "
                    "of AppStoreKit, so the program stops here.\n", what);
#endif
    abort();
}
