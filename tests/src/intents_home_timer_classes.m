// Copyright (C) 2026 Darling Developers
//
// Intents subclasses imported by Home.app, Clock.app, and Calendar.app.

#import <Foundation/Foundation.h>
#import <Intents/Intents.h>
#include <stdio.h>

@interface NSObject (DarlingStubTest)
+ (id)darlingStubClassProbe;
- (id)darlingStubInstanceProbe;
@end

static int g_failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); g_failures++; } } while (0)

static void check_intent_class(NSString *name)
{
	Class cls = NSClassFromString(name);
	CHECK(cls != Nil);
	if (cls == Nil)
		return;

	CHECK([cls superclass] == [INIntent class]);
	CHECK([cls conformsToProtocol:@protocol(NSSecureCoding)]);
	CHECK([cls conformsToProtocol:@protocol(NSCopying)]);
	CHECK([cls supportsSecureCoding]);
	CHECK(![cls respondsToSelector:@selector(darlingStubClassProbe)]);
	CHECK([cls performSelector:@selector(darlingStubClassProbe)] == nil);

	INIntent *inst = [[cls alloc] init];
	CHECK(inst != nil);
	CHECK(inst.identifier != nil && inst.identifier.length > 0);
	CHECK(![inst respondsToSelector:@selector(darlingStubInstanceProbe)]);
	CHECK([inst performSelector:@selector(darlingStubInstanceProbe)] == nil);

	INIntent *copy = [inst copy];
	CHECK(copy != nil && copy != inst);
	CHECK([copy isKindOfClass:cls]);
	CHECK([copy.identifier isEqualToString:inst.identifier]);

	NSError *error = nil;
	NSData *data = [NSKeyedArchiver archivedDataWithRootObject:inst requiringSecureCoding:YES error:&error];
	CHECK(data != nil && error == nil);
	INIntent *decoded = data ? [NSKeyedUnarchiver unarchivedObjectOfClass:cls fromData:data error:&error] : nil;
	CHECK(decoded != nil && decoded != inst && error == nil);
	CHECK([decoded isKindOfClass:cls]);
	CHECK([decoded.identifier isEqualToString:inst.identifier]);

	INShortcut *shortcut = [[INShortcut alloc] initWithIntent:inst];
	CHECK(shortcut != nil);
	error = nil;
	NSData *sdata = shortcut ? [NSKeyedArchiver archivedDataWithRootObject:shortcut requiringSecureCoding:YES error:&error] : nil;
	CHECK(sdata != nil && error == nil);
	INShortcut *sdecoded = sdata ? [NSKeyedUnarchiver unarchivedObjectOfClass:[INShortcut class] fromData:sdata error:&error] : nil;
	CHECK(sdecoded != nil && error == nil);
	CHECK([sdecoded.intent isKindOfClass:cls]);
	CHECK([sdecoded.intent.identifier isEqualToString:inst.identifier]);
}

int main(void)
{
	@autoreleasepool {
		check_intent_class(@"INConfigureHomeIntent");
		check_intent_class(@"INShowHomeIntent");
		check_intent_class(@"INCreateTimerIntent");
		check_intent_class(@"INShowPersonInteractionsIntent");
		printf("%d failure(s)\n", g_failures);
	}
	return g_failures == 0 ? 0 : 1;
}
