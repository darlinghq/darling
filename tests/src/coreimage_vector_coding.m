// CFLAGS: -framework Foundation -framework CoreImage
// Copyright (C) 2026 Darling developers
//
// A CIVector survives a keyed archive, alone and inside an array (a nib stores a view's content filters, and the
// filter's CIVector parameters, that way). The archive layout is not documented; its keys ("CICount", "CI_0", ...)
// are the ones in a nib that Xcode compiled for a shipping macOS app, and the other tests only use archives written
// by this implementation. A decode that finds a component missing fails instead of giving a shorter vector.
// Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, msg); failures++; } } while (0)

static id roundTrip(id object, BOOL secure) {
    NSError *error = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject: object requiringSecureCoding: secure error: &error];
    CHECK(data != nil, "the object archives");
    id result = nil;
    @try {
        if (secure) {
            NSSet *classes = [NSSet setWithObjects: [NSArray class], [CIVector class], nil];
            result = [NSKeyedUnarchiver unarchivedObjectOfClasses: classes fromData: data error: &error];
        } else {
            NSKeyedUnarchiver *unarchiver = [[NSKeyedUnarchiver alloc] initForReadingWithData: data];
            result = [unarchiver decodeObjectForKey: NSKeyedArchiveRootObjectKey];
            [unarchiver finishDecoding];
            [unarchiver release];
        }
    } @catch (NSException *exception) {
        printf("FAIL line %d: decoding raised %s\n", __LINE__, [[exception name] UTF8String]);
        failures++;
    }
    return result;
}

int main(void) {
    @autoreleasepool {
        CHECK([CIVector supportsSecureCoding], "CIVector supports secure coding");
        for (int secure = 0; secure <= 1; secure++) {
            // the vector of a crop rectangle, with the infinite height a nib stores for an unbounded crop
            CIVector *rect = [CIVector vectorWithX: 6 Y: 0 Z: 6 W: INFINITY];
            CIVector *decoded = roundTrip(rect, secure);
            CHECK([decoded isKindOfClass: [CIVector class]], "the vector decodes");
            CHECK([decoded isEqual: rect], "the decoded vector equals the archived one");
            CHECK([decoded count] == 4 && [decoded valueAtIndex: 0] == 6 && isinf([decoded valueAtIndex: 3]),
                  "the components are decoded");

            NSArray *array = roundTrip(@[rect], secure);
            CHECK([array count] == 1 && [array[0] isEqual: rect], "a vector inside an array decodes");

            CIVector *empty = [[[CIVector alloc] initWithValues: NULL count: 0] autorelease];
            decoded = roundTrip(empty, secure);
            CHECK(decoded != nil && [decoded count] == 0, "a vector without components decodes");
        }

        // a component missing from the archive fails the decode: raise the count of a real archive by one
        CIVector *two = [CIVector vectorWithX: 1 Y: 2];
        NSData *good = [NSKeyedArchiver archivedDataWithRootObject: two requiringSecureCoding: NO error: NULL];
        NSMutableDictionary *plist = [NSPropertyListSerialization propertyListWithData: good options: NSPropertyListMutableContainers format: NULL error: NULL];
        NSMutableArray *objects = plist[@"$objects"];
        for (NSUInteger i = 0; i < [objects count]; i++) {
            NSMutableDictionary *entry = objects[i];
            if ([entry isKindOfClass: [NSMutableDictionary class]] && entry[@"CICount"] != nil) {
                entry[@"CICount"] = @3;
            }
        }
        NSData *damaged = [NSPropertyListSerialization dataWithPropertyList: plist format: NSPropertyListBinaryFormat_v1_0 options: 0 error: NULL];
        NSError *error = nil;
        id result = [NSKeyedUnarchiver unarchivedObjectOfClass: [CIVector class] fromData: damaged error: &error];
        CHECK(result == nil, "an archive with a component missing does not decode");
    }
    if (failures) {
        printf("FAILED\n");
        return 1;
    }
    printf("OK\n");
    return 0;
}
