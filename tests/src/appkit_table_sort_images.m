/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * NSTableView and NSOutlineView answer the images of the sort indicators to the
 * private +_defaultTableHeaderSortImage and +_defaultTableHeaderReverseSortImage,
 * as on Mac OS X 10.14.4.
 */

#import <AppKit/AppKit.h>
#include <stdio.h>

@interface NSTableView (SortImages)
+ (NSImage*) _defaultTableHeaderSortImage;
+ (NSImage*) _defaultTableHeaderReverseSortImage;
@end

int main(void)
{
	@autoreleasepool {
		NSImage* up = [NSImage imageNamed: @"NSAscendingSortIndicator"];
		NSImage* down = [NSImage imageNamed: @"NSDescendingSortIndicator"];
		int failed = up == nil || down == nil;

		for (Class cls in [NSArray arrayWithObjects: [NSTableView class], [NSOutlineView class], nil])
		{
			failed |= ![cls respondsToSelector: @selector(_defaultTableHeaderSortImage)]
				|| ![cls respondsToSelector: @selector(_defaultTableHeaderReverseSortImage)];
			if (failed)
				break;
			failed |= [cls _defaultTableHeaderSortImage] != up || [cls _defaultTableHeaderReverseSortImage] != down;
		}
		printf(failed ? "FAIL\n" : "PASS\n");
		return failed;
	}
}
