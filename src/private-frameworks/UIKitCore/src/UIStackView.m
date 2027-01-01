/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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
#import "UIKitLayoutPrivate.h"
#import "NSLayoutConstraintInternal.h"
#import "UIKitNibCoding.h"

/* The priorities of the stack view's own optional constraints, below the fitting size
 * priority: views without an intrinsic size after the first are empty, and the stack
 * shrinks to its content across the axis. */
static const UILayoutPriority keepSizePriority = 49;
static const UILayoutPriority shrinkPriority = 25;
static const UILayoutPriority tieBreak = 0.01;
static const NSUInteger maximumRank = 90; // ranks times tieBreak stay below one priority

static BOOL hasTextBaseline(UIView *view)
{
	if ([view isKindOfClass:[UIStackView class]]) {
		for (UIView *arranged in [(UIStackView *)view arrangedSubviews])
			if (hasTextBaseline(arranged))
				return YES;
		return NO;
	}
	return [view isKindOfClass:[UILabel class]] || [view isKindOfClass:[UITextField class]]
	        || [view isKindOfClass:[UITextView class]] || [view isKindOfClass:[UIButton class]];
}

@implementation UIStackView {
	NSMutableArray<UIView *> *_arrangedSubviews;
	UILayoutConstraintAxis _axis;
	UIStackViewDistribution _distribution;
	UIStackViewAlignment _alignment;
	CGFloat _spacing;
	BOOL _marginsRelative;
	BOOL _baselineRelative;
	/* The constraints and spacer guides made for the arrangement in _signature. */
	NSArray<NSLayoutConstraint *> *_arrangement;
	NSArray<UILayoutGuide *> *_spacers;
	NSString *_signature;
	/* The margins in it. */
	UIEdgeInsets _arrangementInsets;
}

/* A stack sizes itself from its arranged views, constraints of its own or not. */
- (BOOL)_holdsConstraints { return YES; }

- (instancetype)initWithFrame:(CGRect)frame
{
	if ((self = [super initWithFrame:frame]))
		[self _commonStackInit];
	return self;
}

- (instancetype)initWithCoder:(NSCoder *)coder
{
	if ((self = [super initWithCoder:coder]))
		[self _commonStackInit];
	if (self != nil)
		UINibDecodeStackView(self, coder);
	return self;
}

- (void)_commonStackInit
{
	_arrangedSubviews = [[NSMutableArray alloc] init];
	_UIViewSetUsesConstraints();
}

- (instancetype)initWithArrangedSubviews:(NSArray<UIView *> *)views
{
	if ((self = [self initWithFrame:CGRectZero]))
		for (UIView *view in views)
			[self addArrangedSubview:view];
	return self;
}

- (void)dealloc
{
	for (NSLayoutConstraint *constraint in _arrangement)
		[constraint _detachFromOwner:self];
}

- (void)_arrangementChanged
{
	_UIViewLayoutInputsDidChange(self);
	[self setNeedsLayout];
	[[self superview] setNeedsLayout];
}

- (NSArray<UIView *> *)arrangedSubviews { return [_arrangedSubviews copy]; }

- (void)addArrangedSubview:(UIView *)view
{
	[self insertArrangedSubview:view atIndex:[_arrangedSubviews count]];
}

/* An arranged subview is also a subview, and laid out with constraints. */
- (void)insertArrangedSubview:(UIView *)view atIndex:(NSUInteger)index
{
	if (view == nil)
		return;
	[_arrangedSubviews removeObjectIdenticalTo:view];
	[_arrangedSubviews insertObject:view atIndex:MIN(index, [_arrangedSubviews count])];
	_UIViewLayoutListsDidChange(view); /* a stack view is arranged otherwise inside of another one */
	[view setTranslatesAutoresizingMaskIntoConstraints:NO];
	if ([view superview] != self)
		[self addSubview:view];
	[self _arrangementChanged];
}

/* Removing an arranged subview leaves it a subview. */
- (void)removeArrangedSubview:(UIView *)view
{
	[_arrangedSubviews removeObjectIdenticalTo:view];
	if (view != nil)
		_UIViewLayoutListsDidChange(view);
	[self _arrangementChanged];
}

