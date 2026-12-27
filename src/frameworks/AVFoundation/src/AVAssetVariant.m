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

#import <AVFoundation/AVAssetVariant.h>

// Which predicates a qualifier takes, and how the ready-made ones look, was measured with the public API on
// macOS 26.7.3. Test: tests/src/avfoundation_asset_downloads.m

@implementation AVAssetVariant

// Documented: a rate that is not known is negative.
- (double)peakBitRate
{
    return -1;
}

- (double)averageBitRate
{
    return -1;
}

- (AVAssetVariantVideoAttributes *)videoAttributes
{
    return nil;
}

- (AVAssetVariantAudioAttributes *)audioAttributes
{
    return nil;
}

@end

static NSString * const kAudioFunctions[] = {
    @"channelCountForMediaOption:", @"sampleRateForMediaOption:", @"isBinauralMediaOption:", @"isImmersiveMediaOption:", @"isDownmixMediaOption:"
};

static BOOL isVariantKeyPath(NSString *keyPath)
{
    if ([keyPath hasSuffix:@".@count"])
        keyPath = [keyPath substringToIndex:[keyPath length] - 7];
    return [@[ @"peakBitRate", @"averageBitRate", @"videoAttributes", @"audioAttributes", @"audioAttributes.formatIDs",
        @"videoAttributes.videoRange", @"videoAttributes.codecTypes", @"videoAttributes.nominalFrameRate",
        @"videoAttributes.presentationSize", @"videoAttributes.presentationWidth", @"videoAttributes.presentationHeight",
        @"videoAttributes.videoLayoutAttributes", @"videoAttributes.videoLayoutAttributes.stereoViewComponents",
        @"videoAttributes.videoLayoutAttributes.projectionType" ] containsObject:keyPath];
}

static BOOL isSupportedExpression(NSExpression *expression)
{
    switch ([expression expressionType]) {
        case NSConstantValueExpressionType:
        case NSEvaluatedObjectExpressionType:
        case NSAggregateExpressionType:
            return YES;
        case NSKeyPathExpressionType:
            return isVariantKeyPath([expression keyPath]);
        case NSFunctionExpressionType:
            for (size_t i = 0; i < sizeof(kAudioFunctions) / sizeof(*kAudioFunctions); i++)
                if ([[expression function] isEqual:kAudioFunctions[i]])
                    return YES;
            return NO;
        default:
            return NO;
    }
}

static BOOL isSupported(NSPredicate *predicate)
{
    if ([predicate isKindOfClass:[NSCompoundPredicate class]]) {
        for (NSPredicate *part in [(NSCompoundPredicate *)predicate subpredicates])
            if (!isSupported(part))
                return NO;
        return YES;
    }
    if (![predicate isKindOfClass:[NSComparisonPredicate class]])
        return NO;
    NSComparisonPredicate *comparison = (NSComparisonPredicate *)predicate;
    return isSupportedExpression([comparison leftExpression]) && isSupportedExpression([comparison rightExpression]);
}

static NSPredicate *compare(NSExpression *left, NSNumber *value, NSPredicateOperatorType operatorType)
{
    return [NSComparisonPredicate predicateWithLeftExpression:left rightExpression:[NSExpression expressionForConstantValue:value]
        modifier:NSDirectPredicateModifier type:operatorType options:0];
}

// Without an option the predicate asks about the audio selection of the download.
static NSExpression *audio(NSString *function, AVMediaSelectionOption *option)
{
    NSExpression *argument = option ? [NSExpression expressionForConstantValue:option] : [NSExpression expressionForVariable:@"audioMediaSelection"];
    return [NSExpression expressionForFunction:[NSExpression expressionForKeyPath:@"audioAttributes"] selectorName:function arguments:@[ argument ]];
}

@implementation AVAssetVariantQualifier

- (instancetype)_initWithCondition:(id)condition
{
    if ((self = [super init]))
        _condition = [condition retain];
    return self;
}

