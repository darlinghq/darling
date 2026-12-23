// CFLAGS: -framework Foundation -framework Vision -framework CoreMedia
// Copyright (C) 2026 Darling developers
//
// The Vision base classes: request defaults and copying, and observations through a secure archive.
// With the former stubs these messages were only forwarded and answered nothing.
#import <Foundation/Foundation.h>
#import <Vision/Vision.h>
#include <stdio.h>
#include <string.h>

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

static BOOL rectIs(CGRect r, CGFloat x, CGFloat y, CGFloat w, CGFloat h)
{
    return r.origin.x == x && r.origin.y == y && r.size.width == w && r.size.height == h;
}

@interface RevisionTwoRequest : VNImageBasedRequest
@end

@implementation RevisionTwoRequest
+ (NSUInteger)defaultRevision { return 2; }
@end

static int calls = 0;

// The block lives in this function's frame, so the request has to copy it.
static __attribute__((noinline)) VNImageBasedRequest *newRequest(int step)
{
    return [[VNImageBasedRequest alloc] initWithCompletionHandler: ^(VNRequest *r, NSError *e) { calls += step; }];
}

static __attribute__((noinline)) void overwriteStack(void)
{
    volatile char bytes[1024];
    for (size_t i = 0; i < sizeof(bytes); i++) bytes[i] = 0x55;
}

