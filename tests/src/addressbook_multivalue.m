// CFLAGS: -framework Foundation -framework AddressBook
// Copyright (C) 2026 fr4nck
//
// ABMultiValue, the class of an address book property with several labelled values. Darling has no address book store, so a
// multi-value has no entries. GUESS: the documentation text used does not state what an empty one answers; the test pins the
// answers Darling gives (a count of 0, an index raises NSRangeException, an identifier is not found, no primary identifier).
// Prints OK, or the failures with a non-zero exit status.
#import <AddressBook/ABMultiValue.h>
#import <Foundation/Foundation.h>
#include <stdio.h>

static int failures;

#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static BOOL raisesRange(void (^block)(void))
{
	@try {
		block();
	} @catch (NSException *e) {
		return [[e name] isEqualToString:NSRangeException];
	}
	return NO;
}

int main(void)
{
	@autoreleasepool {
		ABMultiValue *value = [[ABMultiValue alloc] init];

		CHECK(value != nil);
		CHECK([value count] == 0);
		CHECK([value indexForIdentifier:@"x"] == NSNotFound);
		CHECK([value valueForIdentifier:@"x"] == nil);
		CHECK([value labelForIdentifier:@"x"] == nil);
		CHECK([value primaryIdentifier] == nil);
		CHECK(raisesRange(^{ (void)[value valueAtIndex:0]; }));
		CHECK(raisesRange(^{ (void)[value labelAtIndex:0]; }));
		CHECK(raisesRange(^{ (void)[value identifierAtIndex:3]; }));
	}
	printf(failures ? "FAILED\n" : "OK\n");
	return failures ? 1 : 0;
}
