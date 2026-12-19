// Copyright (C) 2026 Lubos Dolezel
//
// SearchKit index, document, search group, ranked results and incremental search over an in-memory index. The
// calls are those of the public documentation; where it is silent only self-evident behaviour is checked.
#include <CoreServices/CoreServices.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

static int filterCalls;
static Boolean rejectB(SKIndexRef index, SKDocumentRef document, void *ctx)
{
	filterCalls++;
	return !CFEqual(SKDocumentGetName(document), CFSTR("b"));
}

static SKDocumentRef doc(const char *name)
{
	CFStringRef n = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
	SKDocumentRef d = SKDocumentCreate(CFSTR("file"), NULL, n);
	CFRelease(n);
	return d;
}

static void add(SKIndexRef index, const char *name, const char *text)
{
	SKDocumentRef d = doc(name);
	CFStringRef t = CFStringCreateWithCString(NULL, text, kCFStringEncodingUTF8);
	CHECK(SKIndexAddDocumentWithText(index, d, t, false));
	CFRelease(t);
	CFRelease(d);
}

static CFIndex found(SKIndexRef index, const char *query, SKSearchOptions options, SKDocumentID *ids, float *scores)
{
	CFStringRef q = CFStringCreateWithCString(NULL, query, kCFStringEncodingUTF8);
	SKSearchRef search = SKSearchCreate(index, q, options);
	CFRelease(q);
	CHECK(search != NULL);
	CFIndex count = 0;
	if (search != NULL) {
		SKSearchFindMatches(search, 10, ids, scores, 1.0, &count);
		CFRelease(search);
	}
	return count;
}

