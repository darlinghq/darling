/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#ifndef SKSEARCH_H_
#define SKSEARCH_H_

#include <CoreFoundation/CoreFoundation.h>
#include <SearchKit/SKIndex.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum SKSearchType : unsigned int {
    kSKSearchRanked = 0,
    kSKSearchBooleanRanked = 1,
    kSKSearchRequiredRanked = 2,
    kSKSearchPrefixRanked = 3,
} SKSearchType;

typedef UInt32 SKSearchOptions;
enum : UInt32 {
    kSKSearchOptionDefault = 0,
    kSKSearchOptionNoRelevanceScores = 1L << 0,
    kSKSearchOptionSpaceMeansOR = 1L << 1,
    kSKSearchOptionFindSimilar = 1L << 2,
};


typedef struct __SKSearchGroup *SKSearchGroupRef;
typedef struct __SKSearchResults *SKSearchResultsRef;
typedef struct __SKSearch *SKSearchRef;

typedef Boolean (*SKSearchResultsFilterCallBack)(SKIndexRef index, SKDocumentRef document, void *userData);

extern CFTypeID SKSearchGroupGetTypeID(void);
extern CFTypeID SKSearchResultsGetTypeID(void);
extern CFTypeID SKSearchGetTypeID(void);

extern SKSearchGroupRef SKSearchGroupCreate(CFArrayRef inArrayOfInIndexes);
extern CFArrayRef SKSearchGroupCopyIndexes(SKSearchGroupRef inSearchGroup);

extern SKSearchResultsRef SKSearchResultsCreateWithQuery(SKSearchGroupRef inSearchGroup, CFStringRef inQuery,
    SKSearchType inSearchType, CFIndex inMaxFoundDocumentCount, void *inContext,
    SKSearchResultsFilterCallBack inFilterCallBackFunction);
extern SKSearchResultsRef SKSearchResultsCreateWithDocuments(SKSearchGroupRef inSearchGroup, CFArrayRef inSimilarDocuments,
    CFIndex inMaxFoundDocumentCount, void *inContext, SKSearchResultsFilterCallBack inFilterCallBackFunction);
extern CFIndex SKSearchResultsGetCount(SKSearchResultsRef inSearchResults);
extern CFIndex SKSearchResultsGetInfoInRange(SKSearchResultsRef inSearchResults, CFRange inRange,
    SKDocumentRef *outDocumentsArray, SKIndexRef *outIndexesArray, float *outScoresArray);
extern CFArrayRef SKSearchResultsCopyMatchingTerms(SKSearchResultsRef inSearchResults, CFIndex inItem);

extern SKSearchRef SKSearchCreate(SKIndexRef inIndex, CFStringRef inQuery, SKSearchOptions inSearchOptions);
extern Boolean SKSearchFindMatches(SKSearchRef inSearch, CFIndex inMaximumCount, SKDocumentID *outDocumentIDsArray,
    float *outScoresArray, CFTimeInterval maximumTime, CFIndex *outFoundCount);
extern void SKSearchCancel(SKSearchRef inSearch);

#ifdef __cplusplus
};
#endif

#endif
