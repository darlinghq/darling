/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers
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

// SearchKit indexes and documents. An index is held in memory; a flush writes it, as a binary property list, into
// the data or file it was created or opened with, and opening reads it back. The index type decides nothing here:
// vector and inverted-vector indexes are kept as inverted indexes.
// Where the public documentation is silent, the behaviour is either a QUIRK (observed on macOS 26.7.3, with its test)
// or marked GUESS (no observation of it has been made).

#include <SearchKit/SKIndex.h>
#include <SearchKit/SKAnalysis.h>
#include "SKInternal.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void SKLoadDefaultExtractorPlugIns(void)
{
	// There are no extractor plug-ins: documents are indexed from text, or from plain text files.
}

#pragma mark - Documents

struct __SKDocument {
	CFRuntimeBase base;
	CFStringRef scheme;
	SKDocumentRef parent;
	CFStringRef name;
};

static CFTypeID documentTypeID;

static void documentFinalize(CFTypeRef cf)
{
	struct __SKDocument *document = (struct __SKDocument *) cf;
	CFRelease(document->scheme);
	if (document->parent != NULL)
		CFRelease(document->parent);
	CFRelease(document->name);
}

static Boolean documentEqual(CFTypeRef a, CFTypeRef b)
{
	struct __SKDocument *x = (struct __SKDocument *) a;
	struct __SKDocument *y = (struct __SKDocument *) b;
	if (!CFEqual(x->scheme, y->scheme) || !CFEqual(x->name, y->name))
		return false;
	if (x->parent == NULL || y->parent == NULL)
		return x->parent == y->parent;
	return CFEqual(x->parent, y->parent);
}

static CFHashCode documentHash(CFTypeRef cf)
{
	struct __SKDocument *document = (struct __SKDocument *) cf;
	return CFHash(document->name) ^ (document->parent != NULL ? CFHash(document->parent) * 31 : 0);
}

static CFStringRef documentCopyDescription(CFTypeRef cf)
{
	struct __SKDocument *document = (struct __SKDocument *) cf;
	return CFStringCreateWithFormat(NULL, NULL, CFSTR("<SKDocument %p scheme %@ name %@>"), cf, document->scheme,
		document->name);
}

static const CFRuntimeClass documentClass = {
	0, "SKDocument", NULL, NULL, documentFinalize, documentEqual, documentHash, NULL, documentCopyDescription,
};

static void registerDocumentClass(void)
{
	documentTypeID = _CFRuntimeRegisterClass(&documentClass);
}

CFTypeID SKDocumentGetTypeID(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerDocumentClass);
	return documentTypeID;
}

// QUIRK: a document without a scheme is not created. Not documented. Evidence: black-box observation on macOS 26.7.3
// (tier 2): SKDocumentCreate(NULL, NULL, name) gives NULL.
// Test: tests/src/searchkit_index_search.c (the NULL scheme check)
SKDocumentRef SKDocumentCreate(CFStringRef inScheme, SKDocumentRef inParent, CFStringRef inName)
{
	if (inName == NULL || inScheme == NULL)
		return NULL;
	struct __SKDocument *document = (struct __SKDocument *) _CFRuntimeCreateInstance(NULL, SKDocumentGetTypeID(),
		sizeof(struct __SKDocument) - sizeof(CFRuntimeBase), NULL);
	if (document == NULL)
		return NULL;
	CFStringRef scheme = inScheme;
	document->scheme = CFStringCreateCopy(NULL, scheme);
	document->parent = inParent != NULL ? (SKDocumentRef) CFRetain(inParent) : NULL;
	document->name = CFStringCreateCopy(NULL, inName);
	return (SKDocumentRef) document;
}

CFStringRef SKDocumentGetName(SKDocumentRef inDocument)
{
	return inDocument != NULL ? ((struct __SKDocument *) inDocument)->name : NULL;
}

CFStringRef SKDocumentGetSchemeName(SKDocumentRef inDocument)
{
	return inDocument != NULL ? ((struct __SKDocument *) inDocument)->scheme : NULL;
}

SKDocumentRef SKDocumentGetParent(SKDocumentRef inDocument)
{
	return inDocument != NULL ? ((struct __SKDocument *) inDocument)->parent : NULL;
}

// A document is the last part of a chain: "scheme://" followed by the names from the outermost parent inwards, joined
// by slashes. The URL "file:///a/b" is the chain "", "a", "b" under the scheme "file".
SKDocumentRef SKDocumentCreateWithURL(CFURLRef inURL)
{
	if (inURL == NULL)
		return NULL;
	CFStringRef string = CFURLGetString(inURL);
	if (string == NULL)
		return NULL;
	CFRange colon = CFStringFind(string, CFSTR(":"), 0);
	if (colon.location == kCFNotFound || colon.location == 0)
		return NULL;
	CFStringRef scheme = CFStringCreateWithSubstring(NULL, string, CFRangeMake(0, colon.location));
	CFIndex restStart = colon.location + 1;
	if (CFStringGetLength(string) >= colon.location + 3 &&
	    CFStringFindWithOptions(string, CFSTR("://"), CFRangeMake(colon.location, 3), 0, NULL))
		restStart = colon.location + 3;
	CFStringRef rest = CFStringCreateWithSubstring(NULL, string, CFRangeMake(restStart, CFStringGetLength(string) - restStart));
	CFArrayRef parts = CFStringCreateArrayBySeparatingStrings(NULL, rest, CFSTR("/"));
	CFRelease(rest);
	CFIndex count = CFArrayGetCount(parts);
	while (count > 1 && CFStringGetLength(CFArrayGetValueAtIndex(parts, count - 1)) == 0)
		count--;
	SKDocumentRef document = NULL;
	for (CFIndex i = 0; i < count; i++) {
		CFStringRef part = CFArrayGetValueAtIndex(parts, i);
		CFStringRef name = CFURLCreateStringByReplacingPercentEscapes(NULL, part, CFSTR(""));
		SKDocumentRef next = SKDocumentCreate(scheme, document, name != NULL ? name : part);
		if (name != NULL)
			CFRelease(name);
		if (document != NULL)
			CFRelease(document);
		document = next;
	}
	CFRelease(parts);
	CFRelease(scheme);
	return document;
}

