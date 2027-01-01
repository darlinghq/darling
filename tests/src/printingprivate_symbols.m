// Copyright (C) 2026 Darling Developers
//
// PrintingPrivate C functions and Objective-C classes imported by Print Center.app.

#import <AppKit/AppKit.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

@interface NSObject (DarlingStubTest)
+ (id)darlingStubClassProbe;
- (id)darlingStubInstanceProbe;
@end

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		void *h = dlopen("/System/Library/PrivateFrameworks/PrintingPrivate.framework/Versions/A/PrintingPrivate", RTLD_NOW);
		if (h == NULL) {
			printf("FAIL dlopen PrintingPrivate: %s\n", dlerror());
			return 1;
		}

		void *(*createPK)(void *) = (void *(*)(void *))dlsym(h, "PMCreatePKPrinterInfoControllerPrivate");
		void *(*createPI)(void *) = (void *(*)(void *))dlsym(h, "PMCreatePrinterInfoControllerPrivate");
		int32_t (*removePM)(void *) = (int32_t (*)(void *))dlsym(h, "PMRemovePMPrinter");

		CHECK(createPK != NULL && createPK(NULL) == NULL);
		CHECK(createPI != NULL && createPI(NULL) == NULL);
		CHECK(removePM != NULL && removePM(NULL) == 0);

		Class qcc = NSClassFromString(@"PKQueueCreationController");
		CHECK(qcc != Nil);
		if (qcc != Nil) {
			CHECK([qcc superclass] == [NSWindowController class]);
			CHECK(![qcc conformsToProtocol:@protocol(NSSecureCoding)]);
			CHECK(![qcc conformsToProtocol:@protocol(NSCopying)]);
			CHECK(![qcc respondsToSelector:@selector(darlingStubClassProbe)]);
			CHECK([qcc performSelector:@selector(darlingStubClassProbe)] == nil);
			id qccInst = [[qcc alloc] init];
			CHECK(qccInst != nil);
			CHECK(![qccInst respondsToSelector:@selector(darlingStubInstanceProbe)]);
			CHECK([qccInst performSelector:@selector(darlingStubInstanceProbe)] == nil);
			[qccInst release];
		}

		Class xpc = NSClassFromString(@"PMXPCSupport");
		CHECK(xpc != Nil);
		if (xpc != Nil) {
			CHECK([xpc superclass] == [NSObject class]);
			CHECK(![xpc conformsToProtocol:@protocol(NSSecureCoding)]);
			CHECK(![xpc conformsToProtocol:@protocol(NSCopying)]);
			CHECK(![xpc respondsToSelector:@selector(darlingStubClassProbe)]);
			CHECK([xpc performSelector:@selector(darlingStubClassProbe)] == nil);
			id inst = [[xpc alloc] init];
			CHECK(inst != nil);
			CHECK(![inst respondsToSelector:@selector(darlingStubInstanceProbe)]);
			CHECK([inst performSelector:@selector(darlingStubInstanceProbe)] == nil);
			[inst release];
		}

		printf("%d failure(s)\n", g_failures);
	}
	return g_failures == 0 ? 0 : 1;
}
