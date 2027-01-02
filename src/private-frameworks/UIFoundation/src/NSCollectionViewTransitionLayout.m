/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <UIFoundation/NSCollectionViewTransitionLayout.h>
#import <AppKit/NSCollectionViewLayoutAttributes.h>
#import "NSCollectionViewLayoutPrivate.h"
#import "NSCollectionViewTransitionGeometry.h"

@implementation NSCollectionViewTransitionLayout

@synthesize currentLayout = _currentLayout;
@synthesize nextLayout = _nextLayout;
@synthesize transitionProgress = _transitionProgress;

- (instancetype) initWithCurrentLayout: (NSCollectionViewLayout *) current
                            nextLayout: (NSCollectionViewLayout *) next {
    if ((self = [super init])) {
        _currentLayout = [current retain];
        _nextLayout = [next retain];
    }
    return self;
}

- (instancetype) initWithCoder: (NSCoder *) coder {
    if ((self = [super initWithCoder: coder]) && [coder allowsKeyedCoding]) {
        _currentLayout = [[coder decodeObjectForKey: @"NSCurrentLayout"] retain];
        _nextLayout = [[coder decodeObjectForKey: @"NSNextLayout"] retain];
        _animatedValues = [[coder decodeObjectForKey: @"NSAnimatedValues"] mutableCopy];
        _transitionProgress = [coder decodeDoubleForKey: @"NSTransitionProgress"];
    }
    return self;
}

- (void) encodeWithCoder: (NSCoder *) coder {
    [super encodeWithCoder: coder];
    if ([coder allowsKeyedCoding]) {
        // GUESS: the names of these keys
        [coder encodeObject: _currentLayout forKey: @"NSCurrentLayout"];
        [coder encodeObject: _nextLayout forKey: @"NSNextLayout"];
        [coder encodeObject: _animatedValues forKey: @"NSAnimatedValues"];
        [coder encodeDouble: _transitionProgress forKey: @"NSTransitionProgress"];
    }
}

- (void) dealloc {
    [_currentLayout release];
    [_nextLayout release];
    [_animatedValues release];
    [super dealloc];
}

- (void) setTransitionProgress: (CGFloat) progress {
    _transitionProgress = progress;
    [self invalidateLayout];
}

- (void) updateValue: (CGFloat) value forAnimatedKey: (NSString *) key {
    if (key == nil)
        return;
    if (_animatedValues == nil)
        _animatedValues = [NSMutableDictionary new];
    [_animatedValues setObject: [NSNumber numberWithDouble: value] forKey: key];
}

// The documentation says the value set last. macOS 10.14.4, 26.7.3 and 27.3 answer 0 (black-box observation).
- (CGFloat) valueForAnimatedKey: (NSString *) key {
    return [[_animatedValues objectForKey: key] doubleValue];
}

- (void) _setCollectionView: (NSCollectionView *) view {
    [super _setCollectionView: view];
    [_currentLayout _setCollectionView: view];
    [_nextLayout _setCollectionView: view];
}

- (void) prepareLayout {
    [_currentLayout prepareLayout];
    [_nextLayout prepareLayout];
}

- (BOOL) shouldInvalidateLayoutForBoundsChange: (NSRect) newBounds {
    return [_currentLayout shouldInvalidateLayoutForBoundsChange: newBounds] ||
        [_nextLayout shouldInvalidateLayoutForBoundsChange: newBounds];
}

- (NSSize) collectionViewContentSize {
    NSSize start = _currentLayout == nil ? NSZeroSize : [_currentLayout collectionViewContentSize];
    NSSize end = _nextLayout == nil ? NSZeroSize : [_nextLayout collectionViewContentSize];
    return NSMakeSize(NSCollectionInterpolate(start.width, end.width, _transitionProgress),
                      NSCollectionInterpolate(start.height, end.height, _transitionProgress));
}

