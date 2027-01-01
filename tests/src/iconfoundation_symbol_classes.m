// Copyright (C) 2026 Darling Developers
//
// IconFoundation forwarding stubs imported by VoiceOver Utility.app.

#import <Foundation/Foundation.h>
#include <dlfcn.h>
#include <stdio.h>

@interface NSObject (DarlingStubTest)
+ (id)darlingStubClassProbe;
- (id)darlingStubInstanceProbe;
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

static void check_copying(Class cls)
{
	CHECK([cls conformsToProtocol:@protocol(NSCopying)]);
	id inst = [[cls alloc] init];
	id copy = [inst copy];
	CHECK(copy != nil && copy == inst && [copy isEqual:inst] && [copy isKindOfClass:cls]);
}

int main(void)
{
	@autoreleasepool {
		void *h = dlopen("/System/Library/PrivateFrameworks/IconFoundation.framework/Versions/A/IconFoundation", RTLD_NOW);
		if (h == NULL) {
			printf("FAIL dlopen IconFoundation: %s\n", dlerror());
			return 1;
		}

		Class color = NSClassFromString(@"IFColor");
		CHECK(color != Nil);
		if (color != Nil) {
			CHECK([color superclass] == [NSObject class]);
			check_secure_coding(color);
			check_copying(color);
			check_forwarding(color);
		}

		Class symbol = NSClassFromString(@"IFSymbol");
		CHECK(symbol != Nil);
		if (symbol != Nil) {
			CHECK([symbol superclass] == [NSObject class]);
			check_secure_coding(symbol);
			CHECK(![symbol conformsToProtocol:@protocol(NSCopying)]);
			check_forwarding(symbol);
		}

		Class imgDesc = NSClassFromString(@"IFSymbolImageDescriptor");
		Class graphicDesc = NSClassFromString(@"IFGraphicSymbolDescriptor");
		CHECK(imgDesc != Nil && graphicDesc != Nil);
		if (imgDesc != Nil && graphicDesc != Nil) {
			CHECK([imgDesc superclass] == [NSObject class]);
			CHECK([graphicDesc superclass] == imgDesc);
			CHECK(![imgDesc conformsToProtocol:@protocol(NSSecureCoding)]);
			CHECK(![graphicDesc conformsToProtocol:@protocol(NSSecureCoding)]);
			check_copying(graphicDesc);
			check_forwarding(imgDesc);
			check_forwarding(graphicDesc);
		}

		printf("%d failure(s)\n", g_failures);
	}
	return g_failures == 0 ? 0 : 1;
}
