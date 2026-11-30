// CFLAGS: -framework Foundation -framework CoreImage
// Copyright (C) 2026 Darling developers
//
// A keyed archive that holds a CICrop filter decodes, with its crop rectangle. Xcode archives a view's content
// filters (an NSBox in GoPro Player's export settings nib has one) as an array holding the filter, and a filter that
// decodes to nil makes the whole array, and the nib it is in, fail to decode. Sources:
// https://developer.apple.com/documentation/coreimage/cifilter-swift.class (CIFilter conforms to NSSecureCoding and
// manages its input parameters when archiving) and the filter reference
// https://developer.apple.com/library/archive/documentation/GraphicsImaging/Reference/CoreImageFilterReference/index.html
// (the parameters of CICrop are inputImage and inputRectangle, a CIVector). The archive layout is not documented, so
// the test only uses archives written by this implementation. The class is looked up by name because on macOS CICrop
// is a protocol in the public headers.
// Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, msg); failures++; } } while (0)

// A raised exception is a failure, not a crash. The plain decoder is the one a nib uses.
static NSArray *roundTrip(NSArray *array, BOOL secure) {
    NSError *error = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject: array requiringSecureCoding: secure error: &error];
    CHECK(data != nil, "the array archives");
    NSArray *result = nil;
    @try {
        if (secure) {
            NSSet *classes = [NSSet setWithObjects: [NSArray class], [CIFilter class], [CIVector class], nil];
            result = [NSKeyedUnarchiver unarchivedObjectOfClasses: classes fromData: data error: &error];
        } else {
            NSKeyedUnarchiver *unarchiver = [[NSKeyedUnarchiver alloc] initForReadingWithData: data];
            result = [unarchiver decodeObjectForKey: NSKeyedArchiveRootObjectKey];
            [unarchiver finishDecoding];
            [unarchiver release];
        }
    } @catch (NSException *exception) {
        printf("FAIL line %d: decoding raised %s: %s\n", __LINE__, [[exception name] UTF8String], [[exception reason] UTF8String]);
        failures++;
    }
    return result;
}

int main(void) {
    @autoreleasepool {
        Class filterClass = NSClassFromString(@"CICrop");
        CHECK(filterClass != Nil && [filterClass isSubclassOfClass: [CIFilter class]], "CICrop is a CIFilter");
        if (filterClass == Nil) {
            printf("FAILED\n");
            return 1;
        }

        id filter = [[[filterClass alloc] init] autorelease];
        CHECK([[filter inputKeys] containsObject: kCIInputImageKey], "inputImage is an input parameter");
        CHECK([[filter inputKeys] containsObject: @"inputRectangle"], "inputRectangle is an input parameter");

        CIVector *rect = [CIVector vectorWithX: 6 Y: 0 Z: 6 W: 1000];
        [filter setValue: rect forKey: @"inputRectangle"];
        for (int secure = 0; secure <= 1; secure++) {
            NSArray *decodedArray = roundTrip(@[filter], secure);
            CHECK([decodedArray count] == 1, "the array decodes with its element");
            id decoded = [decodedArray firstObject];
            CHECK([decoded isMemberOfClass: filterClass], "the decoded filter has the archived class");
            CHECK([[decoded valueForKey: @"inputRectangle"] isEqual: rect], "inputRectangle is decoded");
            CHECK([decoded valueForKey: kCIInputImageKey] == nil, "a filter without an image decodes with a nil inputImage");
        }
    }
    printf(failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : 0;
}