- (void)willRemoveSubview:(UIView *)subview
{
	[super willRemoveSubview:subview];
	[_arrangedSubviews removeObjectIdenticalTo:subview];
	[self _arrangementChanged];
}

/* The distance between two neighbours, between their baselines in a stack that is arranged by them. */
- (CGFloat)_spacingFrom:(UIView *)before to:(UIView *)view
{
	CGFloat spacing = [self customSpacingAfterView:before];
	if (spacing == UIStackViewSpacingUseDefault)
		spacing = _spacing;
	/* As the stack's own spacing the default is none (observed on macOS 26.7.3). */
	if (spacing == UIStackViewSpacingUseDefault)
		return 0;
	if (spacing != UIStackViewSpacingUseSystem)
		return spacing;
	BOOL baselines = _baselineRelative && _axis == UILayoutConstraintAxisVertical;
	NSLayoutYAxisAnchor *above = baselines ? [before lastBaselineAnchor] : [before bottomAnchor];
	NSLayoutYAxisAnchor *below = baselines ? [view firstBaselineAnchor] : [view topAnchor];
	return [[below constraintEqualToSystemSpacingBelowAnchor:above multiplier:1] constant];
}

/* QUIRK: a horizontal stack has the first baseline of its first view where the alignment puts the views' tops
 * on one line, and the last baseline of its last view where it does so with the bottoms; else that of the
 * highest view.  Documented is the highest view for all.  Evidence: black-box observation on macOS 26.7.3
 * (Mac Catalyst, tier 2).  Test: tests/src/uikit_baselines.m */
- (UIView *)_viewForBaseline:(BOOL)last
{
	BOOL lined = _axis == UILayoutConstraintAxisVertical || _alignment == UIStackViewAlignmentFill;
	if (last)
		lined |= _alignment == UIStackViewAlignmentBottom || _alignment == UIStackViewAlignmentLastBaseline;
	else
		lined |= _alignment == UIStackViewAlignmentTop || _alignment == UIStackViewAlignmentFirstBaseline;
	UIView *found = nil;
	CGFloat height = 0;
	for (UIView *view in [self arrangedSubviews]) {
		if ([view isHidden])
			continue;
		CGFloat own = lined ? 0 : [view intrinsicContentSize].height;
		if (found == nil || (lined ? last : own > height)) {
			found = view;
			height = own;
		}
	}
	return found;
}

- (UIView *)viewForFirstBaselineLayout
{
	UIView *view = [self _viewForBaseline:NO];
	return view != nil ? [view viewForFirstBaselineLayout] : self;
}

- (UIView *)viewForLastBaselineLayout
{
	UIView *view = [self _viewForBaseline:YES];
	return view != nil ? [view viewForLastBaselineLayout] : self;
}

/* Setting what the stack view has already asks for no layout, as on macOS 27.3 (Mac Catalyst). */
- (UILayoutConstraintAxis)axis { return _axis; }
- (void)setAxis:(UILayoutConstraintAxis)axis { if (_axis == axis) return; _axis = axis; [self _arrangementChanged]; }
- (UIStackViewDistribution)distribution { return _distribution; }
- (void)setDistribution:(UIStackViewDistribution)d { if (_distribution == d) return; _distribution = d; [self _arrangementChanged]; }
- (UIStackViewAlignment)alignment { return _alignment; }
- (void)setAlignment:(UIStackViewAlignment)a { if (_alignment == a) return; _alignment = a; [self _arrangementChanged]; }
- (CGFloat)spacing { return _spacing; }
- (void)setSpacing:(CGFloat)spacing { if (_spacing == spacing) return; _spacing = spacing; [self _arrangementChanged]; }
- (BOOL)isBaselineRelativeArrangement { return _baselineRelative; }
- (void)setBaselineRelativeArrangement:(BOOL)value { if (_baselineRelative == value) return; _baselineRelative = value; [self _arrangementChanged]; }
- (BOOL)isLayoutMarginsRelativeArrangement { return _marginsRelative; }
- (void)setLayoutMarginsRelativeArrangement:(BOOL)value { if (_marginsRelative == value) return; _marginsRelative = value; [self _arrangementChanged]; }

