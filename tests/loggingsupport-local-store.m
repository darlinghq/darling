// Copyright (C) 2026 Lubos Dolezel
//
// +[OSLogEventStore localStore] returns a non-nil store, and sending it an unimplemented message
// (stub forwarding) does not raise.
//   clang -fno-objc-arc -framework Foundation -o /tmp/loggingsupport-local-store tests/loggingsupport-local-store.m
//   (run inside Darling; any arch)
// Exits non-zero on failure.
#import <Foundation/Foundation.h>
#include <dlfcn.h>

@interface NSObject (LoggingSupportProbe)
+ (id)localStore;
- (id)unimplementedProbeMessage;
@end

static int fail;

static void expect(BOOL ok, const char* what)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	fail |= !ok;
}

int main(void)
{
	@autoreleasepool {
		void* h = dlopen("/System/Library/PrivateFrameworks/LoggingSupport.framework/LoggingSupport", RTLD_NOW);
		expect(h != NULL, "LoggingSupport loads");
		if (!h)
			return 1;

		Class storeClass = NSClassFromString(@"OSLogEventStore");
		expect(storeClass != Nil, "OSLogEventStore exists");
		expect([storeClass respondsToSelector:@selector(localStore)], "OSLogEventStore responds to +localStore");
		id store = [storeClass localStore];
		expect(store != nil, "+localStore returns a store");
		expect([store isKindOfClass:storeClass], "+localStore returns an OSLogEventStore");
		BOOL raised = NO;
		@try {
			[store unimplementedProbeMessage];
		} @catch (NSException* e) {
			raised = YES;
		}
		expect(!raised, "an unimplemented message to the store does not raise");
	}
	return fail;
}
