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
EMAILCORE_FWD_CLASS(ECMessageBodyParsingUtils)
EMAILCORE_FWD_CLASS(ECMessageBodyStringAccumulator)
EMAILCORE_FWD_CLASS(ECMessageFlagChange)
EMAILCORE_FWD_CLASS(ECMessageFlags)
EMAILCORE_FWD_CLASS(ECNWActivity)
EMAILCORE_FWD_CLASS(ECPriceFormattingThresholds)
EMAILCORE_FWD_CLASS(ECRawMessageHeader)
EMAILCORE_FWD_CLASS(ECRawMessageHeaders)
EMAILCORE_FWD_CLASS(ECSASLAuthenticator)
EMAILCORE_FWD_CLASS(ECSASLClient)
EMAILCORE_FWD_CLASS(ECSecureMIMETrustEvaluation)
EMAILCORE_FWD_CLASS(ECServerMessage)
EMAILCORE_FWD_CLASS(ECSignatureInfo)
EMAILCORE_FWD_CLASS(ECSubject)
EMAILCORE_FWD_CLASS(ECSubjectParser)
EMAILCORE_FWD_CLASS(ECTagValueList)
EMAILCORE_FWD_CLASS(ECTransferMessageActionItem)
EMAILCORE_FWD_CLASS(_ECBIMIHeaderParser)
EMAILCORE_FWD_CLASS(_ECHeaderAuthenticationResultsParser)
EMAILCORE_FWD_CLASS(_ECMessageBodyConsumableNewline)
EMAILCORE_FWD_CLASS(_ECParsedHTMLNode)
EMAILCORE_FWD_CLASS(_ECSVGProfileExtractor)
EMAILCORE_FWD_CLASS(_ECSubjectFormatterContext)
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
EMAILCORE_FWD_CLASS(ECMessageBodySubparser)
EMAILCORE_FWD_CLASS(ECNTLMAuthScheme)
EMAILCORE_FWD_CLASS(ECOAuth2AuthScheme)
EMAILCORE_FWD_CLASS(ECPOPAccount)
EMAILCORE_FWD_CLASS(ECPlainAuthScheme)
EMAILCORE_FWD_CLASS(ECSMTPAccount)
EMAILCORE_FWD_CLASS(ECSubjectFormatter)
EMAILCORE_FWD_CLASS(ECTransferActionReplayer)
EMAILCORE_FWD_CLASS(ECTransferMessageAction)
EMAILCORE_FWD_CLASS(ECTransferMessageActionResults)
EMAILCORE_FWD_CLASS(ECTransferUndownloadedActionIMAPReplayer)
EMAILCORE_FWD_CLASS(ECTransferUndownloadedMessageAction)
EMAILCORE_FWD_CLASS(_ECMessageBodyHTMLElement)
EMAILCORE_FWD_CLASS(_ECParsedHTMLTag)
EMAILCORE_FWD_CLASS(_ECParsedHTMLText)
EMAILCORE_FWD_CLASS(ECMessageBodyHTMLParser)
EMAILCORE_FWD_CLASS(ECMessageBodyOriginalTextSubparser)
EMAILCORE_FWD_CLASS(ECTransferActionIMAPReplayer)

#undef EMAILCORE_FWD_CLASS
