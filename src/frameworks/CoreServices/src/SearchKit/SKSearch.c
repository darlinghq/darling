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

// SearchKit searches over the in-memory indexes of SKIndex.c: search groups, ranked result sets and the
// incremental SKSearch. Scoring and query syntax follow the public descriptions; where they leave a choice open
// the comment says GUESS (no black-box observation of the original has been made for it yet):
// - a document's score for a term is (1 + ln(frequency)) * ln(1 + documentCount / documentsWithTerm), summed
//   over the matching terms; results come best first, equal scores in document ID order;
// - "*" in a word matches any run of characters ("?" a single one);
// - a Boolean query uses & | ! and parentheses, and white space means AND (OR with kSKSearchOptionSpaceMeansOR).

#include <SearchKit/SKSearch.h>
#include "SKInternal.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#pragma mark - Query evaluation

typedef struct {
	CFIndex count;
	unsigned char *match;
	double *score;
} Selection;

static Selection *selectionCreate(CFIndex count)
{
	Selection *selection = calloc(1, sizeof(Selection));
	selection->count = count;
	selection->match = calloc(count + 1, 1);
	selection->score = calloc(count + 1, sizeof(double));
	return selection;
}

static void selectionFree(Selection *selection)
{
	if (selection == NULL)
		return;
	free(selection->match);
	free(selection->score);
	free(selection);
}

typedef struct {
	SKIndexRef index;
	CFIndex *documentFrequency;	// indexed by term ID
	CFIndex termCount;
	CFMutableArrayRef words;	// the positive words, for the matching terms of a result
	Boolean spaceMeansOR;
	Boolean prefixWords;
	// the text of the query being parsed
	UniChar *text;
	CFIndex length;
	CFIndex position;
	Boolean failed;
} Query;

static Boolean globMatch(const UniChar *pattern, CFIndex patternLength, const UniChar *text, CFIndex textLength)
{
	CFIndex p = 0, t = 0, starP = -1, starT = 0;
	while (t < textLength) {
		if (p < patternLength && (pattern[p] == '?' || pattern[p] == text[t])) {
			p++;
			t++;
		} else if (p < patternLength && pattern[p] == '*') {
			starP = p++;
			starT = t;
		} else if (starP >= 0) {
			p = starP + 1;
			t = ++starT;
		} else {
			return false;
		}
	}
	while (p < patternLength && pattern[p] == '*')
		p++;
	return p == patternLength;
}

// The documents holding any term that matches the word, with their scores. The index lock is held.
static Selection *wordSelection(Query *query, CFStringRef word)
{
	SKIndexRef index = query->index;
	Selection *selection = selectionCreate(index->entryCount);
	CFIndex termCount = query->termCount;
	unsigned char *wanted = calloc(termCount + 1, 1);
	CFIndex wordLength = CFStringGetLength(word);
	UniChar *pattern = malloc((wordLength + 2) * sizeof(UniChar));
	CFStringGetCharacters(word, CFRangeMake(0, wordLength), pattern);
	if (query->prefixWords && (wordLength == 0 || pattern[wordLength - 1] != '*'))
		pattern[wordLength++] = '*';
	Boolean glob = false;
	for (CFIndex i = 0; i < wordLength; i++)
		if (pattern[i] == '*' || pattern[i] == '?')
			glob = true;
	if (!glob) {
		CFStringRef exact = CFStringCreateWithCharacters(NULL, pattern, wordLength);
		CFNumberRef id = CFDictionaryGetValue(index->termIDs, exact);
		CFRelease(exact);
		CFIndex value = 0;
		if (id != NULL)
			CFNumberGetValue(id, kCFNumberCFIndexType, &value);
		if (value >= 1 && value <= termCount)
			wanted[value] = 1;
	} else {
		for (CFIndex t = 1; t <= termCount; t++) {
			CFStringRef term = CFArrayGetValueAtIndex(index->terms, t - 1);
			CFIndex length = CFStringGetLength(term);
			UniChar *chars = malloc((length + 1) * sizeof(UniChar));
			CFStringGetCharacters(term, CFRangeMake(0, length), chars);
			wanted[t] = globMatch(pattern, wordLength, chars, length);
			free(chars);
		}
	}
	free(pattern);
	double documents = (double) index->liveCount;
	for (CFIndex i = 0; i < index->entryCount; i++) {
		SKIndexEntry *entry = &index->entries[i];
		if (entry->document == NULL)
			continue;
		for (CFIndex t = 0; t < entry->termCount; t++) {
			CFIndex id = entry->termIDs[t];
			if (id < 1 || id > termCount || !wanted[id])
				continue;
			selection->match[i] = 1;
			selection->score[i] += (1.0 + log((double) entry->frequencies[t])) *
				log(1.0 + documents / (double) query->documentFrequency[id]);
		}
	}
	free(wanted);
	return selection;
}

