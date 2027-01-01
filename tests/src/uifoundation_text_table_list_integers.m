// Copyright (C) 2026 Lubos Dolezel
//
// NSTextList and NSTextTableBlock take and return NSInteger and NSUInteger, as documented; on LP64 an int would cut the values.
#import <AppKit/AppKit.h>
#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(c, what) do { if (c) printf("ok: %s\n", what); else { printf("FAIL: %s\n", what); failures++; } } while (0)

static BOOL returns(Class c, SEL s, const char *type) {
	return strcmp([[c instanceMethodSignatureForSelector: s] methodReturnType], type) == 0;
}

int main(void) {
	@autoreleasepool {
		NSTextTable *table = [[NSTextTable alloc] init];
		[table setNumberOfColumns: 3];
		CHECK([table numberOfColumns] == 3, "number of columns");
		NSTextTableBlock *block = [[NSTextTableBlock alloc] initWithTable: table startingRow: -1 rowSpan: 2 startingColumn: -3 columnSpan: 4];
		NSInteger row = [block startingRow], column = [block startingColumn];
		CHECK(row == -1 && column == -3 && [block rowSpan] == 2 && [block columnSpan] == 4, "a block keeps negative positions");
		CHECK(returns([NSTextTable class], @selector(numberOfColumns), @encode(NSUInteger)), "numberOfColumns returns NSUInteger");
		CHECK(returns([NSTextTableBlock class], @selector(startingRow), @encode(NSInteger)), "startingRow returns NSInteger");
		CHECK(returns([NSTextList class], @selector(listOptions), @encode(NSUInteger)), "listOptions returns NSUInteger");
		NSTextList *list = [[NSTextList alloc] initWithMarkerFormat: @"{decimal}." options: 1];
		CHECK([list listOptions] == 1, "list options");
		CHECK([[list markerForItemNumber: -7] isEqualToString: @"-7."], "a negative item number");
#if __LP64__
		CHECK([[list markerForItemNumber: 5000000000] isEqualToString: @"5000000000."], "an item number above 32 bits");
		NSTextList *hex = [[NSTextList alloc] initWithMarkerFormat: @"{lower-hexadecimal}" options: 0];
		CHECK([[hex markerForItemNumber: 0x100000001] isEqualToString: @"100000001"], "a hexadecimal item number above 32 bits");
		[hex release];
#endif
		[list release];
		[block release];
		[table release];
	}
	printf(failures ? "FAILED\n" : "PASS\n");
	return failures != 0;
}
