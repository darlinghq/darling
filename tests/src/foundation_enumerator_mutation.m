// Copyright (C) 2026 Lubos Dolezel
//
// test_quirk_enumerator_of_mutable_collections_is_a_snapshot: the enumerator of a mutable array or ordered set visits the
// objects the collection had when the enumerator was made, and raises nothing when the collection is changed during the
// enumeration. Expected values observed on macOS 10.14.4 (x86_64) with the same inputs; the documentation only says that
// changing a collection while enumerating it is unsafe, so this is behaviour programs of Mac OS X 10.5 and earlier rely on.
#import <Foundation/NSArray.h>
#import <Foundation/NSAutoreleasePool.h>
#import <Foundation/NSEnumerator.h>
#import <Foundation/NSException.h>
#import <Foundation/NSOrderedSet.h>
#import <Foundation/NSString.h>
#include <stdio.h>

static int failures;

static void expect(const char *what, int ok)
{
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok)
		failures++;
}

enum { RemoveCurrent, Append, InsertAtFront, ReplaceFirst };

static void mutateArray(NSMutableArray *a, int mode, id current)
{
	switch (mode) {
	case RemoveCurrent: [a removeObject:current]; break;
	case Append: [a addObject:@"new"]; break;
	case InsertAtFront: [a insertObject:@"front" atIndex:0]; break;
	case ReplaceFirst: [a replaceObjectAtIndex:0 withObject:@"replaced"]; break;
	}
}

static void checkArray(const char *what, int mode, int reverse, int expectedCount)
{
	NSMutableArray *a = [NSMutableArray arrayWithObjects:@"a", @"b", @"c", @"d", nil];
	int visited = 0;
	int raised = 0;
	NSMutableString *order = [NSMutableString string];
	@try {
		NSEnumerator *e = reverse ? [a reverseObjectEnumerator] : [a objectEnumerator];
		id o;
		while ((o = [e nextObject])) {
			visited++;
			[order appendString:o];
			if (visited == 1)
				mutateArray(a, mode, o);
		}
	}
	@catch (NSException *x) {
		raised = 1;
	}
	char name[128];
	snprintf(name, sizeof name, "%s: no exception, four objects visited, count %d", what, expectedCount);
	expect(name, !raised && visited == 4 && (int)[a count] == expectedCount);
	snprintf(name, sizeof name, "%s: the order is that of the original array", what);
	expect(name, [order isEqualToString:(reverse ? @"dcba" : @"abcd")]);
}

int main(void)
{
	NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
	setvbuf(stdout, NULL, _IOLBF, 0);

	checkArray("forward, remove the current object", RemoveCurrent, 0, 3);
	checkArray("forward, append", Append, 0, 5);
	checkArray("forward, insert at the front", InsertAtFront, 0, 5);
	checkArray("forward, replace the first object", ReplaceFirst, 0, 4);
	checkArray("reverse, remove the current object", RemoveCurrent, 1, 3);
	checkArray("reverse, append", Append, 1, 5);

	{
		NSMutableOrderedSet *s = [NSMutableOrderedSet orderedSetWithObjects:@"a", @"b", @"c", @"d", nil];
		int visited = 0, raised = 0;
		@try {
			NSEnumerator *e = [s objectEnumerator];
			id o;
			while ((o = [e nextObject])) {
				visited++;
				if (visited == 1) {
					[s removeObject:o];
					[s addObject:@"new"];
				}
			}
		}
		@catch (NSException *x) {
			raised = 1;
		}
		expect("ordered set: no exception, four objects visited", !raised && visited == 4 && [s count] == 4);
	}

	{
		NSArray *immutable = [NSArray arrayWithObjects:@"a", @"b", @"c", nil];
		NSEnumerator *e = [immutable objectEnumerator];
		int n = 0;
		while ([e nextObject])
			n++;
		expect("an immutable array is enumerated as before", n == 3 && [e nextObject] == nil);
	}

	[pool release];
	printf("%s, %d failures\n", failures ? "FAIL" : "PASS", failures);
	return failures ? 1 : 0;
}
