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
/* The options an application adds to the share sheet. Darling's share sheet does not show them, so the
 * values and handlers that only its controls would use are not kept. */
#import <UIKit/UIKit.h>

static BOOL sameObject(id a, id b)
{
	return a == b || [a isEqual:b];
}

@interface _UIActivityItemCustomization : NSObject <NSSecureCoding>
@property (nonatomic, readonly, copy) NSString *title;
@property (nonatomic, readonly, copy) NSString *identifier;
@property (nonatomic, readonly, copy) NSString *footerText;
@property (nonatomic) BOOL enabled;
@end

@implementation _UIActivityItemCustomization

+ (BOOL)supportsSecureCoding { return YES; }

+ (instancetype)actionCustomizationWithTitle:(NSString *)title identifier:(NSString *)identifier
                                  footerText:(NSString *)footerText handler:(void (^)(void))handler
{
	return [[self alloc] _initWithTitle:title identifier:identifier footerText:footerText];
}

+ (instancetype)switchCustomizationWithTitle:(NSString *)title identifier:(NSString *)identifier
                                  footerText:(NSString *)footerText value:(BOOL)value
                         valueChangedHandler:(void (^)(BOOL value))handler
{
	return [[self alloc] _initWithTitle:title identifier:identifier footerText:footerText];
}

+ (instancetype)textFieldCustomizationWithText:(NSString *)text placeholder:(NSString *)placeholder
                                    identifier:(NSString *)identifier footerText:(NSString *)footerText
                            textChangedHandler:(void (^)(NSString *text))handler
{
	return [[self alloc] _initWithTitle:text identifier:identifier footerText:footerText];
}

+ (instancetype)pickerCustomizationWithIdentifier:(NSString *)identifier options:(NSArray *)options
                              selectedOptionIndex:(NSInteger)index footerText:(NSString *)footerText
                              valueChangedHandler:(void (^)(NSInteger index))handler
{
	return [[self alloc] _initWithTitle:nil identifier:identifier footerText:footerText];
}

- (instancetype)_initWithTitle:(NSString *)title identifier:(NSString *)identifier footerText:(NSString *)footerText
{
	if ((self = [super init])) {
		_title = [title copy];
		_identifier = [identifier copy];
		_footerText = [footerText copy];
		_enabled = YES;
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	self = [self _initWithTitle:[coder decodeObjectOfClass:[NSString class] forKey:@"title"]
	                 identifier:[coder decodeObjectOfClass:[NSString class] forKey:@"identifier"]
	                 footerText:[coder decodeObjectOfClass:[NSString class] forKey:@"footerText"]];
	if (self != nil)
		_enabled = [coder decodeBoolForKey:@"enabled"];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_title forKey:@"title"];
	[coder encodeObject:_identifier forKey:@"identifier"];
	[coder encodeObject:_footerText forKey:@"footerText"];
	[coder encodeBool:_enabled forKey:@"enabled"];
}

- (BOOL)isEqual:(id)other
{
	if (![other isKindOfClass:[_UIActivityItemCustomization class]])
		return NO;
	_UIActivityItemCustomization *o = other;
	return sameObject(_title, o.title) && sameObject(_identifier, o.identifier) &&
	       sameObject(_footerText, o.footerText) && _enabled == o.enabled;
}

- (NSUInteger)hash { return [_identifier hash]; }

@end

@interface _UIActivityItemCustomizationGroup : NSObject <NSSecureCoding>
@property (nonatomic, readonly, copy) NSString *name;
@property (nonatomic, readonly, copy) NSString *identifier;
@property (nonatomic, readonly, copy) NSArray<_UIActivityItemCustomization *> *customizations;
@end

@implementation _UIActivityItemCustomizationGroup

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)_initGroupWithName:(NSString *)name identifier:(NSString *)identifier
                    customizations:(NSArray<_UIActivityItemCustomization *> *)customizations
{
	if ((self = [super init])) {
		_name = [name copy];
		_identifier = [identifier copy];
		_customizations = [customizations copy];
	}
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self _initGroupWithName:[coder decodeObjectOfClass:[NSString class] forKey:@"name"]
	                     identifier:[coder decodeObjectOfClass:[NSString class] forKey:@"identifier"]
	                 customizations:[coder decodeArrayOfObjectsOfClass:[_UIActivityItemCustomization class]
	                                                                  forKey:@"customizations"]];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_name forKey:@"name"];
	[coder encodeObject:_identifier forKey:@"identifier"];
	[coder encodeObject:_customizations forKey:@"customizations"];
}

- (BOOL)isEqual:(id)other
{
	if (![other isKindOfClass:[_UIActivityItemCustomizationGroup class]])
		return NO;
	_UIActivityItemCustomizationGroup *o = other;
	return sameObject(_name, o.name) && sameObject(_identifier, o.identifier) &&
	       sameObject(_customizations, o.customizations);
}

- (NSUInteger)hash { return [_identifier hash]; }

@end
