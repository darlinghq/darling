/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <OAuth/OAuth.h>
#import <darling-stub-forwarding.h>

#if __has_feature(objc_arc)
#error "OAuth.m must be compiled with MRC (-fno-objc-arc)"
#endif

/* GUESS: exact C/ObjC declared type unknown (NSString *const vs CFStringRef). */
OAUTH_EXPORT NSString *const OAAuthTokenKey = @"oauth_token";
OAUTH_EXPORT NSString *const OAConsumerKeyKey = @"oauth_consumer_key";
OAUTH_EXPORT NSString *const OANonceKey = @"oauth_nonce";
OAUTH_EXPORT NSString *const OASignatureKey = @"oauth_signature";
OAUTH_EXPORT NSString *const OASignatureMethodKey = @"oauth_signature_method";
OAUTH_EXPORT NSString *const OATimestampKey = @"oauth_timestamp";
OAUTH_EXPORT NSString *const OAVersionKey = @"oauth_version";

/* GUESS: type, kind, and value unknown; revisit if any runtime caller uses it. */
OAUTH_EXPORT const double oauth_version = 0.0;

#define OAUTH_FWD_CLASS(Cls) \
	OAUTH_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	+ (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { NSMethodSignature *sig = [super methodSignatureForSelector:s]; return sig ? sig : DarlingStubMethodSignature(s); } \
	- (void)forwardInvocation:(NSInvocation *)inv { DarlingStubForwardInvocation(self, inv); } \
	@end

OAUTH_FWD_CLASS(OACredential)
OAUTH_FWD_CLASS(OAHMAC_SHA1Signer)
OAUTH_FWD_CLASS(OAPlainTextSigner)
OAUTH_FWD_CLASS(OAURLRequestSigner)