CFURLRef SKDocumentCopyURL(SKDocumentRef inDocument)
{
	if (inDocument == NULL)
		return NULL;
	struct __SKDocument *document = (struct __SKDocument *) inDocument;
	CFMutableStringRef path = CFStringCreateMutable(NULL, 0);
	CFMutableArrayRef chain = CFArrayCreateMutable(NULL, 0, NULL);
	for (struct __SKDocument *d = document; d != NULL; d = (struct __SKDocument *) d->parent)
		CFArrayInsertValueAtIndex(chain, 0, d);
	for (CFIndex i = 0; i < CFArrayGetCount(chain); i++) {
		struct __SKDocument *d = (struct __SKDocument *) CFArrayGetValueAtIndex(chain, i);
		if (i > 0)
			CFStringAppend(path, CFSTR("/"));
		CFStringRef escaped = CFURLCreateStringByAddingPercentEscapes(NULL, d->name, NULL, CFSTR("/?#%"),
			kCFStringEncodingUTF8);
		CFStringAppend(path, escaped != NULL ? escaped : d->name);
		if (escaped != NULL)
			CFRelease(escaped);
	}
	CFStringRef full = CFStringCreateWithFormat(NULL, NULL, CFSTR("%@://%@"), document->scheme, path);
	CFURLRef url = CFURLCreateWithString(NULL, full, NULL);
	CFRelease(full);
	CFRelease(path);
	CFRelease(chain);
	return url;
}

#pragma mark - Index

static CFTypeID indexTypeID;
static CFTypeID iteratorTypeID;

static void entryClear(SKIndexEntry *entry)
{
	if (entry->document != NULL)
		CFRelease(entry->document);
	if (entry->properties != NULL)
		CFRelease(entry->properties);
	free(entry->termIDs);
	free(entry->frequencies);
	memset(entry, 0, sizeof(*entry));
}

static Boolean indexWrite(SKIndexRef index);

static void indexFinalize(CFTypeRef cf)
{
	struct __SKIndex *index = (struct __SKIndex *) cf;
	if (index->writable && !index->closed)
		indexWrite(index);
	for (CFIndex i = 0; i < index->entryCount; i++)
		entryClear(&index->entries[i]);
	free(index->entries);
	if (index->name != NULL)
		CFRelease(index->name);
	if (index->analysis != NULL)
		CFRelease(index->analysis);
	if (index->data != NULL)
		CFRelease(index->data);
	if (index->url != NULL)
		CFRelease(index->url);
	CFRelease(index->terms);
	CFRelease(index->termIDs);
	pthread_mutex_destroy(&index->lock);
}

static CFStringRef indexCopyDescription(CFTypeRef cf)
{
	struct __SKIndex *index = (struct __SKIndex *) cf;
	return CFStringCreateWithFormat(NULL, NULL, CFSTR("<SKIndex %p type %d documents %ld>"), cf, (int) index->type,
		(long) index->liveCount);
}

static const CFRuntimeClass indexClass = {
	0, "SKIndex", NULL, NULL, indexFinalize, NULL, NULL, NULL, indexCopyDescription,
};

static void registerIndexClass(void)
{
	indexTypeID = _CFRuntimeRegisterClass(&indexClass);
}

CFTypeID SKIndexGetTypeID(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerIndexClass);
	return indexTypeID;
}

static SKIndexRef indexAllocate(SKIndexType type, CFStringRef name, CFDictionaryRef analysis)
{
	struct __SKIndex *index = (struct __SKIndex *) _CFRuntimeCreateInstance(NULL, SKIndexGetTypeID(),
		sizeof(struct __SKIndex) - sizeof(CFRuntimeBase), NULL);
	if (index == NULL)
		return NULL;
	pthread_mutex_init(&index->lock, NULL);
	index->type = type;
	// QUIRK: the default of the maximum bytes before a flush is 2000000. Not documented. Evidence: black-box
	// observation on macOS 26.7.3 (tier 2). Test: tests/src/searchkit_index_search.c (the default check)
	index->maximumBytesBeforeFlush = 2000000;
	index->name = name != NULL ? CFStringCreateCopy(NULL, name) : NULL;
	index->analysis = analysis != NULL ? CFDictionaryCreateCopy(NULL, analysis) : NULL;
	index->terms = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	index->termIDs = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	return (SKIndexRef) index;
}

// Writing: the index as a property list.
// GUESS: the layout is Darling's own; nothing else reads it.
static CFDictionaryRef indexCreatePropertyList(struct __SKIndex *index)
{
	CFMutableArrayRef documents = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	for (CFIndex i = 0; i < index->entryCount; i++) {
		SKIndexEntry *entry = &index->entries[i];
		if (entry->document == NULL)
			continue;
		CFMutableDictionaryRef item = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		CFIndex slot = i + 1;
		CFNumberRef idNumber = CFNumberCreate(NULL, kCFNumberCFIndexType, &slot);
		CFDictionarySetValue(item, CFSTR("id"), idNumber);
		CFRelease(idNumber);
		CFURLRef url = SKDocumentCopyURL(entry->document);
		if (url != NULL) {
			CFDictionarySetValue(item, CFSTR("url"), CFURLGetString(url));
			CFRelease(url);
		}
		if (entry->properties != NULL && CFPropertyListIsValid(entry->properties, kCFPropertyListBinaryFormat_v1_0))
			CFDictionarySetValue(item, CFSTR("properties"), entry->properties);
		CFMutableArrayRef ids = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		CFMutableArrayRef frequencies = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		for (CFIndex t = 0; t < entry->termCount; t++) {
			CFNumberRef a = CFNumberCreate(NULL, kCFNumberCFIndexType, &entry->termIDs[t]);
			CFNumberRef b = CFNumberCreate(NULL, kCFNumberCFIndexType, &entry->frequencies[t]);
			CFArrayAppendValue(ids, a);
			CFArrayAppendValue(frequencies, b);
			CFRelease(a);
			CFRelease(b);
		}
		CFDictionarySetValue(item, CFSTR("termIDs"), ids);
		CFDictionarySetValue(item, CFSTR("frequencies"), frequencies);
		CFNumberRef length = CFNumberCreate(NULL, kCFNumberCFIndexType, &entry->length);
		CFDictionarySetValue(item, CFSTR("length"), length);
		CFRelease(length);
		CFRelease(ids);
		CFRelease(frequencies);
		CFArrayAppendValue(documents, item);
		CFRelease(item);
	}
	CFMutableDictionaryRef plist = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
		&kCFTypeDictionaryValueCallBacks);
	int version = 1, type = (int) index->type;
	CFIndex maxID = index->entryCount;
	CFNumberRef versionNumber = CFNumberCreate(NULL, kCFNumberIntType, &version);
	CFNumberRef typeNumber = CFNumberCreate(NULL, kCFNumberIntType, &type);
	CFNumberRef maxNumber = CFNumberCreate(NULL, kCFNumberCFIndexType, &maxID);
	CFDictionarySetValue(plist, CFSTR("version"), versionNumber);
	CFDictionarySetValue(plist, CFSTR("type"), typeNumber);
	CFDictionarySetValue(plist, CFSTR("maxDocumentID"), maxNumber);
	CFRelease(versionNumber);
	CFRelease(typeNumber);
	CFRelease(maxNumber);
	if (index->name != NULL)
		CFDictionarySetValue(plist, CFSTR("name"), index->name);
	if (index->analysis != NULL) {
		// The analysis properties that a property list can hold; a set of stop words is stored as an array.
		CFMutableDictionaryRef analysis = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
			&kCFTypeDictionaryValueCallBacks);
		CFIndex count = CFDictionaryGetCount(index->analysis);
		const void **keys = malloc(count * sizeof(void *) * 2);
		const void **values = keys + count;
		CFDictionaryGetKeysAndValues(index->analysis, keys, values);
		for (CFIndex i = 0; i < count; i++) {
			if (CFGetTypeID(values[i]) == CFSetGetTypeID()) {
				CFIndex n = CFSetGetCount(values[i]);
				const void **members = malloc((n + 1) * sizeof(void *));
				CFSetGetValues(values[i], members);
				CFArrayRef array = CFArrayCreate(NULL, members, n, &kCFTypeArrayCallBacks);
				CFDictionarySetValue(analysis, keys[i], array);
				CFRelease(array);
				free(members);
			} else if (CFPropertyListIsValid(values[i], kCFPropertyListBinaryFormat_v1_0)) {
				CFDictionarySetValue(analysis, keys[i], values[i]);
			}
		}
		free(keys);
		CFDictionarySetValue(plist, CFSTR("analysis"), analysis);
		CFRelease(analysis);
	}
	CFDictionarySetValue(plist, CFSTR("terms"), index->terms);
	CFDictionarySetValue(plist, CFSTR("documents"), documents);
	CFRelease(documents);
	return plist;
}