// Lower-cases a word and drops everything but letters, digits and the two wildcards. Returns NULL when nothing is left.
static CFStringRef cleanWord(const UniChar *chars, CFIndex length)
{
	CFCharacterSetRef alnum = CFCharacterSetGetPredefined(kCFCharacterSetAlphaNumeric);
	UniChar *kept = malloc((length + 1) * sizeof(UniChar));
	CFIndex count = 0;
	for (CFIndex i = 0; i < length; i++)
		if (CFCharacterSetIsCharacterMember(alnum, chars[i]) || chars[i] == '*' || chars[i] == '?')
			kept[count++] = chars[i];
	CFStringRef word = NULL;
	if (count > 0) {
		CFMutableStringRef mutable = CFStringCreateMutable(NULL, 0);
		CFStringAppendCharacters(mutable, kept, count);
		CFStringLowercase(mutable, NULL);
		word = mutable;
	}
	free(kept);
	return word;
}

static Boolean isOperator(UniChar c)
{
	return c == '&' || c == '|' || c == '!' || c == '(' || c == ')';
}

static void skipSpace(Query *query)
{
	CFCharacterSetRef space = CFCharacterSetGetPredefined(kCFCharacterSetWhitespaceAndNewline);
	while (query->position < query->length && CFCharacterSetIsCharacterMember(space, query->text[query->position]))
		query->position++;
}

static Selection *parseOr(Query *query);

// A word, a parenthesized expression or a negation; NULL at the end or at a closing parenthesis.
static Selection *parseUnary(Query *query)
{
	CFCharacterSetRef space = CFCharacterSetGetPredefined(kCFCharacterSetWhitespaceAndNewline);
	for (;;) {
		skipSpace(query);
		if (query->position >= query->length)
			return NULL;
		UniChar c = query->text[query->position];
		if (c == ')' || c == '&' || c == '|')
			return NULL;
		if (c == '!') {
			query->position++;
			Selection *inner = parseUnary(query);
			Selection *result = selectionCreate(query->index->entryCount);
			for (CFIndex i = 0; i < query->index->entryCount; i++)
				result->match[i] = query->index->entries[i].document != NULL && (inner == NULL || !inner->match[i]);
			selectionFree(inner);
			return result;
		}
		if (c == '(') {
			query->position++;
			Selection *inner = parseOr(query);
			skipSpace(query);
			if (query->position < query->length && query->text[query->position] == ')')
				query->position++;
			else
				query->failed = true;
			if (inner == NULL)
				inner = selectionCreate(query->index->entryCount);
			return inner;
		}
		CFIndex start = query->position;
		while (query->position < query->length && !isOperator(query->text[query->position]) &&
		       !CFCharacterSetIsCharacterMember(space, query->text[query->position]))
			query->position++;
		CFStringRef word = cleanWord(query->text + start, query->position - start);
		if (word == NULL)
			continue;
		CFArrayAppendValue(query->words, word);
		Selection *selection = wordSelection(query, word);
		CFRelease(word);
		return selection;
	}
}

static void combine(Selection *into, Selection *other, Boolean both)
{
	for (CFIndex i = 0; i < into->count; i++) {
		if (both) {
			if (into->match[i] && other->match[i])
				into->score[i] += other->score[i];
			else
				into->match[i] = 0;
		} else if (other->match[i]) {
			into->score[i] += other->score[i];
			into->match[i] = 1;
		}
	}
}

