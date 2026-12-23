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
#import <UIKit/UIApplicationShortcutItem.h>

/* Items are kept and returned; a Mac shows them in the Dock menu, which is not
 * populated from them yet. */
@implementation UIApplicationShortcutIcon {
	NSInteger _type;
	NSString *_name;
	BOOL _system;
}

- (instancetype)initWithType:(NSInteger)type name:(NSString *)name system:(BOOL)system
{
	if ((self = [super init])) {
		_type = type;
		_name = [name copy];
		_system = system;
	}
	return self;
}

+ (instancetype)iconWithType:(UIApplicationShortcutIconType)type
{
	return [[self alloc] initWithType:type name:nil system:NO];
}

+ (instancetype)iconWithTemplateImageName:(NSString *)name
{
	return [[self alloc] initWithType:-1 name:name system:NO];
}

+ (instancetype)iconWithSystemImageName:(NSString *)name
{
	return [[self alloc] initWithType:-1 name:name system:YES];
}

- (id)copyWithZone:(NSZone *)zone { return self; }

- (BOOL)isEqual:(id)object
{
	if (![object isKindOfClass:[UIApplicationShortcutIcon class]])
		return NO;
	UIApplicationShortcutIcon *other = object;
	return _type == other->_type && _system == other->_system && (_name == other->_name || [_name isEqual:other->_name]);
}

- (NSUInteger)hash { return (NSUInteger)_type ^ [_name hash]; }

@end

@implementation UIApplicationShortcutItem {
	@protected
	NSString *_type;
	NSString *_localizedTitle;
	NSString *_localizedSubtitle;
	UIApplicationShortcutIcon *_icon;
	NSDictionary *_userInfo;
	id _targetContentIdentifier;
}

- (instancetype)initWithType:(NSString *)type localizedTitle:(NSString *)title localizedSubtitle:(NSString *)subtitle
                        icon:(UIApplicationShortcutIcon *)icon userInfo:(NSDictionary *)userInfo
{
	if ((self = [super init])) {
		_type = [type copy];
		_localizedTitle = [title copy];
		_localizedSubtitle = [subtitle copy];
		_icon = [icon copy];
		_userInfo = [userInfo copy];
	}
	return self;
}

- (instancetype)initWithType:(NSString *)type localizedTitle:(NSString *)title
{
	return [self initWithType:type localizedTitle:title localizedSubtitle:nil icon:nil userInfo:nil];
}

- (NSString *)type { return _type; }
- (NSString *)localizedTitle { return _localizedTitle; }
- (NSString *)localizedSubtitle { return _localizedSubtitle; }
- (UIApplicationShortcutIcon *)icon { return _icon; }
- (NSDictionary *)userInfo { return _userInfo; }
- (id)targetContentIdentifier { return _targetContentIdentifier; }

- (id)copyAsClass:(Class)cls
{
	UIApplicationShortcutItem *copy = [[cls alloc] initWithType:_type localizedTitle:_localizedTitle
		localizedSubtitle:_localizedSubtitle icon:_icon userInfo:_userInfo];
	copy->_targetContentIdentifier = [_targetContentIdentifier copy];
	return copy;
}

- (id)copyWithZone:(NSZone *)zone { return [self copyAsClass:[UIApplicationShortcutItem class]]; }
- (id)mutableCopyWithZone:(NSZone *)zone { return [self copyAsClass:[UIMutableApplicationShortcutItem class]]; }

@end

@implementation UIMutableApplicationShortcutItem

@dynamic type, localizedTitle, localizedSubtitle, icon, userInfo, targetContentIdentifier;

- (void)setType:(NSString *)type { _type = [type copy]; }
- (void)setLocalizedTitle:(NSString *)title { _localizedTitle = [title copy]; }
- (void)setLocalizedSubtitle:(NSString *)subtitle { _localizedSubtitle = [subtitle copy]; }
- (void)setIcon:(UIApplicationShortcutIcon *)icon { _icon = [icon copy]; }
- (void)setUserInfo:(NSDictionary *)userInfo { _userInfo = [userInfo copy]; }
- (void)setTargetContentIdentifier:(id)identifier { _targetContentIdentifier = [identifier copy]; }

@end
