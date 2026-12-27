// CFLAGS: -framework Foundation -framework CoreML
// Copyright (C) 2026 Darling developers
//
// Verify MLComputePlan, MLComputePlanCost, MLComputePlanDeviceUsage, and
// MLModelStructure link and fail loading asynchronously with
// MLModelErrorGeneric on Darling.
#import <Foundation/Foundation.h>
#import <CoreML/CoreML.h>
#import <CoreML/MLComputePlan.h>
#import <CoreML/MLComputePlanCost.h>
#import <CoreML/MLComputePlanDeviceUsage.h>
#import <CoreML/MLModelStructure.h>
#include <dispatch/dispatch.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

static void waitForFailure(const char *label, void (^start)(void (^done)(id, NSError *)))
{
	dispatch_semaphore_t sem = dispatch_semaphore_create(0);
	__block BOOL called = NO;
	__block BOOL resultWasNil = NO;
	__block BOOL errorMatches = NO;
	__block BOOL offMainThread = NO;

	dispatch_retain(sem);
	start(^(id result, NSError *error) {
		called = YES;
		resultWasNil = (result == nil);
		offMainThread = ![NSThread isMainThread];
		errorMatches = (error != nil &&
		                [[error domain] isEqualToString:MLModelErrorDomain] &&
		                [error code] == MLModelErrorGeneric &&
		                [[error localizedDescription] length] > 0);
		dispatch_semaphore_signal(sem);
		dispatch_release(sem);
	});

	long waited = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5LL * NSEC_PER_SEC));
	dispatch_release(sem);
	CHECK(waited == 0);
	if (waited == 0) {
		CHECK(called);
		CHECK(resultWasNil);
		CHECK(errorMatches);
		CHECK(offMainThread);
		if (!called || !resultWasNil || !errorMatches || !offMainThread)
			printf("FAIL detail: %s\n", label);
	} else {
		printf("FAIL detail: %s (timed out)\n", label);
	}
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	CHECK([MLComputePlan class] != Nil);
	CHECK([MLComputePlanCost class] != Nil);
	CHECK([MLComputePlanDeviceUsage class] != Nil);
	CHECK([MLModelStructure class] != Nil);

	CHECK([MLComputePlanCost instancesRespondToSelector:@selector(weight)]);
	CHECK([MLComputePlanDeviceUsage instancesRespondToSelector:@selector(supportedComputeDevices)]);
	CHECK([MLComputePlanDeviceUsage instancesRespondToSelector:@selector(preferredComputeDevice)]);
	CHECK([MLModelStructure respondsToSelector:@selector(loadContentsOfURL:completionHandler:)]);
	CHECK([MLModelStructure respondsToSelector:@selector(loadModelAsset:completionHandler:)]);
	CHECK([MLModelStructure instancesRespondToSelector:@selector(neuralNetwork)]);
	CHECK([MLModelStructure instancesRespondToSelector:@selector(program)]);
	CHECK([MLModelStructure instancesRespondToSelector:@selector(pipeline)]);
	CHECK([MLComputePlan respondsToSelector:@selector(loadContentsOfURL:configuration:completionHandler:)]);
	CHECK([MLComputePlan respondsToSelector:@selector(loadModelAsset:configuration:completionHandler:)]);
	CHECK([MLComputePlan instancesRespondToSelector:@selector(computeDeviceUsageForNeuralNetworkLayer:)]);
	CHECK([MLComputePlan instancesRespondToSelector:@selector(computeDeviceUsageForMLProgramOperation:)]);
	CHECK([MLComputePlan instancesRespondToSelector:@selector(estimatedCostOfMLProgramOperation:)]);
	CHECK([MLComputePlan instancesRespondToSelector:@selector(modelStructure)]);

	NSURL *url = [NSURL fileURLWithPath:@"/nonexistent.mlmodelc"];
	MLModelConfiguration *config = [[[MLModelConfiguration alloc] init] autorelease];
	id nilAsset = nil;
	id nilHandler = nil;

	waitForFailure("MLComputePlan loadContentsOfURL", ^(void (^done)(id, NSError *)) {
		[MLComputePlan loadContentsOfURL:url configuration:config completionHandler:done];
	});
	waitForFailure("MLComputePlan loadModelAsset", ^(void (^done)(id, NSError *)) {
		[MLComputePlan loadModelAsset:nilAsset configuration:config completionHandler:done];
	});
	waitForFailure("MLModelStructure loadContentsOfURL", ^(void (^done)(id, NSError *)) {
		[MLModelStructure loadContentsOfURL:url completionHandler:done];
	});
	waitForFailure("MLModelStructure loadModelAsset", ^(void (^done)(id, NSError *)) {
		[MLModelStructure loadModelAsset:nilAsset completionHandler:done];
	});

	[MLComputePlan loadContentsOfURL:url configuration:config completionHandler:nilHandler];
	[MLComputePlan loadModelAsset:nilAsset configuration:config completionHandler:nilHandler];
	[MLModelStructure loadContentsOfURL:url completionHandler:nilHandler];
	[MLModelStructure loadModelAsset:nilAsset completionHandler:nilHandler];

	[pool drain];
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