static Boolean indexWrite(SKIndexRef index)
{
	if (!index->writable || index->closed)
		return false;
	CFDictionaryRef plist = indexCreatePropertyList(index);
	CFDataRef bytes = CFPropertyListCreateData(NULL, plist, kCFPropertyListBinaryFormat_v1_0, 0, NULL);
	CFRelease(plist);
	if (bytes == NULL)
		return false;
	Boolean ok = true;
	if (index->data != NULL) {
		CFDataSetLength(index->data, 0);
		CFDataAppendBytes(index->data, CFDataGetBytePtr(bytes), CFDataGetLength(bytes));
	} else if (index->url != NULL) {
		char path[PATH_MAX];
		FILE *file = NULL;
		if (CFURLGetFileSystemRepresentation(index->url, true, (UInt8 *) path, sizeof(path)))
			file = fopen(path, "wb");
		if (file == NULL) {
			ok = false;
		} else {
			ok = fwrite(CFDataGetBytePtr(bytes), 1, CFDataGetLength(bytes), file) == (size_t) CFDataGetLength(bytes);
			ok = fclose(file) == 0 && ok;
		}
	} else {
		ok = false;
	}
	CFRelease(bytes);
	for (CFIndex i = 0; ok && i < index->entryCount; i++)
		index->entries[i].addPending = false;
	return ok;
}

static CFIndex numberValue(CFTypeRef number, CFIndex fallback)
{
	CFIndex value = fallback;
	if (number != NULL && CFGetTypeID(number) == CFNumberGetTypeID())
		CFNumberGetValue(number, kCFNumberCFIndexType, &value);
	return value;
}

static SKIndexEntry *entryAppendSlot(struct __SKIndex *index, CFIndex slot)
{
	if (slot >= index->entryCapacity) {
		CFIndex capacity = index->entryCapacity == 0 ? 16 : index->entryCapacity;
		while (capacity <= slot)
			capacity *= 2;
		SKIndexEntry *grown = realloc(index->entries, capacity * sizeof(SKIndexEntry));
		if (grown == NULL)
			return NULL;
		memset(grown + index->entryCapacity, 0, (capacity - index->entryCapacity) * sizeof(SKIndexEntry));
		index->entries = grown;
		index->entryCapacity = capacity;
	}
	if (slot >= index->entryCount)
		index->entryCount = slot + 1;
	return &index->entries[slot];
}

