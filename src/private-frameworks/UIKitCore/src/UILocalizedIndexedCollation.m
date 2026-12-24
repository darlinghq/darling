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

/* The Latin collation: A to Z and "#" for everything else (observed for
 * English on macOS 27.3).  Tables for other scripts are not implemented. */
@implementation UILocalizedIndexedCollation {
	NSArray<NSString *> *_titles;
}

+ (instancetype)currentCollation
{
	static UILocalizedIndexedCollation *collation;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ collation = [[UILocalizedIndexedCollation alloc] init]; });
	return collation;
}

- (instancetype)init
{
	if ((self = [super init])) {
		NSMutableArray *titles = [NSMutableArray arrayWithCapacity:27];
		for (unichar c = 'A'; c <= 'Z'; c++)
			[titles addObject:[NSString stringWithCharacters:&c length:1]];
		[titles addObject:@"#"];
		_titles = [titles copy];
	}
	return self;
}

- (NSArray<NSString *> *)sectionTitles { return _titles; }
- (NSArray<NSString *> *)sectionIndexTitles { return _titles; }
- (NSInteger)sectionForSectionIndexTitleAtIndex:(NSInteger)index { return index; }

static NSString *collationString(id object, SEL selector)
{
	if (selector == NULL || ![object respondsToSelector:selector])
		return @"";
	id value = ((id (*)(id, SEL))[object methodForSelector:selector])(object, selector);
	return [value isKindOfClass:[NSString class]] ? value : @"";
}

- (NSInteger)sectionForObject:(id)object collationStringSelector:(SEL)selector
{
	NSInteger other = (NSInteger)[_titles count] - 1;
	NSString *string = collationString(object, selector);
	if ([string length] == 0)
		return other;
	NSString *first = [[string substringWithRange:[string rangeOfComposedCharacterSequenceAtIndex:0]]
		stringByFoldingWithOptions:NSDiacriticInsensitiveSearch | NSCaseInsensitiveSearch
		                    locale:[NSLocale currentLocale]];
	unichar c = [[first uppercaseString] characterAtIndex:0];
	return c >= 'A' && c <= 'Z' ? c - 'A' : other;
}

- (NSArray *)sortedArrayFromArray:(NSArray *)array collationStringSelector:(SEL)selector
{
	return [array sortedArrayUsingComparator:^NSComparisonResult(id a, id b) {
		return [collationString(a, selector) localizedStandardCompare:collationString(b, selector)];
	}];
}

@end
