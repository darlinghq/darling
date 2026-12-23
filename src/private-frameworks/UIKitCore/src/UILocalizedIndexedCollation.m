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


#import <UIKit/UILocalizedIndexedCollation.h>
#include <objc/message.h>

/* Sections A to Z followed by "#" for everything else.  Only the Latin
 * alphabet is provided; the localised tables of other scripts are not. */

static NSString *collationString(id object, SEL selector)
{
	return ((NSString *(*)(id, SEL))objc_msgSend)(object, selector) ?: @"";
}

@implementation UILocalizedIndexedCollation {
	NSArray<NSString *> *_titles;
}

+ (instancetype)currentCollation
{
	UILocalizedIndexedCollation *collation = [[self alloc] init];
	NSMutableArray *titles = [NSMutableArray array];
	for (unichar c = 'A'; c <= 'Z'; c++)
		[titles addObject:[NSString stringWithCharacters:&c length:1]];
	[titles addObject:@"#"];
	collation->_titles = [titles copy];
	return collation;
}

- (NSArray<NSString *> *)sectionTitles { return _titles; }
- (NSArray<NSString *> *)sectionIndexTitles { return _titles; }
- (NSInteger)sectionForSectionIndexTitleAtIndex:(NSInteger)indexTitleIndex { return indexTitleIndex; }

- (NSInteger)sectionForObject:(id)object collationStringSelector:(SEL)selector
{
	NSString *string = collationString(object, selector);
	if (string.length) {
		NSString *first = [[string substringWithRange:[string rangeOfComposedCharacterSequenceAtIndex:0]]
		    stringByFoldingWithOptions:NSDiacriticInsensitiveSearch | NSCaseInsensitiveSearch locale:[NSLocale currentLocale]];
		unichar c = [first.uppercaseString characterAtIndex:0];
		if (c >= 'A' && c <= 'Z')
			return c - 'A';
	}
	return (NSInteger)_titles.count - 1;
}

- (NSArray *)sortedArrayFromArray:(NSArray *)array collationStringSelector:(SEL)selector
{
	return [array sortedArrayWithOptions:NSSortStable usingComparator:^NSComparisonResult(id a, id b) {
		return [collationString(a, selector) localizedCaseInsensitiveCompare:collationString(b, selector)];
	}];
}

@end
