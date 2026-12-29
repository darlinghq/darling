// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

#import <Foundation/Foundation.h>
#import <ProtocolBuffer/PBCodable.h>
#import <darling-stub-class.h>

// Stubs: the methods of these classes are not known, so nothing is read or written.
// The fields are not known, so reading fails instead of giving an empty message, and writing is logged.
#define STUB_MESSAGE(name) \
	DARLING_STUB_CLASS_OF(name, PBCodable) \
	@implementation name (DarlingStub) \
	- (BOOL)readFrom:(PBDataReader *)reader \
	{ \
		NSLog(@"STUB: %@ cannot be read", [self class]); \
		return NO; \
	} \
	- (void)writeTo:(PBDataWriter *)writer \
	{ \
		NSLog(@"STUB: %@ is written without its fields", [self class]); \
	} \
	@end

STUB_MESSAGE(NTPBBundleIDMapping)
STUB_MESSAGE(NTPBPersonalizationWhitelist)
STUB_MESSAGE(NTPBPublisherFavorabilityScores)
STUB_MESSAGE(NTPBURLMapping)
STUB_MESSAGE(NTPBWidgetEngagement)
