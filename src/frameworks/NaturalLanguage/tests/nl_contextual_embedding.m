/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <Foundation/Foundation.h>
#import <NaturalLanguage/NaturalLanguage.h>
#import "../src/NLContextualEmbeddingInternal.h"
#import <dispatch/dispatch.h>
#include <stdio.h>

#pragma clang diagnostic ignored "-Wnonnull"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL line %d: %s\n", __LINE__, #cond); \
        failures++; \
    } \
} while (0)

static void test_xcode_bound_symbols(void)
{
    CHECK(NLLanguageEnglish != nil && [NLLanguageEnglish isEqualToString:@"en"]);
    CHECK(NLTagSchemeLemma != nil && [NLTagSchemeLemma isEqualToString:NSLinguisticTagSchemeLemma]);

    CHECK([NLEmbedding class] != Nil);
    CHECK([NLEmbedding wordEmbeddingForLanguage:NLLanguageEnglish] == nil);

    CHECK([NLTagger class] != Nil);
    NLTagger *tagger = [[[NLTagger alloc] initWithTagSchemes:@[ NLTagSchemeLemma ]] autorelease];
    CHECK(tagger != nil);
    tagger.string = @"running";
    CHECK([tagger tagAtIndex:0 unit:NLTokenUnitWord scheme:NLTagSchemeLemma tokenRange:NULL] == nil);

    CHECK([NLContextualEmbedding class] != Nil);
    CHECK([NLContextualEmbedding superclass] == [NSObject class]);
    CHECK([NLContextualEmbeddingResult class] != Nil);
    CHECK([NLContextualEmbeddingResult superclass] == [NSObject class]);
}

static void test_contextual_embedding_factories_and_lifecycle(void)
{
    CHECK([NLContextualEmbedding contextualEmbeddingWithModelIdentifier:nil] == nil);
    CHECK([NLContextualEmbedding contextualEmbeddingWithModelIdentifier:@""] == nil);
    CHECK([NLContextualEmbedding contextualEmbeddingWithModelIdentifier:@"com.example.nonexistent"] == nil);

    CHECK([NLContextualEmbedding contextualEmbeddingWithLanguage:nil] == nil);
    CHECK([NLContextualEmbedding contextualEmbeddingWithLanguage:@""] == nil);
    CHECK([NLContextualEmbedding contextualEmbeddingWithLanguage:NLLanguageEnglish] == nil);

    CHECK([NLContextualEmbedding contextualEmbeddingWithScript:nil] == nil);
    CHECK([NLContextualEmbedding contextualEmbeddingWithScript:@""] == nil);
    CHECK([NLContextualEmbedding contextualEmbeddingWithScript:NLScriptLatin] == nil);
    CHECK(NLScriptLatin != nil && [NLScriptLatin isEqualToString:@"Latn"]);
    CHECK(NLScriptCyrillic != nil && [NLScriptCyrillic isEqualToString:@"Cyrl"]);

    NSArray<NLContextualEmbedding *> *emptyForNil = [NLContextualEmbedding contextualEmbeddingsForValues:nil];
    CHECK(emptyForNil != nil && [emptyForNil count] == 0);
    NSArray<NLContextualEmbedding *> *emptyForDict = [NLContextualEmbedding contextualEmbeddingsForValues:@{}];
    CHECK(emptyForDict != nil && [emptyForDict count] == 0);

    NSMutableString *modelID = [NSMutableString stringWithString:@"test.model.v1"];
    NSMutableArray<NLLanguage> *langs = [NSMutableArray arrayWithObject:NLLanguageEnglish];
    NSMutableArray<NLScript> *scripts = [NSMutableArray arrayWithObject:NLScriptLatin];

    NLContextualEmbedding *emb = [[[NLContextualEmbedding alloc] _initWithModelIdentifier:modelID
                                                                                languages:langs
                                                                                  scripts:scripts
                                                                                 revision:2
                                                                                dimension:512
                                                                    maximumSequenceLength:256
                                                                       hasAvailableAssets:NO] autorelease];
    CHECK(emb != nil);
    [modelID setString:@"mutated"];
    [langs addObject:@"fr"];
    [scripts addObject:NLScriptCyrillic];

    CHECK([emb.modelIdentifier isEqualToString:@"test.model.v1"]);
    CHECK([emb.languages isEqualToArray:@[ NLLanguageEnglish ]]);
    CHECK([emb.scripts isEqualToArray:@[ NLScriptLatin ]]);
    CHECK(emb.revision == 2);
    CHECK(emb.dimension == 512);
    CHECK(emb.maximumSequenceLength == 256);
    CHECK(emb.hasAvailableAssets == NO);

    NSError *loadError = nil;
    CHECK([emb loadWithError:&loadError] == NO);
    CHECK(loadError != nil);
    CHECK([loadError.domain isEqualToString:NSCocoaErrorDomain]);
    CHECK(loadError.code == NSFileNoSuchFileError);
    CHECK([emb loadWithError:NULL] == NO);

    [emb unload];

    NSError *embedError = nil;
    CHECK([emb embeddingResultForString:@"Hello world" language:NLLanguageEnglish error:&embedError] == nil);
    CHECK(embedError != nil);
    CHECK([embedError.domain isEqualToString:NSCocoaErrorDomain]);

    NSError *nilStrError = nil;
    CHECK([emb embeddingResultForString:nil language:nil error:&nilStrError] == nil);
    CHECK(nilStrError != nil);
    CHECK([emb embeddingResultForString:@"Hello world" language:nil error:NULL] == nil);

    [emb requestEmbeddingAssetsWithCompletionHandler:nil];

    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    __block BOOL callbackRan = NO;
    __block NLContextualEmbeddingAssetsResult asyncResult = NLContextualEmbeddingAssetsResultError;
    __block NSError *asyncError = nil;
    [emb requestEmbeddingAssetsWithCompletionHandler:^(NLContextualEmbeddingAssetsResult result, NSError *error) {
        callbackRan = YES;
        asyncResult = result;
        asyncError = [error retain];
        dispatch_semaphore_signal(sem);
    }];
    long waitStatus = dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, 5LL * NSEC_PER_SEC));
    CHECK(waitStatus == 0);
    if (waitStatus == 0) {
        CHECK(callbackRan);
        CHECK(asyncResult == NLContextualEmbeddingAssetsResultNotAvailable);
        CHECK(asyncError == nil);
        [asyncError release];
    }
    dispatch_release(sem);
}