static Selection *parseAnd(Query *query)
{
	Selection *left = parseUnary(query);
	if (left == NULL)
		return NULL;
	for (;;) {
		skipSpace(query);
		if (query->position >= query->length)
			break;
		UniChar c = query->text[query->position];
		Boolean explicitAnd = c == '&';
		if (c == '|' || c == ')')
			break;
		if (explicitAnd)
			query->position++;
		Selection *right = parseUnary(query);
		if (right == NULL)
			break;
		combine(left, right, explicitAnd || !query->spaceMeansOR);
		selectionFree(right);
	}
	return left;
}

static Selection *parseOr(Query *query)
{
	Selection *left = parseAnd(query);
	for (;;) {
		skipSpace(query);
		if (query->position >= query->length || query->text[query->position] != '|')
			break;
		query->position++;
		Selection *right = parseAnd(query);
		if (left == NULL) {
			left = right;
			continue;
		}
		if (right != NULL) {
			combine(left, right, false);
			selectionFree(right);
		}
	}
	return left;
}

// Ranked words: "+word" must be in a document, "-word" must not be (only when required words are asked for), and
// any other word adds to the score of the documents that have it. A document needs a required word, or, with none,
// at least one other.
static Selection *parseRanked(Query *query, Boolean signs)
{
	CFCharacterSetRef space = CFCharacterSetGetPredefined(kCFCharacterSetWhitespaceAndNewline);
	CFIndex count = query->index->entryCount;
	Selection *all = selectionCreate(count);
	Selection *required = NULL;
	Selection *excluded = selectionCreate(count);
	while (query->position < query->length) {
		skipSpace(query);
		CFIndex start = query->position;
		while (query->position < query->length && !CFCharacterSetIsCharacterMember(space, query->text[query->position]))
			query->position++;
		if (query->position == start)
			break;
		UniChar sign = signs ? query->text[start] : 0;
		if (sign == '+' || sign == '-')
			start++;
		else
			sign = 0;
		CFStringRef word = cleanWord(query->text + start, query->position - start);
		if (word == NULL)
			continue;
		Selection *selection = wordSelection(query, word);
		if (sign != '-')
			CFArrayAppendValue(query->words, word);
		CFRelease(word);
		if (sign == '-') {
			combine(excluded, selection, false);
		} else {
			combine(all, selection, false);
			if (sign == '+' && required == NULL) {
				required = selection;
				continue;
			}
			if (sign == '+')
				combine(required, selection, true);
		}
		selectionFree(selection);
	}
	Selection *result = selectionCreate(count);
	for (CFIndex i = 0; i < count; i++) {
		Boolean matches = required != NULL ? required->match[i] : all->match[i];
		if (matches && !excluded->match[i]) {
			result->match[i] = 1;
			result->score[i] = all->score[i];
		}
	}
	selectionFree(all);
	selectionFree(required);
	selectionFree(excluded);
	return result;
}

typedef enum { QueryRanked, QueryBoolean, QueryRequired, QueryPrefix, QuerySimilar } QueryKind;

typedef struct {
	CFIndex slot;
	double score;
} Hit;

static int compareHits(const void *a, const void *b)
{
	const Hit *x = a, *y = b;
	if (x->score != y->score)
		return x->score > y->score ? -1 : 1;
	return x->slot < y->slot ? -1 : x->slot > y->slot;
}

