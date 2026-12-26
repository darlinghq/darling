// CFLAGS: -framework Foundation -framework NaturalLanguage
// Copyright (C) 2026 Darling developers
//
// Darling ships no embedding data, so NLEmbedding has no vocabulary: an instance made with alloc and init has no
// vectors and no neighbors, the revision sets are empty, and the file API fails with an error. These are the
// no-model results, not stubs, so the methods log nothing. Methods missing from the framework are reported as
// failures instead of crashing. Prints naturallanguage_embedding_nomodel: OK, or the failures with a non-zero exit status.
#import <Foundation/Foundation.h>
#import <NaturalLanguage/NaturalLanguage.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wnonnull"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int failures;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); failures++; } } while (0)
#define HAS(obj, sel) ([obj respondsToSelector:@selector(sel)] ? 1 : (printf("FAIL: missing %s\n", #sel), failures++, 0))

int main(void)
{
	@autoreleasepool {
		NLEmbedding *e = [[NLEmbedding alloc] init];
		NSURL *url = [NSURL fileURLWithPath:@"/nonexistent/nlembedding-test"];
		NSArray<NSNumber *> *vec = @[ @0.0, @1.0 ];
		__block int calls = 0;
		void (^block)(NSString *, NLDistance, BOOL *) = ^(NSString *n, NLDistance d, BOOL *stop) { calls++; };

		if (HAS(NLEmbedding.class, embeddingWithContentsOfURL:error:)) {
			NSError *error = nil;
			NLEmbedding *loaded = [NLEmbedding embeddingWithContentsOfURL:url error:&error];
			CHECK(loaded == nil, "embeddingWithContentsOfURL returns nil");
			CHECK(error != nil, "embeddingWithContentsOfURL sets the error");
			CHECK([NLEmbedding embeddingWithContentsOfURL:url error:NULL] == nil, "embeddingWithContentsOfURL accepts a NULL error");
		}
		if (HAS(NLEmbedding.class, writeEmbeddingForDictionary:language:revision:toURL:error:)) {
			NSError *error = nil;
			BOOL ok = [NLEmbedding writeEmbeddingForDictionary:@{ @"a" : vec } language:NLLanguageEnglish revision:1 toURL:url error:&error];
			CHECK(!ok, "writeEmbedding returns NO");
			CHECK(error != nil, "writeEmbedding sets the error");
			CHECK(![NLEmbedding writeEmbeddingForDictionary:@{} language:nil revision:1 toURL:url error:NULL],
			      "writeEmbedding accepts a NULL error");
		}
		if (HAS(NLEmbedding.class, wordEmbeddingForLanguage:)) {
			CHECK([NLEmbedding wordEmbeddingForLanguage:NLLanguageEnglish] == nil, "wordEmbedding is nil");
			CHECK([NLEmbedding wordEmbeddingForLanguage:nil] == nil, "wordEmbedding for nil is nil");
		}
		if (HAS(NLEmbedding.class, wordEmbeddingForLanguage:revision:))
			CHECK([NLEmbedding wordEmbeddingForLanguage:NLLanguageEnglish revision:1] == nil, "wordEmbedding with revision is nil");
		if (HAS(NLEmbedding.class, sentenceEmbeddingForLanguage:)) {
			CHECK([NLEmbedding sentenceEmbeddingForLanguage:NLLanguageEnglish] == nil, "sentenceEmbedding is nil");
			CHECK([NLEmbedding sentenceEmbeddingForLanguage:nil] == nil, "sentenceEmbedding for nil is nil");
		}
		if (HAS(NLEmbedding.class, sentenceEmbeddingForLanguage:revision:))
			CHECK([NLEmbedding sentenceEmbeddingForLanguage:NLLanguageEnglish revision:1] == nil, "sentenceEmbedding with revision is nil");
		if (HAS(NLEmbedding.class, supportedRevisionsForLanguage:))
			CHECK([[NLEmbedding supportedRevisionsForLanguage:NLLanguageEnglish] count] == 0, "no supported revisions");
		if (HAS(NLEmbedding.class, supportedSentenceEmbeddingRevisionsForLanguage:))
			CHECK([[NLEmbedding supportedSentenceEmbeddingRevisionsForLanguage:NLLanguageEnglish] count] == 0, "no supported sentence revisions");
		if (HAS(NLEmbedding.class, currentRevisionForLanguage:))
			CHECK([NLEmbedding currentRevisionForLanguage:NLLanguageEnglish] == 0, "current revision is 0");
		if (HAS(NLEmbedding.class, currentSentenceEmbeddingRevisionForLanguage:))
			CHECK([NLEmbedding currentSentenceEmbeddingRevisionForLanguage:NLLanguageEnglish] == 0, "current sentence revision is 0");

		if (HAS(e, getVector:forString:)) {
			float v[4] = { 0 };
			CHECK(![e getVector:v forString:@"swift"], "getVector returns NO");
		}
		if (HAS(e, distanceBetweenString:andString:distanceType:))
			CHECK([e distanceBetweenString:@"a" andString:@"b" distanceType:NLDistanceTypeCosine] > 1e300, "distance to unknown strings is huge");
		CHECK([e vectorForString:@"swift"] == nil, "vectorForString is nil");

		if (HAS(e, neighborsForString:maximumCount:maximumDistance:distanceType:))
			CHECK([[e neighborsForString:@"a" maximumCount:5 maximumDistance:1.0 distanceType:NLDistanceTypeCosine] count] == 0,
			      "neighborsForString with distance is empty");
		CHECK([[e neighborsForString:@"a" maximumCount:5 distanceType:NLDistanceTypeCosine] count] == 0, "neighborsForString is empty");
		if (HAS(e, neighborsForVector:maximumCount:distanceType:)) {
			CHECK([[e neighborsForVector:vec maximumCount:5 distanceType:NLDistanceTypeCosine] count] == 0, "neighborsForVector is empty");
			CHECK([[e neighborsForVector:vec maximumCount:5 maximumDistance:1.0 distanceType:NLDistanceTypeCosine] count] == 0,
			      "neighborsForVector with distance is empty");
		}
		if (HAS(e, enumerateNeighborsForString:maximumCount:distanceType:usingBlock:)) {
			[e enumerateNeighborsForString:@"a" maximumCount:5 distanceType:NLDistanceTypeCosine usingBlock:block];
			[e enumerateNeighborsForString:@"a" maximumCount:5 maximumDistance:1.0 distanceType:NLDistanceTypeCosine usingBlock:block];
			[e enumerateNeighborsForVector:vec maximumCount:5 distanceType:NLDistanceTypeCosine usingBlock:block];
			[e enumerateNeighborsForVector:vec maximumCount:5 maximumDistance:1.0 distanceType:NLDistanceTypeCosine usingBlock:block];
		}
		CHECK(calls == 0, "the enumeration block is never invoked");
		[e release];
	}
	if (failures) {
		printf("%d failures\n", failures);
		return 1;
	}
	printf("naturallanguage_embedding_nomodel: OK\n");
	return 0;
}