static void test_contextual_embedding_result(void)
{
    NSMutableString *text = [NSMutableString stringWithString:@"Hello  world!"];
    NSMutableArray<NSNumber *> *v0 = [NSMutableArray arrayWithObjects:@1.0, @2.0, nil];
    NSMutableArray<NSNumber *> *v1 = [NSMutableArray arrayWithObjects:@3.0, @4.0, nil];
    NSMutableArray<NSNumber *> *v2 = [NSMutableArray arrayWithObjects:@5.0, @6.0, nil];
    NSMutableArray<NSArray<NSNumber *> *> *vecs = [NSMutableArray arrayWithObjects:v0, v1, v2, nil];
    NSArray<NSValue *> *ranges = @[
        [NSValue valueWithRange:NSMakeRange(0, 5)],
        [NSValue valueWithRange:NSMakeRange(7, 5)],
        [NSValue valueWithRange:NSMakeRange(12, 1)],
    ];

    NLContextualEmbeddingResult *result = [[[NLContextualEmbeddingResult alloc] _initWithString:text
                                                                                       language:NLLanguageEnglish
                                                                                   tokenVectors:vecs
                                                                                    tokenRanges:ranges] autorelease];
    [text setString:@"Mutated"];
    [v0 replaceObjectAtIndex:0 withObject:@99.0];
    [vecs removeAllObjects];

    CHECK([result.string isEqualToString:@"Hello  world!"]);
    CHECK([result.language isEqualToString:NLLanguageEnglish]);
    CHECK(result.sequenceLength == 3);

    NSRange tokenRange = NSMakeRange(99, 99);
    NSArray<NSNumber *> *found0 = [result tokenVectorAtIndex:0 tokenRange:&tokenRange];
    CHECK([found0 isEqualToArray:(@[ @1.0, @2.0 ])]);
    CHECK(NSEqualRanges(tokenRange, NSMakeRange(0, 5)));

    tokenRange = NSMakeRange(99, 99);
    NSArray<NSNumber *> *foundMid = [result tokenVectorAtIndex:9 tokenRange:&tokenRange];
    CHECK([foundMid isEqualToArray:(@[ @3.0, @4.0 ])]);
    CHECK(NSEqualRanges(tokenRange, NSMakeRange(7, 5)));

    CHECK([result tokenVectorAtIndex:12 tokenRange:NULL] != nil);

    // Gap index (whitespace at index 5, 6) leaves tokenRange untouched.
    NSRange gapRange = NSMakeRange(42, 7);
    CHECK([result tokenVectorAtIndex:5 tokenRange:&gapRange] == nil);
    CHECK(NSEqualRanges(gapRange, NSMakeRange(42, 7)));

    // Out-of-bounds indices return nil cleanly and leave tokenRange untouched.
    CHECK([result tokenVectorAtIndex:13 tokenRange:&gapRange] == nil);
    CHECK(NSEqualRanges(gapRange, NSMakeRange(42, 7)));
    CHECK([result tokenVectorAtIndex:NSUIntegerMax tokenRange:&gapRange] == nil);
    CHECK(NSEqualRanges(gapRange, NSMakeRange(42, 7)));

    // Full enumeration.
    NSMutableArray<NSArray<NSNumber *> *> *collectedVecs = [NSMutableArray array];
    NSMutableArray<NSValue *> *collectedRanges = [NSMutableArray array];
    [result enumerateTokenVectorsInRange:NSMakeRange(0, 13)
                              usingBlock:^(NSArray<NSNumber *> *tokenVector, NSRange r, BOOL *stop) {
        (void)stop;
        [collectedVecs addObject:tokenVector];
        [collectedRanges addObject:[NSValue valueWithRange:r]];
    }];
    CHECK([collectedVecs count] == 3);
    CHECK([collectedRanges isEqualToArray:ranges]);

    // Subrange enumeration covering partial overlap of token 0 and token 1.
    [collectedRanges removeAllObjects];
    [result enumerateTokenVectorsInRange:NSMakeRange(4, 4)
                              usingBlock:^(NSArray<NSNumber *> *tokenVector, NSRange r, BOOL *stop) {
        (void)tokenVector;
        (void)stop;
        [collectedRanges addObject:[NSValue valueWithRange:r]];
    }];
    CHECK([collectedRanges count] == 2);
    CHECK(NSEqualRanges([[collectedRanges objectAtIndex:0] rangeValue], NSMakeRange(0, 5)));
    CHECK(NSEqualRanges([[collectedRanges objectAtIndex:1] rangeValue], NSMakeRange(7, 5)));

    // Stop flag stops enumeration immediately.
    __block NSUInteger stopCount = 0;
    [result enumerateTokenVectorsInRange:NSMakeRange(0, 13)
                              usingBlock:^(NSArray<NSNumber *> *tokenVector, NSRange r, BOOL *stop) {
        (void)tokenVector;
        (void)r;
        stopCount++;
        *stop = YES;
    }];
    CHECK(stopCount == 1);

    // Zero-length range and nil block on valid range are no-ops.
    __block NSUInteger zeroCount = 0;
    [result enumerateTokenVectorsInRange:NSMakeRange(1, 0)
                              usingBlock:^(NSArray<NSNumber *> *tokenVector, NSRange r, BOOL *stop) {
        (void)tokenVector;
        (void)r;
        (void)stop;
        zeroCount++;
    }];
    CHECK(zeroCount == 0);
    [result enumerateTokenVectorsInRange:NSMakeRange(0, 5) usingBlock:nil];

    // Out-of-bounds ranges raise NSRangeException (including overflow ranges).
    NSRange badRanges[] = {
        NSMakeRange(14, 0),
        NSMakeRange(13, 1),
        NSMakeRange(1, NSUIntegerMax),
        NSMakeRange(NSUIntegerMax, 1),
    };
    for (size_t i = 0; i < sizeof(badRanges) / sizeof(badRanges[0]); i++) {
        BOOL raised = NO;
        @try {
            [result enumerateTokenVectorsInRange:badRanges[i]
                                      usingBlock:^(NSArray<NSNumber *> *tokenVector, NSRange r, BOOL *stop) {
                (void)tokenVector;
                (void)r;
                (void)stop;
            }];
        } @catch (NSException *ex) {
            raised = [[ex name] isEqualToString:NSRangeException];
        }
        CHECK(raised);
    }

    // Empty result.
    NLContextualEmbeddingResult *emptyResult = [[[NLContextualEmbeddingResult alloc] _initWithString:@""
                                                                                            language:NLLanguageUndetermined
                                                                                        tokenVectors:@[]
                                                                                         tokenRanges:@[]] autorelease];
    CHECK(emptyResult.sequenceLength == 0);
    CHECK([emptyResult tokenVectorAtIndex:0 tokenRange:NULL] == nil);
    __block NSUInteger emptyCalls = 0;
    [emptyResult enumerateTokenVectorsInRange:NSMakeRange(0, 0)
                                   usingBlock:^(NSArray<NSNumber *> *tokenVector, NSRange r, BOOL *stop) {
        (void)tokenVector;
        (void)r;
        (void)stop;
        emptyCalls++;
    }];
    CHECK(emptyCalls == 0);
}

int main(void)
{
    @autoreleasepool {
        test_xcode_bound_symbols();
        test_contextual_embedding_factories_and_lifecycle();
        test_contextual_embedding_result();
    }

    if (failures == 0) {
        printf("PASS: nl_contextual_embedding\n");
    }
    return failures == 0 ? 0 : 1;
}