// Runs a query against one index and returns its hits best first (malloc'ed), with their count. wordsOut gets the
// positive words of the query. The index lock is taken here.
static CFIndex runQuery(SKIndexRef index, CFStringRef text, QueryKind kind, Boolean spaceMeansOR, Hit **hitsOut,
                        CFMutableArrayRef wordsOut)
{
	*hitsOut = NULL;
	if (index == NULL || text == NULL)
		return 0;
	pthread_mutex_lock(&index->lock);
	Query query;
	memset(&query, 0, sizeof(query));
	query.index = index;
	query.termCount = CFArrayGetCount(index->terms);
	query.documentFrequency = calloc(query.termCount + 1, sizeof(CFIndex));
	for (CFIndex i = 0; i < index->entryCount; i++)
		for (CFIndex t = 0; index->entries[i].document != NULL && t < index->entries[i].termCount; t++)
			if (index->entries[i].termIDs[t] >= 1 && index->entries[i].termIDs[t] <= query.termCount)
				query.documentFrequency[index->entries[i].termIDs[t]]++;
	query.words = wordsOut;
	query.spaceMeansOR = spaceMeansOR || kind == QuerySimilar;
	query.prefixWords = kind == QueryPrefix;
	query.length = CFStringGetLength(text);
	query.text = malloc((query.length + 1) * sizeof(UniChar));
	CFStringGetCharacters(text, CFRangeMake(0, query.length), query.text);
	Selection *selection;
	if (kind == QueryBoolean)
		selection = parseOr(&query);
	else if (kind == QuerySimilar)
		selection = parseAnd(&query);
	else
		selection = parseRanked(&query, kind == QueryRequired);
	CFIndex count = 0;
	if (selection != NULL && !query.failed) {
		Hit *hits = malloc((index->entryCount + 1) * sizeof(Hit));
		for (CFIndex i = 0; i < index->entryCount; i++) {
			if (selection->match[i] && index->entries[i].document != NULL) {
				hits[count].slot = i;
				hits[count].score = selection->score[i];
				count++;
			}
		}
		qsort(hits, count, sizeof(Hit), compareHits);
		*hitsOut = hits;
	}
	selectionFree(selection);
	free(query.text);
	free(query.documentFrequency);
	pthread_mutex_unlock(&index->lock);
	return count;
}

#pragma mark - Search groups

struct __SKSearchGroup {
	CFRuntimeBase base;
	CFArrayRef indexes;
};

static void groupFinalize(CFTypeRef cf)
{
	CFRelease(((struct __SKSearchGroup *) cf)->indexes);
}

static const CFRuntimeClass groupClass = {
	0, "SKSearchGroup", NULL, NULL, groupFinalize, NULL, NULL, NULL, NULL,
};

static CFTypeID groupTypeID;

static void registerGroupClass(void)
{
	groupTypeID = _CFRuntimeRegisterClass(&groupClass);
}

CFTypeID SKSearchGroupGetTypeID(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerGroupClass);
	return groupTypeID;
}

SKSearchGroupRef SKSearchGroupCreate(CFArrayRef inArrayOfInIndexes)
{
	if (inArrayOfInIndexes == NULL || CFGetTypeID(inArrayOfInIndexes) != CFArrayGetTypeID())
		return NULL;
	for (CFIndex i = 0; i < CFArrayGetCount(inArrayOfInIndexes); i++)
		if (CFGetTypeID(CFArrayGetValueAtIndex(inArrayOfInIndexes, i)) != SKIndexGetTypeID())
			return NULL;
	struct __SKSearchGroup *group = (struct __SKSearchGroup *) _CFRuntimeCreateInstance(NULL, SKSearchGroupGetTypeID(),
		sizeof(struct __SKSearchGroup) - sizeof(CFRuntimeBase), NULL);
	if (group == NULL)
		return NULL;
	group->indexes = CFArrayCreateCopy(NULL, inArrayOfInIndexes);
	return (SKSearchGroupRef) group;
}

CFArrayRef SKSearchGroupCopyIndexes(SKSearchGroupRef inSearchGroup)
{
	if (inSearchGroup == NULL)
		return NULL;
	return CFArrayCreateCopy(NULL, ((struct __SKSearchGroup *) inSearchGroup)->indexes);
}

#pragma mark - Search results

typedef struct {
	SKIndexRef index;
	SKDocumentRef document;
	SKDocumentID documentID;
	float score;
} Result;

struct __SKSearchResults {
	CFRuntimeBase base;
	Result *results;
	CFIndex count;
	CFArrayRef words;
};

static void resultsFinalize(CFTypeRef cf)
{
	struct __SKSearchResults *results = (struct __SKSearchResults *) cf;
	for (CFIndex i = 0; i < results->count; i++) {
		CFRelease(results->results[i].index);
		CFRelease(results->results[i].document);
	}
	free(results->results);
	CFRelease(results->words);
}

static const CFRuntimeClass resultsClass = {
	0, "SKSearchResults", NULL, NULL, resultsFinalize, NULL, NULL, NULL, NULL,
};

static CFTypeID resultsTypeID;

static void registerResultsClass(void)
{
	resultsTypeID = _CFRuntimeRegisterClass(&resultsClass);
}

