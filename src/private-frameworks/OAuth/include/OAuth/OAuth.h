/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef OAUTH_H
#define OAUTH_H

#import <Foundation/Foundation.h>

#ifndef OAUTH_EXPORT
#define OAUTH_EXPORT __attribute__((visibility("default")))
#endif

/* GUESS: exact C/ObjC declared type unknown (NSString *const vs CFStringRef). */
extern OAUTH_EXPORT NSString *const OAAuthTokenKey;
extern OAUTH_EXPORT NSString *const OAConsumerKeyKey;
extern OAUTH_EXPORT NSString *const OANonceKey;
extern OAUTH_EXPORT NSString *const OASignatureKey;
extern OAUTH_EXPORT NSString *const OASignatureMethodKey;
extern OAUTH_EXPORT NSString *const OATimestampKey;
extern OAUTH_EXPORT NSString *const OAVersionKey;

/* GUESS: exact type, symbol kind, and value unknown; revisit if bound or called. */
extern OAUTH_EXPORT const double oauth_version;

OAUTH_EXPORT
@interface OACredential : NSObject {
@protected
	/* GUESS: ivar types, order, ownership, nullability, and access modifier unknown. */
	id _consumerKey;
	id _consumerSecret;
	id _oauthToken;
	id _oauthTokenSecret;
}
@end

OAUTH_EXPORT
@interface OAHMAC_SHA1Signer : NSObject
@end

OAUTH_EXPORT
@interface OAPlainTextSigner : NSObject
@end

OAUTH_EXPORT
@interface OAURLRequestSigner : NSObject {
@protected
	/* GUESS: ivar types, order, ownership, nullability, and access modifier unknown. */
	id _credential;
	id _signatureMethod;
}
@end

#endif
