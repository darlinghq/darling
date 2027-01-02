/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <CryptoTokenKit/TKError.h>
#import <CryptoTokenKit/TKSmartCard.h>
#import "TKReply.h"
#include <stdlib.h>

// Darling has no smart card service, so a card made with -init is in no slot and every operation on it fails.
// The properties only keep what the caller sets.

struct card_state {
	TKSmartCardProtocol allowedProtocols;
	BOOL sensitive;
	UInt8 cla;
	BOOL useExtendedLength;
	BOOL useCommandChaining;
	id context;
};

#define STATE ((struct card_state *)_private)

// GUESS: the error code.
static NSError *no_card_error(void)
{
	return [NSError errorWithDomain:TKErrorDomain code:TKErrorCodeCommunicationError userInfo:nil];
}

@implementation TKSmartCard

- (instancetype)init
{
	if ((self = [super init]) != nil) {
		_private = calloc(1, sizeof(struct card_state));
		if (_private == NULL) {
			[self release];
			return nil;
		}
		STATE->allowedProtocols = TKSmartCardProtocolAny;
	}
	return self;
}

- (void)dealloc
{
	if (_private != NULL) {
		// Cleared first: the context's -dealloc may set the property to nil.
		id context = STATE->context;
		STATE->context = nil;
		[context release];
		free(_private);
	}
	[super dealloc];
}

- (TKSmartCardSlot *)slot
{
	return nil;
}

- (BOOL)valid
{
	return NO;
}

- (TKSmartCardProtocol)allowedProtocols
{
	return STATE->allowedProtocols;
}

- (void)setAllowedProtocols:(TKSmartCardProtocol)allowedProtocols
{
	STATE->allowedProtocols = allowedProtocols;
}

- (TKSmartCardProtocol)currentProtocol
{
	return TKSmartCardProtocolNone;
}

- (BOOL)sensitive
{
	return STATE->sensitive;
}

- (void)setSensitive:(BOOL)sensitive
{
	STATE->sensitive = sensitive;
}

// context is atomic: the getter hands out a reference of its own, taken under the lock the setter swaps it under.
- (id)context
{
	id context;

	@synchronized (self) {
		context = [[STATE->context retain] autorelease];
	}
	return context;
}

// GUESS: the context is retained.
- (void)setContext:(id)context
{
	id old;

	[context retain];
	@synchronized (self) {
		old = STATE->context;
		STATE->context = context;
	}
	// Outside the lock: its -dealloc may run any code.
	[old release];
}

- (UInt8)cla
{
	return STATE->cla;
}

- (void)setCla:(UInt8)cla
{
	STATE->cla = cla;
}

- (BOOL)useExtendedLength
{
	return STATE->useExtendedLength;
}

- (void)setUseExtendedLength:(BOOL)useExtendedLength
{
	STATE->useExtendedLength = useExtendedLength;
}

- (BOOL)useCommandChaining
{
	return STATE->useCommandChaining;
}

- (void)setUseCommandChaining:(BOOL)useCommandChaining
{
	STATE->useCommandChaining = useCommandChaining;
}

- (void)beginSessionWithReply:(void (^)(BOOL success, NSError *error))reply
{
	NSError *error = no_card_error();

	TKCallReply(reply, ^{
		reply(NO, error);
	});
}

- (void)endSession
{
}

- (void)transmitRequest:(NSData *)request reply:(void (^)(NSData *response, NSError *error))reply
{
	NSError *error = no_card_error();

	TKCallReply(reply, ^{
		reply(nil, error);
	});
}

- (void)sendIns:(UInt8)ins p1:(UInt8)p1 p2:(UInt8)p2 data:(NSData *)requestData le:(NSNumber *)le
          reply:(void (^)(NSData *replyData, UInt16 sw, NSError *error))reply
{
	NSError *error = no_card_error();

	TKCallReply(reply, ^{
		reply(nil, 0, error);
	});
}

- (NSData *)sendIns:(UInt8)ins p1:(UInt8)p1 p2:(UInt8)p2 data:(NSData *)requestData le:(NSNumber *)le
                 sw:(UInt16 *)sw error:(NSError **)error
{
	// 0 is no status word of a successful command.
	if (sw != NULL)
		*sw = 0;
	if (error != NULL)
		*error = no_card_error();
	return nil;
}

// There is no session, so the block never runs.
- (BOOL)inSessionWithError:(NSError **)error executeBlock:(BOOL (^)(NSError **error))block
{
	if (error != NULL)
		*error = no_card_error();
	return NO;
}

- (TKSmartCardUserInteractionForSecurePINVerification *)userInteractionForSecurePINVerificationWithPINFormat:(TKSmartCardPINFormat *)PINFormat
    APDU:(NSData *)APDU PINByteOffset:(NSInteger)PINByteOffset
{
	return nil;
}

- (TKSmartCardUserInteractionForSecurePINChange *)userInteractionForSecurePINChangeWithPINFormat:(TKSmartCardPINFormat *)PINFormat
    APDU:(NSData *)APDU currentPINByteOffset:(NSInteger)currentPINByteOffset newPINByteOffset:(NSInteger)newPINByteOffset
{
	return nil;
}

@end
