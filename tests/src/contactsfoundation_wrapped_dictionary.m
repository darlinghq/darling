// CFLAGS: -Isrc/private-frameworks/ContactsFoundation/include -fno-objc-arc -Wall -Wextra -Werror -framework Foundation -F/System/Library/PrivateFrameworks -framework ContactsFoundation -lobjc
/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

/* CNWrappedDictionary as the base of a dictionary class (MRC). */

#import <Foundation/Foundation.h>
#import <ContactsFoundation/ContactsFoundation.h>
#include <stdio.h>

static int failures, deallocations;

#define WANT(...) do { if (!(__VA_ARGS__)) { fprintf(stderr, "FAIL %s\n", #__VA_ARGS__); ++failures; } } while (0)

@interface TestDictionary : CNWrappedDictionary
@end

@implementation TestDictionary
- (void)dealloc
{
	++deallocations;
	[super dealloc];
}
@end

/* Starts with [super init], as a subclass that keeps its own storage may: -init must not send the override again. */
@interface OverridingDictionary : CNWrappedDictionary
@end

@implementation OverridingDictionary
- (instancetype)initWithObjects:(const id [])objects forKeys:(const id<NSCopying> [])keys count:(NSUInteger)count
{
	(void)objects;
	(void)keys;
	(void)count;
	return [super init];
}
@end

static void check_contents(NSDictionary *d, NSDictionary *expected)
{
	WANT(d != nil && [d class] == [TestDictionary class]);
	WANT([d count] == [expected count]);
	WANT([d keyEnumerator] != nil);
	for (id key in expected) WANT([[d objectForKey:key] isEqual:[expected objectForKey:key]]);
	WANT([d objectForKey:@"missing"] == nil);

	NSMutableSet *seen = [NSMutableSet set];
	for (id key in d) [seen addObject:key];
	WANT([seen isEqualToSet:[NSSet setWithArray:[expected allKeys]]]);
	WANT([[NSSet setWithArray:[d allKeys]] isEqualToSet:seen]);

	WANT([d isEqual:expected] && [expected isEqual:d]);
	WANT([d isEqualToDictionary:expected] && [expected isEqualToDictionary:d]);

	id copy = [d copy];
	WANT([copy class] != [TestDictionary class] && [copy isEqual:expected]);
	[copy release];
	NSMutableDictionary *mutableCopy = [d mutableCopy];
	WANT([mutableCopy isEqual:expected]);
	[mutableCopy setObject:@"new" forKey:@"added"];
	WANT([d objectForKey:@"added"] == nil && [d count] == [expected count]);
	[mutableCopy release];
}

int main(void)
{
	@autoreleasepool {
		NSDictionary *expected = @{@"a": @"1", @"b": @"2"};
		NSMutableDictionary *source = [NSMutableDictionary dictionaryWithDictionary:expected];
		TestDictionary *d = [[TestDictionary alloc] initWithDictionary:source];
		[source setObject:@"changed" forKey:@"a"];
		[source setObject:@"3" forKey:@"c"];
		check_contents(d, expected);
		[d release];
		WANT(deallocations == 1);
	}
	deallocations = 0;
	@autoreleasepool {
		NSDictionary *expected = @{@"a": @"1", @"b": @"2"};
		id objects[] = {@"1", @"2"};
		id<NSCopying> keys[] = {@"a", @"b"};
		check_contents([[[TestDictionary alloc] initWithObjects:objects forKeys:keys count:2] autorelease], expected);
		check_contents([[[TestDictionary alloc] initWithObjects:@[@"1", @"2"] forKeys:@[@"a", @"b"]] autorelease], expected);
		check_contents([[[TestDictionary alloc] initWithObjectsAndKeys:@"1", @"a", @"2", @"b", nil] autorelease], expected);
		check_contents([[[TestDictionary alloc] initWithDictionary:expected copyItems:YES] autorelease], expected);
		check_contents([TestDictionary dictionaryWithDictionary:expected], expected);
		check_contents([TestDictionary dictionaryWithObjectsAndKeys:@"1", @"a", @"2", @"b", nil], expected);
		check_contents([TestDictionary dictionaryWithObject:@"1" forKey:@"a"], @{@"a": @"1"});
		check_contents([[[TestDictionary alloc] initWithDictionary:@{}] autorelease], @{});
		check_contents([[[TestDictionary alloc] init] autorelease], @{});
		check_contents([TestDictionary dictionary], @{});

		OverridingDictionary *overriding = [[[OverridingDictionary alloc] init] autorelease];
		WANT(overriding != nil && [overriding count] == 0 && [overriding keyEnumerator] != nil);
	}
	WANT(deallocations == 10);

	if (failures) {
		fprintf(stderr, "FAIL contactsfoundation_wrapped_dictionary_test: %d\n", failures);
		return 1;
	}
	printf("PASS: contactsfoundation_wrapped_dictionary_test\n");
	return 0;
}