static SKIndexRef indexCreateFromBytes(CFDataRef bytes, CFStringRef name)
{
	if (bytes == NULL || CFDataGetLength(bytes) == 0)
		return NULL;
	CFPropertyListRef plist = CFPropertyListCreateWithData(NULL, bytes, kCFPropertyListImmutable, NULL, NULL);
	if (plist == NULL || CFGetTypeID(plist) != CFDictionaryGetTypeID()) {
		if (plist != NULL)
			CFRelease(plist);
		return NULL;
	}
	CFDictionaryRef dict = plist;
	CFTypeRef type = CFDictionaryGetValue(dict, CFSTR("type"));
	CFTypeRef storedName = CFDictionaryGetValue(dict, CFSTR("name"));
	CFArrayRef terms = CFDictionaryGetValue(dict, CFSTR("terms"));
	CFArrayRef documents = CFDictionaryGetValue(dict, CFSTR("documents"));
	CFIndex typeValue = numberValue(type, 0);
	if (typeValue < kSKIndexInverted || typeValue > kSKIndexInvertedVector || terms == NULL || documents == NULL ||
	    CFGetTypeID(terms) != CFArrayGetTypeID() || CFGetTypeID(documents) != CFArrayGetTypeID() ||
	    (name != NULL && (storedName == NULL || !CFEqual(name, storedName)))) {
		CFRelease(plist);
		return NULL;
	}
	struct __SKIndex *index = (struct __SKIndex *) indexAllocate((SKIndexType) typeValue,
		storedName != NULL && CFGetTypeID(storedName) == CFStringGetTypeID() ? storedName : NULL,
		CFDictionaryGetValue(dict, CFSTR("analysis")));
	if (index == NULL) {
		CFRelease(plist);
		return NULL;
	}
	for (CFIndex i = 0; i < CFArrayGetCount(terms); i++) {
		CFStringRef term = CFArrayGetValueAtIndex(terms, i);
		CFIndex id = i + 1;
		CFNumberRef idNumber = CFNumberCreate(NULL, kCFNumberCFIndexType, &id);
		CFArrayAppendValue(index->terms, term);
		CFDictionarySetValue(index->termIDs, term, idNumber);
		CFRelease(idNumber);
	}
	index->entryCount = numberValue(CFDictionaryGetValue(dict, CFSTR("maxDocumentID")), 0);
	if (index->entryCount > 0)
		entryAppendSlot(index, index->entryCount - 1);
	for (CFIndex i = 0; i < CFArrayGetCount(documents); i++) {
		CFDictionaryRef item = CFArrayGetValueAtIndex(documents, i);
		CFIndex id = numberValue(CFDictionaryGetValue(item, CFSTR("id")), 0);
		CFStringRef urlString = CFDictionaryGetValue(item, CFSTR("url"));
		CFArrayRef ids = CFDictionaryGetValue(item, CFSTR("termIDs"));
		CFArrayRef frequencies = CFDictionaryGetValue(item, CFSTR("frequencies"));
		if (id < 1 || urlString == NULL || ids == NULL || frequencies == NULL ||
		    CFArrayGetCount(ids) != CFArrayGetCount(frequencies)) {
			CFRelease(index);
			CFRelease(plist);
			return NULL;
		}
		CFURLRef url = CFURLCreateWithString(NULL, urlString, NULL);
		SKDocumentRef document = SKDocumentCreateWithURL(url);
		if (url != NULL)
			CFRelease(url);
		SKIndexEntry *entry = entryAppendSlot(index, id - 1);
		if (document == NULL || entry == NULL || entry->document != NULL) {
			if (document != NULL)
				CFRelease(document);
			CFRelease(index);
			CFRelease(plist);
			return NULL;
		}
		entry->document = document;
		CFDictionaryRef properties = CFDictionaryGetValue(item, CFSTR("properties"));
		if (properties != NULL && CFGetTypeID(properties) == CFDictionaryGetTypeID())
			entry->properties = CFDictionaryCreateMutableCopy(NULL, 0, properties);
		entry->termCount = CFArrayGetCount(ids);
		entry->termIDs = malloc((entry->termCount + 1) * sizeof(CFIndex));
		entry->frequencies = malloc((entry->termCount + 1) * sizeof(CFIndex));
		for (CFIndex t = 0; t < entry->termCount; t++) {
			entry->termIDs[t] = numberValue(CFArrayGetValueAtIndex(ids, t), 0);
			entry->frequencies[t] = numberValue(CFArrayGetValueAtIndex(frequencies, t), 0);
		}
		entry->length = numberValue(CFDictionaryGetValue(item, CFSTR("length")), 0);
		index->liveCount++;
	}
	CFRelease(plist);
	return (SKIndexRef) index;
}

static SKIndexRef indexCreate(CFMutableDataRef data, CFURLRef url, CFStringRef name, SKIndexType type,
                              CFDictionaryRef analysis)
{
	// GUESS: an unknown index type, or one outside the four values, gives no index.
	if (type < kSKIndexInverted || type > kSKIndexInvertedVector)
		return NULL;
	struct __SKIndex *index = (struct __SKIndex *) indexAllocate(type, name, analysis);
	if (index == NULL)
		return NULL;
	index->writable = true;
	index->data = data != NULL ? (CFMutableDataRef) CFRetain(data) : NULL;
	index->url = url != NULL ? (CFURLRef) CFRetain(url) : NULL;
	if (!indexWrite(index)) {
		index->writable = false;
		CFRelease(index);
		return NULL;
	}
	return (SKIndexRef) index;
}

SKIndexRef SKIndexCreateWithMutableData(CFMutableDataRef inData, CFStringRef inIndexName, SKIndexType inIndexType,
                                        CFDictionaryRef inAnalysisProperties)
{
	if (inData == NULL)
		return NULL;
	return indexCreate(inData, NULL, inIndexName, inIndexType, inAnalysisProperties);
}

SKIndexRef SKIndexCreateWithURL(CFURLRef inURL, CFStringRef inIndexName, SKIndexType inIndexType,
                                CFDictionaryRef inAnalysisProperties)
{
	if (inURL == NULL)
		return NULL;
	return indexCreate(NULL, inURL, inIndexName, inIndexType, inAnalysisProperties);
}

SKIndexRef SKIndexOpenWithData(CFDataRef inData, CFStringRef inIndexName)
{
	return indexCreateFromBytes(inData, inIndexName);
}

SKIndexRef SKIndexOpenWithMutableData(CFMutableDataRef inData, CFStringRef inIndexName)
{
	struct __SKIndex *index = (struct __SKIndex *) indexCreateFromBytes(inData, inIndexName);
	if (index != NULL) {
		index->data = (CFMutableDataRef) CFRetain(inData);
		index->writable = true;
	}
	return (SKIndexRef) index;
}

SKIndexRef SKIndexOpenWithURL(CFURLRef inURL, CFStringRef inIndexName, Boolean inWriteAccess)
{
	char path[PATH_MAX];
	if (inURL == NULL || !CFURLGetFileSystemRepresentation(inURL, true, (UInt8 *) path, sizeof(path)))
		return NULL;
	FILE *file = fopen(path, "rb");
	if (file == NULL)
		return NULL;
	CFMutableDataRef bytes = CFDataCreateMutable(NULL, 0);
	UInt8 buffer[4096];
	size_t got;
	while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
		CFDataAppendBytes(bytes, buffer, got);
	fclose(file);
	struct __SKIndex *index = (struct __SKIndex *) indexCreateFromBytes(bytes, inIndexName);
	CFRelease(bytes);
	if (index != NULL && inWriteAccess) {
		index->url = (CFURLRef) CFRetain(inURL);
		index->writable = true;
	}
	return (SKIndexRef) index;
}

Boolean SKIndexFlush(SKIndexRef inIndex)
{
	if (inIndex == NULL)
		return false;
	pthread_mutex_lock(&inIndex->lock);
	Boolean ok = indexWrite(inIndex);
	pthread_mutex_unlock(&inIndex->lock);
	return ok;
}

Boolean SKIndexCompact(SKIndexRef inIndex)
{
	return SKIndexFlush(inIndex);
}

void SKIndexClose(SKIndexRef inIndex)
{
	if (inIndex == NULL)
		return;
	pthread_mutex_lock(&inIndex->lock);
	if (!inIndex->closed) {
		indexWrite(inIndex);
		inIndex->closed = true;
	}
	pthread_mutex_unlock(&inIndex->lock);
}

