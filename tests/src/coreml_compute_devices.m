// CFLAGS: -framework Foundation -framework CoreML
// Copyright (C) 2026 Darling developers
//
// MLAllComputeDevices() lists the accessible compute devices: on Darling that
// is the CPU alone. Without the classes this program does not link.
#import <Foundation/Foundation.h>
#import <CoreML/CoreML.h>
#include <stdio.h>

static int failures = 0;
#define CHECK(cond) do { int ok_ = (cond) ? 1 : 0; printf("%s: %s\n", ok_ ? "PASS" : "FAIL", #cond); if (!ok_) failures++; } while (0)

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	NSArray *devices = MLAllComputeDevices();
	CHECK([devices count] == 1);
	CHECK([[devices firstObject] isKindOfClass: [MLCPUComputeDevice class]]);
	CHECK([[devices firstObject] conformsToProtocol: @protocol(MLComputeDeviceProtocol)]);
	CHECK(![[devices firstObject] isKindOfClass: [MLGPUComputeDevice class]]);
	CHECK(![[devices firstObject] isKindOfClass: [MLNeuralEngineComputeDevice class]]);
	CHECK([MLGPUComputeDevice instancesRespondToSelector: @selector(metalDevice)]);
	CHECK([MLNeuralEngineComputeDevice instancesRespondToSelector: @selector(totalCoreCount)]);
	CHECK([[MLModel availableComputeDevices] isEqualToArray: MLAllComputeDevices()]);
	[pool drain];
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
