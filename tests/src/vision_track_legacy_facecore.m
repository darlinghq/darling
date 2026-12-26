// CFLAGS: -fno-objc-arc -framework Foundation -framework Vision -framework CoreGraphics
// Copyright (C) 2026 Darling Developers
//
// Verify VNTrackLegacyFaceCoreObjectRequest and the tracking request inheritance chain.
#import <Foundation/Foundation.h>
#import <Vision/Vision.h>
#import <objc/runtime.h>
#include <stdio.h>
#include <string.h>

@interface VNTrackLegacyFaceCoreObjectRequest : VNTrackObjectRequest
@end

static int failures = 0;

static void expect_cond(int cond, const char *msg)
{
    printf("%s: %s\n", cond ? "PASS" : "FAIL", msg);
    if (!cond)
        failures++;
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    Class cls = [VNTrackLegacyFaceCoreObjectRequest class];
    expect_cond(cls != Nil, "VNTrackLegacyFaceCoreObjectRequest class resolves");

    const char *expectedChain[] = {
        "VNTrackLegacyFaceCoreObjectRequest",
        "VNTrackObjectRequest",
        "VNTrackingRequest",
        "VNImageBasedRequest",
        "VNRequest",
        "NSObject",
    };
    size_t expectedLen = sizeof(expectedChain) / sizeof(expectedChain[0]);
    Class cur = cls;
    for (size_t i = 0; i < expectedLen; i++) {
        const char *name = cur ? class_getName(cur) : "<nil>";
        int match = (cur != Nil && strcmp(name, expectedChain[i]) == 0);
        printf("  depth %zu: %s (expected %s)\n", i, name, expectedChain[i]);
        expect_cond(match, "superclass chain link matches");
        cur = cur ? class_getSuperclass(cur) : Nil;
    }
    expect_cond(cur == Nil, "chain terminates at NSObject");

    expect_cond([cls conformsToProtocol:@protocol(NSCopying)] == YES,
                "conforms to NSCopying");
    expect_cond([cls conformsToProtocol:@protocol(NSSecureCoding)] == NO,
                "does not conform to NSSecureCoding");

    VNTrackLegacyFaceCoreObjectRequest *req = [[VNTrackLegacyFaceCoreObjectRequest alloc] init];
    expect_cond(req != nil, "alloc/init non-nil");
    expect_cond([req isKindOfClass:[VNTrackObjectRequest class]], "isKindOfClass VNTrackObjectRequest");
    expect_cond([req isKindOfClass:[VNTrackingRequest class]], "isKindOfClass VNTrackingRequest");
    expect_cond([req isKindOfClass:[VNImageBasedRequest class]], "isKindOfClass VNImageBasedRequest");
    expect_cond([req isKindOfClass:[VNRequest class]], "isKindOfClass VNRequest");
    expect_cond([req isKindOfClass:[NSObject class]], "isKindOfClass NSObject");

    CGRect roi = req.regionOfInterest;
    expect_cond(roi.origin.x == 0 && roi.origin.y == 0 &&
                roi.size.width == 1 && roi.size.height == 1,
                "default regionOfInterest is {{0,0},{1,1}}");

    req.regionOfInterest = CGRectMake(0.125, 0.25, 0.5, 0.5);
    VNTrackLegacyFaceCoreObjectRequest *copy = [req copy];
    expect_cond(copy != nil && copy != req, "copy returns distinct instance");
    expect_cond(copy != nil && [copy class] == cls, "copy preserves dynamic class");
    CGRect copyRoi = copy ? copy.regionOfInterest : CGRectZero;
    expect_cond(copyRoi.origin.x == 0.125 && copyRoi.origin.y == 0.25 &&
                copyRoi.size.width == 0.5 && copyRoi.size.height == 0.5,
                "copy preserves regionOfInterest");

    [copy release];
    [req release];
    [pool drain];

    printf(failures ? "FAILED (%d)\n" : "OK\n", failures);
    return failures ? 1 : 0;
}
