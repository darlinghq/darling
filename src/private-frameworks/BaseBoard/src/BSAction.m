/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <BaseBoard/BaseBoard.h>
#import <darling-stub-forwarding.h>

// Source: WebKit BaseBoardSPI.h @ 2db97d61d769 (declarations only). No Apple binary or private source was read.

@implementation BSActionResponse

@synthesize error = _error;

+ (instancetype)response
{
	return [[[self alloc] init] autorelease];
}

+ (instancetype)responseForError:(NSError *)error
{
	BSActionResponse *response = [[[self alloc] init] autorelease];
	response->_error = [error retain];
	return response;
}

- (void)dealloc
{
	[_error release];
	[super dealloc];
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

@implementation BSActionResponder

+ (BSActionResponder *)responderWithHandler:(BSActionResponseHandler)handler
{
	if (handler == nil)
		[NSException raise:NSInvalidArgumentException format:@"+[BSActionResponder responderWithHandler:]: nil handler"];
	BSActionResponder *responder = [[[self alloc] init] autorelease];
	responder->_darlingHandler = [handler copy];
	return responder;
}

- (void)dealloc
{
	[_darlingHandler release];
	[super dealloc];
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

@implementation BSAction

@synthesize info = _info;

- (instancetype)initWithInfo:(BSSettings *)info responder:(BSActionResponder *)responder
{
	if ((self = [super init])) {
		_info = [info copy];
		_responder = [responder retain];
	}
	return self;
}

- (void)dealloc
{
	[_info release];
	[_responder release];
	[super dealloc];
}

- (BOOL)canSendResponse
{
	return _responder != nil && __c11_atomic_load(&_responseSent, __ATOMIC_ACQUIRE) == 0;
}

- (void)sendResponse:(BSActionResponse *)response
{
	int expected = 0;
	if (_responder == nil || !__c11_atomic_compare_exchange_strong(&_responseSent, &expected, 1, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
		[NSException raise:NSInternalInconsistencyException format:@"-[BSAction sendResponse:]: no responder or already responded"];
	_responder->_darlingHandler(response);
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
