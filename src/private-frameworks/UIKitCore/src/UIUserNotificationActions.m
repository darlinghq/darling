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

NSString *const UIUserNotificationTextInputActionButtonTitleKey = @"UIUserNotificationTextInputActionButtonTitleKey";
NSString *const UIUserNotificationActionResponseTypedTextKey = @"UIUserNotificationActionResponseTypedTextKey";

@implementation UIUserNotificationAction {
@public
	NSString *_identifier;
	NSString *_title;
	UIUserNotificationActionBehavior _behavior;
	NSDictionary *_parameters;
	UIUserNotificationActivationMode _activationMode;
	BOOL _authenticationRequired;
	BOOL _destructive;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
	if ((self = [super init]))
		_parameters = @{};
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_identifier = [[coder decodeObjectOfClass:[NSString class] forKey:@"identifier"] copy];
		_title = [[coder decodeObjectOfClass:[NSString class] forKey:@"title"] copy];
		_behavior = (UIUserNotificationActionBehavior)[coder decodeIntegerForKey:@"behavior"];
		_parameters = [[coder decodeObjectOfClasses:[NSSet setWithObjects:[NSDictionary class], [NSString class],
			[NSNumber class], nil] forKey:@"parameters"] copy] ?: @{};
		_activationMode = (UIUserNotificationActivationMode)[coder decodeIntegerForKey:@"activationMode"];
		_authenticationRequired = [coder decodeBoolForKey:@"authenticationRequired"];
		_destructive = [coder decodeBoolForKey:@"destructive"];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_identifier forKey:@"identifier"];
	[coder encodeObject:_title forKey:@"title"];
	[coder encodeInteger:(NSInteger)_behavior forKey:@"behavior"];
	[coder encodeObject:_parameters forKey:@"parameters"];
	[coder encodeInteger:(NSInteger)_activationMode forKey:@"activationMode"];
	[coder encodeBool:_authenticationRequired forKey:@"authenticationRequired"];
	[coder encodeBool:_destructive forKey:@"destructive"];
}

static UIUserNotificationAction *copyAction(UIUserNotificationAction *from, Class toClass)
{
	UIUserNotificationAction *copy = [[toClass alloc] init];
	copy->_identifier = [from->_identifier copy];
	copy->_title = [from->_title copy];
	copy->_behavior = from->_behavior;
	copy->_parameters = [from->_parameters copy];
	copy->_activationMode = from->_activationMode;
	copy->_authenticationRequired = from->_authenticationRequired;
	copy->_destructive = from->_destructive;
	return copy;
}

- (id)copyWithZone:(NSZone *)zone { return copyAction(self, [UIUserNotificationAction class]); }
- (id)mutableCopyWithZone:(NSZone *)zone { return copyAction(self, [UIMutableUserNotificationAction class]); }

- (NSString *)identifier { return _identifier; }
- (NSString *)title { return _title; }
- (UIUserNotificationActionBehavior)behavior { return _behavior; }
- (NSDictionary *)parameters { return _parameters; }
- (UIUserNotificationActivationMode)activationMode { return _activationMode; }
- (BOOL)isAuthenticationRequired { return _authenticationRequired; }
- (BOOL)isDestructive { return _destructive; }

@end

@implementation UIMutableUserNotificationAction
@dynamic identifier, title, behavior, parameters, activationMode, authenticationRequired, destructive;

- (void)setIdentifier:(NSString *)value { _identifier = [value copy]; }
- (void)setTitle:(NSString *)value { _title = [value copy]; }
- (void)setBehavior:(UIUserNotificationActionBehavior)value { _behavior = value; }
- (void)setParameters:(NSDictionary *)value { _parameters = [value copy] ?: @{}; }
- (void)setActivationMode:(UIUserNotificationActivationMode)value { _activationMode = value; }
- (void)setAuthenticationRequired:(BOOL)value { _authenticationRequired = value; }
- (void)setDestructive:(BOOL)value { _destructive = value; }
- (id)copyWithZone:(NSZone *)zone { return copyAction(self, [UIMutableUserNotificationAction class]); }

@end

@implementation UIUserNotificationCategory {
@public
	NSString *_identifier;
	NSMutableDictionary<NSNumber *, NSArray *> *_actions;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (instancetype)init
{
	if ((self = [super init]))
		_actions = [NSMutableDictionary dictionary];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [self init])) {
		_identifier = [[coder decodeObjectOfClass:[NSString class] forKey:@"identifier"] copy];
		NSDictionary *actions = [coder decodeObjectOfClasses:[NSSet setWithObjects:[NSDictionary class], [NSNumber class],
			[NSArray class], [UIUserNotificationAction class], [UIMutableUserNotificationAction class], nil] forKey:@"actions"];
		if (actions != nil)
			[_actions addEntriesFromDictionary:actions];
	}
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:_identifier forKey:@"identifier"];
	[coder encodeObject:_actions forKey:@"actions"];
}

static UIUserNotificationCategory *copyCategory(UIUserNotificationCategory *from, Class toClass)
{
	UIUserNotificationCategory *copy = [[toClass alloc] init];
	copy->_identifier = [from->_identifier copy];
	[copy->_actions addEntriesFromDictionary:from->_actions];
	return copy;
}

- (id)copyWithZone:(NSZone *)zone { return copyCategory(self, [UIUserNotificationCategory class]); }
- (id)mutableCopyWithZone:(NSZone *)zone { return copyCategory(self, [UIMutableUserNotificationCategory class]); }
- (NSString *)identifier { return _identifier; }
- (NSArray<UIUserNotificationAction *> *)actionsForContext:(UIUserNotificationActionContext)context
{
	return _actions[@(context)];
}

@end

@implementation UIMutableUserNotificationCategory
@dynamic identifier;

- (void)setIdentifier:(NSString *)value { _identifier = [value copy]; }
- (void)setActions:(NSArray<UIUserNotificationAction *> *)actions forContext:(UIUserNotificationActionContext)context
{
	if (actions == nil)
		[_actions removeObjectForKey:@(context)];
	else
		_actions[@(context)] = [actions copy];
}
- (id)copyWithZone:(NSZone *)zone { return copyCategory(self, [UIMutableUserNotificationCategory class]); }

@end
