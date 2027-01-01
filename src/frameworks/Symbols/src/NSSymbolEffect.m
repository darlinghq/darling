/*
 * Copyright (C) 2027 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#import <Symbols/NSSymbolEffect.h>
#import <Foundation/NSCoder.h>
#import <Foundation/NSValue.h>
#include <stdlib.h>

// The values have no accessors, and as on macOS 27.3 two of them are never equal. What this AppKit does with an effect depends
// on its class only; the rest is kept and archived under keys of our own.

// Each family keeps its variant and modifiers independently so a modifier
// changes one choice while preserving the previous choices.
enum {
    SymbolLayerMask = 3,
    SymbolByLayer = 1,
    SymbolWhole = 2,
    SymbolIndividually = 3,
    SymbolIterative = 4,
    SymbolCumulative = 8,
    SymbolDimInactive = 16,
    SymbolHideInactive = 32,
    SymbolNonReversing = 64,
    SymbolReversing = 128,
};

struct _NSSymbolEffectState {
    NSInteger variant;
    NSUInteger modifiers;
    NSNumber *angle;
};

@interface NSSymbolEffect ()
- (instancetype)_initWithVariant:(NSInteger)variant modifiers:(NSUInteger)modifiers angle:(NSNumber *)angle;
- (instancetype)_withModifiers:(NSUInteger)modifiers replacing:(NSUInteger)mask;
@end

@implementation NSSymbolEffect

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)_initWithVariant:(NSInteger)variant modifiers:(NSUInteger)modifiers angle:(NSNumber *)angle
{
    self = [super init];
    if (self != nil)
    {
        _state = calloc(1, sizeof(*_state));
        if (_state == NULL)
        {
            [self release];
            return nil;
        }
        _state->variant = variant;
        _state->modifiers = modifiers;
        _state->angle = [angle copy];
    }
    return self;
}

- (instancetype)init
{
    return [self _initWithVariant:0 modifiers:0 angle:nil];
}

+ (instancetype)new
{
    return [[self alloc] _initWithVariant:0 modifiers:0 angle:nil];
}

- (void)dealloc
{
    if (_state != NULL)
    {
        [_state->angle release];
        free(_state);
    }
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeInteger:_state->variant forKey:@"variant"];
    [coder encodeInteger:_state->modifiers forKey:@"modifiers"];
    [coder encodeObject:_state->angle forKey:@"angle"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [self _initWithVariant:[coder decodeIntegerForKey:@"variant"] modifiers:[coder decodeIntegerForKey:@"modifiers"] angle:[coder decodeObjectOfClass:[NSNumber class] forKey:@"angle"]];
}

- (instancetype)_withModifiers:(NSUInteger)modifiers replacing:(NSUInteger)mask
{
    return [[[[self class] alloc] _initWithVariant:_state->variant modifiers:((_state->modifiers & ~mask) | modifiers) angle:_state->angle] autorelease];
}

@end

struct _NSSymbolContentTransitionState {
    NSInteger variant;
    NSUInteger modifiers;
    id fallback;
};

@interface NSSymbolContentTransition ()
- (instancetype)_initWithVariant:(NSInteger)variant modifiers:(NSUInteger)modifiers fallback:(NSSymbolContentTransition *)fallback;
- (instancetype)_withModifiers:(NSUInteger)modifiers replacing:(NSUInteger)mask;
@end

@implementation NSSymbolContentTransition

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)_initWithVariant:(NSInteger)variant modifiers:(NSUInteger)modifiers fallback:(NSSymbolContentTransition *)fallback
{
    self = [super init];
    if (self != nil)
    {
        _state = calloc(1, sizeof(*_state));
        if (_state == NULL)
        {
            [self release];
            return nil;
        }
        _state->variant = variant;
        _state->modifiers = modifiers;
        _state->fallback = [fallback copy];
    }
    return self;
}

- (instancetype)init
{
    return [self _initWithVariant:0 modifiers:0 fallback:nil];
}

+ (instancetype)new
{
    return [[self alloc] _initWithVariant:0 modifiers:0 fallback:nil];
}

- (void)dealloc
{
    if (_state != NULL)
    {
        [_state->fallback release];
        free(_state);
    }
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeInteger:_state->variant forKey:@"variant"];
    [coder encodeInteger:_state->modifiers forKey:@"modifiers"];
    [coder encodeObject:_state->fallback forKey:@"fallback"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [self _initWithVariant:[coder decodeIntegerForKey:@"variant"] modifiers:[coder decodeIntegerForKey:@"modifiers"] fallback:[coder decodeObjectOfClass:[NSSymbolContentTransition class] forKey:@"fallback"]];
}

- (instancetype)_withModifiers:(NSUInteger)modifiers replacing:(NSUInteger)mask
{
    return [[[[self class] alloc] _initWithVariant:_state->variant modifiers:((_state->modifiers & ~mask) | modifiers) fallback:_state->fallback] autorelease];
}

@end

struct _NSSymbolEffectOptionsRepeatBehaviorState {
    NSInteger mode;
    NSInteger count;
    NSNumber *delay;
};

@interface NSSymbolEffectOptionsRepeatBehavior ()
- (instancetype)_initWithMode:(NSInteger)mode count:(NSInteger)count delay:(NSNumber *)delay;
@end

@implementation NSSymbolEffectOptionsRepeatBehavior

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)_initWithMode:(NSInteger)mode count:(NSInteger)count delay:(NSNumber *)delay
{
    self = [super init];
    if (self != nil)
    {
        _state = calloc(1, sizeof(*_state));
        if (_state == NULL)
        {
            [self release];
            return nil;
        }
        _state->mode = mode;
        _state->count = count;
        _state->delay = [delay copy];
    }
    return self;
}

- (instancetype)init
{
    return [self _initWithMode:0 count:0 delay:nil];
}

+ (instancetype)new
{
    return [[self alloc] _initWithMode:0 count:0 delay:nil];
}

- (void)dealloc
{
    if (_state != NULL)
    {
        [_state->delay release];
        free(_state);
    }
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeInteger:_state->mode forKey:@"mode"];
    [coder encodeInteger:_state->count forKey:@"count"];
    [coder encodeObject:_state->delay forKey:@"delay"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    return [self _initWithMode:[coder decodeIntegerForKey:@"mode"] count:[coder decodeIntegerForKey:@"count"] delay:[coder decodeObjectOfClass:[NSNumber class] forKey:@"delay"]];
}

+ (instancetype)behaviorContinuous
{
    return [[[self alloc] _initWithMode:1 count:0 delay:nil] autorelease];
}

+ (instancetype)behaviorPeriodic
{
    return [[[self alloc] _initWithMode:2 count:0 delay:nil] autorelease];
}

+ (instancetype)behaviorPeriodicWithCount:(NSInteger)count
{
    return [[[self alloc] _initWithMode:3 count:count delay:nil] autorelease];
}

+ (instancetype)behaviorPeriodicWithCount:(NSInteger)count delay:(double)delay
{
    return [[[self alloc] _initWithMode:3 count:count delay:[NSNumber numberWithDouble:delay]] autorelease];
}

+ (instancetype)behaviorPeriodicWithDelay:(double)delay
{
    return [[[self alloc] _initWithMode:2 count:0 delay:[NSNumber numberWithDouble:delay]] autorelease];
}

@end

struct _NSSymbolEffectOptionsState {
    NSInteger repeatMode;
    NSInteger count;
    NSNumber *speed;
    id behavior;
};

@interface NSSymbolEffectOptions ()
- (instancetype)_initWithRepeatMode:(NSInteger)repeatMode count:(NSInteger)count speed:(NSNumber *)speed behavior:(id)behavior;
@end

@implementation NSSymbolEffectOptions

+ (BOOL)supportsSecureCoding
{
    return YES;
}

- (instancetype)_initWithRepeatMode:(NSInteger)repeatMode count:(NSInteger)count speed:(NSNumber *)speed behavior:(id)behavior
{
    self = [super init];
    if (self != nil)
    {
        _state = calloc(1, sizeof(*_state));
        if (_state == NULL)
        {
            [self release];
            return nil;
        }
        _state->repeatMode = repeatMode;
        _state->count = count;
        _state->speed = [speed copy];
        _state->behavior = [behavior copy];
    }
    return self;
}

- (instancetype)init
{
    return [self _initWithRepeatMode:0 count:0 speed:nil behavior:nil];
}

+ (instancetype)new
{
    return [[self alloc] _initWithRepeatMode:0 count:0 speed:nil behavior:nil];
}

- (void)dealloc
{
    if (_state != NULL)
    {
        [_state->speed release];
        [_state->behavior release];
        free(_state);
    }
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    return [self retain];
}

- (void)encodeWithCoder:(NSCoder *)coder
{
    [coder encodeInteger:_state->repeatMode forKey:@"repeatMode"];
    [coder encodeInteger:_state->count forKey:@"count"];
    [coder encodeObject:_state->speed forKey:@"speed"];
    [coder encodeObject:_state->behavior forKey:@"behavior"];
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
    id behavior = nil;
    if (@available(macOS 15.0, *))
        behavior = [coder decodeObjectOfClass:[NSSymbolEffectOptionsRepeatBehavior class] forKey:@"behavior"];
    return [self _initWithRepeatMode:[coder decodeIntegerForKey:@"repeatMode"] count:[coder decodeIntegerForKey:@"count"] speed:[coder decodeObjectOfClass:[NSNumber class] forKey:@"speed"] behavior:behavior];
}

+ (instancetype)options
{
    return [[[self alloc] _initWithRepeatMode:0 count:0 speed:nil behavior:nil] autorelease];
}

+ (instancetype)optionsWithNonRepeating
{
    return [[[self alloc] _initWithRepeatMode:1 count:0 speed:nil behavior:nil] autorelease];
}

+ (instancetype)optionsWithRepeatBehavior:(NSSymbolEffectOptionsRepeatBehavior *)behavior
{
    return [[[self alloc] _initWithRepeatMode:4 count:0 speed:nil behavior:behavior] autorelease];
}

+ (instancetype)optionsWithRepeatCount:(NSInteger)count
{
    return [[[self alloc] _initWithRepeatMode:3 count:count speed:nil behavior:nil] autorelease];
}

+ (instancetype)optionsWithRepeating
{
    return [[[self alloc] _initWithRepeatMode:2 count:0 speed:nil behavior:nil] autorelease];
}

+ (instancetype)optionsWithSpeed:(double)speed
{
    return [[[self alloc] _initWithRepeatMode:0 count:0 speed:[NSNumber numberWithDouble:speed] behavior:nil] autorelease];
}

- (instancetype)optionsWithNonRepeating
{
    return [[[[self class] alloc] _initWithRepeatMode:1 count:0 speed:_state->speed behavior:nil] autorelease];
}

- (instancetype)optionsWithRepeatBehavior:(NSSymbolEffectOptionsRepeatBehavior *)behavior
{
    return [[[[self class] alloc] _initWithRepeatMode:4 count:0 speed:_state->speed behavior:behavior] autorelease];
}

- (instancetype)optionsWithRepeatCount:(NSInteger)count
{
    return [[[[self class] alloc] _initWithRepeatMode:3 count:count speed:_state->speed behavior:nil] autorelease];
}

- (instancetype)optionsWithRepeating
{
    return [[[[self class] alloc] _initWithRepeatMode:2 count:0 speed:_state->speed behavior:nil] autorelease];
}

- (instancetype)optionsWithSpeed:(double)speed
{
    return [[[[self class] alloc] _initWithRepeatMode:_state->repeatMode count:_state->count speed:[NSNumber numberWithDouble:speed] behavior:_state->behavior] autorelease];
}

@end

#define EFFECT_FACTORY(method, variant) \
    + (instancetype)method { return [[[self alloc] _initWithVariant:variant modifiers:0 angle:nil] autorelease]; }

#define TRANSITION_FACTORY(method, variant) \
    + (instancetype)method { return [[[self alloc] _initWithVariant:variant modifiers:0 fallback:nil] autorelease]; }

#define SYMBOL_MODIFIER(method, modifier, mask) \
    - (instancetype)method { return [self _withModifiers:modifier replacing:mask]; }

@implementation NSSymbolAppearEffect

EFFECT_FACTORY(appearDownEffect, 1)
EFFECT_FACTORY(appearUpEffect, 2)
EFFECT_FACTORY(effect, 0)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolAutomaticContentTransition

TRANSITION_FACTORY(transition, 0)

@end

@implementation NSSymbolBounceEffect

EFFECT_FACTORY(bounceDownEffect, 1)
EFFECT_FACTORY(bounceUpEffect, 2)
EFFECT_FACTORY(effect, 0)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolBreatheEffect

EFFECT_FACTORY(breathePlainEffect, 1)
EFFECT_FACTORY(breathePulseEffect, 2)
EFFECT_FACTORY(effect, 0)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolDisappearEffect

EFFECT_FACTORY(disappearDownEffect, 1)
EFFECT_FACTORY(disappearUpEffect, 2)
EFFECT_FACTORY(effect, 0)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolDrawOffEffect

EFFECT_FACTORY(effect, 0)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithIndividually, SymbolIndividually, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithNonReversed, SymbolNonReversing, SymbolNonReversing | SymbolReversing)
SYMBOL_MODIFIER(effectWithReversed, SymbolReversing, SymbolNonReversing | SymbolReversing)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolDrawOnEffect

EFFECT_FACTORY(effect, 0)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithIndividually, SymbolIndividually, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolPulseEffect

EFFECT_FACTORY(effect, 0)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolReplaceContentTransition


+ (instancetype)magicTransitionWithFallback:(NSSymbolReplaceContentTransition *)fallback
{
    return [[[self alloc] _initWithVariant:32 modifiers:0 fallback:fallback] autorelease];
}

TRANSITION_FACTORY(replaceDownUpTransition, 1)
TRANSITION_FACTORY(replaceOffUpTransition, 2)
TRANSITION_FACTORY(replaceUpUpTransition, 3)
TRANSITION_FACTORY(transition, 0)
SYMBOL_MODIFIER(transitionWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(transitionWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolRotateEffect

EFFECT_FACTORY(effect, 0)
EFFECT_FACTORY(rotateClockwiseEffect, 1)
EFFECT_FACTORY(rotateCounterClockwiseEffect, 2)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolScaleEffect

EFFECT_FACTORY(effect, 0)
EFFECT_FACTORY(scaleDownEffect, 1)
EFFECT_FACTORY(scaleUpEffect, 2)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end

@implementation NSSymbolVariableColorEffect

EFFECT_FACTORY(effect, 0)
SYMBOL_MODIFIER(effectWithCumulative, SymbolCumulative, SymbolIterative | SymbolCumulative)
SYMBOL_MODIFIER(effectWithDimInactiveLayers, SymbolDimInactive, SymbolDimInactive | SymbolHideInactive)
SYMBOL_MODIFIER(effectWithHideInactiveLayers, SymbolHideInactive, SymbolDimInactive | SymbolHideInactive)
SYMBOL_MODIFIER(effectWithIterative, SymbolIterative, SymbolIterative | SymbolCumulative)
SYMBOL_MODIFIER(effectWithNonReversing, SymbolNonReversing, SymbolNonReversing | SymbolReversing)
SYMBOL_MODIFIER(effectWithReversing, SymbolReversing, SymbolNonReversing | SymbolReversing)

@end

@implementation NSSymbolWiggleEffect

EFFECT_FACTORY(effect, 0)
EFFECT_FACTORY(wiggleBackwardEffect, 1)
EFFECT_FACTORY(wiggleClockwiseEffect, 2)
EFFECT_FACTORY(wiggleCounterClockwiseEffect, 3)

+ (instancetype)wiggleCustomAngleEffect:(double)angle
{
    return [[[self alloc] _initWithVariant:32 modifiers:0 angle:[NSNumber numberWithDouble:angle]] autorelease];
}

EFFECT_FACTORY(wiggleDownEffect, 4)
EFFECT_FACTORY(wiggleForwardEffect, 5)
EFFECT_FACTORY(wiggleLeftEffect, 6)
EFFECT_FACTORY(wiggleRightEffect, 7)
EFFECT_FACTORY(wiggleUpEffect, 8)
SYMBOL_MODIFIER(effectWithByLayer, SymbolByLayer, SymbolLayerMask)
SYMBOL_MODIFIER(effectWithWholeSymbol, SymbolWhole, SymbolLayerMask)

@end
