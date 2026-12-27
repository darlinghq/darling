/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <EmailCore/EmailCore.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "EmailCore.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void EmailCoreForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define EMAILCORE_FWD_CLASS(Cls) \
	EMAILCORE_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { EmailCoreForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { EmailCoreForwardInvocation(self, inv); } \
	@end

EMAILCORE_FWD_CLASS(ECAccount)
EMAILCORE_FWD_CLASS(ECAccountFactory)
EMAILCORE_FWD_CLASS(ECAccountsObserver)
EMAILCORE_FWD_CLASS(ECAuthScheme)
EMAILCORE_FWD_CLASS(ECAuthenticationScheme)
EMAILCORE_FWD_CLASS(ECBIMIInfo)
EMAILCORE_FWD_CLASS(ECCMSDecoder)
EMAILCORE_FWD_CLASS(ECCMSEncoder)
EMAILCORE_FWD_CLASS(ECCMSRecipient)
EMAILCORE_FWD_CLASS(ECDKIMCryptoUtil)
EMAILCORE_FWD_CLASS(ECDKIMMessageHeader)
EMAILCORE_FWD_CLASS(ECDKIMPublicKey)
EMAILCORE_FWD_CLASS(ECDKIMServerStatement)
EMAILCORE_FWD_CLASS(ECDKIMVerifiableMessage)
EMAILCORE_FWD_CLASS(ECDKIMVerificationContext)
EMAILCORE_FWD_CLASS(ECDKIMVerifier)
EMAILCORE_FWD_CLASS(ECDMARCVerifier)
EMAILCORE_FWD_CLASS(ECDNSClient)
EMAILCORE_FWD_CLASS(ECEmailAddress)
EMAILCORE_FWD_CLASS(ECEmailAddressComponents)
EMAILCORE_FWD_CLASS(ECEmailAddressLists)
EMAILCORE_FWD_CLASS(ECEmailAddressParser)
EMAILCORE_FWD_CLASS(ECEmailCoreFramework)
EMAILCORE_FWD_CLASS(ECEncodedWordDecoder)
EMAILCORE_FWD_CLASS(ECEncodedWordEncoder)
EMAILCORE_FWD_CLASS(ECFlagChangeMessageActionResultsBuilder)
EMAILCORE_FWD_CLASS(ECHTMLStringAndMIMECharset)
EMAILCORE_FWD_CLASS(ECHeaderAuthenticationResultProperty)
EMAILCORE_FWD_CLASS(ECHeaderAuthenticationResultStatement)
EMAILCORE_FWD_CLASS(ECHeaderAuthenticationResults)
EMAILCORE_FWD_CLASS(ECIDNADecoder)
EMAILCORE_FWD_CLASS(ECIDNAEncoder)
EMAILCORE_FWD_CLASS(ECIMAPAppendInfo)
EMAILCORE_FWD_CLASS(ECIMAPCopyInfo)
EMAILCORE_FWD_CLASS(ECLocalActionReplayer)
EMAILCORE_FWD_CLASS(ECLocalMessageAction)
EMAILCORE_FWD_CLASS(ECLocalMessageActionID)
EMAILCORE_FWD_CLASS(ECLocalMessageActionResults)
EMAILCORE_FWD_CLASS(ECMessageAuthenticationResult)
EMAILCORE_FWD_CLASS(ECMessageAuthenticator)
EMAILCORE_FWD_CLASS(ECMessageBodyElement)
EMAILCORE_FWD_CLASS(ECMessageBodyParserObject)
EMAILCORE_FWD_CLASS(ECAPOPAuthScheme)
EMAILCORE_FWD_CLASS(ECAngleBracketIDHash)
EMAILCORE_FWD_CLASS(ECAppleToken2AuthScheme)
EMAILCORE_FWD_CLASS(ECAppleTokenAuthScheme)
EMAILCORE_FWD_CLASS(ECCramMD5AuthScheme)
EMAILCORE_FWD_CLASS(ECDigestMD5AuthScheme)
EMAILCORE_FWD_CLASS(ECEmailAddressFormatter)
EMAILCORE_FWD_CLASS(ECExchangeAccount)
EMAILCORE_FWD_CLASS(ECExternalAuthScheme)
EMAILCORE_FWD_CLASS(ECFlagChangeMessageAction)
EMAILCORE_FWD_CLASS(ECFlagChangeMessageActionResults)
EMAILCORE_FWD_CLASS(ECFlagChangeUndownloadedMessageAction)
EMAILCORE_FWD_CLASS(ECGSSAPIAuthScheme)
EMAILCORE_FWD_CLASS(ECGmailLabelChangeReplayer)
EMAILCORE_FWD_CLASS(ECIMAPAccount)
EMAILCORE_FWD_CLASS(ECIMAPFlagChangeActionReplayer)
EMAILCORE_FWD_CLASS(ECIMAPFlagChangeUndownloadedActionReplayer)
EMAILCORE_FWD_CLASS(ECLabelChangeMessageAction)
EMAILCORE_FWD_CLASS(ECMessageBodyParser)
EMAILCORE_FWD_CLASS(ECMessageBodyHTMLParser)

#undef EMAILCORE_FWD_CLASS
