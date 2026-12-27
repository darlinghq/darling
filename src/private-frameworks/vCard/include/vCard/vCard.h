/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Darling Developers */

#ifndef VCARD_H
#define VCARD_H

#import <Foundation/Foundation.h>

#ifndef VCARD_EXPORT
#define VCARD_EXPORT __attribute__((visibility("default")))
#endif

VCARD_EXPORT @interface CGImageRefWithFormat : NSObject @end
VCARD_EXPORT @interface CNMECARDParser : NSObject @end
VCARD_EXPORT @interface CNVCard30CardBuilder : NSObject @end
VCARD_EXPORT @interface CNVCard30PHOTOHelper : NSObject @end
VCARD_EXPORT @interface CNVCardADRParser : NSObject @end
VCARD_EXPORT @interface CNVCardActivityAlertEscapingSerializationStrategy : NSObject @end
VCARD_EXPORT @interface CNVCardActivityAlertQuotingSerializationStrategy : NSObject @end
VCARD_EXPORT @interface CNVCardActivityAlertScanner : NSObject @end
VCARD_EXPORT @interface CNVCardActivityAlertSerialization : NSObject @end
VCARD_EXPORT @interface CNVCardActivityAlertSerializer : NSObject @end
VCARD_EXPORT @interface CNVCardData : NSObject @end
VCARD_EXPORT @interface CNVCardDataAnalyzer : NSObject @end
VCARD_EXPORT @interface CNVCardDataStorage : NSObject @end
VCARD_EXPORT @interface CNVCardDateComponentsParser : NSObject @end
VCARD_EXPORT @interface CNVCardDateScanner : NSObject @end
VCARD_EXPORT @interface CNVCardDictionarySerialization : NSObject @end
VCARD_EXPORT @interface CNVCardEncoding : NSObject @end
VCARD_EXPORT @interface CNVCardFilteredPerson : NSObject @end
VCARD_EXPORT @interface CNVCardFilteredPersonScope : NSObject @end
VCARD_EXPORT @interface CNVCardImage : NSObject @end
VCARD_EXPORT @interface CNVCardInstantMessageParser : NSObject @end
VCARD_EXPORT @interface CNVCardLexer : NSObject @end
VCARD_EXPORT @interface CNVCardLine : NSObject @end
VCARD_EXPORT @interface CNVCardLineFactory : NSObject @end
VCARD_EXPORT @interface CNVCardLineGenerator : NSObject @end
VCARD_EXPORT @interface CNVCardLineSerializationStrategy : NSObject @end
VCARD_EXPORT @interface CNVCardLineSerializationStrategyImpl : NSObject @end
VCARD_EXPORT @interface CNVCardLogging : NSObject @end
VCARD_EXPORT @interface CNVCardNameComponents : NSObject @end
VCARD_EXPORT @interface CNVCardNameSerialization : NSObject @end
VCARD_EXPORT @interface CNVCardPHOTOParser : NSObject @end
VCARD_EXPORT @interface CNVCardParameter : NSObject @end
VCARD_EXPORT @interface CNVCardParameterDecoder : NSObject @end
VCARD_EXPORT @interface CNVCardParameterEncoder : NSObject @end
VCARD_EXPORT @interface CNVCardParsedDictionaryResultBuilder : NSObject @end
VCARD_EXPORT @interface CNVCardParsedLine : NSObject @end
VCARD_EXPORT @interface CNVCardParsedParameter : NSObject @end
VCARD_EXPORT @interface CNVCardParsedResultBuilderFactory : NSObject @end
VCARD_EXPORT @interface CNVCardParser : NSObject @end
VCARD_EXPORT @interface CNVCardParsingConcurrencyStrategy : NSObject @end
VCARD_EXPORT @interface CNVCardPerson : NSObject @end
VCARD_EXPORT @interface CNVCardProdIdString : NSObject @end
VCARD_EXPORT @interface CNVCardPropertyItem : NSObject @end
VCARD_EXPORT @interface CNVCardRangeFinder : NSObject @end
VCARD_EXPORT @interface CNVCardReading : NSObject @end
VCARD_EXPORT @interface CNVCardReadingOptions : NSObject @end
VCARD_EXPORT @interface CNVCardWritingOptions : NSObject @end
VCARD_EXPORT @interface CNVCardActivityAlertLineGenerator : CNVCardLineGenerator @end
VCARD_EXPORT @interface CNVCardAlternateDateComponentsLineGenerator : CNVCardLineGenerator @end
VCARD_EXPORT @interface CNVCardDateComponentsFormatter : NSFormatter @end
VCARD_EXPORT @interface CNVCardDateComponentsLineGenerator : CNVCardLineGenerator @end
VCARD_EXPORT @interface CNVCardEmailLineGenerator : CNVCardLineGenerator @end
VCARD_EXPORT @interface CNVCardInstantMessagingLineGenerator : CNVCardLineGenerator @end
VCARD_EXPORT @interface CNVCardLegacyInstantMessagingLineGenerator : CNVCardLineGenerator @end
VCARD_EXPORT @interface CNVCardLine21SerializationStrategy : CNVCardLineSerializationStrategyImpl @end
VCARD_EXPORT @interface CNVCardLine30SerializationStrategy : CNVCardLineSerializationStrategyImpl @end
VCARD_EXPORT @interface CNVCardLiteralLine : CNVCardLine @end
VCARD_EXPORT @interface CNVCardMutableImage : CNVCardImage @end
VCARD_EXPORT @interface CNVCardMutableNameComponents : CNVCardNameComponents @end
VCARD_EXPORT @interface CNVCardOptions : CNVCardWritingOptions @end
VCARD_EXPORT @interface CNVCardPhoneLineGenerator : CNVCardLineGenerator @end

#endif
