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

@implementation UIPasteConfiguration

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
	if ((self = [super init]))
		_acceptableTypeIdentifiers = @[];
	return self;
}

- (instancetype)initWithAcceptableTypeIdentifiers:(NSArray<NSString *> *)types
{
	if ((self = [self init]))
		_acceptableTypeIdentifiers = [types copy];
	return self;
}

- (instancetype)initWithTypeIdentifiersForAcceptingClass:(Class<NSItemProviderReading>)aClass
{
	return [self initWithAcceptableTypeIdentifiers:[(id)aClass readableTypeIdentifiersForItemProvider]];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	NSSet *classes = [NSSet setWithObjects:[NSArray class], [NSString class], nil];
	return [self initWithAcceptableTypeIdentifiers:[coder decodeObjectOfClasses:classes forKey:@"types"] ?: @[]];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_acceptableTypeIdentifiers forKey:@"types"];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [[[self class] alloc] initWithAcceptableTypeIdentifiers:_acceptableTypeIdentifiers];
}

- (void)addAcceptableTypeIdentifiers:(NSArray<NSString *> *)types
{
	self.acceptableTypeIdentifiers = [_acceptableTypeIdentifiers arrayByAddingObjectsFromArray:types];
}

- (void)addTypeIdentifiersForAcceptingClass:(Class<NSItemProviderReading>)aClass
{
	[self addAcceptableTypeIdentifiers:[(id)aClass readableTypeIdentifiersForItemProvider]];
}

@end

static const void *const configurationKey = &configurationKey;

@implementation UIResponder (UIPasteConfigurationSupporting)

- (UIPasteConfiguration *)pasteConfiguration { return objc_getAssociatedObject(self, configurationKey); }
- (void)setPasteConfiguration:(UIPasteConfiguration *)configuration
{
	objc_setAssociatedObject(self, configurationKey, configuration, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

/* A responder accepts providers that conform to one of the types of its paste
 * configuration. */
- (BOOL)canPasteItemProviders:(NSArray<NSItemProvider *> *)providers
{
	for (NSItemProvider *provider in providers)
		for (NSString *type in self.pasteConfiguration.acceptableTypeIdentifiers)
			if ([provider hasItemConformingToTypeIdentifier:type])
				return YES;
	return NO;
}

- (void)pasteItemProviders:(NSArray<NSItemProvider *> *)providers { }

@end
