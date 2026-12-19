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

#import <NaturalLanguage/NLContextualEmbedding.h>
#import "NLContextualEmbeddingInternal.h"
#import <dispatch/dispatch.h>

static NSError *NLContextualEmbeddingUnavailableError(NSInteger code, NSString *description)
{
    return [NSError errorWithDomain:NSCocoaErrorDomain
                               code:code
                           userInfo:@{ NSLocalizedDescriptionKey: description }];
}

static NSArray *NLCopyImmutableStringArray(NSArray *input)
{
    if (input == nil) {
        return [[NSArray alloc] init];
    }
    NSMutableArray *items = [[NSMutableArray alloc] initWithCapacity:[input count]];
    for (id obj in input) {
        id copied = [obj copy];
        if (copied != nil) {
            [items addObject:copied];
            [copied release];
        }
    }
    NSArray *result = [[NSArray alloc] initWithArray:items];
    [items release];
    return result;
}

@implementation NLContextualEmbedding

@synthesize modelIdentifier = _modelIdentifier;
@synthesize languages = _languages;
@synthesize scripts = _scripts;
@synthesize revision = _revision;
@synthesize dimension = _dimension;
@synthesize maximumSequenceLength = _maximumSequenceLength;
@synthesize hasAvailableAssets = _hasAvailableAssets;

- (instancetype)_initWithModelIdentifier:(NSString *)modelIdentifier
                               languages:(NSArray<NLLanguage> *)languages
                                 scripts:(NSArray<NLScript> *)scripts
                                revision:(NSUInteger)revision
                               dimension:(NSUInteger)dimension
                   maximumSequenceLength:(NSUInteger)maximumSequenceLength
                      hasAvailableAssets:(BOOL)hasAvailableAssets
{
    self = [super init];
    if (self != nil) {
        _modelIdentifier = modelIdentifier != nil ? [modelIdentifier copy] : [[NSString alloc] init];
        _languages = NLCopyImmutableStringArray(languages);
        _scripts = NLCopyImmutableStringArray(scripts);
        _revision = revision;
        _dimension = dimension;
        _maximumSequenceLength = maximumSequenceLength;
        _loaded = NO;
        _hasAvailableAssets = hasAvailableAssets;
    }
    return self;
}

- (instancetype)init
{
    return [self _initWithModelIdentifier:@""
                                languages:[NSArray array]
                                  scripts:[NSArray array]
                                 revision:0
                                dimension:0
                    maximumSequenceLength:0
                       hasAvailableAssets:NO];
}

- (void)dealloc
{
    [_modelIdentifier release];
    [_languages release];
    [_scripts release];
    [super dealloc];
}

+ (nullable instancetype)contextualEmbeddingWithModelIdentifier:(NSString *)modelIdentifier
{
    if (modelIdentifier == nil || [modelIdentifier length] == 0) {
        return nil;
    }
    return nil;
}

+ (NSArray<NLContextualEmbedding *> *)contextualEmbeddingsForValues:(NSDictionary<NLContextualEmbeddingKey, id> *)valuesDictionary
{
    (void)valuesDictionary;
    return [NSArray array];
}

+ (nullable NLContextualEmbedding *)contextualEmbeddingWithLanguage:(NLLanguage)language
{
    if (language == nil || [language length] == 0) {
        return nil;
    }
    return nil;
}

+ (nullable NLContextualEmbedding *)contextualEmbeddingWithScript:(NLScript)script
{
    if (script == nil || [script length] == 0) {
        return nil;
    }
    return nil;
}

- (BOOL)loadWithError:(NSError **)error
{
    if (_loaded) {
        return YES;
    }
    if (error != NULL) {
        *error = NLContextualEmbeddingUnavailableError(
            NSFileNoSuchFileError,
            @"Contextual embedding model assets are not available."
        );
    }
    return NO;
}

- (void)unload
{
    _loaded = NO;
}

- (nullable NLContextualEmbeddingResult *)embeddingResultForString:(NSString *)string
                                                          language:(nullable NLLanguage)language
                                                             error:(NSError **)error
{
    (void)language;
    if (string == nil) {
        if (error != NULL) {
            *error = NLContextualEmbeddingUnavailableError(
                NSFileReadUnknownError,
                @"Input string cannot be nil."
            );
        }
        return nil;
    }
    if (!_loaded) {
        if (error != NULL) {
            *error = NLContextualEmbeddingUnavailableError(
                NSFileNoSuchFileError,
                @"Contextual embedding model assets are not available."
            );
        }
        return nil;
    }
    return nil;
}

- (void)requestEmbeddingAssetsWithCompletionHandler:(void (^)(NLContextualEmbeddingAssetsResult result, NSError * _Nullable error))completionHandler
{
    if (completionHandler == nil) {
        return;
    }
    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        completionHandler(NLContextualEmbeddingAssetsResultNotAvailable, nil);
    });
}

