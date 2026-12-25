// CFLAGS: -framework Foundation -framework Vision
// Copyright (C) 2026 Darling developers
//
// The aesthetics scores request fails while there is no model; its observation can be copied and archived.
// The failing request and its error code are Darling's own behaviour, not expected on macOS.
#import <Foundation/Foundation.h>
#import <Vision/Vision.h>
#include <objc/runtime.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

static void testRequest(void)
{
    __block int calls = 0;
    VNCalculateImageAestheticsScoresRequest *request = [[VNCalculateImageAestheticsScoresRequest alloc]
        initWithCompletionHandler: ^(VNRequest *r, NSError *e) { calls++; }];
    CHECK([request isKindOfClass: [VNImageBasedRequest class]]);
    // results is atomic, as in the SDK header: no N among the attributes.
    objc_property_t results = class_getProperty([VNCalculateImageAestheticsScoresRequest class], "results");
    CHECK(results != NULL && strstr(property_getAttributes(results), ",N") == NULL);
    VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithData: [NSData data] options: @{}];
    NSError *error = nil;
    CHECK(![handler performRequests: @[ request ] error: &error]);
    CHECK([error.domain isEqualToString: VNErrorDomain] && error.code == VNErrorNotImplemented);
    CHECK(calls == 1);
    CHECK(request.results == nil);
    [handler release];
    [request release];
}

static void testObservation(void)
{
    VNImageAestheticsScoresObservation *observation = [[VNImageAestheticsScoresObservation alloc] init];
    CHECK([observation isKindOfClass: [VNObservation class]]);
    CHECK(observation.overallScore == 0 && !observation.isUtility);

    // Values with no public setter, so that the archive has something to lose.
    // macOS may refuse this; then the default values are compared.
    BOOL changed = NO;
    @try {
        [observation setValue: [NSNumber numberWithFloat: -0.25f] forKey: @"overallScore"];
        [observation setValue: [NSNumber numberWithBool: YES] forKey: @"isUtility"];
        changed = YES;
    } @catch (NSException *e) {
        printf("NOTE: the read-only properties cannot be set here\n");
    }
    VNImageAestheticsScoresObservation *copy = [observation copy];
    CHECK(copy.overallScore == observation.overallScore && copy.isUtility == observation.isUtility);
    CHECK([copy.uuid isEqual: observation.uuid]);
    [copy release];

    CHECK([VNImageAestheticsScoresObservation supportsSecureCoding]);
    NSError *error = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject: observation requiringSecureCoding: YES error: &error];
    CHECK(data != nil);
    VNImageAestheticsScoresObservation *decoded = data ? [NSKeyedUnarchiver
        unarchivedObjectOfClass: [VNImageAestheticsScoresObservation class] fromData: data error: &error] : nil;
    CHECK(decoded != nil && decoded != observation);
    CHECK([decoded.uuid isEqual: observation.uuid]);
    CHECK(decoded.confidence == observation.confidence);
    CHECK(decoded.overallScore == observation.overallScore && decoded.isUtility == observation.isUtility);
    CHECK(!changed || (decoded.overallScore == -0.25f && decoded.isUtility));
    [observation release];
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    testRequest();
    testObservation();
    [pool drain];
    printf(failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : 0;
}
