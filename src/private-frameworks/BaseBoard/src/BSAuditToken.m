/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <BaseBoard/BaseBoard.h>
#include <bsm/libbsm.h>
#include <string.h>

// Sources: bsm/libbsm.h (audit_token_t layout); the "_auditToken" key and its 32-byte NSData value as
// observed black-box in src/runningboardd/archive.m. No Apple binary or private source was read.
static NSString *const kAuditTokenKey = @"_auditToken";
static const NSInteger kCoderReadCorruptError = 4864; // NSCoderReadCorruptError, not declared by every SDK

@implementation BSAuditToken {
	audit_token_t _token;
}

+ (BOOL)supportsSecureCoding
{
	return YES;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if (![coder allowsKeyedCoding]) {
		[self release];
		[NSException raise:NSInvalidArgumentException format:@"BSAuditToken requires a keyed coder"];
	}
	NSData *data = [coder decodeObjectOfClass:[NSData class] forKey:kAuditTokenKey];
	if ([data length] != sizeof(_token)) {
		[coder failWithError:[NSError errorWithDomain:NSCocoaErrorDomain
		                                         code:kCoderReadCorruptError
		                                     userInfo:@{NSLocalizedDescriptionKey:
		                                         @"BSAuditToken: _auditToken is missing or not 32 bytes"}]];
		[self release];
		return nil;
	}
	if ((self = [super init]))
		memcpy(&_token, [data bytes], sizeof(_token));
	return self;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
	[coder encodeObject:[NSData dataWithBytes:&_token length:sizeof(_token)] forKey:kAuditTokenKey];
}

- (id)copyWithZone:(NSZone *)zone
{
	return [self retain]; // immutable
}

- (BOOL)isEqual:(id)object
{
	if (self == object)
		return YES;
	if (![object isKindOfClass:[BSAuditToken class]])
		return NO;
	return memcmp(&_token, &((BSAuditToken *)object)->_token, sizeof(_token)) == 0;
}

- (NSUInteger)hash
{
	NSUInteger h = 14695981039346656037ULL; // FNV-1a over the token bytes
	const unsigned char *b = (const unsigned char *)&_token;
	for (size_t i = 0; i < sizeof(_token); i++)
		h = (h ^ b[i]) * 1099511628211ULL;
	return h;
}

@end
