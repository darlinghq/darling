/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef BS_ACTION_H
#define BS_ACTION_H

#import <Foundation/Foundation.h>
#import <BaseBoard/BSSettings.h>

// Declarations: WebKit Source/WebKit/Platform/spi/ios/BaseBoardSPI.h @ 2db97d61d769 (BSD-2). See PROVENANCE.
@interface BSActionResponse : NSObject {
@private
	NSError *_error;
}
+ (instancetype)response;
+ (instancetype)responseForError:(NSError *)error;
@property (nonatomic, retain, readonly) NSError *error;
@end

typedef void(^BSActionResponseHandler)(BSActionResponse *response);

@interface BSActionResponder : NSObject {
@package
	BSActionResponseHandler _darlingHandler;
}
+ (BSActionResponder *)responderWithHandler:(BSActionResponseHandler)handler;
@end

@interface BSAction : NSObject {
@private
	BSSettings *_info;
	BSActionResponder *_responder;
	_Atomic(int) _responseSent;
}
- (instancetype)initWithInfo:(BSSettings *)info responder:(BSActionResponder *)responder;
- (BOOL)canSendResponse;
- (void)sendResponse:(BSActionResponse *)response;
@property (nonatomic, copy, readonly) BSSettings *info;
@end

#endif
