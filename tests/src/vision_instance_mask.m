// CFLAGS: -framework Foundation -framework Vision
// Copyright (C) 2026 Lubos Dolezel
//
// The instance mask requests fail cleanly: performing them returns NO with an
// error in VNErrorDomain, their results stay nil and an observation makes no
// mask. Prints OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <Vision/Vision.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int failures;

static void expect(const char *name, BOOL ok) {
	if (!ok) {
		printf("FAIL: %s\n", name);
		failures++;
	}
}

int main(void) {
	@autoreleasepool {
		VNImageRequestHandler *handler = [[[VNImageRequestHandler alloc] initWithData:[NSData data]
		                                                                      options:@{}] autorelease];
		Class classes[] = {[VNGenerateForegroundInstanceMaskRequest class],
		                   [VNGeneratePersonInstanceMaskRequest class]};
		for (int i = 0; i < 2; i++) {
			__block int calls = 0;
			VNImageBasedRequest *request = [[[classes[i] alloc] initWithCompletionHandler:
			        ^(VNRequest *r, NSError *e) { calls++; }] autorelease];
			NSError *error = nil;
			expect("perform fails", ![handler performRequests:@[request] error:&error]);
			expect("error domain", [error.domain isEqualToString:VNErrorDomain]);
			expect("handler called once", calls == 1);
			expect("no results", request.results == nil);
		}

		VNInstanceMaskObservation *observation = [[[VNInstanceMaskObservation alloc] init] autorelease];
		expect("no instances", observation.allInstances.count == 0);
		NSError *error = nil;
		expect("no mask", [observation generateMaskForInstances:observation.allInstances error:&error] == NULL);
		expect("mask error", [error.domain isEqualToString:VNErrorDomain]);
	}
	if (!failures)
		printf("OK\n");
	return failures != 0;
}