#pragma mark - Constraints

static NSLayoutConstraint *relate(id item, NSLayoutAttribute attribute, NSLayoutRelation relation,
                                  id other, NSLayoutAttribute otherAttribute, CGFloat multiplier, CGFloat constant,
                                  UILayoutPriority priority)
{
	NSLayoutConstraint *constraint = [NSLayoutConstraint constraintWithItem:item attribute:attribute relatedBy:relation
	        toItem:other attribute:otherAttribute multiplier:multiplier constant:constant];
	[constraint setPriority:priority];
	return constraint;
}

#define EQUAL(a, aa, b, ba, c) \
	[constraints addObject:relate(a, aa, NSLayoutRelationEqual, b, ba, 1, c, UILayoutPriorityRequired)]

/* What the arrangement's constraints depend on. */
- (NSString *)_signatureOfViews:(NSArray<UIView *> *)views insets:(UIEdgeInsets)insets
{
	NSMutableString *signature = [NSMutableString stringWithFormat:@"%ld %ld %ld %d %g %g %g %g %g", (long)_axis,
	        (long)_distribution, (long)_alignment, _baselineRelative, _spacing, insets.top, insets.left, insets.bottom, insets.right];
	UIView *before = nil;
	for (UIView *view in views) {
		if (before != nil)
			[signature appendFormat:@" %g", [self _spacingFrom:before to:view]];
		before = view;
		CGSize size = [view intrinsicContentSize];
		[signature appendFormat:@" %p %g %g %g %g", view, size.width, size.height,
		        [view contentHuggingPriorityForAxis:_axis], [view contentCompressionResistancePriorityForAxis:_axis]];
	}
	return signature;
}

