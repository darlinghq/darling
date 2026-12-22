// CryptoTokenKit TKErrorDomain and the smart card slot classes.
// The first part is what should hold on a Mac: the documented answers for a slot name that does not exist, and
// the value of TKErrorDomain, which the documentation does not give. It is inferred, and a Mac run is meant to
// confirm it. Build with -DCONTRACT_ONLY to run only that part there, and sign the tool with the
// com.apple.security.smartcard entitlement: without it there is no slot manager, the checks that need one are
// skipped and the run does not pass. The second part is what Darling answers without a smart card service.
// Classes are looked up at run time, so this builds against a CryptoTokenKit that does not have them.
// Prints nothing to stdout on success; the exit code is the number of failed or skipped checks.
#import <CryptoTokenKit/CryptoTokenKit.h>
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

static int failures;
static int skipped;
#define CHECK(...) do { if (!(__VA_ARGS__)) { printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); failures++; } } while (0)

static dispatch_time_t after(double seconds)
{
	return dispatch_time(DISPATCH_TIME_NOW, (int64_t)(seconds * NSEC_PER_SEC));
}

// `call` passes its reply on to `replied`, saying whether the arguments were the expected ones. The reply must
// come exactly once, on another thread than the one that asked for it.
static void check_reply(int line, void (^call)(void (^replied)(BOOL expected)))
{
	dispatch_semaphore_t done = dispatch_semaphore_create(0);
	__block pthread_t replier = pthread_self();
	__block BOOL good = NO;

	call(^(BOOL expected) {
		good = expected;
		replier = pthread_self();
		dispatch_semaphore_signal(done);
	});
	BOOL once = dispatch_semaphore_wait(done, after(10)) == 0 && dispatch_semaphore_wait(done, after(0.5)) != 0;
	if (!once || !good || pthread_equal(replier, pthread_self())) {
		printf("FAIL line %d: reply (once %d, expected arguments %d, other thread %d)\n", line, once, good,
			!pthread_equal(replier, pthread_self()));
		failures++;
	}
}

static void contract(Class managerClass)
{
	TKSmartCardSlotManager *manager = [managerClass performSelector:@selector(defaultManager)];
	if (manager == nil) {
		// The documented answer without the com.apple.security.smartcard entitlement.
		printf("SKIP: slotNamed: of an unknown name, no slot manager\n");
		printf("SKIP: getSlotWithName:reply: of an unknown name, no slot manager\n");
		skipped += 2;
		return;
	}

	NSString *name = [[NSProcessInfo processInfo] globallyUniqueString];
	CHECK([manager slotNamed:name] == nil);
	check_reply(__LINE__, ^(void (^replied)(BOOL)) {
		[manager getSlotWithName:name reply:^(TKSmartCardSlot *slot) { replied(slot == nil); }];
	});
}

#ifndef CONTRACT_ONLY
// The properties named here are atomic in the SDK header.
static void atomic_properties(Class cls, NSString *names)
{
	for (NSString *name in [names componentsSeparatedByString:@" "]) {
		objc_property_t property = class_getProperty(cls, name.UTF8String);
		CHECK(property != NULL && strstr(property_getAttributes(property), ",N") == NULL);
	}
}

static void slots(Class managerClass, Class slotClass)
{
	TKSmartCardSlotManager *manager = [managerClass performSelector:@selector(defaultManager)];
	CHECK(manager != nil);
	if (manager == nil)
		return;
	CHECK([managerClass performSelector:@selector(defaultManager)] == manager);
	CHECK([manager respondsToSelector:@selector(slotNames)]);
	CHECK([manager respondsToSelector:@selector(getSlotWithName:reply:)]);
	CHECK([manager respondsToSelector:@selector(slotNamed:)]);
	atomic_properties(managerClass, @"slotNames");
	atomic_properties(slotClass, @"state ATR");
	CHECK(manager.slotNames != nil && manager.slotNames.count == 0);

	// A nil reply is ignored; a call of it on another queue would crash while we sleep.
	[manager getSlotWithName:@"none" reply:nil];
	usleep(500000);

	TKSmartCardSlot *slot = [[slotClass alloc] init];
	CHECK(slot != nil);
	if (slot == nil)
		return;
	CHECK([slot respondsToSelector:@selector(state)]);
	CHECK([slot respondsToSelector:@selector(ATR)]);
	CHECK([slot respondsToSelector:@selector(name)]);
	CHECK([slot respondsToSelector:@selector(maxInputLength)]);
	CHECK([slot respondsToSelector:@selector(maxOutputLength)]);
	CHECK([slot respondsToSelector:@selector(makeSmartCard)]);
	CHECK(slot.state == TKSmartCardSlotStateMissing);
	CHECK(slot.ATR == nil);
	CHECK(slot.name != nil);
	CHECK(slot.maxInputLength == 0 && slot.maxOutputLength == 0);
	CHECK([slot makeSmartCard] == nil);
	[slot release];
}
#endif

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];

	NSString **domain = (NSString **)dlsym(RTLD_DEFAULT, "TKErrorDomain");
	CHECK(domain != NULL && [*domain isEqualToString:@"CryptoTokenKit"]);

	Class managerClass = NSClassFromString(@"TKSmartCardSlotManager");
	Class slotClass = NSClassFromString(@"TKSmartCardSlot");
	CHECK(managerClass != Nil && slotClass != Nil);
	if (managerClass == Nil || slotClass == Nil)
		return failures;

	contract(managerClass);
#ifndef CONTRACT_ONLY
	slots(managerClass, slotClass);
#endif

	[pool drain];
	if (skipped != 0)
		printf("NOT PASSED: %d checks skipped, is the tool signed with the smartcard entitlement?\n", skipped);
	return failures + skipped;
}
