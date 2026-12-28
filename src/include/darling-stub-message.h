// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#ifndef DARLING_STUB_MESSAGE_H
#define DARLING_STUB_MESSAGE_H

#import <ProtocolBuffer/PBCodable.h>
#import <ProtocolBuffer/PBDataReader.h>
#import <darling-stub-class.h>

/*
 DARLING_STUB_MESSAGE(name) defines a stub class for a message of the protocol buffers. Its fields are not known, so a message
 with content cannot be read: initWithData: gives nil.
*/
#define DARLING_STUB_MESSAGE(name) \
	DARLING_STUB_CLASS_OF(name, PBCodable) \
	@implementation name (DarlingStubMessage) \
	- (BOOL)readFrom:(PBDataReader *)reader { return DarlingStubReadMessage(self, reader); } \
	- (void)writeTo:(PBDataWriter *)writer { NSLog(@"%@ is a stub and cannot write its fields", [self class]); } \
	@end

static inline BOOL DarlingStubReadMessage(id message, PBDataReader *reader)
{
	if ([reader position] >= [reader length]) return YES;
	NSLog(@"%@ is a stub and cannot read its fields", [message class]);
	return NO;
}

#endif
