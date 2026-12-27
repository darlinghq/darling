/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EMAILCORE_H
#define EMAILCORE_H

#import <Foundation/Foundation.h>
#import <EmailFoundation/EmailFoundation.h>

#ifndef EMAILCORE_EXPORT
#define EMAILCORE_EXPORT __attribute__((visibility("default")))
#endif

EMAILCORE_EXPORT @interface ECAccount : NSObject @end
EMAILCORE_EXPORT @interface ECAccountFactory : NSObject @end
EMAILCORE_EXPORT @interface ECAccountsObserver : NSObject @end
EMAILCORE_EXPORT @interface ECAuthScheme : NSObject @end
EMAILCORE_EXPORT @interface ECAuthenticationScheme : NSObject @end
EMAILCORE_EXPORT @interface ECBIMIInfo : NSObject @end
EMAILCORE_EXPORT @interface ECCMSDecoder : NSObject @end
EMAILCORE_EXPORT @interface ECCMSEncoder : NSObject @end
EMAILCORE_EXPORT @interface ECCMSRecipient : NSObject @end
EMAILCORE_EXPORT @interface ECDKIMCryptoUtil : NSObject @end
EMAILCORE_EXPORT @interface ECDKIMMessageHeader : NSObject @end
EMAILCORE_EXPORT @interface ECDKIMPublicKey : NSObject @end
EMAILCORE_EXPORT @interface ECDKIMServerStatement : NSObject @end
EMAILCORE_EXPORT @interface ECDKIMVerifiableMessage : NSObject @end
EMAILCORE_EXPORT @interface ECDKIMVerificationContext : NSObject @end
EMAILCORE_EXPORT @interface ECDKIMVerifier : NSObject @end
EMAILCORE_EXPORT @interface ECDMARCVerifier : NSObject @end
EMAILCORE_EXPORT @interface ECDNSClient : NSObject @end
EMAILCORE_EXPORT @interface ECEmailAddress : NSObject @end
EMAILCORE_EXPORT @interface ECEmailAddressComponents : NSObject @end
EMAILCORE_EXPORT @interface ECEmailAddressLists : NSObject @end
EMAILCORE_EXPORT @interface ECEmailAddressParser : NSObject @end
EMAILCORE_EXPORT @interface ECEmailCoreFramework : NSObject @end
EMAILCORE_EXPORT @interface ECEncodedWordDecoder : NSObject @end
EMAILCORE_EXPORT @interface ECEncodedWordEncoder : NSObject @end
EMAILCORE_EXPORT @interface ECFlagChangeMessageActionResultsBuilder : NSObject @end
EMAILCORE_EXPORT @interface ECHTMLStringAndMIMECharset : NSObject @end
EMAILCORE_EXPORT @interface ECHeaderAuthenticationResultProperty : NSObject @end
EMAILCORE_EXPORT @interface ECHeaderAuthenticationResultStatement : NSObject @end
EMAILCORE_EXPORT @interface ECHeaderAuthenticationResults : NSObject @end
EMAILCORE_EXPORT @interface ECIDNADecoder : NSObject @end
EMAILCORE_EXPORT @interface ECIDNAEncoder : NSObject @end
EMAILCORE_EXPORT @interface ECIMAPAppendInfo : NSObject @end
EMAILCORE_EXPORT @interface ECIMAPCopyInfo : NSObject @end
EMAILCORE_EXPORT @interface ECLocalActionReplayer : NSObject @end
EMAILCORE_EXPORT @interface ECLocalMessageAction : NSObject @end
EMAILCORE_EXPORT @interface ECLocalMessageActionID : NSObject @end
EMAILCORE_EXPORT @interface ECLocalMessageActionResults : NSObject @end
EMAILCORE_EXPORT @interface ECMessageAuthenticationResult : NSObject @end
EMAILCORE_EXPORT @interface ECMessageAuthenticator : NSObject @end
EMAILCORE_EXPORT @interface ECMessageBodyElement : NSObject @end
EMAILCORE_EXPORT @interface ECMessageBodyParserObject : NSObject @end
EMAILCORE_EXPORT @interface ECMessageBodyParsingUtils : NSObject @end
EMAILCORE_EXPORT @interface ECMessageBodyStringAccumulator : NSObject @end
EMAILCORE_EXPORT @interface ECMessageFlagChange : NSObject @end
EMAILCORE_EXPORT @interface ECMessageFlags : NSObject @end
EMAILCORE_EXPORT @interface ECNWActivity : NSObject @end
EMAILCORE_EXPORT @interface ECPriceFormattingThresholds : NSObject @end
EMAILCORE_EXPORT @interface ECRawMessageHeader : NSObject @end
EMAILCORE_EXPORT @interface ECRawMessageHeaders : NSObject @end
EMAILCORE_EXPORT @interface ECSASLAuthenticator : NSObject @end
EMAILCORE_EXPORT @interface ECSASLClient : NSObject @end
EMAILCORE_EXPORT @interface ECSecureMIMETrustEvaluation : NSObject @end
EMAILCORE_EXPORT @interface ECServerMessage : NSObject @end
EMAILCORE_EXPORT @interface ECSignatureInfo : NSObject @end
EMAILCORE_EXPORT @interface ECSubject : NSObject @end
EMAILCORE_EXPORT @interface ECSubjectParser : NSObject @end
EMAILCORE_EXPORT @interface ECTagValueList : NSObject @end
EMAILCORE_EXPORT @interface ECTransferMessageActionItem : NSObject @end
EMAILCORE_EXPORT @interface _ECBIMIHeaderParser : NSObject @end
EMAILCORE_EXPORT @interface _ECHeaderAuthenticationResultsParser : NSObject @end
EMAILCORE_EXPORT @interface _ECMessageBodyConsumableNewline : NSObject @end
EMAILCORE_EXPORT @interface _ECParsedHTMLNode : NSObject @end
EMAILCORE_EXPORT @interface _ECSVGProfileExtractor : NSObject @end
EMAILCORE_EXPORT @interface _ECSubjectFormatterContext : NSObject @end
EMAILCORE_EXPORT @interface ECAPOPAuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECAngleBracketIDHash : EFStringHash @end
EMAILCORE_EXPORT @interface ECAppleToken2AuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECAppleTokenAuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECCramMD5AuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECDigestMD5AuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECEmailAddressFormatter : NSFormatter @end
EMAILCORE_EXPORT @interface ECExchangeAccount : ECAccount @end
EMAILCORE_EXPORT @interface ECExternalAuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECFlagChangeMessageAction : ECLocalMessageAction @end
EMAILCORE_EXPORT @interface ECFlagChangeMessageActionResults : ECLocalMessageActionResults @end
EMAILCORE_EXPORT @interface ECFlagChangeUndownloadedMessageAction : ECLocalMessageAction @end
EMAILCORE_EXPORT @interface ECGSSAPIAuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECGmailLabelChangeReplayer : ECLocalActionReplayer @end
EMAILCORE_EXPORT @interface ECIMAPAccount : ECAccount @end
EMAILCORE_EXPORT @interface ECIMAPFlagChangeActionReplayer : ECLocalActionReplayer @end
EMAILCORE_EXPORT @interface ECIMAPFlagChangeUndownloadedActionReplayer : ECLocalActionReplayer @end
EMAILCORE_EXPORT @interface ECLabelChangeMessageAction : ECLocalMessageAction @end
EMAILCORE_EXPORT @interface ECMessageBodyParser : ECMessageBodyParserObject @end
EMAILCORE_EXPORT @interface ECMessageBodySubparser : ECMessageBodyParserObject @end
EMAILCORE_EXPORT @interface ECNTLMAuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECOAuth2AuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECPOPAccount : ECAccount @end
EMAILCORE_EXPORT @interface ECPlainAuthScheme : ECAuthScheme @end
EMAILCORE_EXPORT @interface ECSMTPAccount : ECAccount @end
EMAILCORE_EXPORT @interface ECSubjectFormatter : NSFormatter @end
EMAILCORE_EXPORT @interface ECTransferActionReplayer : ECLocalActionReplayer @end
EMAILCORE_EXPORT @interface ECTransferMessageAction : ECLocalMessageAction @end
EMAILCORE_EXPORT @interface ECTransferMessageActionResults : ECLocalMessageActionResults @end
EMAILCORE_EXPORT @interface ECTransferUndownloadedActionIMAPReplayer : ECLocalActionReplayer @end
EMAILCORE_EXPORT @interface ECTransferUndownloadedMessageAction : ECLocalMessageAction @end
EMAILCORE_EXPORT @interface _ECMessageBodyHTMLElement : ECMessageBodyElement @end
EMAILCORE_EXPORT @interface _ECParsedHTMLTag : _ECParsedHTMLNode @end
EMAILCORE_EXPORT @interface _ECParsedHTMLText : _ECParsedHTMLNode @end
EMAILCORE_EXPORT @interface ECMessageBodyHTMLParser : ECMessageBodyParser @end
EMAILCORE_EXPORT @interface ECMessageBodyOriginalTextSubparser : ECMessageBodySubparser @end
EMAILCORE_EXPORT @interface ECTransferActionIMAPReplayer : ECTransferActionReplayer @end

#endif
