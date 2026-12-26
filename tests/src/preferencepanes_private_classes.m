// Copyright (C) 2026 Darling Developers
//
// Private PreferencePanes forwarding stubs imported by System Settings.app.

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

@interface NSObject (DarlingStubTest)
+ (id)darlingStubClassProbe;
- (id)darlingStubInstanceProbe;
- (NSString *)mainNibName;
@end

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void check_forwarding(Class cls)
{
	CHECK(![cls respondsToSelector:@selector(darlingStubClassProbe)]);
	CHECK([cls performSelector:@selector(darlingStubClassProbe)] == nil);
	id inst = [[cls alloc] init];
	CHECK(inst != nil);
	CHECK(![inst respondsToSelector:@selector(darlingStubInstanceProbe)]);
	CHECK([inst performSelector:@selector(darlingStubInstanceProbe)] == nil);
}

static void check_secure_coding(Class cls)
{
	CHECK([cls conformsToProtocol:@protocol(NSSecureCoding)]);
	CHECK([cls supportsSecureCoding]);
	id inst = [[cls alloc] init];
	NSError *error = nil;
	NSData *data = inst ? [NSKeyedArchiver archivedDataWithRootObject:inst requiringSecureCoding:YES error:&error] : nil;
	CHECK(data != nil && error == nil);
	error = nil;
	id decoded = data ? [NSKeyedUnarchiver unarchivedObjectOfClass:cls fromData:data error:&error] : nil;
	CHECK(decoded != nil && decoded != inst && error == nil);
	CHECK([decoded isKindOfClass:cls]);
}

int main(void)
{
	@autoreleasepool {
		void *h = dlopen("/System/Library/Frameworks/PreferencePanes.framework/Versions/A/PreferencePanes", RTLD_NOW);
		if (h == NULL) {
			printf("FAIL dlopen PreferencePanes: %s\n", dlerror());
			return 1;
		}

		Class prefPaneBundle = NSClassFromString(@"NSPrefPaneBundle");
		CHECK(prefPaneBundle != Nil);
		if (prefPaneBundle != Nil) {
			CHECK([prefPaneBundle superclass] == [NSObject class]);
			check_secure_coding(prefPaneBundle);
			CHECK(![prefPaneBundle conformsToProtocol:@protocol(NSCopying)]);
			check_forwarding(prefPaneBundle);
		}

		Class prefPanesCenter = NSClassFromString(@"NSPrefPanesCenter");
		CHECK(prefPanesCenter != Nil);
		if (prefPanesCenter != Nil) {
			CHECK([prefPanesCenter superclass] == [NSObject class]);
			CHECK(![prefPanesCenter conformsToProtocol:@protocol(NSSecureCoding)]);
			CHECK(![prefPanesCenter conformsToProtocol:@protocol(NSCopying)]);
			check_forwarding(prefPanesCenter);
		}

		Class prefPane = NSClassFromString(@"NSPreferencePane");
		Class proxyPane = NSClassFromString(@"NSProxyPreferencePane");
		Class vbProxyPane = NSClassFromString(@"NSVBProxyPreferencePane");
		CHECK(prefPane != Nil && proxyPane != Nil && vbProxyPane != Nil);
		if (prefPane != Nil && proxyPane != Nil && vbProxyPane != Nil) {
			CHECK([proxyPane superclass] == prefPane);
			CHECK([vbProxyPane superclass] == proxyPane);
			CHECK(![proxyPane conformsToProtocol:@protocol(NSSecureCoding)]);
			CHECK(![proxyPane conformsToProtocol:@protocol(NSCopying)]);
			CHECK(![vbProxyPane conformsToProtocol:@protocol(NSSecureCoding)]);
			CHECK(![vbProxyPane conformsToProtocol:@protocol(NSCopying)]);
			check_forwarding(proxyPane);
			check_forwarding(vbProxyPane);
			id vbInst = [[vbProxyPane alloc] init];
			CHECK(vbInst != nil && [@"Main" isEqualToString:[vbInst mainNibName]]);
		}

		printf("%d failure(s)\n", g_failures);
	}
	return g_failures == 0 ? 0 : 1;
}