void SKIndexSetMaximumBytesBeforeFlush(SKIndexRef inIndex, CFIndex inBytesForUpdate)
{
	if (inIndex != NULL)
		inIndex->maximumBytesBeforeFlush = inBytesForUpdate;
}

CFIndex SKIndexGetMaximumBytesBeforeFlush(SKIndexRef inIndex)
{
	return inIndex != NULL ? inIndex->maximumBytesBeforeFlush : 0;
}

SKIndexType SKIndexGetIndexType(SKIndexRef inIndex)
{
	return inIndex != NULL ? inIndex->type : kSKIndexUnknown;
}

CFDictionaryRef SKIndexGetAnalysisProperties(SKIndexRef inIndex)
{
	return inIndex != NULL ? inIndex->analysis : NULL;
}

CFIndex SKIndexGetDocumentCount(SKIndexRef inIndex)
{
	return inIndex != NULL ? inIndex->liveCount : 0;
}

SKDocumentID SKIndexGetMaximumDocumentID(SKIndexRef inIndex)
{
	return inIndex != NULL ? inIndex->entryCount : 0;
}

CFIndex SKIndexGetMaximumTermID(SKIndexRef inIndex)
{
	return inIndex != NULL ? CFArrayGetCount(inIndex->terms) : 0;
}

SKIndexEntry *SKIndexEntryForID(SKIndexRef index, SKDocumentID documentID)
{
	if (index == NULL || documentID < 1 || documentID > index->entryCount)
		return NULL;
	SKIndexEntry *entry = &index->entries[documentID - 1];
	return entry->document != NULL ? entry : NULL;
}

static SKDocumentID idForDocument(SKIndexRef index, SKDocumentRef document)
{
	for (CFIndex i = 0; i < index->entryCount; i++)
		if (index->entries[i].document != NULL && CFEqual(index->entries[i].document, document))
			return i + 1;
	return 0;
}

// QUIRK: a document that is not in the index has the ID 0 (not kCFNotFound). Not documented. Evidence: black-box
// observation on macOS 26.7.3 (tier 2). Test: tests/src/searchkit_index_search.c
SKDocumentID SKIndexGetDocumentID(SKIndexRef inIndex, SKDocumentRef inDocument)
{
	if (inIndex == NULL || inDocument == NULL)
		return 0;
	pthread_mutex_lock(&inIndex->lock);
	SKDocumentID id = idForDocument(inIndex, inDocument);
	pthread_mutex_unlock(&inIndex->lock);
	return id;
}

SKDocumentIndexState SKIndexGetDocumentState(SKIndexRef inIndex, SKDocumentRef inDocument)
{
	if (!inIndex || !inDocument || CFGetTypeID(inIndex) != SKIndexGetTypeID() ||
		CFGetTypeID(inDocument) != SKDocumentGetTypeID())
		return kSKDocumentStateNotIndexed;
	// Measured on 10.14.4: an added document is pending until the index is flushed, a removed one is not indexed
	// at once. Searches here see the addition immediately.
	SKDocumentIndexState state = kSKDocumentStateNotIndexed;
	pthread_mutex_lock(&inIndex->lock);
	SKDocumentID id = idForDocument(inIndex, inDocument);
	SKIndexEntry *entry = id ? SKIndexEntryForID(inIndex, id) : NULL;
	if (entry)
		state = entry->addPending ? kSKDocumentStateAddPending : kSKDocumentStateIndexed;
	pthread_mutex_unlock(&inIndex->lock);
	return state;
}

SKDocumentRef SKIndexCopyDocumentForDocumentID(SKIndexRef inIndex, SKDocumentID inDocumentID)
{
	if (!inIndex || CFGetTypeID(inIndex) != SKIndexGetTypeID())
		return NULL;
	SKDocumentRef document;
	SKIndexCopyDocumentRefsForDocumentIDs(inIndex, 1, &inDocumentID, &document);
	return document;
}

#pragma mark - Analysis

static CFIndex analysisNumber(SKIndexRef index, CFStringRef key, CFIndex fallback)
{
	if (index->analysis == NULL)
		return fallback;
	return numberValue(CFDictionaryGetValue(index->analysis, key), fallback);
}

static Boolean isStopWord(SKIndexRef index, CFStringRef term)
{
	if (index->analysis == NULL)
		return false;
	CFTypeRef words = CFDictionaryGetValue(index->analysis, kSKStopWords);
	if (words == NULL)
		return false;
	if (CFGetTypeID(words) == CFSetGetTypeID())
		return CFSetContainsValue(words, term);
	if (CFGetTypeID(words) == CFArrayGetTypeID())
		return CFArrayContainsValue(words, CFRangeMake(0, CFArrayGetCount(words)), term);
	return false;
}

// GUESS: a term is a run of letters and digits, plus the characters of kSKTermChars; it is lower-cased; a term
// shorter than kSKMinTermLength (1 by default), or a stop word, is not indexed; kSKMaximumTerms (no limit by
// default) bounds the terms taken from one text.
CFIndex SKIndexTokenize(SKIndexRef index, CFStringRef text, CFStringRef **outTerms)
{
	*outTerms = NULL;
	if (text == NULL)
		return 0;
	CFCharacterSetRef alnum = CFCharacterSetGetPredefined(kCFCharacterSetAlphaNumeric);
	CFStringRef extra = index->analysis != NULL ? CFDictionaryGetValue(index->analysis, kSKTermChars) : NULL;
	if (extra != NULL && CFGetTypeID(extra) != CFStringGetTypeID())
		extra = NULL;
	CFIndex minLength = analysisNumber(index, kSKMinTermLength, 1);
	CFIndex maxTerms = analysisNumber(index, kSKMaximumTerms, 0);
	CFIndex length = CFStringGetLength(text);
	CFIndex capacity = 16, count = 0;
	CFStringRef *terms = malloc(capacity * sizeof(CFStringRef));
	CFIndex start = kCFNotFound;
	for (CFIndex i = 0; i <= length; i++) {
		Boolean member = false;
		if (i < length) {
			UniChar c = CFStringGetCharacterAtIndex(text, i);
			member = CFCharacterSetIsCharacterMember(alnum, c);
			for (CFIndex e = 0; !member && extra != NULL && e < CFStringGetLength(extra); e++)
				member = CFStringGetCharacterAtIndex(extra, e) == c;
		}
		if (member) {
			if (start == kCFNotFound)
				start = i;
			continue;
		}
		if (start == kCFNotFound)
			continue;
		CFMutableStringRef term = CFStringCreateMutableCopy(NULL, 0, CFSTR(""));
		CFStringRef piece = CFStringCreateWithSubstring(NULL, text, CFRangeMake(start, i - start));
		CFStringAppend(term, piece);
		CFRelease(piece);
		CFStringLowercase(term, NULL);
		start = kCFNotFound;
		if (CFStringGetLength(term) < minLength || isStopWord(index, term) || (maxTerms > 0 && count >= maxTerms)) {
			CFRelease(term);
			continue;
		}
		if (count == capacity) {
			capacity *= 2;
			terms = realloc(terms, capacity * sizeof(CFStringRef));
		}
		terms[count++] = term;
	}
	*outTerms = terms;
	return count;
}