- (NSCollectionViewLayoutAttributes *) _blendFrom: (NSCollectionViewLayoutAttributes *) start
                                               to: (NSCollectionViewLayoutAttributes *) end {
    if (start == nil && end == nil)
        return nil;
    NSCollectionViewLayoutAttributes *result = [[(start ?: end) copy] autorelease];
    NSRect a = [(start ?: end) frame];
    NSRect b = [(end ?: start) frame];
    CGFloat p = _transitionProgress;
    NSCollectionTransitionRect from = {NSMinX(a), NSMinY(a), NSWidth(a), NSHeight(a)};
    NSCollectionTransitionRect to = {NSMinX(b), NSMinY(b), NSWidth(b), NSHeight(b)};
    NSCollectionTransitionRect frame = NSCollectionInterpolateRect(from, to, p);
    [result setFrame: NSMakeRect(frame.x, frame.y, frame.width, frame.height)];
    [result setAlpha: NSCollectionInterpolate([start alpha], [end alpha], p)];
    if (end != nil && (start == nil || p >= 0.5)) {
        [result setZIndex: [end zIndex]];
        [result setHidden: [end isHidden]];
    }
    return result;
}

- (NSCollectionViewLayoutAttributes *) layoutAttributesForItemAtIndexPath: (NSIndexPath *) path {
    return [self _blendFrom: [_currentLayout layoutAttributesForItemAtIndexPath: path]
                         to: [_nextLayout layoutAttributesForItemAtIndexPath: path]];
}

- (NSCollectionViewLayoutAttributes *) layoutAttributesForSupplementaryViewOfKind: (NSCollectionViewSupplementaryElementKind) kind
                                                                      atIndexPath: (NSIndexPath *) path {
    return [self _blendFrom: [_currentLayout layoutAttributesForSupplementaryViewOfKind: kind atIndexPath: path]
                         to: [_nextLayout layoutAttributesForSupplementaryViewOfKind: kind atIndexPath: path]];
}

- (NSCollectionViewLayoutAttributes *) layoutAttributesForDecorationViewOfKind: (NSCollectionViewDecorationElementKind) kind
                                                                   atIndexPath: (NSIndexPath *) path {
    return [self _blendFrom: [_currentLayout layoutAttributesForDecorationViewOfKind: kind atIndexPath: path]
                         to: [_nextLayout layoutAttributesForDecorationViewOfKind: kind atIndexPath: path]];
}

- (NSArray *) layoutAttributesForElementsInRect: (NSRect) rect {
    // An interpolated element may cross the query even when both endpoint
    // frames are outside it. Use both content extents to find candidates.
    NSSize startSize = _currentLayout == nil ? NSZeroSize : [_currentLayout collectionViewContentSize];
    NSSize endSize = _nextLayout == nil ? NSZeroSize : [_nextLayout collectionViewContentSize];
    NSRect extent = NSUnionRect(rect, NSMakeRect(0, 0, MAX(startSize.width, endSize.width), MAX(startSize.height, endSize.height)));
    NSArray *start = [_currentLayout layoutAttributesForElementsInRect: extent] ?: [NSArray array];
    NSArray *end = [_nextLayout layoutAttributesForElementsInRect: extent] ?: [NSArray array];
    NSMutableSet *seen = [NSMutableSet set];
    NSMutableArray *result = [NSMutableArray array];
    for (NSCollectionViewLayoutAttributes *candidate in [start arrayByAddingObjectsFromArray: end]) {
        NSIndexPath *path = [candidate indexPath];
        NSString *kind = [candidate representedElementKind];
        NSCollectionElementCategory category = [candidate representedElementCategory];
        if (path == nil)
            continue;
        NSArray *key = [NSArray arrayWithObjects: path, [NSNumber numberWithInteger: category], kind, nil];
        if ([seen containsObject: key])
            continue;
        [seen addObject: key];
        NSCollectionViewLayoutAttributes *attributes = nil;
        switch (category) {
            case NSCollectionElementCategoryItem:
                attributes = [self layoutAttributesForItemAtIndexPath: path];
                break;
            case NSCollectionElementCategorySupplementaryView:
                attributes = [self layoutAttributesForSupplementaryViewOfKind: kind atIndexPath: path];
                break;
            case NSCollectionElementCategoryDecorationView:
                attributes = [self layoutAttributesForDecorationViewOfKind: kind atIndexPath: path];
                break;
            case NSCollectionElementCategoryInterItemGap:
                break;
        }
        if (attributes != nil && NSIntersectsRect(rect, [attributes frame]))
            [result addObject: attributes];
    }
    return result;
}

@end
