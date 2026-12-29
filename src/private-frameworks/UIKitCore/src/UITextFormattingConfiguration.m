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
/* What a text formatting view shows: components, in groups, in a configuration.
 *
 * Declarations: Apple's documentation of UITextFormattingViewController. The values of the constants, the default
 * configuration and how the objects compare were read with public API on macOS 26.7.3.
 *
 * Known differences: macOS compares the key of a component, and the array of a group, by pointer; here they compare by
 * value.  A group made with +new does not equal its copy there.  macOS also codes the font picker configuration, whose
 * class does not support coding here.  The keys that macOS uses in archives are not known, so an archive made
 * there may decode to an object without its content.
 * Test: tests/src/uikit_text_formatting_configuration.m */
#import "UIKitPrivate.h"
#import <UIKit/UITextFormattingViewController.h>
#import <UIKit/UITextFormattingViewControllerConfiguration.h>

/* The value is the name with "Component" in place of "ComponentKey". */
#define COMPONENT(name) \
	UITextFormattingViewControllerComponentKey const UITextFormattingViewController##name##ComponentKey = \
		@"UITextFormattingViewController" #name "Component";
COMPONENT(FormattingStyles)
COMPONENT(FontAttributes)
COMPONENT(FontPicker)
COMPONENT(FontSize)
COMPONENT(FontPointSize)
COMPONENT(TextAlignment)
COMPONENT(TextAlignmentAndJustification)
COMPONENT(TextIndentation)
COMPONENT(LineHeight)
COMPONENT(ListStyles)
COMPONENT(TextColor)
COMPONENT(Highlight)
COMPONENT(HighlightPicker)

@implementation UITextFormattingViewControllerComponent
@synthesize componentKey = _componentKey, preferredSize = _preferredSize;

- (instancetype)initWithComponentKey:(UITextFormattingViewControllerComponentKey)componentKey
                       preferredSize:(UITextFormattingViewControllerComponentSize)preferredSize
{
	if ((self = [super init])) {
		_componentKey = [componentKey copy];
		_preferredSize = preferredSize;
	}
	return self;
}

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass:[UITextFormattingViewControllerComponent class]])
		return NO;
	UITextFormattingViewControllerComponent *other = object;
	return _preferredSize == other->_preferredSize
	       && (_componentKey == other->_componentKey || [_componentKey isEqualToString:other->_componentKey]);
}

- (NSUInteger)hash { return [_componentKey hash] ^ (NSUInteger)_preferredSize; }

- (id)copyWithZone:(NSZone *)zone
{
	return [[[self class] allocWithZone:zone] initWithComponentKey:_componentKey preferredSize:_preferredSize];
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self initWithComponentKey:[coder decodeObjectOfClass:[NSString class] forKey:@"componentKey"]
	                    preferredSize:[coder decodeIntegerForKey:@"preferredSize"]];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_componentKey forKey:@"componentKey"];
	[coder encodeInteger:_preferredSize forKey:@"preferredSize"];
}
@end

@implementation UITextFormattingViewControllerComponentGroup
@synthesize components = _components;

- (instancetype)initWithComponents:(NSArray<UITextFormattingViewControllerComponent *> *)components
{
	if ((self = [super init]))
		_components = [components copy];
	return self;
}

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass:[UITextFormattingViewControllerComponentGroup class]])
		return NO;
	UITextFormattingViewControllerComponentGroup *other = object;
	return _components == other->_components || [_components isEqualToArray:other->_components];
}

- (NSUInteger)hash { return [_components hash]; }

- (id)copyWithZone:(NSZone *)zone { return [[[self class] allocWithZone:zone] initWithComponents:_components]; }

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self initWithComponents:[coder decodeArrayOfObjectsOfClass:[UITextFormattingViewControllerComponent class]
	                                                            forKey:@"components"] ?: @[]];
}

- (void)encodeWithCoder:(NSCoder *)coder { [coder encodeObject:_components forKey:@"components"]; }
@end

static UITextFormattingViewControllerComponent *component(UITextFormattingViewControllerComponentKey key,
                                                          UITextFormattingViewControllerComponentSize size)
{
	return [[UITextFormattingViewControllerComponent alloc] initWithComponentKey:key preferredSize:size];
}

/* Configurations compare by identity, as on macOS. */
@implementation UITextFormattingViewControllerConfiguration
@synthesize groups = _groups, fontPickerConfiguration = _fontPickerConfiguration;

- (instancetype)init
{
	NSArray *styles = @[component(UITextFormattingViewControllerFormattingStylesComponentKey,
	                              UITextFormattingViewControllerComponentSizeExtraLarge)];
	NSArray *attributes = @[
		component(UITextFormattingViewControllerFontAttributesComponentKey, UITextFormattingViewControllerComponentSizeExtraLarge),
		component(UITextFormattingViewControllerTextColorComponentKey, UITextFormattingViewControllerComponentSizeMini),
		component(UITextFormattingViewControllerFontPickerComponentKey, UITextFormattingViewControllerComponentSizeRegular),
		component(UITextFormattingViewControllerFontSizeComponentKey, UITextFormattingViewControllerComponentSizeSmall),
		component(UITextFormattingViewControllerHighlightComponentKey, UITextFormattingViewControllerComponentSizeMini),
		component(UITextFormattingViewControllerTextAlignmentComponentKey, UITextFormattingViewControllerComponentSizeRegular),
		component(UITextFormattingViewControllerListStylesComponentKey, UITextFormattingViewControllerComponentSizeRegular),
	];
	return [self initWithGroups:@[
		[[UITextFormattingViewControllerComponentGroup alloc] initWithComponents:styles],
		[[UITextFormattingViewControllerComponentGroup alloc] initWithComponents:attributes],
	]];
}

- (instancetype)initWithGroups:(NSArray<UITextFormattingViewControllerComponentGroup *> *)groups
{
	if ((self = [super init]))
		_groups = [groups copy];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UITextFormattingViewControllerConfiguration *copy = [[[self class] allocWithZone:zone] initWithGroups:_groups];
	[copy setFontPickerConfiguration:_fontPickerConfiguration];
	return copy;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)initWithCoder:(NSCoder *)coder
{
	return [self initWithGroups:[coder decodeArrayOfObjectsOfClass:[UITextFormattingViewControllerComponentGroup class]
	                                                        forKey:@"groups"] ?: @[]];
}

- (void)encodeWithCoder:(NSCoder *)coder { [coder encodeObject:_groups forKey:@"groups"]; }
@end

@implementation UITextFormattingViewController
@end

@implementation UITextFormattingViewControllerFormattingDescriptor
@synthesize strikethroughPresent = _strikethroughPresent;
@end

@implementation UITextFormattingViewControllerChangeValue
@end