#pragma mark - Documents in an index

static CFIndex termIDForString(SKIndexRef index, CFStringRef term, Boolean create)
{
	CFNumberRef number = CFDictionaryGetValue(index->termIDs, term);
	if (number != NULL)
		return numberValue(number, 0);
	if (!create)
		return 0;
	CFIndex id = CFArrayGetCount(index->terms) + 1;
	CFNumberRef idNumber = CFNumberCreate(NULL, kCFNumberCFIndexType, &id);
	CFArrayAppendValue(index->terms, term);
	CFDictionarySetValue(index->termIDs, term, idNumber);
	CFRelease(idNumber);
	return id;
}

static int compareIDs(const void *a, const void *b)
{
	CFIndex x = *(const CFIndex *) a, y = *(const CFIndex *) b;
	return x < y ? -1 : x > y;
}

// The index lock is held.
static Boolean indexSetText(SKIndexRef index, SKIndexEntry *entry, CFStringRef text)
{
	CFStringRef *terms = NULL;
	CFIndex count = SKIndexTokenize(index, text, &terms);
	CFIndex *ids = malloc((count + 1) * sizeof(CFIndex));
	CFIndex *frequencies = malloc((count + 1) * sizeof(CFIndex));
	if (ids == NULL || frequencies == NULL) {
		free(ids);
		free(frequencies);
		for (CFIndex i = 0; i < count; i++)
			CFRelease(terms[i]);
		free(terms);
		return false;
	}
	for (CFIndex i = 0; i < count; i++) {
		ids[i] = termIDForString(index, terms[i], true);
		CFRelease(terms[i]);
	}
	free(terms);
	qsort(ids, count, sizeof(CFIndex), compareIDs);
	CFIndex distinct = 0;
	for (CFIndex i = 0; i < count; i++) {
		if (distinct > 0 && ids[distinct - 1] == ids[i]) {
			frequencies[distinct - 1]++;
		} else {
			ids[distinct] = ids[i];
			frequencies[distinct] = 1;
			distinct++;
		}
	}
	free(entry->termIDs);
	free(entry->frequencies);
	entry->termIDs = ids;
	entry->frequencies = frequencies;
	entry->termCount = distinct;
	entry->length = count;
	return true;
}

Boolean SKIndexAddDocumentWithText(SKIndexRef inIndex, SKDocumentRef inDocument, CFStringRef inDocumentText,
                                   Boolean inCanReplace)
{
	if (inIndex == NULL || inDocument == NULL || inDocumentText == NULL)
		return false;
	pthread_mutex_lock(&inIndex->lock);
	Boolean ok = false;
	if (inIndex->writable && !inIndex->closed) {
		SKDocumentID id = idForDocument(inIndex, inDocument);
		if (id != 0 && !inCanReplace) {
			ok = false;
		} else {
			SKIndexEntry *entry = id != 0 ? &inIndex->entries[id - 1] : entryAppendSlot(inIndex, inIndex->entryCount);
			if (entry != NULL) {
				Boolean isNew = entry->document == NULL;
				if (isNew)
					entry->document = (SKDocumentRef) CFRetain(inDocument);
				ok = indexSetText(inIndex, entry, inDocumentText);
				if (!ok && isNew) {
					CFRelease(entry->document);
					entry->document = NULL;
					inIndex->entryCount--;
				} else if (isNew) {
					inIndex->liveCount++;
				}
				if (ok)
					entry->addPending = true;
			}
		}
	}
	pthread_mutex_unlock(&inIndex->lock);
	return ok;
}

// GUESS: without an extractor plug-in, only a text file is read, as UTF-8, and only from a file URL.
Boolean SKIndexAddDocument(SKIndexRef inIndex, SKDocumentRef inDocument, CFStringRef inMIMETypeHint, Boolean inCanReplace)
{
	(void) inMIMETypeHint;
	if (inIndex == NULL || inDocument == NULL)
		return false;
	CFURLRef url = SKDocumentCopyURL(inDocument);
	char path[PATH_MAX];
	Boolean haveFile = url != NULL && CFURLGetFileSystemRepresentation(url, true, (UInt8 *) path, sizeof(path));
	if (url != NULL)
		CFRelease(url);
	if (!haveFile)
		return false;
	FILE *file = fopen(path, "rb");
	if (file == NULL)
		return false;
	CFMutableDataRef bytes = CFDataCreateMutable(NULL, 0);
	UInt8 buffer[4096];
	size_t got;
	while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
		CFDataAppendBytes(bytes, buffer, got);
	fclose(file);
	CFStringRef text = CFStringCreateFromExternalRepresentation(NULL, bytes, kCFStringEncodingUTF8);
	CFRelease(bytes);
	if (text == NULL)
		return false;
	Boolean ok = SKIndexAddDocumentWithText(inIndex, inDocument, text, inCanReplace);
	CFRelease(text);
	return ok;
}

Boolean SKIndexRemoveDocument(SKIndexRef inIndex, SKDocumentRef inDocument)
{
	if (inIndex == NULL || inDocument == NULL)
		return false;
	pthread_mutex_lock(&inIndex->lock);
	Boolean ok = false;
	SKDocumentID id = inIndex->writable && !inIndex->closed ? idForDocument(inIndex, inDocument) : 0;
	if (id != 0) {
		entryClear(&inIndex->entries[id - 1]);
		inIndex->liveCount--;
		ok = true;
	}
	pthread_mutex_unlock(&inIndex->lock);
	return ok;
}

