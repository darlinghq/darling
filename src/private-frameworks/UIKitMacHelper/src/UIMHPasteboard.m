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

#import <UIKitMacHelper/UIKitMacHelper.h>
#import <AppKit/AppKit.h>

@implementation UIMHPasteboard {
	NSPasteboard *_pasteboard;
}

- (instancetype)initWithPasteboard:(NSPasteboard *)pasteboard
{
	if ((self = [super init]))
		_pasteboard = pasteboard;
	return self;
}

+ (UIMHPasteboard *)generalPasteboard
{
	static UIMHPasteboard *general;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ general = [[UIMHPasteboard alloc] initWithPasteboard:[NSPasteboard generalPasteboard]]; });
	return general;
}

+ (UIMHPasteboard *)pasteboardWithName:(NSString *)name
{
	return [[UIMHPasteboard alloc] initWithPasteboard:[NSPasteboard pasteboardWithName:name]];
}

+ (UIMHPasteboard *)pasteboardWithUniqueName
{
	return [[UIMHPasteboard alloc] initWithPasteboard:[NSPasteboard pasteboardWithUniqueName]];
}

- (NSString *)name
{
	return [_pasteboard name];
}

- (NSInteger)changeCount
{
	return [_pasteboard changeCount];
}

- (NSArray<NSString *> *)types
{
	return [_pasteboard types] ?: @[];
}

- (NSArray<NSDictionary<NSString *, id> *> *)items
{
	NSMutableArray *items = [NSMutableArray array];
	for (NSPasteboardItem *item in [_pasteboard pasteboardItems]) {
		NSMutableDictionary *entry = [NSMutableDictionary dictionary];
		for (NSString *type in [item types]) {
			id value = [type isEqualToString:NSPasteboardTypeString] ? (id)[item stringForType:type]
			                                                         : (id)[item dataForType:type];
			if (value != nil)
				entry[type] = value;
		}
		[items addObject:entry];
	}
	return items;
}

- (NSData *)dataForType:(NSString *)type
{
	return [_pasteboard dataForType:type];
}

- (void)clearContents
{
	[_pasteboard clearContents];
}

- (void)addItems:(NSArray<NSDictionary<NSString *, id> *> *)items
{
	NSMutableArray *objects = [NSMutableArray array];
	for (NSDictionary *entry in items) {
		NSPasteboardItem *item = [[NSPasteboardItem alloc] init];
		for (NSString *type in entry) {
			id value = entry[type];
			if ([value isKindOfClass:[NSString class]])
				[item setString:value forType:type];
			else if ([value isKindOfClass:[NSData class]])
				[item setData:value forType:type];
		}
		[objects addObject:item];
	}
	[_pasteboard writeObjects:objects];
}

- (void)releaseGlobally
{
	[_pasteboard releaseGlobally];
}

@end
