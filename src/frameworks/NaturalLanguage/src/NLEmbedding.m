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

#import <NaturalLanguage/NLEmbedding.h>
#import <float.h>

// Placeholder: no embedding is available. Every factory returns nil, which the documentation gives as the
// result when no embedding is available for the language. An instance can only come from alloc and init, and
// describes an empty embedding: no dimension, no vocabulary, no vectors and no neighbors.
@implementation NLEmbedding

@synthesize dimension = _dimension;
@synthesize vocabularySize = _vocabularySize;
@synthesize language = _language;
@synthesize revision = _revision;

- (void)dealloc
{
    [_language release];
    [super dealloc];
}

+ (NLEmbedding *)wordEmbeddingForLanguage:(NLLanguage)language
{
    return nil;
}

+ (NLEmbedding *)wordEmbeddingForLanguage:(NLLanguage)language revision:(NSUInteger)revision
{
    return nil;
}

+ (NLEmbedding *)sentenceEmbeddingForLanguage:(NLLanguage)language
{
    return nil;
}

+ (NLEmbedding *)sentenceEmbeddingForLanguage:(NLLanguage)language revision:(NSUInteger)revision
{
    return nil;
}

- (BOOL)containsString:(NSString *)string
{
    return NO;
}

- (NSArray<NSNumber *> *)vectorForString:(NSString *)string
{
    return nil;
}

- (NSArray<NSString *> *)neighborsForString:(NSString *)string
                               maximumCount:(NSUInteger)maxCount
                               distanceType:(NLDistanceType)distanceType
{
    return [NSArray array];
}

- (NSArray<NSString *> *)neighborsForString:(NSString *)string
                               maximumCount:(NSUInteger)maxCount
                            maximumDistance:(NLDistance)maxDistance
                               distanceType:(NLDistanceType)distanceType
{
    return [NSArray array];
}

- (NSArray<NSString *> *)neighborsForVector:(NSArray<NSNumber *> *)vector
                               maximumCount:(NSUInteger)maxCount
                               distanceType:(NLDistanceType)distanceType
{
    return [NSArray array];
}

- (NSArray<NSString *> *)neighborsForVector:(NSArray<NSNumber *> *)vector
                               maximumCount:(NSUInteger)maxCount
                            maximumDistance:(NLDistance)maxDistance
                               distanceType:(NLDistanceType)distanceType
{
    return [NSArray array];
}

// The enumerations below visit nothing: an embedding without data has no neighbors.
- (void)enumerateNeighborsForString:(NSString *)string
                       maximumCount:(NSUInteger)maxCount
                       distanceType:(NLDistanceType)distanceType
                         usingBlock:(void (NS_NOESCAPE ^)(NSString *neighbor, NLDistance distance, BOOL *stop))block
{
}

- (void)enumerateNeighborsForString:(NSString *)string
                       maximumCount:(NSUInteger)maxCount
                    maximumDistance:(NLDistance)maxDistance
                       distanceType:(NLDistanceType)distanceType
                         usingBlock:(void (NS_NOESCAPE ^)(NSString *neighbor, NLDistance distance, BOOL *stop))block
{
}

- (void)enumerateNeighborsForVector:(NSArray<NSNumber *> *)vector
                       maximumCount:(NSUInteger)maxCount
                       distanceType:(NLDistanceType)distanceType
                         usingBlock:(void (NS_NOESCAPE ^)(NSString *neighbor, NLDistance distance, BOOL *stop))block
{
}

- (void)enumerateNeighborsForVector:(NSArray<NSNumber *> *)vector
                       maximumCount:(NSUInteger)maxCount
                    maximumDistance:(NLDistance)maxDistance
                       distanceType:(NLDistanceType)distanceType
                         usingBlock:(void (NS_NOESCAPE ^)(NSString *neighbor, NLDistance distance, BOOL *stop))block
{
}

// GUESS: the distance to a string that is not in the vocabulary is the largest finite double.
- (NLDistance)distanceBetweenString:(NSString *)firstString
                          andString:(NSString *)secondString
                       distanceType:(NLDistanceType)distanceType
{
    return DBL_MAX;
}

- (BOOL)getVector:(float *)vector forString:(NSString *)string
{
    return NO;
}

+ (NSIndexSet *)supportedRevisionsForLanguage:(NLLanguage)language
{
    return [NSIndexSet indexSet];
}

// GUESS: revision 0 stands for "none" when no revision is supported.
+ (NSUInteger)currentRevisionForLanguage:(NLLanguage)language
{
    return 0;
}

+ (NSIndexSet *)supportedSentenceEmbeddingRevisionsForLanguage:(NLLanguage)language
{
    return [NSIndexSet indexSet];
}

// GUESS: 0 for "none", as above.
+ (NSUInteger)currentSentenceEmbeddingRevisionForLanguage:(NLLanguage)language
{
    return 0;
}

// GUESS: the error domain and code for a file that cannot be read or written as an embedding.
+ (instancetype)embeddingWithContentsOfURL:(NSURL *)url error:(NSError **)error
{
    if (error)
        *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileReadUnknownError userInfo:nil];
    return nil;
}

+ (BOOL)writeEmbeddingForDictionary:(NSDictionary<NSString *, NSArray<NSNumber *> *> *)dictionary
                           language:(NLLanguage)language
                           revision:(NSUInteger)revision
                              toURL:(NSURL *)url
                              error:(NSError **)error
{
    if (error)
        *error = [NSError errorWithDomain:NSCocoaErrorDomain code:NSFileWriteUnknownError userInfo:nil];
    return NO;
}

@end