+ (instancetype)assetVariantQualifierWithPredicate:(NSPredicate *)predicate
{
    if (!predicate)
        [NSException raise:NSInvalidArgumentException format:@"*** +[AVAssetVariantQualifier assetVariantQualifierWithPredicate:] predicate cannot be nil"];
    if (!isSupported(predicate))
        [NSException raise:NSInvalidArgumentException format:@"one of the constituent parts of %@ are not supported by AVAssetVariantQualifier", predicate];
    return [[[self alloc] _initWithCondition:predicate] autorelease];
}

+ (instancetype)assetVariantQualifierWithVariant:(AVAssetVariant *)variant
{
    if (!variant)
        [NSException raise:NSInvalidArgumentException format:@"*** +[AVAssetVariantQualifier assetVariantQualifierWithVariant:] variant cannot be nil"];
    return [[[self alloc] _initWithCondition:variant] autorelease];
}

- (void)dealloc
{
    [_condition release];
    [super dealloc];
}

// As on macOS, a copy is another object, and not an equal one.
- (id)copyWithZone:(NSZone *)zone
{
    return [[[self class] allocWithZone:zone] _initWithCondition:_condition];
}

+ (NSPredicate *)predicateForChannelCount:(NSInteger)channelCount operatorType:(NSPredicateOperatorType)operatorType
{
    return [self predicateForChannelCount:channelCount mediaSelectionOption:nil operatorType:operatorType];
}

+ (NSPredicate *)predicateForChannelCount:(NSInteger)channelCount mediaSelectionOption:(AVMediaSelectionOption *)option operatorType:(NSPredicateOperatorType)operatorType
{
    return compare(audio(@"channelCountForMediaOption:", option), @(channelCount), operatorType);
}

+ (NSPredicate *)predicateForAudioSampleRate:(double)sampleRate operatorType:(NSPredicateOperatorType)operatorType
{
    return [self predicateForAudioSampleRate:sampleRate mediaSelectionOption:nil operatorType:operatorType];
}

+ (NSPredicate *)predicateForAudioSampleRate:(double)sampleRate mediaSelectionOption:(AVMediaSelectionOption *)option operatorType:(NSPredicateOperatorType)operatorType
{
    return compare(audio(@"sampleRateForMediaOption:", option), @(sampleRate), operatorType);
}

+ (NSPredicate *)predicateForBinauralAudio:(BOOL)value
{
    return [self predicateForBinauralAudio:value mediaSelectionOption:nil];
}

+ (NSPredicate *)predicateForBinauralAudio:(BOOL)value mediaSelectionOption:(AVMediaSelectionOption *)option
{
    return compare(audio(@"isBinauralMediaOption:", option), @(value), NSEqualToPredicateOperatorType);
}

+ (NSPredicate *)predicateForImmersiveAudio:(BOOL)value
{
    return [self predicateForImmersiveAudio:value mediaSelectionOption:nil];
}

+ (NSPredicate *)predicateForImmersiveAudio:(BOOL)value mediaSelectionOption:(AVMediaSelectionOption *)option
{
    return compare(audio(@"isImmersiveMediaOption:", option), @(value), NSEqualToPredicateOperatorType);
}

+ (NSPredicate *)predicateForDownmixAudio:(BOOL)value
{
    return [self predicateForDownmixAudio:value mediaSelectionOption:nil];
}

+ (NSPredicate *)predicateForDownmixAudio:(BOOL)value mediaSelectionOption:(AVMediaSelectionOption *)option
{
    return compare(audio(@"isDownmixMediaOption:", option), @(value), NSEqualToPredicateOperatorType);
}

+ (NSPredicate *)predicateForPresentationWidth:(CGFloat)width operatorType:(NSPredicateOperatorType)operatorType
{
    return compare([NSExpression expressionForKeyPath:@"videoAttributes.presentationWidth"], @(width), operatorType);
}

+ (NSPredicate *)predicateForPresentationHeight:(CGFloat)height operatorType:(NSPredicateOperatorType)operatorType
{
    return compare([NSExpression expressionForKeyPath:@"videoAttributes.presentationHeight"], @(height), operatorType);
}

@end
