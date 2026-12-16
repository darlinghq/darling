/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef _TEXTENCODINGCONVERTER_H
#define _TEXTENCODINGCONVERTER_H
#include <MacTypes.h>
#include "TextCommon.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct OpaqueTECObjectRef* TECObjectRef;

OSStatus TECCreateConverter(TECObjectRef *newEncodingConverter, TextEncoding inputEncoding, TextEncoding outputEncoding);

OSStatus TECConvertText(TECObjectRef encodingConverter, ConstTextPtr inputBuffer, ByteCount inputBufferLength, ByteCount *actualInputLength, TextPtr outputBuffer, ByteCount outputBufferLength, ByteCount *actualOutputLength);

OSStatus TECFlushText(TECObjectRef encodingConverter, TextPtr outputBuffer, ByteCount outputBufferLength, ByteCount *actualOutputLength);

OSStatus TECClearConverterContextInfo(TECObjectRef encodingConverter);

OSStatus TECGetTextEncodingFromInternetName(TextEncoding *encoding, ConstStr255Param internetName);

OSStatus TECDisposeConverter(TECObjectRef newEncodingConverter);

// The encodings the web uses in a region, the preferred one first.
OSStatus TECGetWebTextEncodings(RegionCode locale, TextEncoding *availableEncodings, ItemCount maxAvailableEncodings, ItemCount *actualAvailableEncodings);

// The encodings TECCreateConverter converts from and to
OSStatus TECCountAvailableTextEncodings(ItemCount* numberEncodings);
OSStatus TECGetAvailableTextEncodings(TextEncoding availableEncodings[], ItemCount maxAvailableEncodings, ItemCount* actualAvailableEncodings);
// Like TECGetWebTextEncodings, there are no tables of the encodings of each region's mail: none, kTECMissingTableErr
OSStatus TECCountMailTextEncodings(RegionCode locale, ItemCount* numberEncodings);
OSStatus TECGetMailTextEncodings(RegionCode locale, TextEncoding availableEncodings[], ItemCount maxAvailableEncodings, ItemCount* actualAvailableEncodings);

// The sniffer needs the statistics tables of the encodings, which Darling does not have: a sniffer cannot be made
// (kTECMissingTableErr), and the other calls on one report paramErr, as for any invalid reference
typedef struct OpaqueTECSnifferObjectRef* TECSnifferObjectRef;
OSStatus TECCreateSniffer(TECSnifferObjectRef* encodingSniffer, const TextEncoding testEncodings[], ItemCount numTextEncodings);
OSStatus TECSniffTextEncoding(TECSnifferObjectRef encodingSniffer, ConstTextPtr inputBuffer, ByteCount inputBufferLength, TextEncoding testEncodings[], ItemCount numTextEncodings, ItemCount numErrsArray[], ItemCount maxErrs, ItemCount numFeaturesArray[], ItemCount maxFeatures);
OSStatus TECDisposeSniffer(TECSnifferObjectRef encodingSniffer);
OSStatus TECClearSnifferContextInfo(TECSnifferObjectRef encodingSniffer);

#ifdef __cplusplus
}
#endif

#endif