static void testRequests(void)
{
    VNImageBasedRequest *request = newRequest(1);
    overwriteStack();
    CHECK([request isKindOfClass: [VNRequest class]]);
    CHECK(rectIs(request.regionOfInterest, 0, 0, 1, 1));
    CHECK(request.results == nil);
    CHECK(request.completionHandler != nil);
    if (request.completionHandler) request.completionHandler(request, nil);
    CHECK(calls == 1);
    CHECK(!request.preferBackgroundProcessing);
    CHECK(!request.usesCPUOnly);
    CHECK(request.revision == [VNImageBasedRequest defaultRevision]);
    RevisionTwoRequest *two = [[RevisionTwoRequest alloc] init];
    CHECK(two.revision == 2);
    [two release];
    CHECK([VNImageBasedRequest currentRevision] == 1);
    CHECK([VNImageBasedRequest defaultRevision] == 1);
    CHECK([[VNImageBasedRequest supportedRevisions] isEqualToIndexSet: [NSIndexSet indexSetWithIndex: 1]]);
    VNImageBasedRequest *fresh = [[VNImageBasedRequest alloc] init];
    CHECK(fresh.revision == 1);
    [fresh release];
#ifdef DARLING
    // Darling's choice for the requests whose revisions were not measured.
    NSString *const unmeasured[] = { @"VNCalculateImageAestheticsScoresRequest",
        @"VNGenerateForegroundInstanceMaskRequest", @"VNGeneratePersonInstanceMaskRequest" };
    for (size_t i = 0; i < sizeof(unmeasured) / sizeof(unmeasured[0]); i++) {
        Class cls = NSClassFromString(unmeasured[i]);
        CHECK(cls != Nil && [cls defaultRevision] == 0 && [[cls supportedRevisions] count] == 0);
    }
#endif

    request.regionOfInterest = CGRectMake(0.25, 0.25, 0.5, 0.5);
    request.preferBackgroundProcessing = YES;
    request.usesCPUOnly = YES;
    request.revision = 7;
    VNImageBasedRequest *copy = [request copy];
    CHECK(copy != request);
    CHECK([copy class] == [VNImageBasedRequest class]);
    request.regionOfInterest = CGRectMake(0, 0, 1, 1);
    request.revision = 8;
    CHECK(rectIs(copy.regionOfInterest, 0.25, 0.25, 0.5, 0.5));
    CHECK(copy.preferBackgroundProcessing);
    CHECK(copy.usesCPUOnly);
    CHECK(copy.revision == 7);
    CHECK(copy.completionHandler != nil);
    [request cancel];
    CHECK(calls == 1);
    [copy release];
    [request release];

    VNRequest *plain = [[VNRequest alloc] init];
    CHECK(plain != nil && plain.completionHandler == nil && plain.results == nil);
    [plain release];
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new" // enum constants, no symbol is looked up
static void testErrorCodes(void)
{
    const NSInteger codes[] = {
        VNErrorTuriCoreErrorCode, VNErrorOK, VNErrorRequestCancelled, VNErrorInvalidFormat, VNErrorOperationFailed,
        VNErrorOutOfBoundsError, VNErrorInvalidOption, VNErrorIOError, VNErrorMissingOption, VNErrorNotImplemented,
        VNErrorInternalError, VNErrorOutOfMemory, VNErrorUnknownError, VNErrorInvalidOperation, VNErrorInvalidImage,
        VNErrorInvalidArgument, VNErrorInvalidModel, VNErrorUnsupportedRevision, VNErrorDataUnavailable,
        VNErrorTimeStampNotFound, VNErrorUnsupportedRequest, VNErrorTimeout, VNErrorUnsupportedComputeStage,
        VNErrorUnsupportedComputeDevice,
    };
    // The codes run from -1 to 22 without a gap, in this order.
    for (NSInteger i = 0; i < (NSInteger)(sizeof(codes) / sizeof(codes[0])); i++) {
        CHECK(codes[i] == i - 1);
    }
    CHECK(sizeof(codes) / sizeof(codes[0]) == 24);
    CHECK(VNRequestRevisionUnspecified == 0);
}
#pragma clang diagnostic pop

#ifdef DARLING
// macOS gives nil for [[VNObservation alloc] init], and Darling has no public
// way to make an observation yet, so these checks are for Darling only.
static void testObservations(void)
{
    VNObservation *observation = [[VNObservation alloc] init];
    VNObservation *other = [[VNObservation alloc] init];
    CHECK(observation.uuid != nil);
    CHECK(![observation.uuid isEqual: other.uuid]);
    CHECK(observation.confidence == 1.0f);
    CHECK(observation.requestRevision == 0);
    CMTimeRange range = observation.timeRange;
    CHECK(memcmp(&range, &kCMTimeRangeZero, sizeof(range)) == 0);
    VNObservation *copy = [observation copy];
    CHECK([copy.uuid isEqual: observation.uuid]);
    [copy release];

    // Values with no public setter, so that the archive has something to lose.
    // macOS may refuse this; then the default values are compared.
    BOOL changed = NO;
    @try {
        [observation setValue: [NSNumber numberWithFloat: 0.25f] forKey: @"confidence"];
        [observation setValue: [NSNumber numberWithUnsignedInteger: 3] forKey: @"requestRevision"];
        changed = YES;
    } @catch (NSException *e) {
        printf("NOTE: the read-only properties cannot be set here\n");
    }
    CHECK([VNObservation supportsSecureCoding]);
    NSError *error = nil;
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject: observation requiringSecureCoding: YES error: &error];
    CHECK(data != nil);
    VNObservation *decoded = data ? [NSKeyedUnarchiver unarchivedObjectOfClass: [VNObservation class] fromData: data error: &error] : nil;
    CHECK(decoded != nil && decoded != observation);
    CHECK([decoded.uuid isEqual: observation.uuid]);
    CHECK(decoded.confidence == observation.confidence);
    CHECK(decoded.requestRevision == observation.requestRevision);
    CHECK(!changed || (decoded.confidence == 0.25f && decoded.requestRevision == 3));
    [observation release];
    [other release];
}
#endif

int main(void)
{
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    testRequests();
#ifdef DARLING
    testObservations();
#endif
    testErrorCodes();
    CHECK([VNErrorDomain isEqualToString: @"com.apple.Vision"]);
    [pool drain];
    printf(failures ? "FAILED\n" : "OK\n");
    return failures ? 1 : 0;
}
