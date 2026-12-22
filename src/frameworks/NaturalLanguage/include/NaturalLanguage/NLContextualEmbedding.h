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

#ifndef _NLCONTEXTUALEMBEDDING_H_
#define _NLCONTEXTUALEMBEDDING_H_

#import <Foundation/Foundation.h>
#import <NaturalLanguage/NLEmbedding.h>
#import <NaturalLanguage/NLLanguage.h>
#import <NaturalLanguage/NLScript.h>
#import <NaturalLanguage/NLTokenizer.h>

NS_ASSUME_NONNULL_BEGIN

@class NLContextualEmbeddingResult;

// Note: NLContextualEmbeddingKey{Languages,Scripts,Revision} string values are not stated in
// public SDK headers and are omitted until verified on macOS rather than guessing private literals.
typedef NSString *NLContextualEmbeddingKey NS_TYPED_EXTENSIBLE_ENUM API_AVAILABLE(macos(14.0));

typedef NS_ENUM(NSInteger, NLContextualEmbeddingAssetsResult) {
    NLContextualEmbeddingAssetsResultAvailable,
    NLContextualEmbeddingAssetsResultNotAvailable,
    NLContextualEmbeddingAssetsResultError
} NS_SWIFT_NAME(NLContextualEmbedding.AssetsResult) API_AVAILABLE(macos(14.0));

// Instance variables are declared directly in @interface for i386 fragile ABI compatibility.
API_AVAILABLE(macos(14.0))
@interface NLContextualEmbedding : NSObject {
@private
    NSString *_modelIdentifier;
    NSArray<NLLanguage> *_languages;
    NSArray<NLScript> *_scripts;
    NSUInteger _revision;
    NSUInteger _dimension;
    NSUInteger _maximumSequenceLength;
    BOOL _loaded;
    BOOL _hasAvailableAssets;
}

- (instancetype)init NS_UNAVAILABLE;

+ (nullable instancetype)contextualEmbeddingWithModelIdentifier:(NSString *)modelIdentifier;

+ (NSArray<NLContextualEmbedding *> *)contextualEmbeddingsForValues:(NSDictionary<NLContextualEmbeddingKey, id> *)valuesDictionary;

+ (nullable NLContextualEmbedding *)contextualEmbeddingWithLanguage:(NLLanguage)language;
+ (nullable NLContextualEmbedding *)contextualEmbeddingWithScript:(NLScript)script;

@property (readonly, copy) NSString *modelIdentifier;
@property (readonly, copy) NSArray<NLLanguage> *languages;
@property (readonly, copy) NSArray<NLScript> *scripts;
@property (readonly) NSUInteger revision;

@property (readonly) NSUInteger dimension;
@property (readonly) NSUInteger maximumSequenceLength;

- (BOOL)loadWithError:(NSError **)error;
- (void)unload;

- (nullable NLContextualEmbeddingResult *)embeddingResultForString:(NSString *)string language:(nullable NLLanguage)language error:(NSError **)error;

@property (readonly) BOOL hasAvailableAssets;
- (void)requestEmbeddingAssetsWithCompletionHandler:(void (^)(NLContextualEmbeddingAssetsResult result, NSError * _Nullable error))completionHandler;

@end

API_AVAILABLE(macos(14.0))
@interface NLContextualEmbeddingResult : NSObject {
@private
    NSString *_string;
    NLLanguage _language;
    NSArray<NSArray<NSNumber *> *> *_tokenVectors;
    NSArray<NSValue *> *_tokenRanges;
}

- (instancetype)init NS_UNAVAILABLE;

@property (readonly, copy) NSString *string;
@property (readonly, copy) NLLanguage language;

@property (readonly) NSUInteger sequenceLength;

- (void)enumerateTokenVectorsInRange:(NSRange)range usingBlock:(void (NS_NOESCAPE ^)(NSArray<NSNumber *> *tokenVector, NSRange tokenRange, BOOL *stop))block NS_REFINED_FOR_SWIFT;

- (nullable NSArray<NSNumber *> *)tokenVectorAtIndex:(NSUInteger)characterIndex tokenRange:(nullable NSRangePointer)tokenRange NS_REFINED_FOR_SWIFT;

@end

NS_ASSUME_NONNULL_END

#endif