@end

@implementation NLContextualEmbeddingResult

@synthesize string = _string;
@synthesize language = _language;

- (instancetype)_initWithString:(NSString *)string
                       language:(NLLanguage)language
                   tokenVectors:(NSArray<NSArray<NSNumber *> *> *)tokenVectors
                    tokenRanges:(NSArray<NSValue *> *)tokenRanges
{
    self = [super init];
    if (self != nil) {
        NSArray<NSArray<NSNumber *> *> *safeVectors = tokenVectors != nil ? tokenVectors : [NSArray array];
        NSArray<NSValue *> *safeRanges = tokenRanges != nil ? tokenRanges : [NSArray array];

        if ([safeVectors count] != [safeRanges count]) {
            [self release];
            [NSException raise:NSInvalidArgumentException
                        format:@"tokenVectors count (%lu) must match tokenRanges count (%lu)",
                               (unsigned long)[safeVectors count],
                               (unsigned long)[safeRanges count]];
        }

        _string = string != nil ? [string copy] : [[NSString alloc] init];
        _language = language != nil ? [language copy] : [NLLanguageUndetermined copy];

        NSUInteger strLen = [_string length];
        NSUInteger count = [safeVectors count];
        NSMutableArray<NSArray<NSNumber *> *> *copiedVectors = [[NSMutableArray alloc] initWithCapacity:count];
        NSMutableArray<NSValue *> *copiedRanges = [[NSMutableArray alloc] initWithCapacity:count];

        for (NSUInteger i = 0; i < count; i++) {
            NSArray<NSNumber *> *vec = [safeVectors objectAtIndex:i];
            NSArray<NSNumber *> *safeVec = vec != nil ? vec : [NSArray array];
            NSRange range = [[safeRanges objectAtIndex:i] rangeValue];
            if (range.location > strLen || range.length > strLen - range.location) {
                [copiedVectors release];
                [copiedRanges release];
                [self release];
                [NSException raise:NSRangeException
                            format:@"Token range {%lu, %lu} out of bounds for string length %lu",
                                   (unsigned long)range.location,
                                   (unsigned long)range.length,
                                   (unsigned long)strLen];
            }

            NSArray<NSNumber *> *vecCopy = [[NSArray alloc] initWithArray:safeVec copyItems:YES];
            [copiedVectors addObject:vecCopy];
            [vecCopy release];

            [copiedRanges addObject:[NSValue valueWithRange:range]];
        }

        _tokenVectors = [[NSArray alloc] initWithArray:copiedVectors];
        _tokenRanges = [[NSArray alloc] initWithArray:copiedRanges];
        [copiedVectors release];
        [copiedRanges release];
    }
    return self;
}

- (instancetype)init
{
    return [self _initWithString:@""
                        language:NLLanguageUndetermined
                    tokenVectors:[NSArray array]
                     tokenRanges:[NSArray array]];
}

- (void)dealloc
{
    [_string release];
    [_language release];
    [_tokenVectors release];
    [_tokenRanges release];
    [super dealloc];
}

- (NSUInteger)sequenceLength
{
    return [_tokenVectors count];
}

- (void)enumerateTokenVectorsInRange:(NSRange)range
                          usingBlock:(void (NS_NOESCAPE ^)(NSArray<NSNumber *> *tokenVector, NSRange tokenRange, BOOL *stop))block
{
    NSUInteger len = [_string length];
    if (range.location > len || range.length > len - range.location) {
        [NSException raise:NSRangeException
                    format:@"Range {%lu, %lu} out of bounds for string length %lu",
                           (unsigned long)range.location,
                           (unsigned long)range.length,
                           (unsigned long)len];
    }
    if (block == nil || range.length == 0) {
        return;
    }

    BOOL stop = NO;
    NSUInteger count = [_tokenRanges count];
    for (NSUInteger i = 0; i < count; i++) {
        NSRange tokenRange = [[_tokenRanges objectAtIndex:i] rangeValue];
        if (NSIntersectionRange(tokenRange, range).length > 0) {
            block([_tokenVectors objectAtIndex:i], tokenRange, &stop);
            if (stop) {
                break;
            }
        }
    }
}

- (nullable NSArray<NSNumber *> *)tokenVectorAtIndex:(NSUInteger)characterIndex
                                          tokenRange:(nullable NSRangePointer)tokenRange
{
    if (characterIndex >= [_string length]) {
        return nil;
    }

    NSUInteger count = [_tokenRanges count];
    for (NSUInteger i = 0; i < count; i++) {
        NSRange r = [[_tokenRanges objectAtIndex:i] rangeValue];
        if (NSLocationInRange(characterIndex, r)) {
            if (tokenRange != NULL) {
                *tokenRange = r;
            }
            return [[[_tokenVectors objectAtIndex:i] retain] autorelease];
        }
    }
    return nil;
}

@end
