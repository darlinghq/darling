/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef EMAILCORE_H
#define EMAILCORE_H

#include <stdint.h>
#import <Foundation/Foundation.h>
#import <EmailFoundation/EmailFoundation.h>

#ifndef EMAILCORE_EXPORT
#define EMAILCORE_EXPORT __attribute__((visibility("default")))
#endif

EMAILCORE_EXPORT extern NSString * const ECAccountCacheKeyEnabled;
EMAILCORE_EXPORT extern NSString * const ECAccountCacheKeyParentAccount;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeAPOP;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeAppleToken;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeAppleToken2;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeClearText;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeCramMD5;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeDigestMD5;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeExternal;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeGSSAPI;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeKPop;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeKerberos4;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeNTLM;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeNoAuthentication;
EMAILCORE_EXPORT extern NSString * const ECAuthSchemeOAuth2;
EMAILCORE_EXPORT extern NSString * const ECAuthenticationErrorDomain;
EMAILCORE_EXPORT extern NSString * const ECAuthenticationSchemeAPOP;
EMAILCORE_EXPORT extern NSString * const ECAuthenticationSchemeCramMD5;
EMAILCORE_EXPORT extern NSString * const ECAuthenticationSchemeDigestMD5;
EMAILCORE_EXPORT extern NSString * const ECAuthenticationSchemeGSSAPI;
EMAILCORE_EXPORT extern NSString * const ECAuthenticationSchemeKerberos4;
EMAILCORE_EXPORT extern NSString * const ECAuthenticationSchemeNTLM;
EMAILCORE_EXPORT extern NSString * const ECCMSErrorDomain;
EMAILCORE_EXPORT extern NSString * const ECCMSRecipientErrorsKey;
EMAILCORE_EXPORT extern NSString * const ECDKIMMessageHeaderParseErrorDomain;
EMAILCORE_EXPORT extern NSString * const ECDKIMVerifierErrorDomain;
EMAILCORE_EXPORT extern NSString * const ECEmailAddressAttributedStringKey;
EMAILCORE_EXPORT extern NSString * const ECGmailLabelDrafts;
EMAILCORE_EXPORT extern NSString * const ECGmailLabelImportant;
EMAILCORE_EXPORT extern NSString * const ECGmailLabelInbox;
EMAILCORE_EXPORT extern NSString * const ECGmailLabelSent;
EMAILCORE_EXPORT extern NSString * const ECGmailLabelSpam;
EMAILCORE_EXPORT extern NSString * const ECGmailLabelStarred;
EMAILCORE_EXPORT extern NSString * const ECGmailLabelTrash;
EMAILCORE_EXPORT extern NSString * const ECHeaderAuthenticationResultPropertyTypeBody;
EMAILCORE_EXPORT extern NSString * const ECHeaderAuthenticationResultPropertyTypeHeader;
EMAILCORE_EXPORT extern NSString * const ECHeaderAuthenticationResultPropertyTypePolicy;
EMAILCORE_EXPORT extern NSString * const ECHeaderAuthenticationResultPropertyTypeSMTP;
EMAILCORE_EXPORT extern NSString * const ECLocalActionReplayErrorDomain;
EMAILCORE_EXPORT extern NSString * const ECMIMEDispositionAttachment;
EMAILCORE_EXPORT extern NSString * const ECMIMEDispositionInline;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterAccessType;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterAutoArchive;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterBoundary;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterCharset;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterCreatorCode;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterDelSp;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterExpirationDate;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterFilename;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterFilesize;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterFormat;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterHideExtension;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterICloudImage;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterID;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterImageBytes;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterImageSize;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterMICAlg;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterMethod;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterMimeType;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterName;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterNumber;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterPreserveFidelity;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterProtocol;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterRemoteICloudImage;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterRemoteImage;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterReportType;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterSMIMEType;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterSize;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterStartPart;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterTotal;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterType;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterTypeCode;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterUNIXMode;
EMAILCORE_EXPORT extern NSString * const ECMIMEParameterURL;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeAlternative;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeAppleDouble;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeAppleFile;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeBasic;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeCalendar;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeDeliveryStatus;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeDigest;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeDirectory;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeEarthlinkXML;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeEnriched;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeExternalBody;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeFolder;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeGIF;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeHTML;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeJPEG;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeMPEG;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeMixed;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeOctetStream;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypePDF;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypePKCS7MIME;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypePKCSSignature;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypePNG;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypePartial;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypePlain;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypePostScript;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeRFC822;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeRelated;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeReport;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeSigned;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeTIFF;
EMAILCORE_EXPORT extern NSString * const ECMIMESubtypeZip;
EMAILCORE_EXPORT extern NSString * const ECMIMETransferEncoding7Bit;
EMAILCORE_EXPORT extern NSString * const ECMIMETransferEncoding8Bit;
EMAILCORE_EXPORT extern NSString * const ECMIMETransferEncodingBase64;
EMAILCORE_EXPORT extern NSString * const ECMIMETransferEncodingBinary;
EMAILCORE_EXPORT extern NSString * const ECMIMETransferEncodingMSUUEncode;
EMAILCORE_EXPORT extern NSString * const ECMIMETransferEncodingQuotedPrintable;
EMAILCORE_EXPORT extern NSString * const ECMIMETransferEncodingUUEncode;
EMAILCORE_EXPORT extern NSString * const ECMIMETypeApplication;
EMAILCORE_EXPORT extern NSString * const ECMIMETypeAudio;
EMAILCORE_EXPORT extern NSString * const ECMIMETypeImage;
EMAILCORE_EXPORT extern NSString * const ECMIMETypeMessage;
EMAILCORE_EXPORT extern NSString * const ECMIMETypeMultipart;
EMAILCORE_EXPORT extern NSString * const ECMIMETypeText;
EMAILCORE_EXPORT extern NSString * const ECMIMETypeVideo;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueASCII;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueAuthEnvelopedData;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueDeliveryStatus;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueEnvelopedData;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueFlowed;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueLocalFile;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueSHA256;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueSignatureProtocol;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueSignedData;
EMAILCORE_EXPORT extern NSString * const ECMIMEValueURL;
EMAILCORE_EXPORT extern NSString * const ECMIMEVersion1_0;
EMAILCORE_EXPORT extern NSString * const ECMailAccountsDidChangeNotification;
EMAILCORE_EXPORT extern NSString * const ECMailAccountsDidChangeNotificationAccountsNeedInitializationKey;
EMAILCORE_EXPORT extern NSString * const ECMailAccountsDidChangeNotificationKeyAccountIdentifiers;
EMAILCORE_EXPORT extern NSString * const ECMailAccountsDidChangeNotificationKeyPreviousAccountIdentifiers;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyAccountDirectoryTildeAbbreviatedPath;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyArchiveMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyBigMessageWarningSize;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyCompactWhenClosingMailboxes;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyDateOfLastSync;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyDaysAfterDownloadToDeleteMessagesFromServer;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyDaysBetweenSyncs;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyDeleteMessagesInPlace;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyDeletionPolicy;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyDraftsMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyFolderHierarchySyncState;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyHasNotFinishedFirstTimeSync;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyHasServerDefinedAllMailMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyHasServerDefinedArchiveMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyHasServerDefinedDraftsMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyHasServerDefinedJunkMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyHasServerDefinedSentMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyHasServerDefinedTrashMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyIgnoreServerDefinedArchiveMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyIgnoreServerDefinedDraftsMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyIgnoreServerDefinedJunkMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyIgnoreServerDefinedSentMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyIgnoreServerDefinedTrashMailbox;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyInboxMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyJournalMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyJunkMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyNeedsGmailLabelsCleanup;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyNotesMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyNumberOfDaysToKeepJunk;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyNumberOfDaysToKeepTrash;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyOutboxMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyQueriedUserToSetPathPrefix;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertySentMessagesMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyShouldUseGmailLabelStores;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyToDosMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMailDataclassPropertyTrashMailboxName;
EMAILCORE_EXPORT extern NSString * const ECMessageBodyHTMLParserErrorDomain;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyAttachments;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyAuthenticationResults;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyAutoSubmitted;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyBCC;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyBIMIIndicator;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyBIMILocation;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyCC;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyContentDescription;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyContentDisposition;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyContentID;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyContentLanguage;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyContentLocation;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyContentTransferEncoding;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyContentType;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyDKIMSignature;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyDate;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyFrom;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyHMEAddress;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyHMEDraft;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyHMEReplyAddress;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyImageArchiveURL;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyInReplyTo;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyListID;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyListUnsubscribe;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyListUnsubscribePost;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyMIMEVersion;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyMessageID;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyReceived;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyReferences;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyRemoteAttachmentURL;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyReplyTo;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyResentCC;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyResentDate;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyResentFrom;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyResentMessageID;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyResentTo;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeySubject;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyTo;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyUserAgent;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyXAppleUUID;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyXAppleUnsubscribe;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyXBIMIIndicatorHash;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyXMailer;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyXNotifyThread;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyXPriority;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyXSMIMEEncrypt;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyXSMIMEOriginalMessageEncrypted;
EMAILCORE_EXPORT extern NSString * const ECMessageHeaderKeyXUniversallyUniqueIdentifier;
EMAILCORE_EXPORT extern NSString * const ECMessagePropertyNumberOfAttachments;
EMAILCORE_EXPORT extern NSString * const ECMessagePropertySubject;
EMAILCORE_EXPORT extern NSString * const ECMessagePropertySummary;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismAppleToken;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismAppleToken2;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismCramMD5;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismDigestMD5;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismExternal;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismGSSAPI;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismLogin;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismNTLM;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismOAuth2;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismPlain;
EMAILCORE_EXPORT extern NSString * const ECSASLMechanismPlainClientToken;
EMAILCORE_EXPORT extern NSString * const ECTagValueListErrorDomain;
EMAILCORE_EXPORT extern NSString * const ECWhiteMailboxNameGmail;
EMAILCORE_EXPORT extern NSString * const ECWhiteMailboxNameGoogleMail;
EMAILCORE_EXPORT extern NSString * const ECWhiteMailboxNameGoogleSpaceMail;

