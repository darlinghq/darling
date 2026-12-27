/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#import <vCard/vCard.h>
#import <darling-stub-forwarding.h>
#include <errno.h>

#if __has_feature(objc_arc)
#error "vCard.m must be compiled with MRC (-fno-objc-arc)"
#endif

static inline void vCardForwardInvocation(id receiver, NSInvocation *invocation)
{
	int saved_errno = errno;
	DarlingStubForwardInvocation(receiver, invocation);
	errno = saved_errno;
}

#define VCARD_FWD_CLASS(Cls) \
	VCARD_EXPORT @implementation Cls \
	+ (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	+ (void)forwardInvocation:(NSInvocation *)inv { vCardForwardInvocation(self, inv); } \
	- (NSMethodSignature *)methodSignatureForSelector:(SEL)s { \
		NSMethodSignature *sig = [super methodSignatureForSelector:s]; \
		return sig ? sig : DarlingStubMethodSignature(s); \
	} \
	- (void)forwardInvocation:(NSInvocation *)inv { vCardForwardInvocation(self, inv); } \
	@end

VCARD_FWD_CLASS(CGImageRefWithFormat)
VCARD_FWD_CLASS(CNMECARDParser)
VCARD_FWD_CLASS(CNVCard30CardBuilder)
VCARD_FWD_CLASS(CNVCard30PHOTOHelper)
VCARD_FWD_CLASS(CNVCardADRParser)
VCARD_FWD_CLASS(CNVCardActivityAlertEscapingSerializationStrategy)
VCARD_FWD_CLASS(CNVCardActivityAlertQuotingSerializationStrategy)
VCARD_FWD_CLASS(CNVCardActivityAlertScanner)
VCARD_FWD_CLASS(CNVCardActivityAlertSerialization)
VCARD_FWD_CLASS(CNVCardActivityAlertSerializer)
VCARD_FWD_CLASS(CNVCardData)
VCARD_FWD_CLASS(CNVCardDataAnalyzer)
VCARD_FWD_CLASS(CNVCardDataStorage)
VCARD_FWD_CLASS(CNVCardDateComponentsParser)
VCARD_FWD_CLASS(CNVCardDateScanner)
VCARD_FWD_CLASS(CNVCardDictionarySerialization)
VCARD_FWD_CLASS(CNVCardEncoding)
VCARD_FWD_CLASS(CNVCardFilteredPerson)
VCARD_FWD_CLASS(CNVCardFilteredPersonScope)
VCARD_FWD_CLASS(CNVCardImage)
VCARD_FWD_CLASS(CNVCardInstantMessageParser)
VCARD_FWD_CLASS(CNVCardLexer)
VCARD_FWD_CLASS(CNVCardLine)
VCARD_FWD_CLASS(CNVCardLineFactory)
VCARD_FWD_CLASS(CNVCardLineGenerator)
VCARD_FWD_CLASS(CNVCardLineSerializationStrategy)
VCARD_FWD_CLASS(CNVCardLineSerializationStrategyImpl)
VCARD_FWD_CLASS(CNVCardLogging)
VCARD_FWD_CLASS(CNVCardNameComponents)
VCARD_FWD_CLASS(CNVCardNameSerialization)
VCARD_FWD_CLASS(CNVCardPHOTOParser)
VCARD_FWD_CLASS(CNVCardParameter)
VCARD_FWD_CLASS(CNVCardParameterDecoder)
VCARD_FWD_CLASS(CNVCardParameterEncoder)
VCARD_FWD_CLASS(CNVCardParsedDictionaryResultBuilder)
VCARD_FWD_CLASS(CNVCardParsedLine)
VCARD_FWD_CLASS(CNVCardParsedParameter)
VCARD_FWD_CLASS(CNVCardParsedResultBuilderFactory)
VCARD_FWD_CLASS(CNVCardParser)
VCARD_FWD_CLASS(CNVCardParsingConcurrencyStrategy)
VCARD_FWD_CLASS(CNVCardPerson)
VCARD_FWD_CLASS(CNVCardProdIdString)
VCARD_FWD_CLASS(CNVCardPropertyItem)
VCARD_FWD_CLASS(CNVCardRangeFinder)
VCARD_FWD_CLASS(CNVCardReading)
VCARD_FWD_CLASS(CNVCardReadingOptions)
VCARD_FWD_CLASS(CNVCardSelectorMap)
VCARD_FWD_CLASS(CNVCardSerializationStorage)
VCARD_FWD_CLASS(CNVCardStringStorage)
VCARD_FWD_CLASS(CNVCardTesting)
VCARD_FWD_CLASS(CNVCardURLParser)
VCARD_FWD_CLASS(CNVCardUnknownPropertyDescription)
VCARD_FWD_CLASS(CNVCardUserDefaults)
VCARD_FWD_CLASS(CNVCardValueEncoder)
VCARD_FWD_CLASS(CNVCardWriting)
VCARD_FWD_CLASS(CNVCardWritingOptions)
VCARD_FWD_CLASS(CNVCardXABPHOTOParser)
VCARD_FWD_CLASS(CNVCardXACTIVITYALERTParser)
VCARD_FWD_CLASS(CNVCardXSOCIALPROFILEParser)
VCARD_FWD_CLASS(_CNVCardParsedResultBuilderBlockFactory)
VCARD_FWD_CLASS(_CNVCardParsingConcurrentStrategy)
VCARD_FWD_CLASS(_CNVCardParsingSerialStrategy)
VCARD_FWD_CLASS(CNVCardActivityAlertLineGenerator)
VCARD_FWD_CLASS(CNVCardAlternateDateComponentsLineGenerator)
VCARD_FWD_CLASS(CNVCardDateComponentsFormatter)
VCARD_FWD_CLASS(CNVCardDateComponentsLineGenerator)
VCARD_FWD_CLASS(CNVCardEmailLineGenerator)
VCARD_FWD_CLASS(CNVCardInstantMessagingLineGenerator)
VCARD_FWD_CLASS(CNVCardLegacyInstantMessagingLineGenerator)
VCARD_FWD_CLASS(CNVCardLine21SerializationStrategy)
VCARD_FWD_CLASS(CNVCardLine30SerializationStrategy)
VCARD_FWD_CLASS(CNVCardLiteralLine)
VCARD_FWD_CLASS(CNVCardMutableImage)
VCARD_FWD_CLASS(CNVCardMutableNameComponents)
VCARD_FWD_CLASS(CNVCardOptions)
VCARD_FWD_CLASS(CNVCardPhoneLineGenerator)
VCARD_FWD_CLASS(CNVCardSocialProfileLineGenerator)
VCARD_FWD_CLASS(CNVCardStreetAddressLineGenerator)
VCARD_FWD_CLASS(CNVCardVersionPlaceholderLine)

#undef VCARD_FWD_CLASS
