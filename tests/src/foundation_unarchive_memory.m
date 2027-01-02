// Copyright (C) 2027 Lubos Dolezel
//
// Decoding an archive with NSKeyedUnarchiver leaves nothing behind once the objects are released and the autorelease pool
// around it is drained, whichever way the functions on the path return. Prints PASS or FAIL; exits non-zero on failure.
#import <Foundation/Foundation.h>
#include <malloc/malloc.h>
#include <stdio.h>

enum { CALLS = 200 };

static size_t inUse(void) {
    malloc_statistics_t statistics;
    malloc_zone_statistics(NULL, &statistics);
    return statistics.size_in_use;
}

static void decode(NSData *data, NSUInteger count) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    NSArray *array = [NSKeyedUnarchiver unarchiveObjectWithData: data];

    if ([array count] != count) {
        printf("FAIL: the archive does not decode\n");
        exit(1);
    }
    [pool drain];
}

int main(void) {
    NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
    // Plain values, an object that is there twice and objects with a class
    NSDate *date = [NSDate dateWithTimeIntervalSinceReferenceDate: 1];
    NSArray *array = [NSArray arrayWithObjects: @"one", [NSNumber numberWithInt: 2], [NSNumber numberWithBool: YES], [NSNull null],
                                                date, date, [NSSet setWithObject: @"three"], nil];
    NSData *data = [NSKeyedArchiver archivedDataWithRootObject: array];
    size_t least = (size_t) -1;
    int i, round;

    for (i = 0; i < 20; i++)
        decode(data, [array count]);
    for (round = 0; round < 3; round++) {
        size_t before = inUse();
        for (i = 0; i < CALLS; i++)
            decode(data, [array count]);
        size_t after = inUse();
        size_t grown = after > before ? after - before : 0;
        printf("%lu bytes in %d calls\n", (unsigned long) grown, CALLS);
        if (grown < least)
            least = grown;
    }
    [pool drain];
    // what a call leaves behind it leaves in every round
    if (least / CALLS >= 16) {
        printf("FAIL: every call leaves %lu bytes\n", (unsigned long) (least / CALLS));
        return 1;
    }
    printf("PASS foundation_unarchive_memory\n");
    return 0;
}
