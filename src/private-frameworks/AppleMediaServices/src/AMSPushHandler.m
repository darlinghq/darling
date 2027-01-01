/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <AppleMediaServices/AppleMediaServices.h>
#import <darling-stub-forwarding.h>

@implementation AMSPushConfiguration

- (instancetype)initWithEnabledActionTypes:(NSSet *)actionTypes
{
	if ((self = [super init]))
		_enabledActionTypes = actionTypes;
	return self;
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

@implementation AMSPushHandler

- (instancetype)initWithConfiguration:(AMSPushConfiguration *)configuration bag:(AMSBag *)bag
{
	if ((self = [super init])) {
		_configuration = configuration;
		_bag = bag;
	}
	return self;
}

- (id)delegate
{
	return self.configuration.delegate;
}

- (void)setDelegate:(id)delegate
{
	self.configuration.delegate = delegate;
}

- (BOOL)shouldHandleNotification:(NSDictionary *)notification
{
	return NO;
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
