// CFLAGS: -framework Foundation -framework CoreImage
// Copyright (C) 2026 Darling developers
//
// +[CIFilter registerFilterName:constructor:classAttributes:]: a filter requested by name comes from the
// constructor registered for it.
// https://developer.apple.com/documentation/coreimage/cifilterconstructor
// Precedence, re-registration and the defaults were observed on macOS 26.7.3; the check marked "own choice" was not.
// Prints OK, or the failures with a non-zero exit status.
#import <CoreImage/CoreImage.h>
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <stdio.h>

static int failures;

#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); failures++; } } while (0)

@interface OwnFilter : CIFilter {
    NSNumber *inputAmount;
}
@end

@implementation OwnFilter
- (void) setDefaults {
    [self setValue: [NSNumber numberWithInt: 3] forKey: @"inputAmount"];
}
@end

@interface Constructor : NSObject <CIFilterConstructor> {
@public
    int calls;
    BOOL *deallocated;
}
@end

@implementation Constructor
- (CIFilter *) filterWithName: (NSString *) name {
    calls++;
    // built on another filter that is requested by name
    if ([name isEqual: @"Composed name"])
        return [CIFilter filterWithName: @"CILanczosScaleTransform"];
    return [name isEqual: @"Own name"] || [name isEqual: @"OwnFilter"] || [name isEqual: @"CISepiaTone"] ? [[OwnFilter new] autorelease] : nil;
}
- (void) dealloc {
    if (deallocated != NULL)
        *deallocated = YES;
    [super dealloc];
}
@end

int main(void) {
    NSAutoreleasePool *pool = [NSAutoreleasePool new];
    BOOL deallocated = NO;
    Constructor *constructor = [Constructor new];
    constructor->deallocated = &deallocated;
    NSDictionary *attributes = [NSDictionary dictionaryWithObjectsAndKeys: @"Shown name", kCIAttributeFilterDisplayName,
        [NSArray arrayWithObject: kCICategoryStillImage], kCIAttributeFilterCategories, nil];

    CHECK([CIFilter filterWithName: @"Own name"] == nil);
    [CIFilter registerFilterName: @"Own name" constructor: constructor classAttributes: attributes];
    [CIFilter registerFilterName: @"Composed name" constructor: constructor classAttributes: nil];
    [CIFilter registerFilterName: @"No filter" constructor: constructor classAttributes: attributes];
    CHECK(constructor->calls == 0);

    // the categories of a registration put its name into the lists of filters
    CHECK([[CIFilter filterNamesInCategory: kCICategoryStillImage] containsObject: @"Own name"]);
    CHECK(![[CIFilter filterNamesInCategory: kCICategoryBuiltIn] containsObject: @"Own name"]);
    CHECK([[CIFilter filterNamesInCategory: nil] containsObject: @"Composed name"]);

    CIFilter *filter = [CIFilter filterWithName: @"Own name"];
    CHECK([filter isKindOfClass: [OwnFilter class]] && constructor->calls == 1);
    CHECK([[filter valueForKey: @"inputAmount"] intValue] == 3);
    CHECK([CIFilter filterWithName: @"Own name"] != filter);
    CHECK([[CIFilter filterWithName: @"Own name" setDefaults: NO] valueForKey: @"inputAmount"] == nil);
    filter = [CIFilter filterWithName: @"Own name"
                  withInputParameters: [NSDictionary dictionaryWithObject: [NSNumber numberWithInt: 7] forKey: @"inputAmount"]];
    CHECK([[filter valueForKey: @"inputAmount"] intValue] == 7);
    CHECK([[CIFilter filterWithName: @"Composed name"] isKindOfClass: NSClassFromString(@"CILanczosScaleTransform")]);
    CHECK([CIFilter filterWithName: @"No filter"] == nil);
    CHECK([CIFilter filterWithName: @"Another name"] == nil);
    CHECK([CIFilter filterWithName: nil] == nil);

    // a name that is also the class of the filter: the constructor counts once it is registered
    int calls = constructor->calls;
    CHECK([[CIFilter filterWithName: @"OwnFilter"] isKindOfClass: [OwnFilter class]] && constructor->calls == calls);
    [CIFilter registerFilterName: @"OwnFilter" constructor: constructor classAttributes: attributes];
    CHECK([[CIFilter filterWithName: @"OwnFilter"] isKindOfClass: [OwnFilter class]] && constructor->calls == calls + 1);

    Class made = objc_allocateClassPair([OwnFilter class], "FilterMadeAtRunTime", 0);
    objc_registerClassPair(made);
    CHECK([[CIFilter filterWithName: @"FilterMadeAtRunTime"] isKindOfClass: made]);

    // a constructor replaces a filter of Core Image, and also when it gives nil
    calls = constructor->calls;
    [CIFilter registerFilterName: @"CISepiaTone" constructor: constructor classAttributes: nil];
    CHECK([[CIFilter filterWithName: @"CISepiaTone"] isKindOfClass: [OwnFilter class]] && constructor->calls == calls + 1);
    [CIFilter registerFilterName: @"CIGaussianBlur" constructor: constructor classAttributes: nil];
    CHECK([CIFilter filterWithName: @"CIGaussianBlur"] == nil && constructor->calls == calls + 2);

    // own choice: nothing is registered without a constructor or a name. A later constructor replaces the first.
    [CIFilter registerFilterName: @"Own name" constructor: nil classAttributes: nil];
    [CIFilter registerFilterName: nil constructor: constructor classAttributes: nil];
    CHECK([CIFilter filterWithName: @"Own name"] != nil);
    Constructor *second = [[Constructor new] autorelease];
    [CIFilter registerFilterName: @"Own name" constructor: second classAttributes: nil];
    calls = constructor->calls;
    CHECK([CIFilter filterWithName: @"Own name"] != nil && second->calls == 1 && constructor->calls == calls);

    // the registration keeps the constructor
    [constructor release];
    [pool drain];
    CHECK(!deallocated);
    pool = [NSAutoreleasePool new];
    CHECK([CIFilter filterWithName: @"Composed name"] != nil);
    [pool drain];

    if (failures != 0) {
        printf("FAILED\n");
        return 1;
    }
    printf("OK\n");
    return 0;
}
