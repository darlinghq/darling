/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#ifndef SKINDEX_H_
#define SKINDEX_H_

#include <CoreFoundation/CoreFoundation.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct __SKIndex *SKIndexRef;
typedef struct __SKDocument *SKDocumentRef;
typedef struct __SKIndexDocumentIterator *SKIndexDocumentIteratorRef;
typedef CFIndex SKDocumentID;

typedef enum SKIndexType : unsigned int {
    kSKIndexUnknown = 0,
    kSKIndexInverted = 1,
    kSKIndexVector = 2,
    kSKIndexInvertedVector = 3,
} SKIndexType;

extern void SKLoadDefaultExtractorPlugIns(void);

extern CFTypeID SKIndexGetTypeID(void);
extern CFTypeID SKIndexDocumentIteratorGetTypeID(void);
extern CFTypeID SKDocumentGetTypeID(void);

extern SKIndexRef SKIndexCreateWithURL(CFURLRef inURL, CFStringRef inIndexName, SKIndexType inIndexType, CFDictionaryRef inAnalysisProperties);
extern SKIndexRef SKIndexOpenWithURL(CFURLRef inURL, CFStringRef inIndexName, Boolean inWriteAccess);
extern SKIndexRef SKIndexCreateWithMutableData(CFMutableDataRef inData, CFStringRef inIndexName, SKIndexType inIndexType, CFDictionaryRef inAnalysisProperties);
extern SKIndexRef SKIndexOpenWithData(CFDataRef inData, CFStringRef inIndexName);
extern SKIndexRef SKIndexOpenWithMutableData(CFMutableDataRef inData, CFStringRef inIndexName);

extern Boolean SKIndexFlush(SKIndexRef inIndex);
extern Boolean SKIndexCompact(SKIndexRef inIndex);
extern void SKIndexClose(SKIndexRef inIndex);
extern void SKIndexSetMaximumBytesBeforeFlush(SKIndexRef inIndex, CFIndex inBytesForUpdate);
extern CFIndex SKIndexGetMaximumBytesBeforeFlush(SKIndexRef inIndex);

extern SKIndexType SKIndexGetIndexType(SKIndexRef inIndex);
extern CFDictionaryRef SKIndexGetAnalysisProperties(SKIndexRef inIndex);
extern CFIndex SKIndexGetDocumentCount(SKIndexRef inIndex);
extern SKDocumentID SKIndexGetMaximumDocumentID(SKIndexRef inIndex);
extern CFIndex SKIndexGetMaximumTermID(SKIndexRef inIndex);

extern SKDocumentRef SKDocumentCreate(CFStringRef inScheme, SKDocumentRef inParent, CFStringRef inName);
extern SKDocumentRef SKDocumentCreateWithURL(CFURLRef inURL);
extern CFURLRef SKDocumentCopyURL(SKDocumentRef inDocument);
extern CFStringRef SKDocumentGetName(SKDocumentRef inDocument);
extern CFStringRef SKDocumentGetSchemeName(SKDocumentRef inDocument);
extern SKDocumentRef SKDocumentGetParent(SKDocumentRef inDocument);
typedef enum SKDocumentIndexState {
	kSKDocumentStateNotIndexed = 0,
	kSKDocumentStateIndexed = 1,
	kSKDocumentStateAddPending = 2,
	kSKDocumentStateDeletePending = 3,
} SKDocumentIndexState;

extern SKDocumentIndexState SKIndexGetDocumentState(SKIndexRef inIndex, SKDocumentRef inDocument);
extern SKDocumentRef SKIndexCopyDocumentForDocumentID(SKIndexRef inIndex, SKDocumentID inDocumentID);
extern SKDocumentID SKIndexGetDocumentID(SKIndexRef inIndex, SKDocumentRef inDocument);

extern Boolean SKIndexAddDocumentWithText(SKIndexRef inIndex, SKDocumentRef inDocument, CFStringRef inDocumentText, Boolean inCanReplace);
extern Boolean SKIndexAddDocument(SKIndexRef inIndex, SKDocumentRef inDocument, CFStringRef inMIMETypeHint, Boolean inCanReplace);
extern Boolean SKIndexRemoveDocument(SKIndexRef inIndex, SKDocumentRef inDocument);
extern Boolean SKIndexRenameDocument(SKIndexRef inIndex, SKDocumentRef inDocument, CFStringRef inNewName);
extern Boolean SKIndexMoveDocument(SKIndexRef inIndex, SKDocumentRef inDocument, SKDocumentRef inNewParent);
extern CFDictionaryRef SKIndexCopyDocumentProperties(SKIndexRef inIndex, SKDocumentRef inDocument);
extern void SKIndexSetDocumentProperties(SKIndexRef inIndex, SKDocumentRef inDocument, CFDictionaryRef inProperties);

extern SKIndexDocumentIteratorRef SKIndexDocumentIteratorCreate(SKIndexRef inIndex, SKDocumentRef inParentDocument);
extern SKDocumentRef SKIndexDocumentIteratorCopyNext(SKIndexDocumentIteratorRef inIterator);

extern CFIndex SKIndexGetDocumentTermCount(SKIndexRef inIndex, SKDocumentID inDocumentID);
extern CFArrayRef SKIndexCopyTermIDArrayForDocumentID(SKIndexRef inIndex, SKDocumentID inDocumentID);
extern CFIndex SKIndexGetDocumentTermFrequency(SKIndexRef inIndex, SKDocumentID inDocumentID, CFIndex inTermID);
extern CFIndex SKIndexGetTermDocumentCount(SKIndexRef inIndex, CFIndex inTermID);
extern CFArrayRef SKIndexCopyDocumentIDArrayForTermID(SKIndexRef inIndex, CFIndex inTermID);
extern CFStringRef SKIndexCopyTermStringForTermID(SKIndexRef inIndex, CFIndex inTermID);
extern CFIndex SKIndexGetTermIDForTermString(SKIndexRef inIndex, CFStringRef inTermString);

extern void SKIndexCopyInfoForDocumentIDs(SKIndexRef inIndex, CFIndex inCount, SKDocumentID *inDocumentIDsArray,
    CFStringRef *outNamesArray, SKDocumentID *outParentIDsArray);
extern void SKIndexCopyDocumentRefsForDocumentIDs(SKIndexRef inIndex, CFIndex inCount, SKDocumentID *inDocumentIDsArray,
    SKDocumentRef *outDocumentRefsArray);
extern void SKIndexCopyDocumentURLsForDocumentIDs(SKIndexRef inIndex, CFIndex inCount, SKDocumentID *inDocumentIDsArray,
    CFURLRef *outDocumentURLsArray);

#ifdef __cplusplus
}
#endif

#endif
