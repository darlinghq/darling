/*
 * Regression test for -[DMAPFS initWithManager:].
 *   clang -fno-objc-arc -framework Foundation \
 *         -o /tmp/dmapfs-init-with-manager \
 *         src/private-frameworks/DiskManagement/tests/dmapfs-init-with-manager.m
 * Exits non-zero on failure.
 */
#import <Foundation/Foundation.h>
#import <objc/runtime.h>
#include <dlfcn.h>
#include <stdio.h>

@interface NSObject (DMAPFSTest)
- (instancetype)initWithManager:(id)manager;
@end

static int fail;
static BOOL gProbeDeallocated;

static void report(BOOL ok, const char *what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		fail = 1;
}

static void probeDealloc(id self, SEL _cmd)
{
	(void)_cmd;
	gProbeDeallocated = YES;
	Class superCls = class_getSuperclass(object_getClass(self));
	IMP superDealloc = class_getMethodImplementation(superCls, @selector(dealloc));
	((void (*)(id, SEL))superDealloc)(self, @selector(dealloc));
}

int main(void)
{
	void *handle = dlopen("/System/Library/PrivateFrameworks/DiskManagement.framework/Versions/A/DiskManagement", RTLD_NOW);
	report(handle != NULL, "dlopen DiskManagement succeeds");
	if (!handle)
		return 1;

	Class dmManagerClass = NSClassFromString(@"DMManager");
	Class dmapfsClass = NSClassFromString(@"DMAPFS");
	report(dmManagerClass != Nil, "DMManager class is loaded");
	report(dmapfsClass != Nil, "DMAPFS class is loaded");
	if (dmManagerClass == Nil || dmapfsClass == Nil)
		return 1;

	report([dmapfsClass instancesRespondToSelector:@selector(initWithManager:)],
	       "DMAPFS instances respond to initWithManager:");

	Class probeClass = objc_allocateClassPair(dmManagerClass, "DMAPFSTestManagerProbe", 0);
	report(probeClass != Nil, "allocate DMManager subclass probe");
	if (probeClass == Nil)
		return 1;
	class_addMethod(probeClass, @selector(dealloc), (IMP)probeDealloc, "v@:");
	objc_registerClassPair(probeClass);

	@autoreleasepool {
		gProbeDeallocated = NO;
		id mgr = [[probeClass alloc] init];
		report(mgr != nil, "DMManager probe init returns non-nil");

		id apfs = [[dmapfsClass alloc] initWithManager:mgr];
		report(apfs != nil, "DMAPFS initWithManager: returns non-nil");
		report([apfs isKindOfClass:dmapfsClass], "result is DMAPFS instance");

		[mgr release];
		report(!gProbeDeallocated, "DMAPFS retains manager after caller releases");

		@autoreleasepool {
			[apfs release];
		}
		report(gProbeDeallocated, "DMAPFS dealloc releases manager without leak");

		id plain = [[dmapfsClass alloc] init];
		report(plain != nil && [plain isKindOfClass:dmapfsClass], "DMAPFS default init returns instance");
		[plain release];

		id nilMgr = [[dmapfsClass alloc] initWithManager:nil];
		report(YES, "DMAPFS initWithManager:nil completes without crashing");
		[nilMgr release];
	}
	return fail;
}