- (void)_updateArrangement
{
	NSMutableArray<UIView *> *views = [NSMutableArray array];
	for (UIView *view in _arrangedSubviews)
		if (![view isHidden])
			[views addObject:view];
	UIEdgeInsets insets = _marginsRelative ? [self layoutMargins] : UIEdgeInsetsZero;
	/* QUIRK: which of equally compression resistant views gives way first depends on
	 * whether the stack view is itself arranged in a stack view: if not, the first one
	 * does, then the next; if so, the last one does, then the one before it. The extra
	 * room goes to the first one either way. Documented is only that the order of the
	 * arranged subviews decides. Evidence: black-box observation of a Mac Catalyst
	 * process on macOS 26.7.3, both axes. Test: uikit_autolayout_constraints,
	 * testStackGiveWay. */
	BOOL nested = [[self superview] isKindOfClass:[UIStackView class]]
	        && [[(UIStackView *)[self superview] arrangedSubviews] indexOfObjectIdenticalTo:self] != NSNotFound;
	NSString *signature = [[self _signatureOfViews:views insets:insets] stringByAppendingFormat:@" %d", nested];
	if ([signature isEqualToString:_signature])
		return;
	_signature = signature;
	_arrangementInsets = insets;
	for (NSLayoutConstraint *constraint in _arrangement)
		[constraint _detachFromOwner:self];

	BOOL horizontal = _axis == UILayoutConstraintAxisHorizontal;
	NSLayoutAttribute start = horizontal ? NSLayoutAttributeLeading : NSLayoutAttributeTop;
	NSLayoutAttribute end = horizontal ? NSLayoutAttributeTrailing : NSLayoutAttributeBottom;
	NSLayoutAttribute length = horizontal ? NSLayoutAttributeWidth : NSLayoutAttributeHeight;
	NSLayoutAttribute center = horizontal ? NSLayoutAttributeCenterX : NSLayoutAttributeCenterY;
	NSLayoutAttribute crossStart = horizontal ? NSLayoutAttributeTop : NSLayoutAttributeLeading;
	NSLayoutAttribute crossEnd = horizontal ? NSLayoutAttributeBottom : NSLayoutAttributeTrailing;
	NSLayoutAttribute crossCenter = horizontal ? NSLayoutAttributeCenterY : NSLayoutAttributeCenterX;
	NSLayoutAttribute crossLength = horizontal ? NSLayoutAttributeHeight : NSLayoutAttributeWidth;
	CGFloat startInset = horizontal ? insets.left : insets.top;
	CGFloat endInset = horizontal ? insets.right : insets.bottom;
	CGFloat crossStartInset = horizontal ? insets.top : insets.left;
	CGFloat crossEndInset = horizontal ? insets.bottom : insets.right;

	NSMutableArray<NSLayoutConstraint *> *constraints = [NSMutableArray array];
	NSMutableArray<UILayoutGuide *> *spacers = [NSMutableArray array];
	NSUInteger count = [views count];
	BOOL equalGaps = _distribution == UIStackViewDistributionEqualSpacing;
	BOOL equalCenters = _distribution == UIStackViewDistributionEqualCentering;

	/* Along the axis: a chain from one edge to the other. */
	if (count > 0) {
		EQUAL(views[0], start, self, start, startInset);
		EQUAL(views[count - 1], end, self, end, -endInset);
	}
	for (NSUInteger i = 1; i < count; i++) {
		UIView *before = views[i - 1], *view = views[i];
		if (!equalGaps && !equalCenters) {
			/* A vertical stack may space its views from baseline to baseline. */
			BOOL baselines = _baselineRelative && !horizontal;
			CGFloat spacing = [self _spacingFrom:before to:view];
			if (baselines)
				EQUAL(view, NSLayoutAttributeFirstBaseline, before, NSLayoutAttributeLastBaseline, spacing);
			else
				EQUAL(view, start, before, end, spacing);
			continue;
		}
		UILayoutGuide *spacer = [[UILayoutGuide alloc] init];
		[spacer setOwningView:self];
		[spacers addObject:spacer];
		if (equalGaps) {
			EQUAL(spacer, start, before, end, 0);
			EQUAL(view, start, spacer, end, 0);
			[constraints addObject:relate(spacer, length, NSLayoutRelationGreaterThanOrEqual, nil,
			        NSLayoutAttributeNotAnAttribute, 1, _spacing, UILayoutPriorityRequired)];
		} else {
			EQUAL(spacer, start, before, center, 0);
			EQUAL(spacer, end, view, center, 0);
			[constraints addObject:relate(view, start, NSLayoutRelationGreaterThanOrEqual, before, end, 1,
			        _spacing, UILayoutPriorityRequired)];
		}
		if ([spacers count] > 1)
			EQUAL(spacer, length, spacers[0], length, 0);
		[constraints addObject:relate(spacer, length, NSLayoutRelationEqual, nil,
		        NSLayoutAttributeNotAnAttribute, 1, equalGaps ? _spacing : 0, keepSizePriority)];
	}

	/* The views' lengths. */
	UIView *reference = nil;
	CGFloat referenceLength = 0;
	for (NSUInteger i = 0; i < count; i++) {
		UIView *view = views[i];
		CGSize natural = [view intrinsicContentSize];
		CGFloat size = horizontal ? natural.width : natural.height;
		if (_distribution == UIStackViewDistributionFillEqually) {
			if (reference == nil)
				reference = view;
			else
				EQUAL(view, length, reference, length, 0);
		} else if (_distribution == UIStackViewDistributionFillProportionally && size > 0) {
			if (reference == nil) {
				reference = view;
				referenceLength = size;
			} else {
				[constraints addObject:relate(view, length, NSLayoutRelationEqual, reference, length,
				        size / referenceLength, 0, UILayoutPriorityRequired)];
			}
		}
		/* Between views of the same priorities the order decides who gives way (above) and
		 * who takes up spare length: the first one, observed on a Mac Catalyst process on
		 * macOS 27.3. The engine settles one priority at a time, so a view with an intrinsic
		 * size is held just above its own hugging and compression resistance by its rank; a
		 * lower priority would come too late to break the tie. */
		if (size < 0) {
			if (i == 0)
				continue;
			[constraints addObject:relate(view, length, NSLayoutRelationEqual, nil,
			        NSLayoutAttributeNotAnAttribute, 1, 0, keepSizePriority)];
			continue;
		}
		if (i > 0)
			[constraints addObject:relate(view, length, NSLayoutRelationLessThanOrEqual, nil,
			        NSLayoutAttributeNotAnAttribute, 1, size,
			        MIN([view contentHuggingPriorityForAxis:_axis] + tieBreak, UILayoutPriorityRequired - tieBreak))];
		NSUInteger rank = MIN(nested ? count - 1 - i : i, maximumRank);
		if (rank > 0)
			[constraints addObject:relate(view, length, NSLayoutRelationGreaterThanOrEqual, nil,
			        NSLayoutAttributeNotAnAttribute, 1, size,
			        MIN([view contentCompressionResistancePriorityForAxis:_axis] + tieBreak * rank,
			            UILayoutPriorityRequired - tieBreak))];
	}

	/* Across the axis. */
	BOOL baselines = horizontal && (_alignment == UIStackViewAlignmentFirstBaseline
	        || _alignment == UIStackViewAlignmentLastBaseline);
	UIView *baselineView = nil;
	for (UIView *view in views) {
		BOOL pinStart = _alignment == UIStackViewAlignmentFill || _alignment == UIStackViewAlignmentLeading;
		BOOL pinEnd = _alignment == UIStackViewAlignmentFill || _alignment == UIStackViewAlignmentTrailing;
		[constraints addObject:relate(view, crossStart,
		        pinStart ? NSLayoutRelationEqual : NSLayoutRelationGreaterThanOrEqual, self, crossStart, 1,
		        crossStartInset, UILayoutPriorityRequired)];
		[constraints addObject:relate(view, crossEnd,
		        pinEnd ? NSLayoutRelationEqual : NSLayoutRelationLessThanOrEqual, self, crossEnd, 1,
		        -crossEndInset, UILayoutPriorityRequired)];
		if (_alignment == UIStackViewAlignmentCenter)
			EQUAL(view, crossCenter, self, crossCenter, (crossStartInset - crossEndInset) / 2);
		/* Views with text line up their baselines; the others their top
		 * or bottom edges. Observed on macOS 26.7.3. */
		if (baselines) {
			BOOL first = _alignment == UIStackViewAlignmentFirstBaseline;
			NSLayoutAttribute baseline = first ? NSLayoutAttributeFirstBaseline : NSLayoutAttributeLastBaseline;
			NSLayoutAttribute edge = first ? crossStart : crossEnd;
			CGFloat inset = first ? crossStartInset : -crossEndInset;
			if (!hasTextBaseline(view)) {
				EQUAL(view, edge, self, edge, inset);
			} else if (baselineView == nil) {
				baselineView = view;
				[constraints addObject:relate(view, edge, NSLayoutRelationEqual, self, edge, 1, inset, shrinkPriority)];
			} else {
				EQUAL(view, baseline, baselineView, baseline, 0);
			}
		}
	}
	if (count > 0 && _alignment != UIStackViewAlignmentFill)
		[constraints addObject:relate(self, crossLength, NSLayoutRelationEqual, nil,
		        NSLayoutAttributeNotAnAttribute, 1, 0, shrinkPriority)];

	for (NSLayoutConstraint *constraint in constraints)
		[constraint _attachToOwner:self];
	_arrangement = constraints;
	_spacers = spacers;
}

- (BOOL)_checkArrangementMargins
{
	if (!_marginsRelative || _signature == nil || UIEdgeInsetsEqualToEdgeInsets(_arrangementInsets, [self layoutMargins]))
		return NO;
	_UIViewLayoutListsDidChange(self);
	return YES;
}

- (NSArray *)_layoutEngineConstraints
{
	[self _updateArrangement];
	return [[super _layoutEngineConstraints] arrayByAddingObjectsFromArray:_arrangement ?: @[]];
}

- (NSArray *)_layoutEngineGuides
{
	return [[super _layoutEngineGuides] arrayByAddingObjectsFromArray:_spacers ?: @[]];
}

@end
