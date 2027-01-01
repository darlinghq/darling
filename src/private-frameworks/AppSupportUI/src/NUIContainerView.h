// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

// The framework has no public header. The same source is built for AppKit and, in /System/iOSSupport, for UIKit.
#if NUI_UIKIT
#import <UIKit/UIKit.h>
#define NUIPlatformView UIView
#define NUIEdgeInsets UIEdgeInsets
#else
#import <AppKit/AppKit.h>
#define NUIPlatformView NSView
#define NUIEdgeInsets NSEdgeInsets
#endif

#define EXPORT __attribute__((visibility("default")))
#define SETTER(name, type, ivar) - (void)name:(type)value { ivar = value; [self _arrangementDidChange]; }

// The visibility has to be here: clang ignores it at the implementation.
EXPORT
@interface NUIContainerView : NUIPlatformView
@property (nonatomic, copy) NSArray<NUIPlatformView *> *arrangedSubviews;
@property (nonatomic, getter=isLayoutMarginsRelativeArrangement) BOOL layoutMarginsRelativeArrangement;
@property (nonatomic, getter=isBaselineRelativeArrangement) BOOL baselineRelativeArrangement;
#if !NUI_UIKIT
@property (nonatomic) NSEdgeInsets layoutMargins;
#endif

- (instancetype)initWithArrangedSubviews:(NSArray<NUIPlatformView *> *)views;
- (void)addArrangedSubview:(NUIPlatformView *)view;
- (void)insertArrangedSubview:(NUIPlatformView *)view atIndex:(NSInteger)index;
- (void)removeArrangedSubview:(NUIPlatformView *)view;

// Axis 0 is horizontal, 1 vertical. NUIAlignmentDefault leaves it to the container.
- (void)setAlignment:(NSInteger)alignment forView:(NUIPlatformView *)view inAxis:(NSInteger)axis;
- (NSInteger)alignmentForView:(NUIPlatformView *)view inAxis:(NSInteger)axis;

// Subclasses implement these two.
- (CGSize)calculateArrangedSizeFittingSize:(CGSize)size;
- (void)layoutArrangedSubviewsInBounds:(CGRect)bounds;
@end

@interface NUIContainerView (Private)
- (NSArray<NUIPlatformView *> *)_visibleArrangedSubviews;
- (void)_arrangementDidChange;
// Gives VIEW the frame, on whole pixels.
- (void)_place:(NUIPlatformView *)view in:(CGRect)frame;
@end

// The size that a view wants, 0 where it wants none.
CGSize NUIOwnSize(NUIPlatformView *view);
// The height that a view of the size OWN wants in LIMIT: text that has to wrap gets higher.
CGFloat NUIHeightIn(NUIPlatformView *view, CGSize own, CGSize limit);

// The values of UIStackViewAlignment, for both directions. 2 and 5 are the baselines, which count as the edges here.
enum { NUIAlignmentDefault = -1, NUIAlignmentFill, NUIAlignmentLeading, NUIAlignmentFirst, NUIAlignmentCenter, NUIAlignmentTrailing, NUIAlignmentLast };
CGFloat NUIAlign(NSInteger alignment, CGFloat own, CGFloat length, CGFloat *origin);
