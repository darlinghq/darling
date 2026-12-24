/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/
#import "UIKitScrolling.h"

/* section and item come from the NSIndexPath category of the collection view
 * layer below; UIKit adds row. */
@implementation NSIndexPath (UIKitAdditions)

+ (instancetype)indexPathForRow:(NSInteger)row inSection:(NSInteger)section
{
	NSUInteger indexes[2] = { (NSUInteger)section, (NSUInteger)row };
	return [self indexPathWithIndexes:indexes length:2];
}

- (NSInteger)row
{
	return (NSInteger)[self indexAtPosition:1];
}

@end