Boolean SKIndexRenameDocument(SKIndexRef inIndex, SKDocumentRef inDocument, CFStringRef inNewName)
{
	if (inIndex == NULL || inDocument == NULL || inNewName == NULL)
		return false;
	pthread_mutex_lock(&inIndex->lock);
	Boolean ok = false;
	SKDocumentID id = inIndex->writable && !inIndex->closed ? idForDocument(inIndex, inDocument) : 0;
	if (id != 0) {
		SKDocumentRef renamed = SKDocumentCreate(SKDocumentGetSchemeName(inDocument), SKDocumentGetParent(inDocument),
			inNewName);
		if (renamed != NULL) {
			CFRelease(inIndex->entries[id - 1].document);
			inIndex->entries[id - 1].document = renamed;
			ok = true;
		}
	}
	pthread_mutex_unlock(&inIndex->lock);
	return ok;
}

Boolean SKIndexMoveDocument(SKIndexRef inIndex, SKDocumentRef inDocument, SKDocumentRef inNewParent)
{
	if (inIndex == NULL || inDocument == NULL)
		return false;
	pthread_mutex_lock(&inIndex->lock);
	Boolean ok = false;
	SKDocumentID id = inIndex->writable && !inIndex->closed ? idForDocument(inIndex, inDocument) : 0;
	if (id != 0) {
		SKDocumentRef moved = SKDocumentCreate(SKDocumentGetSchemeName(inDocument), inNewParent,
			SKDocumentGetName(inDocument));
		if (moved != NULL) {
			CFRelease(inIndex->entries[id - 1].document);
			inIndex->entries[id - 1].document = moved;
			ok = true;
		}
	}
	pthread_mutex_unlock(&inIndex->lock);
	return ok;
}

CFDictionaryRef SKIndexCopyDocumentProperties(SKIndexRef inIndex, SKDocumentRef inDocument)
{
	if (inIndex == NULL || inDocument == NULL)
		return NULL;
	pthread_mutex_lock(&inIndex->lock);
	CFDictionaryRef copy = NULL;
	SKDocumentID id = idForDocument(inIndex, inDocument);
	if (id != 0 && inIndex->entries[id - 1].properties != NULL)
		copy = CFDictionaryCreateCopy(NULL, inIndex->entries[id - 1].properties);
	pthread_mutex_unlock(&inIndex->lock);
	return copy;
}

void SKIndexSetDocumentProperties(SKIndexRef inIndex, SKDocumentRef inDocument, CFDictionaryRef inProperties)
{
	if (inIndex == NULL || inDocument == NULL)
		return;
	pthread_mutex_lock(&inIndex->lock);
	SKDocumentID id = inIndex->writable && !inIndex->closed ? idForDocument(inIndex, inDocument) : 0;
	if (id != 0) {
		SKIndexEntry *entry = &inIndex->entries[id - 1];
		if (entry->properties != NULL)
			CFRelease(entry->properties);
		entry->properties = inProperties != NULL ? CFDictionaryCreateMutableCopy(NULL, 0, inProperties) : NULL;
	}
	pthread_mutex_unlock(&inIndex->lock);
}

#pragma mark - Terms and document IDs

// QUIRK: the count is of the terms of the text with repeats ("a a b" has three), not of the distinct terms. Not
// documented. Evidence: black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/searchkit_index_search.c
CFIndex SKIndexGetDocumentTermCount(SKIndexRef inIndex, SKDocumentID inDocumentID)
{
	if (inIndex == NULL)
		return 0;
	pthread_mutex_lock(&inIndex->lock);
	SKIndexEntry *entry = SKIndexEntryForID(inIndex, inDocumentID);
	CFIndex count = entry != NULL ? entry->length : 0;
	pthread_mutex_unlock(&inIndex->lock);
	return count;
}

CFArrayRef SKIndexCopyTermIDArrayForDocumentID(SKIndexRef inIndex, SKDocumentID inDocumentID)
{
	if (inIndex == NULL)
		return NULL;
	pthread_mutex_lock(&inIndex->lock);
	CFMutableArrayRef array = NULL;
	SKIndexEntry *entry = SKIndexEntryForID(inIndex, inDocumentID);
	if (entry != NULL) {
		array = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		for (CFIndex i = 0; i < entry->termCount; i++) {
			CFNumberRef number = CFNumberCreate(NULL, kCFNumberCFIndexType, &entry->termIDs[i]);
			CFArrayAppendValue(array, number);
			CFRelease(number);
		}
	}
	pthread_mutex_unlock(&inIndex->lock);
	return array;
}

CFIndex SKIndexGetDocumentTermFrequency(SKIndexRef inIndex, SKDocumentID inDocumentID, CFIndex inTermID)
{
	if (inIndex == NULL)
		return 0;
	pthread_mutex_lock(&inIndex->lock);
	CFIndex frequency = 0;
	SKIndexEntry *entry = SKIndexEntryForID(inIndex, inDocumentID);
	for (CFIndex i = 0; entry != NULL && i < entry->termCount; i++)
		if (entry->termIDs[i] == inTermID)
			frequency = entry->frequencies[i];
	pthread_mutex_unlock(&inIndex->lock);
	return frequency;
}

CFIndex SKIndexGetTermDocumentCount(SKIndexRef inIndex, CFIndex inTermID)
{
	CFArrayRef ids = SKIndexCopyDocumentIDArrayForTermID(inIndex, inTermID);
	CFIndex count = ids != NULL ? CFArrayGetCount(ids) : 0;
	if (ids != NULL)
		CFRelease(ids);
	return count;
}

CFArrayRef SKIndexCopyDocumentIDArrayForTermID(SKIndexRef inIndex, CFIndex inTermID)
{
	if (inIndex == NULL)
		return NULL;
	pthread_mutex_lock(&inIndex->lock);
	CFMutableArrayRef array = NULL;
	if (inTermID >= 1 && inTermID <= CFArrayGetCount(inIndex->terms)) {
		array = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
		for (CFIndex i = 0; i < inIndex->entryCount; i++) {
			SKIndexEntry *entry = &inIndex->entries[i];
			for (CFIndex t = 0; entry->document != NULL && t < entry->termCount; t++) {
				if (entry->termIDs[t] == inTermID) {
					CFIndex id = i + 1;
					CFNumberRef number = CFNumberCreate(NULL, kCFNumberCFIndexType, &id);
					CFArrayAppendValue(array, number);
					CFRelease(number);
					break;
				}
			}
		}
	}
	pthread_mutex_unlock(&inIndex->lock);
	return array;
}

