/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <BaseBoard/BaseBoard.h>
#import "BSStubForwarding.h"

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

BS_STUB_FORWARDING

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

BS_STUB_FORWARDING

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
	return _responder != nil && !_responseSent;
}

- (void)sendResponse:(BSActionResponse *)response
{
	if (![self canSendResponse])
		[NSException raise:NSInternalInconsistencyException format:@"-[BSAction sendResponse:]: no responder or already responded"];
	_responseSent = YES;
	_responder->_darlingHandler(response);
}

BS_STUB_FORWARDING

@end
