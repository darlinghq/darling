/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// Shared by the index (SKIndex.c) and the searches (SKSearch.c): the in-memory layout of an index.

#ifndef SKINTERNAL_H_
#define SKINTERNAL_H_

#include <SearchKit/SKIndex.h>
#include <CoreFoundation/CFRuntime.h>
#include <pthread.h>

// One slot per document ID: slot i holds the document with ID i + 1. A removed document leaves its slot with a NULL
// document; its ID is not reused.
typedef struct {
	SKDocumentRef document;
	CFMutableDictionaryRef properties;
	CFIndex *termIDs;
	CFIndex *frequencies;
	CFIndex termCount;
	CFIndex length;	// the number of terms in the text, repeated ones included
	Boolean addPending;	// added or replaced since the last flush
} SKIndexEntry;

struct __SKIndex {
	CFRuntimeBase base;
	pthread_mutex_t lock;
	SKIndexType type;
	CFStringRef name;
	CFDictionaryRef analysis;
	CFMutableDataRef data;	// where a flush writes to; NULL for an index opened read-only
	CFURLRef url;
	Boolean writable;
	Boolean closed;
	CFIndex maximumBytesBeforeFlush;
	SKIndexEntry *entries;
	CFIndex entryCount;
	CFIndex entryCapacity;
	CFIndex liveCount;
	CFMutableArrayRef terms;	// term string of ID i + 1 at position i
	CFMutableDictionaryRef termIDs;	// term string to ID, as CFNumber
};

// Splits text into index terms with the index's analysis properties. Returns a malloc'ed array of term strings
// (the caller releases them and frees the array) and their count; every term is lower case.
CFIndex SKIndexTokenize(SKIndexRef index, CFStringRef text, CFStringRef **outTerms);

// The slot of a document ID, or NULL when no such document is in the index. The index lock must be held.
SKIndexEntry *SKIndexEntryForID(SKIndexRef index, SKDocumentID documentID);

#endif