CFStringRef SKIndexCopyTermStringForTermID(SKIndexRef inIndex, CFIndex inTermID)
{
	if (inIndex == NULL)
		return NULL;
	pthread_mutex_lock(&inIndex->lock);
	CFStringRef term = NULL;
	if (inTermID >= 1 && inTermID <= CFArrayGetCount(inIndex->terms))
		term = CFRetain(CFArrayGetValueAtIndex(inIndex->terms, inTermID - 1));
	pthread_mutex_unlock(&inIndex->lock);
	return term;
}

// QUIRK: the term string is looked up as given, so an upper case spelling of an indexed term has no ID; a term that is
// not in the index has the ID 0. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2).
// Test: tests/src/searchkit_index_search.c
CFIndex SKIndexGetTermIDForTermString(SKIndexRef inIndex, CFStringRef inTermString)
{
	if (inIndex == NULL || inTermString == NULL)
		return 0;
	pthread_mutex_lock(&inIndex->lock);
	CFIndex id = termIDForString(inIndex, inTermString, false);
	pthread_mutex_unlock(&inIndex->lock);
	return id;
}

void SKIndexCopyInfoForDocumentIDs(SKIndexRef inIndex, CFIndex inCount, SKDocumentID *inDocumentIDsArray,
                                   CFStringRef *outNamesArray, SKDocumentID *outParentIDsArray)
{
	for (CFIndex i = 0; i < inCount; i++) {
		if (outNamesArray != NULL)
			outNamesArray[i] = NULL;
		if (outParentIDsArray != NULL)
			outParentIDsArray[i] = 0;
		if (inIndex == NULL)
			continue;
		pthread_mutex_lock(&inIndex->lock);
		SKIndexEntry *entry = SKIndexEntryForID(inIndex, inDocumentIDsArray[i]);
		if (entry != NULL) {
			if (outNamesArray != NULL)
				outNamesArray[i] = CFRetain(SKDocumentGetName(entry->document));
			// QUIRK: a document whose parent is not in the index has the parent ID 0. Not documented. Evidence:
			// black-box observation on macOS 26.7.3 (tier 2). Test: tests/src/searchkit_index_search.c
			SKDocumentRef parent = SKDocumentGetParent(entry->document);
			SKDocumentID parentID = parent != NULL ? idForDocument(inIndex, parent) : 0;
			if (outParentIDsArray != NULL && parentID != 0)
				outParentIDsArray[i] = parentID;
		}
		pthread_mutex_unlock(&inIndex->lock);
	}
}

void SKIndexCopyDocumentRefsForDocumentIDs(SKIndexRef inIndex, CFIndex inCount, SKDocumentID *inDocumentIDsArray,
                                           SKDocumentRef *outDocumentRefsArray)
{
	for (CFIndex i = 0; i < inCount; i++) {
		outDocumentRefsArray[i] = NULL;
		if (inIndex == NULL)
			continue;
		pthread_mutex_lock(&inIndex->lock);
		SKIndexEntry *entry = SKIndexEntryForID(inIndex, inDocumentIDsArray[i]);
		if (entry != NULL)
			outDocumentRefsArray[i] = (SKDocumentRef) CFRetain(entry->document);
		pthread_mutex_unlock(&inIndex->lock);
	}
}

void SKIndexCopyDocumentURLsForDocumentIDs(SKIndexRef inIndex, CFIndex inCount, SKDocumentID *inDocumentIDsArray,
                                           CFURLRef *outDocumentURLsArray)
{
	for (CFIndex i = 0; i < inCount; i++) {
		SKDocumentRef document = NULL;
		SKIndexCopyDocumentRefsForDocumentIDs(inIndex, 1, &inDocumentIDsArray[i], &document);
		outDocumentURLsArray[i] = document != NULL ? SKDocumentCopyURL(document) : NULL;
		if (document != NULL)
			CFRelease(document);
	}
}

#pragma mark - Document iterator

struct __SKIndexDocumentIterator {
	CFRuntimeBase base;
	SKIndexRef index;
	SKDocumentRef parent;
	CFIndex position;
};

static void iteratorFinalize(CFTypeRef cf)
{
	struct __SKIndexDocumentIterator *iterator = (struct __SKIndexDocumentIterator *) cf;
	CFRelease(iterator->index);
	if (iterator->parent != NULL)
		CFRelease(iterator->parent);
}

static const CFRuntimeClass iteratorClass = {
	0, "SKIndexDocumentIterator", NULL, NULL, iteratorFinalize, NULL, NULL, NULL, NULL,
};

static void registerIteratorClass(void)
{
	iteratorTypeID = _CFRuntimeRegisterClass(&iteratorClass);
}

CFTypeID SKIndexDocumentIteratorGetTypeID(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerIteratorClass);
	return iteratorTypeID;
}

// GUESS: the iterator visits the indexed documents whose parent is the given document (those without a parent for
// NULL), in the order of their IDs.
SKIndexDocumentIteratorRef SKIndexDocumentIteratorCreate(SKIndexRef inIndex, SKDocumentRef inParentDocument)
{
	if (inIndex == NULL)
		return NULL;
	struct __SKIndexDocumentIterator *iterator = (struct __SKIndexDocumentIterator *) _CFRuntimeCreateInstance(NULL,
		SKIndexDocumentIteratorGetTypeID(), sizeof(struct __SKIndexDocumentIterator) - sizeof(CFRuntimeBase), NULL);
	if (iterator == NULL)
		return NULL;
	iterator->index = (SKIndexRef) CFRetain(inIndex);
	iterator->parent = inParentDocument != NULL ? (SKDocumentRef) CFRetain(inParentDocument) : NULL;
	return (SKIndexDocumentIteratorRef) iterator;
}

SKDocumentRef SKIndexDocumentIteratorCopyNext(SKIndexDocumentIteratorRef inIterator)
{
	if (inIterator == NULL)
		return NULL;
	struct __SKIndexDocumentIterator *iterator = (struct __SKIndexDocumentIterator *) inIterator;
	SKIndexRef index = iterator->index;
	SKDocumentRef found = NULL;
	pthread_mutex_lock(&index->lock);
	while (iterator->position < index->entryCount && found == NULL) {
		SKDocumentRef document = index->entries[iterator->position++].document;
		if (document == NULL)
			continue;
		SKDocumentRef parent = SKDocumentGetParent(document);
		if ((parent == NULL && iterator->parent == NULL) ||
		    (parent != NULL && iterator->parent != NULL && CFEqual(parent, iterator->parent)))
			found = (SKDocumentRef) CFRetain(document);
	}
	pthread_mutex_unlock(&index->lock);
	return found;
}
