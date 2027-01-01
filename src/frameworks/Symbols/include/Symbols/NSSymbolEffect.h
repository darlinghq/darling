/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#pragma once

#import <Foundation/NSObject.h>

NS_ASSUME_NONNULL_BEGIN

API_AVAILABLE(macos(14.0))
@interface NSSymbolEffect : NSObject <NSCopying, NSSecureCoding> {
@private
    struct _NSSymbolEffectState *_state;
}
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolContentTransition : NSObject <NSCopying, NSSecureCoding> {
@private
    struct _NSSymbolContentTransitionState *_state;
}
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@end

API_AVAILABLE(macos(15.0))
@interface NSSymbolEffectOptionsRepeatBehavior : NSObject <NSCopying, NSSecureCoding> {
@private
    struct _NSSymbolEffectOptionsRepeatBehaviorState *_state;
}
+ (instancetype)behaviorContinuous;
+ (instancetype)behaviorPeriodic;
+ (instancetype)behaviorPeriodicWithCount:(NSInteger)count;
+ (instancetype)behaviorPeriodicWithCount:(NSInteger)count delay:(double)delay;
+ (instancetype)behaviorPeriodicWithDelay:(double)delay;
+ (instancetype)new NS_UNAVAILABLE;
- (instancetype)init NS_UNAVAILABLE;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolEffectOptions : NSObject <NSCopying, NSSecureCoding> {
@private
    struct _NSSymbolEffectOptionsState *_state;
}
+ (instancetype)new NS_UNAVAILABLE;
+ (instancetype)options;
+ (instancetype)optionsWithNonRepeating;
+ (instancetype)optionsWithRepeatBehavior:(NSSymbolEffectOptionsRepeatBehavior *)behavior API_AVAILABLE(macos(15.0));
+ (instancetype)optionsWithRepeatCount:(NSInteger)count;
+ (instancetype)optionsWithRepeating;
+ (instancetype)optionsWithSpeed:(double)speed;
- (instancetype)init NS_UNAVAILABLE;
- (instancetype)optionsWithNonRepeating;
- (instancetype)optionsWithRepeatBehavior:(NSSymbolEffectOptionsRepeatBehavior *)behavior API_AVAILABLE(macos(15.0));
- (instancetype)optionsWithRepeatCount:(NSInteger)count;
- (instancetype)optionsWithRepeating;
- (instancetype)optionsWithSpeed:(double)speed;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolAppearEffect : NSSymbolEffect
+ (instancetype)appearDownEffect;
+ (instancetype)appearUpEffect;
+ (instancetype)effect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithWholeSymbol;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolAutomaticContentTransition : NSSymbolContentTransition
+ (instancetype)transition;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolBounceEffect : NSSymbolEffect
+ (instancetype)bounceDownEffect;
+ (instancetype)bounceUpEffect;
+ (instancetype)effect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithWholeSymbol;
@end

API_AVAILABLE(macos(15.0))
@interface NSSymbolBreatheEffect : NSSymbolEffect
+ (instancetype)breathePlainEffect;
+ (instancetype)breathePulseEffect;
+ (instancetype)effect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithWholeSymbol;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolDisappearEffect : NSSymbolEffect
+ (instancetype)disappearDownEffect;
+ (instancetype)disappearUpEffect;
+ (instancetype)effect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithWholeSymbol;
@end

API_AVAILABLE(macos(26.0))
@interface NSSymbolDrawOffEffect : NSSymbolEffect
+ (instancetype)effect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithIndividually;
- (instancetype)effectWithNonReversed;
- (instancetype)effectWithReversed;
- (instancetype)effectWithWholeSymbol;
@end

API_AVAILABLE(macos(26.0))
@interface NSSymbolDrawOnEffect : NSSymbolEffect
+ (instancetype)effect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithIndividually;
- (instancetype)effectWithWholeSymbol;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolPulseEffect : NSSymbolEffect
+ (instancetype)effect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithWholeSymbol;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolReplaceContentTransition : NSSymbolContentTransition
+ (instancetype)magicTransitionWithFallback:(NSSymbolReplaceContentTransition *)fallback API_AVAILABLE(macos(15.0));
+ (instancetype)replaceDownUpTransition;
+ (instancetype)replaceOffUpTransition;
+ (instancetype)replaceUpUpTransition;
+ (instancetype)transition;
- (instancetype)transitionWithByLayer;
- (instancetype)transitionWithWholeSymbol;
@end

API_AVAILABLE(macos(15.0))
@interface NSSymbolRotateEffect : NSSymbolEffect
+ (instancetype)effect;
+ (instancetype)rotateClockwiseEffect;
+ (instancetype)rotateCounterClockwiseEffect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithWholeSymbol;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolScaleEffect : NSSymbolEffect
+ (instancetype)effect;
+ (instancetype)scaleDownEffect;
+ (instancetype)scaleUpEffect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithWholeSymbol;
@end

API_AVAILABLE(macos(14.0))
@interface NSSymbolVariableColorEffect : NSSymbolEffect
+ (instancetype)effect;
- (instancetype)effectWithCumulative;
- (instancetype)effectWithDimInactiveLayers;
- (instancetype)effectWithHideInactiveLayers;
- (instancetype)effectWithIterative;
- (instancetype)effectWithNonReversing;
- (instancetype)effectWithReversing;
@end

API_AVAILABLE(macos(15.0))
@interface NSSymbolWiggleEffect : NSSymbolEffect
+ (instancetype)effect;
+ (instancetype)wiggleBackwardEffect;
+ (instancetype)wiggleClockwiseEffect;
+ (instancetype)wiggleCounterClockwiseEffect;
+ (instancetype)wiggleCustomAngleEffect:(double)angle;
+ (instancetype)wiggleDownEffect;
+ (instancetype)wiggleForwardEffect;
+ (instancetype)wiggleLeftEffect;
+ (instancetype)wiggleRightEffect;
+ (instancetype)wiggleUpEffect;
- (instancetype)effectWithByLayer;
- (instancetype)effectWithWholeSymbol;
@end

NS_ASSUME_NONNULL_END
