/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

NS_ASSUME_NONNULL_BEGIN

@class AVAssetVariantAudioAttributes, AVAssetVariantVideoAttributes, AVMediaSelectionOption;

// One of the versions of a stream. Darling does not read the list of a stream yet, so an app never gets one.
API_AVAILABLE(macos(12.0))
@interface AVAssetVariant : NSObject
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@property (nonatomic, readonly) double peakBitRate NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly) double averageBitRate NS_REFINED_FOR_SWIFT;
@property (nonatomic, readonly, nullable) AVAssetVariantVideoAttributes *videoAttributes;
@property (nonatomic, readonly, nullable) AVAssetVariantAudioAttributes *audioAttributes;
@end

API_AVAILABLE(macos(12.0))
@interface AVAssetVariantQualifier : NSObject <NSCopying> {
    id _condition;
}
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)assetVariantQualifierWithPredicate:(NSPredicate *)predicate;
+ (instancetype)assetVariantQualifierWithVariant:(AVAssetVariant *)variant;
+ (NSPredicate *)predicateForChannelCount:(NSInteger)channelCount operatorType:(NSPredicateOperatorType)operatorType;
+ (NSPredicate *)predicateForChannelCount:(NSInteger)channelCount mediaSelectionOption:(nullable AVMediaSelectionOption *)mediaSelectionOption operatorType:(NSPredicateOperatorType)operatorType;
+ (NSPredicate *)predicateForAudioSampleRate:(double)sampleRate operatorType:(NSPredicateOperatorType)operatorType;
+ (NSPredicate *)predicateForAudioSampleRate:(double)sampleRate mediaSelectionOption:(nullable AVMediaSelectionOption *)mediaSelectionOption operatorType:(NSPredicateOperatorType)operatorType;
+ (NSPredicate *)predicateForBinauralAudio:(BOOL)isBinauralAudio;
+ (NSPredicate *)predicateForBinauralAudio:(BOOL)isBinauralAudio mediaSelectionOption:(nullable AVMediaSelectionOption *)mediaSelectionOption;
+ (NSPredicate *)predicateForImmersiveAudio:(BOOL)isImmersiveAudio;
+ (NSPredicate *)predicateForImmersiveAudio:(BOOL)isImmersiveAudio mediaSelectionOption:(nullable AVMediaSelectionOption *)mediaSelectionOption;
+ (NSPredicate *)predicateForDownmixAudio:(BOOL)isDownmixAudio;
+ (NSPredicate *)predicateForDownmixAudio:(BOOL)isDownmixAudio mediaSelectionOption:(nullable AVMediaSelectionOption *)mediaSelectionOption;
+ (NSPredicate *)predicateForPresentationWidth:(CGFloat)width operatorType:(NSPredicateOperatorType)operatorType;
+ (NSPredicate *)predicateForPresentationHeight:(CGFloat)height operatorType:(NSPredicateOperatorType)operatorType;
@end

NS_ASSUME_NONNULL_END
