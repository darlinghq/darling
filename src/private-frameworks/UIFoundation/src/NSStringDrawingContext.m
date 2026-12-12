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

#import <UIFoundation/NSStringDrawingContext.h>
#import <darling-stub-forwarding.h>

// The layout results are written by AppKit's string drawing, which reports
// them through the context.
@interface NSStringDrawingContext ()
@property CGFloat actualScaleFactor;
@property CGFloat actualTrackingAdjustment;
@property NSRect totalBounds;
@property NSInteger numberOfLineFragments;
@property BOOL hasTruncatedRanges;
@end

@implementation NSStringDrawingContext

NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, minimumScaleFactor, _minimumScaleFactor, CGFloat, minimumScaleFactor, setMinimumScaleFactor:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, minimumTrackingAdjustment, _minimumTrackingAdjustment, CGFloat, minimumTrackingAdjustment, setMinimumTrackingAdjustment:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, actualScaleFactor, _actualScaleFactor, CGFloat, actualScaleFactor, setActualScaleFactor:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, actualTrackingAdjustment, _actualTrackingAdjustment, CGFloat, actualTrackingAdjustment, setActualTrackingAdjustment:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, totalBounds, _totalBounds, NSRect, totalBounds, setTotalBounds:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, maximumNumberOfLines, _maximumNumberOfLines, NSInteger, maximumNumberOfLines, setMaximumNumberOfLines:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, wrapsForTruncationMode, _wrapsForTruncationMode, BOOL, wrapsForTruncationMode, setWrapsForTruncationMode:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, wantsNumberOfLineFragments, _wantsNumberOfLineFragments, BOOL, wantsNumberOfLineFragments, setWantsNumberOfLineFragments:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, numberOfLineFragments, _numberOfLineFragments, NSInteger, numberOfLineFragments, setNumberOfLineFragments:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, hasTruncatedRanges, _hasTruncatedRanges, BOOL, hasTruncatedRanges, setHasTruncatedRanges:)

// QUIRK: private NSStringDrawingContext state that SwiftUI sets and reads (baseline offsets, scaled baseline offset and
// line height and their "wants" flags, the layout, its caching flag, the active renderers and the link text attributes
// provider). Stored and returned as set; evidence tier: inference (names and the selector collector of a run of Xcode
// under Darling; the types follow the names). Test: tests/appkit-string-drawing-context-private-state.m
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, wantsBaselineOffset, _wantsBaselineOffset, BOOL, wantsBaselineOffset, setWantsBaselineOffset:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, baselineOffset, _baselineOffset, CGFloat, baselineOffset, setBaselineOffset:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, firstBaselineOffset, _firstBaselineOffset, CGFloat, firstBaselineOffset, setFirstBaselineOffset:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, wantsScaledBaselineOffset, _wantsScaledBaselineOffset, BOOL, wantsScaledBaselineOffset, setWantsScaledBaselineOffset:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, scaledBaselineOffset, _scaledBaselineOffset, CGFloat, scaledBaselineOffset, setScaledBaselineOffset:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, wantsScaledLineHeight, _wantsScaledLineHeight, BOOL, wantsScaledLineHeight, setWantsScaledLineHeight:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, scaledLineHeight, _scaledLineHeight, CGFloat, scaledLineHeight, setScaledLineHeight:)
NS_EXTRA_SYNTHESIZE_ASSIGN(NSStringDrawingContext, cachesLayout, _cachesLayout, BOOL, cachesLayout, setCachesLayout:)
NS_EXTRA_SYNTHESIZE_RETAIN(NSStringDrawingContext, layout, _layout, id, layout, setLayout:)
NS_EXTRA_SYNTHESIZE_RETAIN(NSStringDrawingContext, activeRenderers, _activeRenderers, id, activeRenderers, setActiveRenderers:)
NS_EXTRA_SYNTHESIZE_COPY(NSStringDrawingContext, linkTextAttributesProvider, _linkTextAttributesProvider, id, linkTextAttributesProvider, setLinkTextAttributesProvider:)

- (void)dealloc
{
    if (NS_EXTRA_ALLOCATED(NSStringDrawingContext, self)) {
        [NS_EXTRA(NSStringDrawingContext, self)->_layout release];
        [NS_EXTRA(NSStringDrawingContext, self)->_activeRenderers release];
        [NS_EXTRA(NSStringDrawingContext, self)->_linkTextAttributesProvider release];
    }
    NS_EXTRA_FREE(NSStringDrawingContext, self);
    [super dealloc];
}

// Scaling and tracking adjustment are never applied by our string drawing, so
// the actual factors keep their identity values.
- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        NS_EXTRA(NSStringDrawingContext, self)->_actualScaleFactor = 1.0;
    }
    return self;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end
