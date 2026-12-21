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

NS_ASSUME_NONNULL_BEGIN

@interface NLContextualEmbedding (Internal)

- (instancetype)_initWithModelIdentifier:(NSString *)modelIdentifier
                               languages:(NSArray<NLLanguage> *)languages
                                 scripts:(NSArray<NLScript> *)scripts
                                revision:(NSUInteger)revision
                               dimension:(NSUInteger)dimension
                   maximumSequenceLength:(NSUInteger)maximumSequenceLength
                      hasAvailableAssets:(BOOL)hasAvailableAssets;

@end

@interface NLContextualEmbeddingResult (Internal)

- (instancetype)_initWithString:(NSString *)string
                       language:(NLLanguage)language
                   tokenVectors:(NSArray<NSArray<NSNumber *> *> *)tokenVectors
                    tokenRanges:(NSArray<NSValue *> *)tokenRanges;

@end

NS_ASSUME_NONNULL_END
