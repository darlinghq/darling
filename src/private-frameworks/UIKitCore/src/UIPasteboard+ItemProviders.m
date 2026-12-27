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
#import "UIKitPrivate.h"
#import <objc/runtime.h>

static const void *const providersKey = &providersKey;
static const void *const countKey = &countKey;
static const void *const pendingKey = &pendingKey;

@implementation UIPasteboard (UIKitItemProviders)

/* The representations are written once every one of them has loaded; item
 * providers report their data asynchronously, so that is later.  Until then
 * the pasteboard holds one item per provider with the provider's types (see
 * -_pendingItemTypes).  A later change of the pasteboard wins over a slow
 * provider. */
- (void)setItemProviders:(NSArray<NSItemProvider *> *)itemProviders localOnly:(BOOL)localOnly
          expirationDate:(NSDate *)expirationDate
{
	NSArray<NSItemProvider *> *providers = [itemProviders copy] ?: @[];
	[self setItems:@[]];
	NSInteger start = [self changeCount];
	objc_setAssociatedObject(self, providersKey, providers, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	objc_setAssociatedObject(self, countKey, @(start), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	NSMutableArray<NSMutableDictionary *> *items = [NSMutableArray array];
	dispatch_group_t group = dispatch_group_create();
	objc_setAssociatedObject(self, pendingKey, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	void (^write)(void) = ^{
		if ([self changeCount] != start)
			return;
		objc_setAssociatedObject(self, pendingKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		NSDictionary *options = expirationDate != nil
			? @{UIPasteboardOptionExpirationDate: expirationDate, UIPasteboardOptionLocalOnly: @(localOnly)}
			: @{UIPasteboardOptionLocalOnly: @(localOnly)};
		@synchronized(items) {
			[self setItems:items options:options];
		}
		objc_setAssociatedObject(self, countKey, @([self changeCount]), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	};
	for (NSItemProvider *provider in providers) {
		NSMutableDictionary *item = [NSMutableDictionary dictionary];
		[items addObject:item];
		for (NSString *type in [provider registeredTypeIdentifiers]) {
			dispatch_group_enter(group);
			[provider loadDataRepresentationForTypeIdentifier:type completionHandler:^(NSData *data, NSError *error) {
				if (data != nil) {
					@synchronized(items) {
						item[type] = data;
					}
				}
				dispatch_group_leave(group);
			}];
		}
	}
	if (dispatch_group_wait(group, DISPATCH_TIME_NOW) != 0)
		dispatch_group_notify(group, dispatch_get_main_queue(), write);
	else
		write();
}

/* The types of the items of providers whose data is still loading, one list
 * per provider; nil when no such write is pending. */
- (NSArray<NSArray<NSString *> *> *)_pendingItemTypes
{
	if (![objc_getAssociatedObject(self, pendingKey) boolValue] ||
	    [objc_getAssociatedObject(self, countKey) integerValue] != [self changeCount])
		return nil;
	NSMutableArray *types = [NSMutableArray array];
	for (NSItemProvider *provider in objc_getAssociatedObject(self, providersKey))
		[types addObject:[provider registeredTypeIdentifiers]];
	return types;
}

- (void)setItemProviders:(NSArray<NSItemProvider *> *)itemProviders
{
	[self setItemProviders:itemProviders localOnly:NO expirationDate:nil];
}

- (NSArray<NSItemProvider *> *)itemProviders
{
	NSArray *own = objc_getAssociatedObject(self, providersKey);
	if (own != nil && [objc_getAssociatedObject(self, countKey) integerValue] == [self changeCount])
		return own;
	NSMutableArray *providers = [NSMutableArray array];
	for (NSDictionary *item in [self items]) {
		NSItemProvider *provider = [[NSItemProvider alloc] init];
		for (NSString *type in item) {
			id value = item[type];
			NSData *data = [value isKindOfClass:[NSString class]] ? [value dataUsingEncoding:NSUTF8StringEncoding] : value;
			[provider registerDataRepresentationForTypeIdentifier:type
				visibility:NSItemProviderRepresentationVisibilityAll
				loadHandler:^NSProgress *(void (^completion)(NSData *, NSError *)) {
					completion(data, nil);
					return nil;
				}];
		}
		[providers addObject:provider];
	}
	return providers;
}

- (void)setObjects:(NSArray<id<NSItemProviderWriting>> *)objects localOnly:(BOOL)localOnly
    expirationDate:(NSDate *)expirationDate
{
	NSMutableArray *providers = [NSMutableArray array];
	for (id<NSItemProviderWriting> object in objects)
		[providers addObject:[[NSItemProvider alloc] initWithObject:object]];
	[self setItemProviders:providers localOnly:localOnly expirationDate:expirationDate];
}

- (void)setObjects:(NSArray<id<NSItemProviderWriting>> *)objects
{
	[self setObjects:objects localOnly:NO expirationDate:nil];
}

@end