CFTypeID SKSearchResultsGetTypeID(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerResultsClass);
	return resultsTypeID;
}

static int compareResults(const void *a, const void *b)
{
	const Result *x = a, *y = b;
	if (x->score != y->score)
		return x->score > y->score ? -1 : 1;
	return 0;
}

static SKSearchResultsRef resultsCreate(SKSearchGroupRef group, CFStringRef query, QueryKind kind, CFIndex maximum,
                                        void *context, SKSearchResultsFilterCallBack filter)
{
	if (group == NULL || query == NULL)
		return NULL;
	struct __SKSearchResults *results = (struct __SKSearchResults *) _CFRuntimeCreateInstance(NULL,
		SKSearchResultsGetTypeID(), sizeof(struct __SKSearchResults) - sizeof(CFRuntimeBase), NULL);
	if (results == NULL)
		return NULL;
	CFArrayRef indexes = ((struct __SKSearchGroup *) group)->indexes;
	CFMutableArrayRef words = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	CFIndex capacity = 16;
	results->results = malloc(capacity * sizeof(Result));
	for (CFIndex n = 0; n < CFArrayGetCount(indexes); n++) {
		SKIndexRef index = (SKIndexRef) CFArrayGetValueAtIndex(indexes, n);
		Hit *hits;
		CFIndex count = runQuery(index, query, kind, false, &hits, words);
		for (CFIndex h = 0; h < count; h++) {
			SKDocumentRef document = NULL;
			SKDocumentID id = hits[h].slot + 1;
			SKIndexCopyDocumentRefsForDocumentIDs(index, 1, &id, &document);
			if (document == NULL)
				continue;
			if (filter != NULL && !filter(index, document, context)) {
				CFRelease(document);
				continue;
			}
			if (results->count == capacity) {
				capacity *= 2;
				results->results = realloc(results->results, capacity * sizeof(Result));
			}
			Result *result = &results->results[results->count++];
			result->index = (SKIndexRef) CFRetain(index);
			result->document = document;
			result->documentID = id;
			result->score = (float) hits[h].score;
		}
		free(hits);
	}
	// A stable merge of the indexes' hits: qsort is not stable, so ties keep the order of the indexes by position.
	for (CFIndex i = 1; i < results->count; i++) {
		Result key = results->results[i];
		CFIndex j = i - 1;
		while (j >= 0 && compareResults(&results->results[j], &key) > 0) {
			results->results[j + 1] = results->results[j];
			j--;
		}
		results->results[j + 1] = key;
	}
	// GUESS: a maximum of zero or less gives no limit.
	if (maximum > 0 && results->count > maximum) {
		for (CFIndex i = maximum; i < results->count; i++) {
			CFRelease(results->results[i].index);
			CFRelease(results->results[i].document);
		}
		results->count = maximum;
	}
	results->words = words;
	return (SKSearchResultsRef) results;
}

SKSearchResultsRef SKSearchResultsCreateWithQuery(SKSearchGroupRef inSearchGroup, CFStringRef inQuery,
                                                  SKSearchType inSearchType, CFIndex inMaxFoundDocumentCount,
                                                  void *inContext, SKSearchResultsFilterCallBack inFilterCallBackFunction)
{
	QueryKind kind = QueryRanked;
	switch (inSearchType) {
		case kSKSearchRanked: kind = QueryRanked; break;
		case kSKSearchBooleanRanked: kind = QueryBoolean; break;
		case kSKSearchRequiredRanked: kind = QueryRequired; break;
		case kSKSearchPrefixRanked: kind = QueryPrefix; break;
		default: return NULL;
	}
	return resultsCreate(inSearchGroup, inQuery, kind, inMaxFoundDocumentCount, inContext, inFilterCallBackFunction);
}

