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

static const void *const teamKey = &teamKey;
static const void *const sizeKey = &sizeKey;
static const void *const styleKey = &styleKey;

@implementation NSItemProvider (UIKitAdditions)

- (NSData *)teamData { return objc_getAssociatedObject(self, teamKey); }
- (void)setTeamData:(NSData *)data { objc_setAssociatedObject(self, teamKey, data, OBJC_ASSOCIATION_COPY); }

- (CGSize)preferredPresentationSize
{
	NSValue *value = objc_getAssociatedObject(self, sizeKey);
	CGSize size = CGSizeZero;
	[value getValue:&size];
	return size;
}

- (void)setPreferredPresentationSize:(CGSize)size
{
	objc_setAssociatedObject(self, sizeKey, [NSValue valueWithBytes:&size objCType:@encode(CGSize)], OBJC_ASSOCIATION_RETAIN);
}

- (UIPreferredPresentationStyle)preferredPresentationStyle
{
	return (UIPreferredPresentationStyle)[objc_getAssociatedObject(self, styleKey) integerValue];
}

- (void)setPreferredPresentationStyle:(UIPreferredPresentationStyle)style
{
	objc_setAssociatedObject(self, styleKey, @(style), OBJC_ASSOCIATION_RETAIN);
}

@end

static NSError *unreadable(void)
{
	return [NSError errorWithDomain:NSItemProviderErrorDomain code:NSItemProviderUnavailableCoercionError userInfo:nil];
}

@implementation UIImage (UIKitItemProvider)

+ (NSArray<NSString *> *)readableTypeIdentifiersForItemProvider
{
	return @[@"public.png", @"public.jpeg", @"com.compuserve.gif", @"public.tiff", @"public.image"];
}

+ (instancetype)objectWithItemProviderData:(NSData *)data typeIdentifier:(NSString *)type error:(NSError **)error
{
	UIImage *image = [self imageWithData:data];
	if (image == nil && error != NULL)
		*error = unreadable();
	return image;
}

+ (NSArray<NSString *> *)writableTypeIdentifiersForItemProvider { return @[@"public.png", @"public.jpeg"]; }
- (NSArray<NSString *> *)writableTypeIdentifiersForItemProvider { return [[self class] writableTypeIdentifiersForItemProvider]; }

- (NSProgress *)loadDataWithTypeIdentifier:(NSString *)type
          forItemProviderCompletionHandler:(void (^)(NSData *, NSError *))completionHandler
{
	NSData *data = [type isEqualToString:@"public.jpeg"] ? UIImageJPEGRepresentation(self, 1) : UIImagePNGRepresentation(self);
	completionHandler(data, data != nil ? nil : unreadable());
	return nil;
}

@end

/* A colour is written as an array of its red, green, blue and alpha
 * components, the form UIPasteboard stores it in. */
@implementation UIColor (UIKitItemProvider)

+ (NSArray<NSString *> *)readableTypeIdentifiersForItemProvider { return @[@"com.apple.uikit.color"]; }
+ (NSArray<NSString *> *)writableTypeIdentifiersForItemProvider { return @[@"com.apple.uikit.color"]; }
- (NSArray<NSString *> *)writableTypeIdentifiersForItemProvider { return @[@"com.apple.uikit.color"]; }

+ (instancetype)objectWithItemProviderData:(NSData *)data typeIdentifier:(NSString *)type error:(NSError **)error
{
	NSArray *c = [NSPropertyListSerialization propertyListWithData:data options:0 format:NULL error:NULL];
	if (![c isKindOfClass:[NSArray class]] || [c count] != 4) {
		if (error != NULL)
			*error = unreadable();
		return nil;
	}
	return [[self alloc] initWithRed:[c[0] doubleValue] green:[c[1] doubleValue] blue:[c[2] doubleValue]
		alpha:[c[3] doubleValue]];
}

- (NSProgress *)loadDataWithTypeIdentifier:(NSString *)type
          forItemProviderCompletionHandler:(void (^)(NSData *, NSError *))completionHandler
{
	CGFloat r = 0, g = 0, b = 0, a = 0, white = 0;
	if (![self getRed:&r green:&g blue:&b alpha:&a]) {
		if (![self getWhite:&white alpha:&a]) {
			completionHandler(nil, unreadable());
			return nil;
		}
		r = g = b = white;
	}
	completionHandler([NSPropertyListSerialization dataWithPropertyList:@[@(r), @(g), @(b), @(a)]
		format:NSPropertyListBinaryFormat_v1_0 options:0 error:NULL], nil);
	return nil;
}

@end
