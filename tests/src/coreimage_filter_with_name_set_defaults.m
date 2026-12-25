// CFLAGS: -framework Foundation -framework CoreImage
// Copyright (C) 2026 Darling developers
//
// +[CIFilter filterWithName:setDefaults:] is public API
// (https://developer.apple.com/documentation/coreimage/cifilter/1437783-filterwithname).
// Expected values are from a real Mac, recorded in darlinghq/darling#3467 (CISepiaTone): YES applies the
// defaults, NO returns a non-nil filter with no parameter values, plain +filterWithName: matches YES,
// an unknown name gives nil. CILanczosScaleTransform stands in for CISepiaTone because Darling implements it.
// Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, msg); failures++; } } while (0)

int main(void) {
    @autoreleasepool {
        CIFilter *yes = [CIFilter filterWithName: @"CILanczosScaleTransform" setDefaults: YES];
        CHECK(yes != nil, "setDefaults YES returns a filter");
        CHECK([[yes valueForKey: kCIInputScaleKey] isEqual: @1.0], "setDefaults YES applies inputScale 1");

        CIFilter *no = [CIFilter filterWithName: @"CILanczosScaleTransform" setDefaults: NO];
        CHECK(no != nil, "setDefaults NO returns a filter");
        CHECK([no valueForKey: kCIInputScaleKey] == nil, "setDefaults NO leaves inputScale without a value");

        CIFilter *plain = [CIFilter filterWithName: @"CILanczosScaleTransform"];
        CHECK(plain != nil, "plain filterWithName: returns a filter");
        CHECK([[plain valueForKey: kCIInputScaleKey] isEqual: @1.0], "plain filterWithName: applies the defaults");

        CHECK([CIFilter filterWithName: @"CIDoesNotExistFilter" setDefaults: YES] == nil, "unknown name gives nil");
        CHECK([CIFilter filterWithName: @"CIDoesNotExistFilter" setDefaults: NO] == nil, "unknown name gives nil with NO");

        CIFilter *changed = [CIFilter filterWithName: @"CILanczosScaleTransform" setDefaults: YES];
        [changed setValue: @0.25 forKey: kCIInputScaleKey];
        CIFilter *later = [CIFilter filterWithName: @"CILanczosScaleTransform" setDefaults: YES];
        CHECK([[later valueForKey: kCIInputScaleKey] isEqual: @1.0], "a changed instance does not affect later defaults");
    }
    if (failures != 0) {
        printf("FAILED\n");
        return 1;
    }
    printf("OK\n");
    return 0;
}