// The documents are found as the terms they have: the other documents are ranked by those terms.
SKSearchResultsRef SKSearchResultsCreateWithDocuments(SKSearchGroupRef inSearchGroup, CFArrayRef inSimilarDocuments,
                                                      CFIndex inMaxFoundDocumentCount, void *inContext,
                                                      SKSearchResultsFilterCallBack inFilterCallBackFunction)
{
	if (inSearchGroup == NULL || inSimilarDocuments == NULL)
		return NULL;
	CFMutableStringRef query = CFStringCreateMutable(NULL, 0);
	CFArrayRef indexes = ((struct __SKSearchGroup *) inSearchGroup)->indexes;
	for (CFIndex d = 0; d < CFArrayGetCount(inSimilarDocuments); d++) {
		SKDocumentRef document = (SKDocumentRef) CFArrayGetValueAtIndex(inSimilarDocuments, d);
		for (CFIndex n = 0; n < CFArrayGetCount(indexes); n++) {
			SKIndexRef index = (SKIndexRef) CFArrayGetValueAtIndex(indexes, n);
			SKDocumentID id = SKIndexGetDocumentID(index, document);
			CFArrayRef ids = id != 0 ? SKIndexCopyTermIDArrayForDocumentID(index, id) : NULL;
			for (CFIndex t = 0; ids != NULL && t < CFArrayGetCount(ids); t++) {
				CFIndex termID = 0;
				CFNumberGetValue(CFArrayGetValueAtIndex(ids, t), kCFNumberCFIndexType, &termID);
				CFStringRef term = SKIndexCopyTermStringForTermID(index, termID);
				if (term != NULL) {
					CFStringAppend(query, term);
					CFStringAppend(query, CFSTR(" "));
					CFRelease(term);
				}
			}
			if (ids != NULL)
				CFRelease(ids);
		}
	}
	SKSearchResultsRef results = resultsCreate(inSearchGroup, query, QuerySimilar, inMaxFoundDocumentCount, inContext,
		inFilterCallBackFunction);
	CFRelease(query);
	return results;
}

CFIndex SKSearchResultsGetCount(SKSearchResultsRef inSearchResults)
{
	return inSearchResults != NULL ? ((struct __SKSearchResults *) inSearchResults)->count : 0;
}

// QUIRK: the documents (and indexes) are not retained for the caller: they stay valid while the results exist, as for
// a Get function. Not documented. Evidence: black-box observation on macOS 26.7.3 (tier 2): the retain count of a
// document does not change across calls. Test: tests/src/searchkit_index_search.c
CFIndex SKSearchResultsGetInfoInRange(SKSearchResultsRef inSearchResults, CFRange inRange,
                                      SKDocumentRef *outDocumentsArray, SKIndexRef *outIndexesArray,
                                      float *outScoresArray)
{
	if (inSearchResults == NULL || inRange.location < 0 || inRange.length < 0)
		return 0;
	struct __SKSearchResults *results = (struct __SKSearchResults *) inSearchResults;
	CFIndex available = results->count - inRange.location;
	CFIndex count = available < inRange.length ? available : inRange.length;
	if (count < 0)
		count = 0;
	for (CFIndex i = 0; i < count; i++) {
		Result *result = &results->results[inRange.location + i];
		if (outDocumentsArray != NULL)
			outDocumentsArray[i] = result->document;
		if (outIndexesArray != NULL)
			outIndexesArray[i] = result->index;
		if (outScoresArray != NULL)
			outScoresArray[i] = result->score;
	}
	return count;
}

CFArrayRef SKSearchResultsCopyMatchingTerms(SKSearchResultsRef inSearchResults, CFIndex inItem)
{
	struct __SKSearchResults *results = (struct __SKSearchResults *) inSearchResults;
	if (results == NULL || inItem < 0 || inItem >= results->count)
		return NULL;
	Result *result = &results->results[inItem];
	CFMutableArrayRef terms = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	CFArrayRef ids = SKIndexCopyTermIDArrayForDocumentID(result->index, result->documentID);
	for (CFIndex t = 0; ids != NULL && t < CFArrayGetCount(ids); t++) {
		CFIndex termID = 0;
		CFNumberGetValue(CFArrayGetValueAtIndex(ids, t), kCFNumberCFIndexType, &termID);
		CFStringRef term = SKIndexCopyTermStringForTermID(result->index, termID);
		if (term == NULL)
			continue;
		CFIndex length = CFStringGetLength(term);
		UniChar *chars = malloc((length + 1) * sizeof(UniChar));
		CFStringGetCharacters(term, CFRangeMake(0, length), chars);
		for (CFIndex w = 0; w < CFArrayGetCount(results->words); w++) {
			CFStringRef word = CFArrayGetValueAtIndex(results->words, w);
			CFIndex wordLength = CFStringGetLength(word);
			UniChar *pattern = malloc((wordLength + 1) * sizeof(UniChar));
			CFStringGetCharacters(word, CFRangeMake(0, wordLength), pattern);
			if (globMatch(pattern, wordLength, chars, length) && !CFArrayContainsValue(terms, CFRangeMake(0, CFArrayGetCount(terms)), term))
				CFArrayAppendValue(terms, term);
			free(pattern);
		}
		free(chars);
		CFRelease(term);
	}
	if (ids != NULL)
		CFRelease(ids);
	return terms;
}

