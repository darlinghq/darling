/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <BaseBoard/BaseBoard.h>
#import <darling-stub-forwarding.h>

// Source: WebKit BaseBoardSPI.h @ 2db97d61d769 (declarations only). No Apple binary or private source was read.

@implementation BSSettings

- (instancetype)init
{
	if ((self = [super init]))
		_darlingSettings = [[NSMutableDictionary alloc] init];
	return self;
}

- (void)dealloc
{
	[_darlingSettings release];
	[super dealloc];
}

- (id)objectForSetting:(NSUInteger)setting
{
	return [_darlingSettings objectForKey:@(setting)];
}

// Always an immutable BSSettings, whatever the receiver's class.
- (id)copyWithZone:(NSZone *)zone
{
	BSSettings *copy = [[BSSettings allocWithZone:zone] init];
	[copy->_darlingSettings setDictionary:_darlingSettings];
	return copy;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
	return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
	DarlingStubForwardInvocation(self, anInvocation);
}

@end

@implementation BSMutableSettings

- (void)setObject:(id)object forSetting:(NSUInteger)setting
{
	if (object == nil)
		[NSException raise:NSInvalidArgumentException format:@"-[BSMutableSettings setObject:forSetting:]: nil object"];
	[_darlingSettings setObject:object forKey:@(setting)];
}

@end
