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

#ifndef _NLEMBEDDING_H_
#define _NLEMBEDDING_H_

#import <Foundation/Foundation.h>
#import <NaturalLanguage/NLLanguage.h>

typedef double NLDistance API_AVAILABLE(macos(10.14));

// The documentation names a single case and gives no numeric value.
// GUESS: cosine is 0.
typedef NS_ENUM(NSInteger, NLDistanceType) {
    NLDistanceTypeCosine = 0,
} API_AVAILABLE(macos(10.14));

NS_ASSUME_NONNULL_BEGIN

// The instance variables are declared here, and the properties are synthesized by name, because the
// i386 slice uses the legacy Objective-C runtime: no automatic property synthesis and no instance
// variables in @implementation.
API_AVAILABLE(macos(10.15))
@interface NLEmbedding : NSObject {
@private
    NSUInteger _dimension;
    NSUInteger _vocabularySize;
    NLLanguage _language;
    NSUInteger _revision;
}

+ (nullable NLEmbedding *)wordEmbeddingForLanguage:(NLLanguage)language NS_SWIFT_NAME(wordEmbedding(for:));
+ (nullable NLEmbedding *)wordEmbeddingForLanguage:(NLLanguage)language revision:(NSUInteger)revision NS_SWIFT_NAME(wordEmbedding(for:revision:));
+ (nullable NLEmbedding *)sentenceEmbeddingForLanguage:(NLLanguage)language API_AVAILABLE(macos(11.0)) NS_SWIFT_NAME(sentenceEmbedding(for:));
+ (nullable NLEmbedding *)sentenceEmbeddingForLanguage:(NLLanguage)language revision:(NSUInteger)revision API_AVAILABLE(macos(11.0)) NS_SWIFT_NAME(sentenceEmbedding(for:revision:));

@property (readonly) NSUInteger dimension;
@property (readonly) NSUInteger vocabularySize;
@property (copy, readonly, nullable) NLLanguage language;
@property (readonly) NSUInteger revision;

+ (nullable instancetype)embeddingWithContentsOfURL:(NSURL *)url error:(NSError **)error API_AVAILABLE(macos(10.15));
+ (NSIndexSet *)supportedRevisionsForLanguage:(NLLanguage)language API_AVAILABLE(macos(10.15)) NS_SWIFT_NAME(supportedRevisions(for:));
+ (NSUInteger)currentRevisionForLanguage:(NLLanguage)language API_AVAILABLE(macos(10.15)) NS_SWIFT_NAME(currentRevision(for:));
+ (NSIndexSet *)supportedSentenceEmbeddingRevisionsForLanguage:(NLLanguage)language API_AVAILABLE(macos(11.0)) NS_SWIFT_NAME(supportedSentenceEmbeddingRevisions(for:));
+ (NSUInteger)currentSentenceEmbeddingRevisionForLanguage:(NLLanguage)language API_AVAILABLE(macos(11.0)) NS_SWIFT_NAME(currentSentenceEmbeddingRevision(for:));
+ (BOOL)writeEmbeddingForDictionary:(NSDictionary<NSString *, NSArray<NSNumber *> *> *)dictionary
                           language:(nullable NLLanguage)language
                           revision:(NSUInteger)revision
                              toURL:(NSURL *)url
                              error:(NSError **)error API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;

- (BOOL)containsString:(NSString *)string;
// Not refined for Swift, unlike in the SDK: darling-swift's overlay calls it by its imported name.
- (nullable NSArray<NSNumber *> *)vectorForString:(NSString *)string API_AVAILABLE(macos(10.15));
- (NLDistance)distanceBetweenString:(NSString *)firstString andString:(NSString *)secondString distanceType:(NLDistanceType)distanceType API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;
- (BOOL)getVector:(float *)vector forString:(NSString *)string API_AVAILABLE(macos(10.15)) NS_SWIFT_UNAVAILABLE("Use 'vector(for:)' instead");
- (void)enumerateNeighborsForString:(NSString *)string maximumCount:(NSUInteger)maxCount distanceType:(NLDistanceType)distanceType usingBlock:(void (NS_NOESCAPE ^)(NSString *neighbor, NLDistance distance, BOOL *stop))block API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;
- (void)enumerateNeighborsForString:(NSString *)string maximumCount:(NSUInteger)maxCount maximumDistance:(NLDistance)maxDistance distanceType:(NLDistanceType)distanceType usingBlock:(void (NS_NOESCAPE ^)(NSString *neighbor, NLDistance distance, BOOL *stop))block API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;
- (nullable NSArray<NSString *> *)neighborsForString:(NSString *)string maximumCount:(NSUInteger)maxCount distanceType:(NLDistanceType)distanceType API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;
- (nullable NSArray<NSString *> *)neighborsForString:(NSString *)string maximumCount:(NSUInteger)maxCount maximumDistance:(NLDistance)maxDistance distanceType:(NLDistanceType)distanceType API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;
- (void)enumerateNeighborsForVector:(NSArray<NSNumber *> *)vector maximumCount:(NSUInteger)maxCount distanceType:(NLDistanceType)distanceType usingBlock:(void (NS_NOESCAPE ^)(NSString *neighbor, NLDistance distance, BOOL *stop))block API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;
- (void)enumerateNeighborsForVector:(NSArray<NSNumber *> *)vector maximumCount:(NSUInteger)maxCount maximumDistance:(NLDistance)maxDistance distanceType:(NLDistanceType)distanceType usingBlock:(void (NS_NOESCAPE ^)(NSString *neighbor, NLDistance distance, BOOL *stop))block API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;
- (NSArray<NSString *> *)neighborsForVector:(NSArray<NSNumber *> *)vector maximumCount:(NSUInteger)maxCount distanceType:(NLDistanceType)distanceType API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;
- (NSArray<NSString *> *)neighborsForVector:(NSArray<NSNumber *> *)vector maximumCount:(NSUInteger)maxCount maximumDistance:(NLDistance)maxDistance distanceType:(NLDistanceType)distanceType API_AVAILABLE(macos(10.15)) NS_REFINED_FOR_SWIFT;

@end

NS_ASSUME_NONNULL_END

#endif