#pragma mark - Incremental search

struct __SKSearch {
	CFRuntimeBase base;
	SKIndexRef index;
	Hit *hits;
	CFIndex count;
	CFIndex position;
	Boolean noScores;
	Boolean cancelled;
};

static void searchFinalize(CFTypeRef cf)
{
	struct __SKSearch *search = (struct __SKSearch *) cf;
	CFRelease(search->index);
	free(search->hits);
}

static const CFRuntimeClass searchClass = {
	0, "SKSearch", NULL, NULL, searchFinalize, NULL, NULL, NULL, NULL,
};

static CFTypeID searchTypeID;

static void registerSearchClass(void)
{
	searchTypeID = _CFRuntimeRegisterClass(&searchClass);
}

CFTypeID SKSearchGetTypeID(void)
{
	static pthread_once_t once = PTHREAD_ONCE_INIT;
	pthread_once(&once, registerSearchClass);
	return searchTypeID;
}

// The query is evaluated when the search is created.
SKSearchRef SKSearchCreate(SKIndexRef inIndex, CFStringRef inQuery, SKSearchOptions inSearchOptions)
{
	if (inIndex == NULL || inQuery == NULL)
		return NULL;
	struct __SKSearch *search = (struct __SKSearch *) _CFRuntimeCreateInstance(NULL, SKSearchGetTypeID(),
		sizeof(struct __SKSearch) - sizeof(CFRuntimeBase), NULL);
	if (search == NULL)
		return NULL;
	search->index = (SKIndexRef) CFRetain(inIndex);
	search->noScores = (inSearchOptions & kSKSearchOptionNoRelevanceScores) != 0;
	CFMutableArrayRef words = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
	QueryKind kind = (inSearchOptions & kSKSearchOptionFindSimilar) != 0 ? QuerySimilar : QueryBoolean;
	search->count = runQuery(inIndex, inQuery, kind, (inSearchOptions & kSKSearchOptionSpaceMeansOR) != 0,
		&search->hits, words);
	CFRelease(words);
	if (search->noScores) {
		for (CFIndex i = 0; i < search->count; i++)
			search->hits[i].score = 0;
		qsort(search->hits, search->count, sizeof(Hit), compareHits);
	}
	return (SKSearchRef) search;
}

// Gives up to inMaximumCount further matches and answers whether more may follow. The wait is unused: the matches
// are all known at once.
Boolean SKSearchFindMatches(SKSearchRef inSearch, CFIndex inMaximumCount, SKDocumentID *outDocumentIDsArray,
                            float *outScoresArray, CFTimeInterval maximumTime, CFIndex *outFoundCount)
{
	(void) maximumTime;
	CFIndex found = 0;
	Boolean more = false;
	if (inSearch != NULL) {
		struct __SKSearch *search = (struct __SKSearch *) inSearch;
		if (!search->cancelled) {
			while (found < inMaximumCount && search->position < search->count) {
				Hit *hit = &search->hits[search->position++];
				if (outDocumentIDsArray != NULL)
					outDocumentIDsArray[found] = hit->slot + 1;
				if (outScoresArray != NULL)
					outScoresArray[found] = (float) hit->score;
				found++;
			}
			more = search->position < search->count;
		}
	}
	if (outFoundCount != NULL)
		*outFoundCount = found;
	return more;
}

void SKSearchCancel(SKSearchRef inSearch)
{
	if (inSearch != NULL)
		((struct __SKSearch *) inSearch)->cancelled = true;
}
