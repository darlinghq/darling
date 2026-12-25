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


#import <UIKit/UIKit.h>

@implementation UIMenuDisplayPreferences

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super init]) && [coder containsValueForKey:@"maximumNumberOfTitleLines"])
		[self setMaximumNumberOfTitleLines:[coder decodeIntegerForKey:@"maximumNumberOfTitleLines"]];
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeInteger:[self maximumNumberOfTitleLines] forKey:@"maximumNumberOfTitleLines"];
}

- (id)copyWithZone:(NSZone *)zone
{
	UIMenuDisplayPreferences *copy = [[[self class] allocWithZone:zone] init];
	copy.maximumNumberOfTitleLines = _maximumNumberOfTitleLines;
	return copy;
}
@end

@implementation UIDeferredMenuElementProvider {
	void (^_elementProvider)(void (^)(NSArray<UIMenuElement *> *));
}

+ (instancetype)providerWithElementProvider:(void (^)(void (^)(NSArray<UIMenuElement *> *)))elementProvider
{
	UIDeferredMenuElementProvider *provider = [[self alloc] init];
	provider->_elementProvider = [elementProvider copy];
	return provider;
}

- (void (^)(void (^)(NSArray<UIMenuElement *> *)))_elementProvider { return _elementProvider; }

@end

@implementation UIMenuSystemFindElementGroupConfiguration
- (id)copyWithZone:(NSZone *)zone
{
	UIMenuSystemFindElementGroupConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy.style = _style;
	return copy;
}
@end

@implementation UIMainMenuSystemConfiguration

- (instancetype)init
{
	if ((self = [super init]))
		_findingConfiguration = [[UIMenuSystemFindElementGroupConfiguration alloc] init];
	return self;
}

- (id)copyWithZone:(NSZone *)zone
{
	UIMainMenuSystemConfiguration *copy = [[[self class] allocWithZone:zone] init];
	copy.newScenePreference = _newScenePreference;
	copy.documentPreference = _documentPreference;
	copy.printingPreference = _printingPreference;
	copy.findingPreference = _findingPreference;
	copy.findingConfiguration.style = _findingConfiguration.style;
	copy.toolbarPreference = _toolbarPreference;
	copy.sidebarPreference = _sidebarPreference;
	copy.inspectorPreference = _inspectorPreference;
	copy.textFormattingPreference = _textFormattingPreference;
	return copy;
}

@end

@implementation UIMainMenuSystem {
	UIMainMenuSystemConfiguration *_configuration;
	void (^_buildHandler)(id<UIMenuBuilder>);
}

+ (UIMainMenuSystem *)sharedSystem
{
	static UIMainMenuSystem *shared;
	static dispatch_once_t once;
	dispatch_once(&once, ^{ shared = [[UIMainMenuSystem alloc] init]; });
	return shared;
}

/* Kept for the menu bar builder, which does not consult it yet. */
- (void)setBuildConfiguration:(UIMainMenuSystemConfiguration *)configuration
                 buildHandler:(void (^)(id<UIMenuBuilder>))buildHandler
{
	_configuration = [configuration copy];
	_buildHandler = [buildHandler copy];
}

@end
