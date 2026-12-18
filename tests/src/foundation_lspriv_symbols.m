// Copyright (C) 2026 Lubos Dolezel
//
// Foundation private symbols Xcode imports (probes X78b, X79b on macOS 26.1): NSBOOLFromString,
// NSStringFromBOOL, NSSecurityScopedURLWrapper. Marker: lspriv-foundation-x75. Run with no arguments.
#import <Foundation/Foundation.h>
#include <dlfcn.h>
#import <objc/runtime.h>
#include <stdio.h>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

int main(void)
{
	@autoreleasepool {
		printf("marker lspriv-foundation-x75\n");
		BOOL (*fromString)(NSString *) = dlsym(RTLD_DEFAULT, "NSBOOLFromString");
		CHECK(fromString != NULL);
		if (fromString) {
			CHECK(fromString(@"YES") && fromString(@"yes") && fromString(@"Yes") && fromString(@"y"));
			CHECK(!fromString(@"NO") && !fromString(@"no") && !fromString(@"n") && !fromString(@""));
			CHECK(fromString(@"1") && fromString(@"2") && fromString(@"-1") && !fromString(@"0"));
			CHECK(!fromString(@"TRUE") && !fromString(@"true") && !fromString(@" YES") && !fromString(@"YES ") && !fromString(@"abc"));
			CHECK(fromString(nil));
		}
		NSString *(*toString)(BOOL) = dlsym(RTLD_DEFAULT, "NSStringFromBOOL");
		CHECK(toString != NULL);
		if (toString) {
			CHECK([toString(YES) isEqualToString:@"YES"] && [toString(NO) isEqualToString:@"NO"]);
		}
		Class c = NSClassFromString(@"NSSecurityScopedURLWrapper");
		CHECK(c != Nil);
		if (c) {
			CHECK(class_getSuperclass(c) == [NSObject class]);
			CHECK([c conformsToProtocol:@protocol(NSSecureCoding)] && [c conformsToProtocol:@protocol(NSCoding)]);
			CHECK(![c conformsToProtocol:@protocol(NSCopying)]);
			CHECK([c supportsSecureCoding]);
			NSURL *u = [NSURL fileURLWithPath:@"/tmp"];
			id w = [[c alloc] performSelector:NSSelectorFromString(@"initWithURL:") withObject:u];
			CHECK([[w performSelector:NSSelectorFromString(@"url")] isEqual:u]);
			id w2 = [[c alloc] performSelector:NSSelectorFromString(@"initWithURL:") withObject:u];
			CHECK([w isEqual:w2] && [w hash] == [w2 hash]);
			id other = [[c alloc] performSelector:NSSelectorFromString(@"initWithURL:") withObject:[NSURL fileURLWithPath:@"/usr"]];
			CHECK(![w isEqual:other]);
			NSData *d = [NSKeyedArchiver archivedDataWithRootObject:w requiringSecureCoding:YES error:NULL];
			id back = d ? [NSKeyedUnarchiver unarchivedObjectOfClass:c fromData:d error:NULL] : nil;
			CHECK([back isEqual:w]);
			CHECK([[[c alloc] init] performSelector:NSSelectorFromString(@"url")] == nil);
		}
	}
	printf(g_failures ? "FAILED %d\n" : "PASS\n", g_failures);
	return g_failures != 0;
}