int main(void)
{
	// types
	CHECK(SKIndexGetTypeID() != 0 && SKDocumentGetTypeID() != 0 && SKIndexDocumentIteratorGetTypeID() != 0);
	CHECK(SKSearchGroupGetTypeID() != 0 && SKSearchResultsGetTypeID() != 0 && SKSearchGetTypeID() != 0);
	CHECK(SKIndexGetTypeID() != SKDocumentGetTypeID() && SKSearchGroupGetTypeID() != SKSearchResultsGetTypeID());

	// creation
	CFMutableDataRef data = CFDataCreateMutable(NULL, 0);
	CHECK(SKIndexCreateWithMutableData(NULL, NULL, kSKIndexInverted, NULL) == NULL);
	CHECK(SKIndexCreateWithMutableData(data, NULL, kSKIndexUnknown, NULL) == NULL);
	SKIndexRef index = SKIndexCreateWithMutableData(data, CFSTR("test"), kSKIndexInverted, NULL);
	CHECK(index != NULL);
	if (index == NULL)
		return 1;
	CHECK(CFGetTypeID(index) == SKIndexGetTypeID());
	CHECK(SKIndexGetIndexType(index) == kSKIndexInverted);
	CHECK(SKIndexGetDocumentCount(index) == 0 && SKIndexGetMaximumDocumentID(index) == 0);
	CHECK(SKIndexGetMaximumBytesBeforeFlush(index) == 2000000);	// QUIRK: the default

	// documents
	add(index, "a", "The quick brown fox jumps over the lazy dog");
	add(index, "b", "A quick quick quick start guide");
	add(index, "c", "Lazy afternoons are for sleeping");
	CHECK(SKIndexGetDocumentCount(index) == 3 && SKIndexGetMaximumDocumentID(index) == 3);
	SKDocumentRef a = doc("a"), z = doc("z");
	CFStringRef again = CFSTR("replacement text");
	CHECK(!SKIndexAddDocumentWithText(index, a, again, false));
	CHECK(SKIndexAddDocumentWithText(index, a, CFSTR("The quick brown fox jumps over the lazy dog"), true));
	CHECK(SKIndexGetDocumentCount(index) == 3);
	CHECK(SKIndexGetDocumentID(index, a) == 1);
	CHECK(SKIndexGetDocumentID(index, z) == 0);	// QUIRK: 0, not kCFNotFound
	CHECK(!SKIndexRemoveDocument(index, z));
	CHECK(!SKIndexAddDocumentWithText(index, NULL, CFSTR("x"), false));
	CHECK(!SKIndexAddDocumentWithText(index, a, NULL, false));

	// terms
	CFIndex quick = SKIndexGetTermIDForTermString(index, CFSTR("quick"));
	CHECK(quick != 0);
	CHECK(SKIndexGetTermIDForTermString(index, CFSTR("absent")) == 0);
	CHECK(SKIndexGetTermIDForTermString(index, CFSTR("QUICK")) == 0);	// QUIRK: the lookup is not case folded
	CFStringRef quickString = SKIndexCopyTermStringForTermID(index, quick);
	CHECK(quickString != NULL && CFEqual(quickString, CFSTR("quick")));
	if (quickString != NULL)
		CFRelease(quickString);
	CHECK(SKIndexCopyTermStringForTermID(index, 0) == NULL);
	CHECK(SKIndexGetDocumentTermFrequency(index, 2, quick) == 3);
	CHECK(SKIndexGetDocumentTermFrequency(index, 1, quick) == 1);
	CHECK(SKIndexGetTermDocumentCount(index, quick) == 2);
	CFArrayRef withQuick = SKIndexCopyDocumentIDArrayForTermID(index, quick);
	CHECK(withQuick != NULL && CFArrayGetCount(withQuick) == 2);
	if (withQuick != NULL)
		CFRelease(withQuick);
	CFArrayRef termIDs = SKIndexCopyTermIDArrayForDocumentID(index, 3);
	CHECK(termIDs != NULL && CFArrayGetCount(termIDs) == 5);
	CHECK(SKIndexGetDocumentTermCount(index, 3) == 5);
	CHECK(SKIndexGetDocumentTermCount(index, 2) == 6);	// QUIRK: repeated terms count each time
	if (termIDs != NULL)
		CFRelease(termIDs);

	// document properties
	CFStringRef keys[1] = {CFSTR("k")};
	CFStringRef values[1] = {CFSTR("v")};
	CFDictionaryRef props = CFDictionaryCreate(NULL, (const void **) keys, (const void **) values, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	SKIndexSetDocumentProperties(index, a, props);
	CFDictionaryRef got = SKIndexCopyDocumentProperties(index, a);
	CHECK(got != NULL && CFEqual(got, props));
	if (got != NULL)
		CFRelease(got);
	CFRelease(props);

	// IDs to documents
	SKDocumentID ids[2] = {1, 3};
	SKDocumentRef refs[2];
	CFURLRef urls[2];
	SKIndexCopyDocumentRefsForDocumentIDs(index, 2, ids, refs);
	CHECK(refs[0] != NULL && CFEqual(refs[0], a));
	CHECK(refs[1] != NULL && CFEqual(SKDocumentGetName(refs[1]), CFSTR("c")));
	CFRelease(refs[0]);
	CFRelease(refs[1]);
	SKDocumentID unknownID = 99;
	SKDocumentRef unknownRef = (SKDocumentRef) 1;
	SKIndexCopyDocumentRefsForDocumentIDs(index, 1, &unknownID, &unknownRef);
	CHECK(unknownRef == NULL);
	SKIndexCopyDocumentURLsForDocumentIDs(index, 2, ids, urls);
	CHECK(urls[0] != NULL && urls[1] != NULL);
	CFRelease(urls[0]);
	CFRelease(urls[1]);
	CFStringRef names[1];
	SKDocumentID parentIDs[1];
	SKIndexCopyInfoForDocumentIDs(index, 1, &ids[1], names, parentIDs);
	CHECK(names[0] != NULL && CFEqual(names[0], CFSTR("c")));
	CHECK(parentIDs[0] == 0);	// QUIRK: 0 for a parent that is not indexed
	if (names[0] != NULL)
		CFRelease(names[0]);

	// the document iterator
	SKIndexDocumentIteratorRef it = SKIndexDocumentIteratorCreate(index, NULL);
	CHECK(it != NULL && CFGetTypeID(it) == SKIndexDocumentIteratorGetTypeID());
	int visited = 0;
	SKDocumentRef next;
	while (it != NULL && (next = SKIndexDocumentIteratorCopyNext(it)) != NULL) {
		visited++;
		CFRelease(next);
	}
	CHECK(visited == 3);
	if (it != NULL)
		CFRelease(it);

	// incremental searches
	SKDocumentID hits[10];
	float scores[10];
	CFIndex n = found(index, "quick", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 2 && hits[0] == 2 && hits[1] == 1);	// the document with the term three times comes first
	CHECK(scores[0] > scores[1] && scores[1] > 0);
	n = found(index, "quick lazy", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 1 && hits[0] == 1);	// white space is AND
	n = found(index, "quick lazy", kSKSearchOptionSpaceMeansOR, hits, scores);
	CHECK(n == 3);
	n = found(index, "quick | lazy", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 3);
	n = found(index, "quick & lazy", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 1 && hits[0] == 1);
	n = found(index, "quick !fox", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 1 && hits[0] == 2);
	n = found(index, "(fox | sleeping) & !quick", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 1 && hits[0] == 3);
	n = found(index, "qui*", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 2);
	n = found(index, "QUICK", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 2);
	n = found(index, "nothing", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 0);
	n = found(index, "", kSKSearchOptionDefault, hits, scores);
	CHECK(n == 0);
	n = found(index, "quick", kSKSearchOptionNoRelevanceScores, hits, scores);
	CHECK(n == 2 && scores[0] == 0 && scores[1] == 0);

	CFStringRef q = CFSTR("lazy");
	SKSearchRef search = SKSearchCreate(index, q, kSKSearchOptionDefault);
	CHECK(search != NULL && CFGetTypeID(search) == SKSearchGetTypeID());
	CFIndex count = 0;
	Boolean more = SKSearchFindMatches(search, 1, hits, scores, 1.0, &count);
	CHECK(count == 1 && more);
	more = SKSearchFindMatches(search, 1, hits, scores, 1.0, &count);
	CHECK(count == 1 && !more);
	more = SKSearchFindMatches(search, 1, hits, scores, 1.0, &count);
	CHECK(count == 0 && !more);
	CFRelease(search);
	search = SKSearchCreate(index, CFSTR("quick"), kSKSearchOptionDefault);
	SKSearchCancel(search);
	more = SKSearchFindMatches(search, 5, hits, scores, 1.0, &count);
	CHECK(count == 0 && !more);
	CFRelease(search);
	CHECK(SKSearchCreate(NULL, CFSTR("x"), 0) == NULL && SKSearchCreate(index, NULL, 0) == NULL);

	// search groups and ranked results
	CFArrayRef one = CFArrayCreate(NULL, (const void **) &index, 1, &kCFTypeArrayCallBacks);
	CHECK(SKSearchGroupCreate(NULL) == NULL);
	SKSearchGroupRef group = SKSearchGroupCreate(one);
	CHECK(group != NULL && CFGetTypeID(group) == SKSearchGroupGetTypeID());
	CFArrayRef members = SKSearchGroupCopyIndexes(group);
	CHECK(members != NULL && CFArrayGetCount(members) == 1 && CFArrayGetValueAtIndex(members, 0) == index);
	if (members != NULL)
		CFRelease(members);
	SKSearchResultsRef results = SKSearchResultsCreateWithQuery(group, CFSTR("quick"), kSKSearchRanked, 10, NULL, NULL);
	CHECK(results != NULL && CFGetTypeID(results) == SKSearchResultsGetTypeID());
	CHECK(SKSearchResultsGetCount(results) == 2);
	SKDocumentRef rd[2];
	SKIndexRef ri[2];
	float rs[2];
	CHECK(SKSearchResultsGetInfoInRange(results, CFRangeMake(0, 5), rd, ri, rs) == 2);
	CHECK(CFEqual(SKDocumentGetName(rd[0]), CFSTR("b")) && ri[0] == index && rs[0] >= rs[1]);
	// QUIRK: the documents are not retained for the caller
	long retainsBefore = CFGetRetainCount(rd[0]);
	SKDocumentRef again3[2];
	SKSearchResultsGetInfoInRange(results, CFRangeMake(0, 2), again3, NULL, NULL);
	CHECK(again3[0] == rd[0] && CFGetRetainCount(rd[0]) == retainsBefore);
	CFArrayRef matching = SKSearchResultsCopyMatchingTerms(results, 0);
	CHECK(matching != NULL && CFArrayGetCount(matching) == 1 && CFEqual(CFArrayGetValueAtIndex(matching, 0), CFSTR("quick")));
	if (matching != NULL)
		CFRelease(matching);
	CHECK(SKSearchResultsGetInfoInRange(results, CFRangeMake(1, 5), NULL, NULL, rs) == 1);
	CHECK(SKSearchResultsGetInfoInRange(results, CFRangeMake(5, 5), NULL, NULL, rs) == 0);
	CFRelease(results);
	results = SKSearchResultsCreateWithQuery(group, CFSTR("fox lazy"), kSKSearchRanked, 1, NULL, NULL);
	CHECK(SKSearchResultsGetCount(results) == 1);	// limited to one; the best one is document a (both terms)
	SKSearchResultsGetInfoInRange(results, CFRangeMake(0, 1), rd, NULL, NULL);
	CHECK(CFEqual(SKDocumentGetName(rd[0]), CFSTR("a")));
	CFRelease(results);
	results = SKSearchResultsCreateWithQuery(group, CFSTR("quick"), kSKSearchRanked, 10, NULL, rejectB);
	CHECK(SKSearchResultsGetCount(results) == 1 && filterCalls == 2);
	CFRelease(results);
	results = SKSearchResultsCreateWithQuery(group, CFSTR("+quick -fox"), kSKSearchRequiredRanked, 10, NULL, NULL);
	CHECK(SKSearchResultsGetCount(results) == 1);
	CFRelease(results);
	results = SKSearchResultsCreateWithQuery(group, CFSTR("qui"), kSKSearchPrefixRanked, 10, NULL, NULL);
	CHECK(SKSearchResultsGetCount(results) == 2);
	CFRelease(results);
	results = SKSearchResultsCreateWithQuery(group, CFSTR("quick & fox"), kSKSearchBooleanRanked, 10, NULL, NULL);
	CHECK(SKSearchResultsGetCount(results) == 1);
	CFRelease(results);
	results = SKSearchResultsCreateWithQuery(group, CFSTR(".*"), kSKSearchRanked, 1, NULL, NULL);
	CHECK(results != NULL && SKSearchResultsGetCount(results) == 1);
	CFRelease(results);
	CHECK(SKSearchResultsCreateWithQuery(NULL, CFSTR("x"), kSKSearchRanked, 1, NULL, NULL) == NULL);
	CFArrayRef similar = CFArrayCreate(NULL, (const void **) &a, 1, &kCFTypeArrayCallBacks);
	results = SKSearchResultsCreateWithDocuments(group, similar, 10, NULL, NULL);
	CHECK(results != NULL && SKSearchResultsGetCount(results) >= 1);
	CFRelease(results);
	CFRelease(similar);
	CFRelease(group);
	CFRelease(one);

	// rename, move, remove
	SKDocumentRef renamed = doc("c2");
	CHECK(SKIndexRenameDocument(index, doc("c"), CFSTR("c2")));
	CHECK(SKIndexGetDocumentID(index, renamed) == 3);
	CHECK(SKIndexRemoveDocument(index, renamed));
	CHECK(SKIndexGetDocumentCount(index) == 2 && SKIndexGetMaximumDocumentID(index) == 3);
	CHECK(SKIndexGetDocumentID(index, renamed) == 0);
	CFRelease(renamed);

	// the data holds the index after a flush; opening it gives the same documents and terms
	CHECK(SKIndexFlush(index));
	CHECK(CFDataGetLength(data) > 0);
	SKIndexRef opened = SKIndexOpenWithData(data, CFSTR("test"));
	CHECK(opened != NULL);
	if (opened != NULL) {
		CHECK(SKIndexGetDocumentCount(opened) == 2);
		CHECK(SKIndexGetIndexType(opened) == kSKIndexInverted);
		CHECK(SKIndexGetTermIDForTermString(opened, CFSTR("quick")) == quick);
		CHECK(SKIndexGetDocumentTermFrequency(opened, 2, quick) == 3);
		n = found(opened, "quick", kSKSearchOptionDefault, hits, scores);
		CHECK(n == 2);
		SKIndexRef reread = SKIndexOpenWithMutableData(data, CFSTR("test"));
		CHECK(reread != NULL);
		if (reread != NULL)
			CFRelease(reread);
		CHECK(!SKIndexAddDocumentWithText(opened, z, CFSTR("more"), false));	// opened without write access
		CFRelease(opened);
	}
	CHECK(SKIndexOpenWithData(data, CFSTR("other")) == NULL);
	CFMutableDataRef empty = CFDataCreateMutable(NULL, 0);
	CHECK(SKIndexOpenWithData(empty, NULL) == NULL);
	CFRelease(empty);

	// a file index
	char path[] = "/tmp/searchkit-test-XXXXXX";
	int fd = mkstemp(path);
	close(fd);
	unlink(path);
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(NULL, (const UInt8 *) path, strlen(path), false);
	SKIndexRef fileIndex = SKIndexCreateWithURL(url, CFSTR("f"), kSKIndexInverted, NULL);
	CHECK(fileIndex != NULL);
	if (fileIndex != NULL) {
		add(fileIndex, "x", "stored in a file");
		SKIndexClose(fileIndex);
		CFRelease(fileIndex);
		SKIndexRef reopened = SKIndexOpenWithURL(url, CFSTR("f"), false);
		CHECK(reopened != NULL && SKIndexGetDocumentCount(reopened) == 1);
		if (reopened != NULL)
			CFRelease(reopened);
	}
	unlink(path);
	CFRelease(url);

	// analysis properties
	CFNumberRef minLength;
	int three = 3;
	minLength = CFNumberCreate(NULL, kCFNumberIntType, &three);
	CFDictionaryRef analysis = CFDictionaryCreate(NULL, (const void **) &kSKMinTermLength, (const void **) &minLength, 1,
		&kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
	CFMutableDataRef data2 = CFDataCreateMutable(NULL, 0);
	SKIndexRef analyzed = SKIndexCreateWithMutableData(data2, NULL, kSKIndexInverted, analysis);
	CHECK(analyzed != NULL && SKIndexGetAnalysisProperties(analyzed) != NULL);
	add(analyzed, "m", "a an the fox");
	CHECK(SKIndexGetTermIDForTermString(analyzed, CFSTR("an")) == 0);
	CHECK(SKIndexGetTermIDForTermString(analyzed, CFSTR("fox")) != 0);
	CFRelease(analyzed);
	CFRelease(analysis);
	CFRelease(minLength);
	CFRelease(data2);

	// documents and URLs
	CFURLRef fileURL = CFURLCreateWithString(NULL, CFSTR("file:///tmp/dir/some%20file.txt"), NULL);
	SKDocumentRef byURL = SKDocumentCreateWithURL(fileURL);
	CHECK(byURL != NULL && CFEqual(SKDocumentGetName(byURL), CFSTR("some file.txt")));
	CHECK(byURL != NULL && CFEqual(SKDocumentGetSchemeName(byURL), CFSTR("file")));
	CHECK(byURL != NULL && SKDocumentGetParent(byURL) != NULL && CFEqual(SKDocumentGetName(SKDocumentGetParent(byURL)), CFSTR("dir")));
	CFURLRef back = SKDocumentCopyURL(byURL);
	CHECK(back != NULL && CFEqual(CFURLGetString(back), CFURLGetString(fileURL)));
	if (back != NULL)
		CFRelease(back);
	SKDocumentRef again2 = SKDocumentCreateWithURL(fileURL);
	CHECK(again2 != NULL && CFEqual(again2, byURL) && CFHash(again2) == CFHash(byURL));
	CFRelease(again2);
	CFRelease(byURL);
	CFRelease(fileURL);
	CHECK(SKDocumentCreate(CFSTR("file"), NULL, NULL) == NULL);
	CHECK(SKDocumentCreate(NULL, NULL, CFSTR("a")) == NULL);	// QUIRK: no scheme, no document
	CHECK(SKDocumentCreateWithURL(NULL) == NULL);

	SKLoadDefaultExtractorPlugIns();
	CFRelease(a);
	CFRelease(z);
	CFRelease(index);
	CFRelease(data);
	puts(failures ? "FAIL" : "PASS");
	return failures != 0;
}
