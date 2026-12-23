// CFLAGS: -framework Foundation -framework Vision -framework CoreGraphics
// Copyright (C) 2026 Darling developers
//
// VNImageRequestHandler: every request is completed before performRequests:error: returns.
//
// Darling's own behaviour, not expected on macOS: every request failing (Darling has no models),
// the error codes, which of several errors is returned, an empty array succeeding, and the
// VNRecognizeTextRequest and stand-in subclass checks.
#import <Foundation/Foundation.h>
#import <Vision/Vision.h>
#include <math.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

@interface UnimplementedRequest : VNRequest
@end
@implementation UnimplementedRequest
@end

static int calls = 0;
static VNRequest *lastRequest;
static NSError *lastError;
static const VNRequestCompletionHandler record = ^(VNRequest *request, NSError *error) {
    calls++;
    lastRequest = request;
    lastError = error;
};

static BOOL isVisionError(NSError *error, NSInteger code)
{
    return [error.domain isEqualToString: VNErrorDomain] && error.code == code;
}

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

    for (NSString *source in @[ @"CGImage", @"CIImage", @"CVPixelBuffer", @"CMSampleBuffer", @"Data", @"URL" ]) {
        NSString *start = [@"initWith" stringByAppendingString: source];
        NSMutableArray *names = [NSMutableArray arrayWithObjects: @":options:", @":orientation:options:", nil];
        if ([source hasSuffix: @"Buffer"]) [names addObject: @":depthData:orientation:options:"];
        for (NSString *rest in names) {
            SEL selector = NSSelectorFromString([start stringByAppendingString: rest]);
            CHECK([VNImageRequestHandler instancesRespondToSelector: selector]);
        }
    }
    VNImageRequestHandler *handler = [[VNImageRequestHandler alloc] initWithData: [NSData data] options: @{}];
    CHECK(handler != nil);
    NSError *error = nil;

    UnimplementedRequest *unimplemented = [[UnimplementedRequest alloc] initWithCompletionHandler: record];
    CHECK(![handler performRequests: @[ unimplemented ] error: &error]);
    CHECK(isVisionError(error, VNErrorNotImplemented));
    CHECK(calls == 1 && lastRequest == unimplemented && isVisionError(lastError, VNErrorNotImplemented));
    CHECK(unimplemented.results == nil);
    CHECK(![handler performRequests: @[ unimplemented ] error: NULL]);
    CHECK(calls == 2);

    VNImageBasedRequest *request = [[VNImageBasedRequest alloc] initWithCompletionHandler: record];
    CGRect outside[] = { CGRectMake(-0.1, 0, 0.5, 0.5), CGRectMake(0, -0.1, 0.5, 0.5), CGRectMake(0.6, 0, 0.5, 0.5),
        CGRectMake(0, 0.6, 0.5, 0.5),
        CGRectMake(NAN, 0, 0.5, 0.5) };
    for (size_t i = 0; i < sizeof(outside) / sizeof(outside[0]); i++) {
        request.regionOfInterest = outside[i];
        calls = 0;
        CHECK(![handler performRequests: @[ request ] error: &error]);
        CHECK(isVisionError(error, VNErrorInvalidArgument) && calls == 0);
        CHECK(request.results == nil);
    }
    // A negative size is standardized, so this region is inside.
    request.regionOfInterest = CGRectMake(0.5, 0.5, -0.25, 0.25);
    CHECK(CGRectEqualToRect(request.regionOfInterest, CGRectMake(0.25, 0.5, 0.25, 0.25)));

    request.regionOfInterest = CGRectZero;
    calls = 0;
    CHECK(![handler performRequests: @[ request ] error: &error]);
    CHECK(isVisionError(error, VNErrorOperationFailed) && calls == 1 && lastError == error);

    request.regionOfInterest = CGRectMake(0.5, 0.5, 0.5, 0.5);
    CHECK(![handler performRequests: @[ request ] error: &error]);
    CHECK(isVisionError(error, VNErrorNotImplemented));

    // Both requests are completed, and the first error is returned.
    calls = 0;
    CHECK(![handler performRequests: (@[ request, unimplemented ]) error: &error]);
    CHECK(isVisionError(error, VNErrorNotImplemented) && calls == 2);

    // One region outside fails the whole batch before any request runs.
    request.regionOfInterest = CGRectMake(0, 0, 2, 2);
    calls = 0;
    CHECK(![handler performRequests: (@[ unimplemented, request ]) error: &error]);
    CHECK(isVisionError(error, VNErrorInvalidArgument) && calls == 0);
    request.regionOfInterest = CGRectMake(0, 0, 1, 1);
    error = nil;
    CHECK([handler performRequests: @[] error: &error] && error == nil);

    // A request class that is still a stub. Its initWithCompletionHandler: answers nil, so init.
    id stub = [[VNRecognizeTextRequest alloc] init];
    calls = 0;
    CHECK(stub != nil);
    CHECK(![handler performRequests: @[ stub ] error: &error]);
    CHECK(isVisionError(error, VNErrorNotImplemented) && calls == 0);

    // A handler that empties the caller's array does not stop the other requests.
    NSMutableArray *batch = [NSMutableArray array];
    VNRequest *emptying = [[VNRequest alloc] initWithCompletionHandler: ^(VNRequest *r, NSError *e) {
        [batch removeAllObjects];
    }];
    [batch addObject: emptying];
    [batch addObject: unimplemented];
    calls = 0;
    CHECK(![handler performRequests: batch error: NULL]);
    CHECK(batch.count == 0 && calls == 1);

    [emptying release];
    [stub release];
    [request release];
    [unimplemented release];
    [handler release];
    [pool drain];
    printf(failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : 0;
}
