/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <BaseBoard/BaseBoard.h>
#import <darling-stub-forwarding.h>
#include <bsm/libbsm.h>
#include <string.h>

// Sources: bsm/libbsm.h (audit_token_t layout); the "_auditToken" key and its 32-byte NSData value as
// observed black-box in src/runningboardd/archive.m. No Apple binary or private source was read.
static NSString *const kAuditTokenKey = @"_auditToken";

_Static_assert(sizeof(audit_token_t) == 8 * sizeof(unsigned int), "audit_token_t layout");

@implementation BSAuditToken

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
		NSError *error = [NSError errorWithDomain:NSCocoaErrorDomain
		                                     code:NSCoderReadCorruptError
		                                 userInfo:@{NSLocalizedDescriptionKey:
		                                     @"BSAuditToken: _auditToken is missing or not 32 bytes"}];
		[self release]; // before failWithError:, which may throw
		[coder failWithError:error];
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
	NSUInteger h = 0; // fold the token words; independent of NSUInteger width
	const unsigned char *b = (const unsigned char *)&_token;
	for (size_t i = 0; i < sizeof(_token); i++)
		h = h * 31 + b[i];
	return h;
}

// Unknown selectors stay forwarded (nil/0, as before this class was real) until probe P1 gives the real ones.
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