/* GUESS: signatures unknown. */
EMAILCORE_EXPORT void *ECAllowNetworkActivityButLog(void);
EMAILCORE_EXPORT void *ECAssertNetworkActivityAllowed(void);
EMAILCORE_EXPORT void *ECBeginDisallowingNetworkActivity(void);
EMAILCORE_EXPORT void *ECBytesInEncodingCanBeConcatenated(void);
EMAILCORE_EXPORT void *ECConvertCharacterSetNameToEncoding(void);
EMAILCORE_EXPORT void *ECConvertEncodingToCharacterSetName(void);
EMAILCORE_EXPORT extern const int64_t ECDefaultNumberOfDaysToKeepJunk;
EMAILCORE_EXPORT extern const int64_t ECDefaultNumberOfDaysToKeepTrash;
EMAILCORE_EXPORT void *ECEncodingIsASCIISuperset(void);
EMAILCORE_EXPORT void *ECEndDisallowingNetworkActivity(void);
EMAILCORE_EXPORT void *ECFindHTMLEntity(void);
EMAILCORE_EXPORT void *ECGetNextHeaderFromData(void);
EMAILCORE_EXPORT void *ECGetNextHeaderFromDataInRange(void);
EMAILCORE_EXPORT void *ECNSStringFromMailboxMailboxType(void);
EMAILCORE_EXPORT void *ECNetworkAllowedLog(void);
EMAILCORE_EXPORT void *ECPrettyDescriptionFromMailboxType(void);
EMAILCORE_EXPORT void *ECSMIMELog(void);
EMAILCORE_EXPORT void *_ECBeginAllowingMainThreadNetworking(void);
EMAILCORE_EXPORT void *_ECEndAllowingMainThreadNetworking(void);
EMAILCORE_EXPORT void *_ECIsNetworkActivityAllowed(void);
EMAILCORE_EXPORT void *_ef_log_ECCMSEncoder(void);
EMAILCORE_EXPORT void *_ef_log_ECDKIMCryptoUtil(void);
EMAILCORE_EXPORT void *_ef_log_ECDKIMVerifier(void);
EMAILCORE_EXPORT void *_ef_log_ECHeaderAuthenticationResults(void);
EMAILCORE_EXPORT void *_ef_log_ECMessageBodyParser(void);
EMAILCORE_EXPORT void *_ef_log_ECTagValueList(void);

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

// GUESS: the types and the parsing (see PROVENANCE.md).
@interface ECEmailAddress (Parsing) <NSCopying>
- (NSString *)simpleAddress;
- (NSString *)displayName;
- (ECEmailAddress *)emailAddressValue;
- (NSString *)stringValue;
@end

@interface NSString (DarlingEmailAddress)
- (ECEmailAddress *)emailAddressValue;
- (NSString *)stringValue;
@end

#endif
