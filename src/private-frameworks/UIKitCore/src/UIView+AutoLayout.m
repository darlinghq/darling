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
/*
 * UIView's Auto Layout: constraints, anchors, layout guides and the pass that solves them
 * with the engine of CoreAutoLayout, which AppKit uses too.  UIView implements the
 * selectors of CoreAutoLayout/DarlingLayoutItem.h at the end of this file.
 */
#import "UIKitLayoutPrivate.h"
#import "UIKitPrivate.h"
#import "UIKitScrolling.h"
#import "DarlingLayoutEngine.h"
#import "NSLayoutConstraintInternal.h"
#import <objc/runtime.h>

enum { SystemGuideSafeArea, SystemGuideMargins, SystemGuideReadable, SystemGuideCount };

/* The widest readable content, observed for the default text size in a Mac Catalyst
 * process on macOS 27.3.  On iOS it is 672 (https://useyourloaf.com/blog/readable-content-guides/),
 * and other text sizes, which this doesn't follow, have other widths there. */
static CGFloat readableContentWidth(void) { return _UIKitIsIOS() ? 672 : 920; }

static BOOL usesConstraints;
static BOOL solving;

/* A guide the system maintains: constraints tie it to its owner's edges. */
@interface _UISystemLayoutGuide : NSObject {
@public
	UILayoutGuide *guide;
	NSArray<NSLayoutConstraint *> *constraints;
}
@end
@implementation _UISystemLayoutGuide
@end

@interface _UIViewLayoutState : NSObject {
@public
	__unsafe_unretained UIView *view;
	NSMutableArray<NSLayoutConstraint *> *constraints;
	NSMutableArray<UILayoutGuide *> *guides;
	_UISystemLayoutGuide *system[SystemGuideCount];
	BOOL noTranslation, updated, preservesSuperviewMargins, marginsIgnoreSafeArea;
	/* Its -layoutSubviews is running. */
	BOOL layingOut;
	uint64_t intrinsicInvalidatedAt;
	/* The width the second intrinsic size calculation was made for; 0 for none. */
	CGFloat secondPassWidth;
	/* For the root of a pass: when something in it last changed, and the changes its last pass knew of. */
	uint64_t changedAt, laidOutAt;
	/* For the root of an area that is solved apart: when something the solver reads there last changed, and
	 * the size it was last solved for. The second is without the intrinsic sizes that were invalidated. */
	uint64_t areaChangedAt, areaInputsChangedAt;
	/* How many of its constraints are about its own size alone. */
	NSInteger ownSizes;
	CGSize solvedSize;
	/* The constraints held outside of the view that mention it or its contents. */
	NSHashTable<NSLayoutConstraint *> *outside;
	UILayoutPriority hugging[2], compression[2];
	UIEdgeInsets reportedSafeArea;
	/* The margins that a view which takes some from its superview had in the last pass. */
	UIEdgeInsets passMargins;
	/* What -safeAreaInsets found at a generation, while the guides of a pass are brought up to date. */
	UIEdgeInsets foundSafeArea;
	uint64_t foundSafeAreaAt;
}
@end

@implementation _UIViewLayoutState
/* Constraints and guides hold their owner unretained. */
- (void)dealloc
{
	for (NSLayoutConstraint *constraint in constraints)
		[constraint _detachFromOwner:view];
	for (int i = 0; i < SystemGuideCount; i++)
		if (system[i] != nil)
			for (NSLayoutConstraint *constraint in system[i]->constraints)
				[constraint _detachFromOwner:view];
}
@end

static char layoutStateKey;

static _UIViewLayoutState *existingState(UIView *view)
{
	return objc_getAssociatedObject(view, &layoutStateKey);
}

static _UIViewLayoutState *layoutState(UIView *view)
{
	_UIViewLayoutState *state = existingState(view);
	if (state == nil) {
		state = [[_UIViewLayoutState alloc] init];
		state->view = view;
		state->constraints = [[NSMutableArray alloc] init];
		state->guides = [[NSMutableArray alloc] init];
		state->hugging[0] = state->hugging[1] = UILayoutPriorityDefaultLow;
		state->compression[0] = state->compression[1] = UILayoutPriorityDefaultHigh;
		objc_setAssociatedObject(view, &layoutStateKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return state;
}

/* Set while a second pass is prepared, so that the invalidations it causes do not
 * ask for another one. */
static BOOL preparingSecondPass;

/* The view a constraint's item is, or belongs to. */
static UIView *viewOfItem(id item)
{
	if ([item isKindOfClass:[UILayoutGuide class]])
		return [(UILayoutGuide *)item owningView];
	return [item isKindOfClass:[UIView class]] ? item : nil;
}

static BOOL reachedInto(UIView *view);

/* QUIRK: the contents of a cell, and of a header or footer view, are laid out by
 * a pass of their own: a change outside of it does not measure them again, nor a
 * change in one of them the others. It is part of the pass around it only while a
 * constraint from outside reaches into it, or constraints place it. Not
 * documented. Evidence: black-box observation on macOS 26.7.3 (Mac Catalyst,
 * tier 2). Test: tests/src/uikit_cells_laid_out_alone.m */
static BOOL laidOutAlone(UIView *view)
{
	return [view _mayBeLaidOutAlone] && [view superview] != nil && [view translatesAutoresizingMaskIntoConstraints] &&
	       !reachedInto(view);
}

/* Whether a constraint from outside of the view places something inside of it. */
static BOOL reachedInto(UIView *view)
{
	_UIViewLayoutState *state = existingState(view);
	/* A size it is given by a constraint of its own competes with its frame. */
	if (state != nil && state->ownSizes > 0 && ![view _mayBeLaidOutAlone])
		return YES;
	if (state != nil)
		for (NSLayoutConstraint *constraint in state->outside)
			for (int i = 0; i < 2 && [constraint isActive]; i++) {
				id item = i == 0 ? [constraint firstItem] : [constraint secondItem];
				if (item != view && [viewOfItem(item) isDescendantOfView:view])
					return YES;
			}
	return NO;
}

/* A pass is solved in areas.  The frame of a view that translates its autoresizing
 * mask is given, not solved, when that holds for all views above it too: nothing
 * inside can change it then, and unless a constraint from outside reaches into it
 * its contents are a problem of their own.  Such an area is solved again only when
 * something in it, or the size of its root, changed.  The result is the one of a
 * single problem; only the work is less.  Test: tests/src/uikit_layout_areas.m
 *
 * The root of the area that lays out the contents of the view (and the view, if
 * that has no area of its own). */
static UIView *areaOf(UIView *view)
{
	UIView *area = nil;
	for (;; view = [view superview]) {
		if ([view superview] == nil || laidOutAlone(view))
			return area ?: view;
		if (![view translatesAutoresizingMaskIntoConstraints])
			area = nil;
		else if (area == nil && !reachedInto(view))
			area = view;
	}
}

/* The root of the area being solved. */
static UIView *areaBeingSolved;

/* Whether the contents of a view inside the area being solved, or else inside the pass, are left out of it. */
static BOOL leftOut(UIView *view)
{
	if (areaBeingSolved == nil || view == areaBeingSolved)
		return laidOutAlone(view);
	if (reachedInto(view))
		return NO;
	for (UIView *each = view; each != nil && each != areaBeingSolved; each = [each superview])
		if (![each translatesAutoresizingMaskIntoConstraints])
			return NO;
	return YES;
}

/* The areas still to be solved. */
static NSHashTable<UIView *> *pendingAreas;
static BOOL areaMarked;
/* The areas that hold views asking for two passes.  QUIRK: those are measured
 * again by every pass around them, whatever it was made for.  Not documented.
 * Evidence: black-box observation on macOS 26.7.3 (Mac Catalyst, tier 2).
 * Test: tests/src/uikit_cells_laid_out_alone.m */
static NSHashTable<UIView *> *twoPassAreas;

/* What a change calls for: the calls of a pass alone, that intrinsic sizes are asked for again, or that the area is solved. */
typedef enum { ChangedCalls, ChangedSize, ChangedInput } LayoutChange;

static void markAreaFor(UIView *root, LayoutChange change)
{
	if (change == ChangedCalls)
		return;
	_UIViewLayoutState *state = layoutState(root);
	state->areaChangedAt = DarlingLayoutGeneration();
	if (change == ChangedInput)
		state->areaInputsChangedAt = state->areaChangedAt;
	if (pendingAreas == nil)
		pendingAreas = [NSHashTable weakObjectsHashTable];
	[pendingAreas addObject:root];
	areaMarked = YES;
}

static void markArea(UIView *root)
{
	markAreaFor(root, ChangedInput);
}

/* Whether no constraint decides the frame of the view within its pass. */
static BOOL frameIsGiven(UIView *view)
{
	for (; [view superview] != nil && !laidOutAlone(view); view = [view superview])
		if (![view translatesAutoresizingMaskIntoConstraints])
			return NO;
	return YES;
}

/* The areas below a view, whose own frame is given or not, may be others than before, or read other insets. */
static void markAreasBelow(UIView *view, BOOL given)
{
	for (UIView *subview in [view subviews]) {
		BOOL subviewGiven = (given && [subview translatesAutoresizingMaskIntoConstraints]) || laidOutAlone(subview);
		if (subviewGiven && !reachedInto(subview))
			markArea(subview);
		markAreasBelow(subview, subviewGiven);
	}
}

/* The views laid out alone whose pass is still to be made. */
static NSHashTable<UIView *> *pendingAlone;

static void markRoot(UIView *root)
{
	layoutState(root)->changedAt = DarlingLayoutGeneration();
	if ([root superview] == nil)
		return;
	if (pendingAlone == nil)
		pendingAlone = [NSHashTable weakObjectsHashTable];
	[pendingAlone addObject:root];
}

static BOOL isOwnSize(NSLayoutConstraint *constraint, UIView *view)
{
	id second = [constraint secondItem];
	return [constraint firstItem] == view && (second == nil || second == view);
}

/* Has the views between an item and the owner of its constraint that may be laid
 * out alone know of the constraint, or forget it. */
static void noteOutsideConstraint(NSLayoutConstraint *constraint, UIView *owner, BOOL added)
{
	for (int i = 0; i < 2; i++) {
		UIView *item = viewOfItem(i == 0 ? [constraint firstItem] : [constraint secondItem]), *stop = owner;
		if (item == nil)
			continue;
		/* The state remembers the safe area, which the margins include. */
		layoutState(item);
		/* The item may be outside of the owner, whose contents then depend on what is outside. */
		if (![item isDescendantOfView:owner]) {
			item = owner;
			stop = nil;
		}
		for (UIView *view = item; view != nil && view != stop; view = [view superview]) {
			_UIViewLayoutState *state = layoutState(view);
			if (added && state->outside == nil)
				state->outside = [NSHashTable weakObjectsHashTable];
			if (added)
				[state->outside addObject:constraint];
			else
				[state->outside removeObject:constraint];
			/* Its contents may change to another area or pass. */
			_UIViewLayoutListsDidChange(view);
			DarlingLayoutViewInputsChanged();
			markArea(view);
			if ([view _mayBeLaidOutAlone])
				markRoot(view);
		}
	}
}

/* The view whose pass lays out the view. */
static UIView *rootOf(UIView *view)
{
	while ([view superview] != nil && !laidOutAlone(view))
		view = [view superview];
	return view;
}

/* Set while the intrinsic sizes of an area are asked for again before it is solved. */
static BOOL preparingArea;

/* The generation has advanced for a change of the view: tells the areas and passes that read it. */
static void markChanged(UIView *view, LayoutChange change)
{
	UIView *area = areaOf(view);
	markAreaFor(area, change);
	if (area == view && [view superview] != nil && [[existingState(view)->outside allObjects] count] > 0)
		markAreaFor(areaOf([view superview]), change);
	if (preparingArea)
		return;
	if (laidOutAlone(view)) {
		markRoot(view);
		_UIViewLayoutState *state = existingState(view);
		if ([[state->outside allObjects] count] == 0)
			return;
		view = [view superview];
	}
	markRoot(rootOf(view));
}

/* QUIRK: has the pass that lays out the view made again.  A view that is laid out
 * alone is not laid out itself for this, only what the pass moves is: a cell whose
 * -layoutSubviews changes its constraints, or a size they use, is not laid out
 * again and again.  Not documented.  Evidence: black-box observation on macOS
 * 26.7.3 (Mac Catalyst, tier 2).  Test: tests/src/uikit_cells_laid_out_alone.m */
static void askForPass(UIView *view)
{
	while ([view superview] != nil)
		view = [view superview];
	[[view layer] setNeedsLayout];
}

/* Which views inside of the view are left out of a pass depends on whether constraints place it (leftOut). */
static void listsBelowChanged(UIView *view)
{
	for (UIView *subview in [view subviews]) {
		_UIViewLayoutListsDidChange(subview);
		listsBelowChanged(subview);
	}
}

static void markAloneBelow(UIView *view)
{
	for (UIView *subview in [view subviews]) {
		if (laidOutAlone(subview))
			markRoot(subview);
		markAloneBelow(subview);
	}
}

void _UIViewSetUsesConstraints(void)
{
	usesConstraints = YES;
}

static void changed(UIView *view, LayoutChange change)
{
	usesConstraints = YES;
	if (change == ChangedInput)
		DarlingLayoutViewInputsChanged();
	else
		DarlingLayoutFrameChanged();
	markChanged(view, change);
	/* The layers are flagged directly: invalidating constraints or the intrinsic content size does not send
	 * -setNeedsLayout (checked on macOS 26.7.3, Mac Catalyst).  Test: uikit_swift_property_wrappers. */
	if (!layoutState(view)->layingOut || !laidOutAlone(view))
		[[view layer] setNeedsLayout];
	askForPass(view);
}

/* The constraints or guides of the view, or what they are made from, are others. */
static void constraintsChanged(UIView *view)
{
	_UIViewLayoutListsDidChange(view);
	changed(view, ChangedInput);
}

void _UIViewLayoutInputsDidChange(UIView *view)
{
	_UIViewLayoutListsDidChange(view);
	_UIViewGeometryDidChange(view);
}

/* The subviews keep their frames, but may get other insets. */
void _UIViewDidScrollLayout(UIView *view)
{
	if (!usesConstraints)
		return;
	DarlingLayoutFrameChanged();
	markChanged(view, ChangedCalls);
}

void _UIViewGeometryDidChange(UIView *view)
{
	if (!usesConstraints)
		return;
	/* The frames a pass sets are its result, not input of the next, but the size of an area it did not solve yet. */
	if (DarlingLayoutIsPlacing(view) && !laidOutAlone(view)) {
		_UIViewLayoutState *state = existingState(view);
		if ((state != nil && CGSizeEqualToSize([view bounds].size, state->solvedSize)) || areaOf(view) != view)
			return;
		DarlingLayoutFrameChanged();
		markArea(view);
		return;
	}
	DarlingLayoutViewInputsChanged();
	markChanged(view, ChangedInput);
}

/* A view was added to a superview.  One that is laid out alone is no input of the pass around it. */
void _UIViewLayoutSubviewAdded(UIView *superview, UIView *view)
{
	if (!usesConstraints)
		return;
	if (laidOutAlone(view) || areaOf(view) != view) {
		_UIViewLayoutInputsDidChange(laidOutAlone(view) ? view : superview);
		return;
	}
	/* Its contents are a problem of their own, which may be solved already. */
	DarlingLayoutViewInputsChanged();
	markRoot(rootOf(superview));
	if (DarlingLayoutLastGeneration(view, DarlingLayoutKindLayout) == 0)
		markArea(view);
}

/* Margins and safe areas reach the views below, also those that are laid out alone. */
void _UIViewLayoutInsetsDidChange(UIView *view)
{
	_UIViewLayoutInputsDidChange(view);
	if (usesConstraints) {
		markAloneBelow(view);
		markAreasBelow(view, frameIsGiven(view));
	}
}

void _UIViewNoteConstraintClass(UIView *view)
{
	if (usesConstraints)
		return;
	Class cls = [view class];
	UIViewController *controller = [view _viewController];
	if (class_getMethodImplementation(cls, @selector(updateConstraints)) !=
	        class_getMethodImplementation([UIView class], @selector(updateConstraints)) ||
	    [cls requiresConstraintBasedLayout] ||
	    (controller != nil && class_getMethodImplementation([controller class], @selector(updateViewConstraints)) !=
	        class_getMethodImplementation([UIViewController class], @selector(updateViewConstraints))))
		usesConstraints = YES;
}

void _UIViewIntrinsicSizeDidInvalidate(UIView *view)
{
	if (!usesConstraints)
		return;
	_UIViewLayoutListsDidChange(view);
	layoutState(view)->intrinsicInvalidatedAt = DarlingLayoutIntrinsicSizeInvalidated();
	markChanged(view, ChangedSize);
	if (preparingSecondPass)
		return;
	layoutState(view)->secondPassWidth = 0;
	/* QUIRK: neither the view nor its superview is laid out for this. The next
	 * pass asks for the size again, and only a changed frame has its superview
	 * laid out. Not documented. Evidence: black-box observation on macOS 26.7.3
	 * (Mac Catalyst, tier 2). Test: tests/src/uikit_invalidate_size.m */
	askForPass(view);
}

static BOOL itemIsWithin(id item, UIView *view)
{
	UIView *candidate = [item isKindOfClass:[UILayoutGuide class]] ? [(UILayoutGuide *)item owningView] : item;
	return [candidate isKindOfClass:[UIView class]] && [candidate isDescendantOfView:view];
}

/* Removing a view removes the constraints that relate it, or its subviews, to views
 * outside of it (-[UIView removeFromSuperview]). */
void _UIViewWillLeaveSuperview(UIView *view, UIView *superview)
{
	if (!usesConstraints)
		return;
	for (UIView *ancestor = superview; ancestor != nil; ancestor = [ancestor superview]) {
		_UIViewLayoutState *state = existingState(ancestor);
		if (state == nil)
			continue;
		for (NSLayoutConstraint *constraint in [state->constraints copy])
			if (itemIsWithin([constraint firstItem], view) || itemIsWithin([constraint secondItem], view))
				[constraint setActive:NO];
	}
	DarlingLayoutViewInputsChanged();
	markRoot(view);
	if (areaOf(view) != view)
		markArea(view);
	/* It is the root of a pass now: what is below may be solved apart where it was not. */
	if (!frameIsGiven(view))
		markAreasBelow(view, YES);
}

#pragma mark - Safe area and margins

/* What is left of an inset at a distance inside the edge; outside the edge it does not grow. */
static CGFloat insetAtDistance(CGFloat inset, CGFloat distance)
{
	return MAX(0, inset - MAX(0, distance));
}

/* The part of a view's insets that reaches into a subview with the frame.  safeArea is the
 * safe area the insets include.  On the axes where a scroll view adds its safe area to the
 * content inset, that part is not passed on and scrolling makes no difference.
 * Observed on macOS 26.7.3 (Mac Catalyst).  Test: uikit_subview_insets. */
static UIEdgeInsets insetsForSubview(UIView *view, UIEdgeInsets insets, UIEdgeInsets safeArea, CGRect frame)
{
	CGRect bounds = [view bounds];
	UIAxis axes = [view isKindOfClass:[UIScrollView class]] ? [(UIScrollView *)view _safeAreaAxes] : UIAxisNeither;
	if (axes & UIAxisHorizontal) {
		bounds.origin.x = 0;
		insets.left -= safeArea.left;
		insets.right -= safeArea.right;
	}
	if (axes & UIAxisVertical) {
		bounds.origin.y = 0;
		insets.top -= safeArea.top;
		insets.bottom -= safeArea.bottom;
	}
	return UIEdgeInsetsMake(insetAtDistance(insets.top, CGRectGetMinY(frame) - CGRectGetMinY(bounds)),
	                        insetAtDistance(insets.left, CGRectGetMinX(frame) - CGRectGetMinX(bounds)),
	                        insetAtDistance(insets.bottom, CGRectGetMaxY(bounds) - CGRectGetMaxY(frame)),
	                        insetAtDistance(insets.right, CGRectGetMaxX(bounds) - CGRectGetMaxX(frame)));
}

/* The left and right margins that a view controller's view has at least; an ancestor's for a table (see below). */
static UIEdgeInsets systemMinimumMargins(UIView *view)
{
	BOOL isTable = [view isKindOfClass:[UITableView class]];
	for (UIView *ancestor = view; ancestor != nil; ancestor = isTable ? [ancestor superview] : nil) {
		UIViewController *controller = [ancestor _viewController];
		if (controller == nil || !(isTable || [controller viewRespectsSystemMinimumLayoutMargins]))
			continue;
		NSDirectionalEdgeInsets least = [controller systemMinimumLayoutMargins];
		UIEdgeInsets margins = UIEdgeInsetsMake(0, least.leading, 0, least.trailing);
		if (ancestor == view)
			return margins;
		margins = insetsForSubview(ancestor, margins, UIEdgeInsetsZero, [ancestor convertRect:[view bounds] fromView:view]);
		return UIEdgeInsetsMake(0, margins.left, 0, margins.right);
	}
	return UIEdgeInsetsZero;
}

/* QUIRK: a table takes the horizontal minimum of the view controller whose view it is in, reduced by its distance from
 * that view's edges, also where the controller doesn't respect the minimum.
 * Evidence: black-box observation on macOS 27.3, Mac Catalyst, both idioms (tier 2).
 * Test: tests/src/uikit_table_grouped_sections.m */
UIEdgeInsets _UIViewEffectiveLayoutMargins(UIView *view, UIEdgeInsets own)
{
	UIEdgeInsets least = systemMinimumMargins(view);
	own.left = MAX(own.left, least.left);
	own.right = MAX(own.right, least.right);
	_UIViewLayoutState *state = existingState(view);
	UIView *superview = [view superview];
	if (state != nil && state->preservesSuperviewMargins && superview != nil) {
		_UIViewLayoutState *superviewState = existingState(superview);
		BOOL withoutSafeArea = superviewState != nil && superviewState->marginsIgnoreSafeArea;
		UIEdgeInsets inherited = insetsForSubview(superview, [superview layoutMargins],
			withoutSafeArea ? UIEdgeInsetsZero : [superview safeAreaInsets], [view frame]);
		own = UIEdgeInsetsMake(MAX(own.top, inherited.top), MAX(own.left, inherited.left),
		                       MAX(own.bottom, inherited.bottom), MAX(own.right, inherited.right));
	}
	if (state == nil || !state->marginsIgnoreSafeArea) {
		UIEdgeInsets safe = [view safeAreaInsets];
		own = UIEdgeInsetsMake(own.top + safe.top, own.left + safe.left, own.bottom + safe.bottom, own.right + safe.right);
	}
	return own;
}

/* The constant of each edge constraint of a system guide, from the view's edges inwards. */
static UIEdgeInsets systemGuideInsets(UIView *view, int kind)
{
	if (kind == SystemGuideSafeArea)
		return [view safeAreaInsets];
	UIEdgeInsets margins = [view layoutMargins];
	if (kind == SystemGuideReadable) {
		CGFloat excess = [view bounds].size.width - margins.left - margins.right - readableContentWidth();
		if (excess > 0) {
			margins.left += excess / 2;
			margins.right += excess / 2;
		}
	}
	return margins;
}

static void updateSystemGuide(UIView *view, _UISystemLayoutGuide *system, int kind)
{
	UIEdgeInsets insets = systemGuideInsets(view, kind);
	CGFloat constants[4] = {insets.top, insets.left, -insets.bottom, -insets.right};
	for (NSUInteger i = 0; i < 4; i++)
		[system->constraints[i] setConstant:constants[i]];
}

static UILayoutGuide *systemGuide(UIView *view, int kind, NSString *identifier)
{
	_UIViewLayoutState *state = layoutState(view);
	_UISystemLayoutGuide *system = state->system[kind];
	if (system == nil) {
		system = [[_UISystemLayoutGuide alloc] init];
		system->guide = [[UILayoutGuide alloc] init];
		[system->guide setIdentifier:identifier];
		[system->guide setOwningView:view];
		NSLayoutAttribute attributes[4] = {NSLayoutAttributeTop, NSLayoutAttributeLeft,
		                                   NSLayoutAttributeBottom, NSLayoutAttributeRight};
		NSMutableArray *constraints = [NSMutableArray array];
		for (int i = 0; i < 4; i++) {
			NSLayoutConstraint *constraint = [NSLayoutConstraint constraintWithItem:system->guide attribute:attributes[i]
			        relatedBy:NSLayoutRelationEqual toItem:view attribute:attributes[i] multiplier:1 constant:0];
			[constraint _attachToOwner:view];
			[constraints addObject:constraint];
		}
		system->constraints = constraints;
		state->system[kind] = system;
		updateSystemGuide(view, system, kind);
		constraintsChanged(view);
	}
	return system->guide;
}

static void tellSafeAreaChanged(UIView *view)
{
	[view safeAreaInsetsDidChange];
	[[view _viewController] viewSafeAreaInsetsDidChange];
}

/* The view of a controller and a view with a method for it are told of their first safe area too. */
static BOOL wantsSafeAreaChanges(UIView *view)
{
	static IMP plain;
	if (plain == NULL)
		plain = [UIView instanceMethodForSelector:@selector(safeAreaInsetsDidChange)];
	return [view _viewController] != nil || [view methodForSelector:@selector(safeAreaInsetsDidChange)] != plain;
}

static BOOL updatingGuides;

static void updateGuidesBelow(UIView *view);

/* Brings the system guides of a subtree up to date and tells views whose safe area changed. */
static void updateSystemGuides(UIView *view)
{
	BOOL outer = updatingGuides;
	if (!outer)
		/* Nothing found by an earlier pass counts. */
		DarlingLayoutFrameChanged();
	updatingGuides = YES;
	@try {
		updateGuidesBelow(view);
	} @finally {
		updatingGuides = outer;
	}
}

static void updateGuidesBelow(UIView *view)
{
	_UIKitUpdateLayoutSupport(view);
	_UIViewLayoutState *state = existingState(view);
	if (state == nil && wantsSafeAreaChanges(view))
		state = layoutState(view);
	if (state != nil) {
		UIEdgeInsets safe = [view safeAreaInsets];
		if (!UIEdgeInsetsEqualToEdgeInsets(safe, state->reportedSafeArea)) {
			state->reportedSafeArea = safe;
			/* Constraints to its margins read it. */
			DarlingLayoutViewInputsChanged();
			markArea(areaOf(view));
			tellSafeAreaChanged(view);
		}
		if (state->preservesSuperviewMargins) {
			UIEdgeInsets margins = [view layoutMargins];
			if (!UIEdgeInsetsEqualToEdgeInsets(margins, state->passMargins)) {
				state->passMargins = margins;
				DarlingLayoutViewInputsChanged();
				markArea(areaOf(view));
			}
		}
		for (int i = 0; i < SystemGuideCount; i++)
			if (state->system[i] != nil)
				updateSystemGuide(view, state->system[i], i);
	}
	if ([view isKindOfClass:[UIStackView class]] && [(UIStackView *)view _checkArrangementMargins]) {
		DarlingLayoutViewInputsChanged();
		markArea(areaOf(view));
	}
	for (UIView *subview in [view subviews])
		updateGuidesBelow(subview);
}

/* Around -layoutSubviews.  Returns the previous value. */
BOOL _UIViewSetLayingOut(UIView *view, BOOL layingOut)
{
	if (!usesConstraints)
		return NO;
	_UIViewLayoutState *state = layingOut ? layoutState(view) : existingState(view);
	if (state == nil)
		return NO;
	BOOL previous = state->layingOut;
	state->layingOut = layingOut;
	return previous;
}

#pragma mark - The layout pass

/* Views whose intrinsic size depends on the width they are given, as wrapping
 * labels do, ask for two passes: the first finds the width, then the size is
 * asked again. The order of the calls was observed on macOS 26.7.3.
 * QUIRK: the first pass sets no frame. The view is told the width that the
 * solver found while its frame is still the old one, and each frame is set once,
 * after the second pass. Not documented. Evidence: black-box observation on
 * macOS 26.7.3 (Mac Catalyst, tier 2). Test: tests/src/uikit_double_pass_frames.m */
static BOOL prepareFirstPass(UIView *view)
{
	BOOL wanted = NO;
	if ([view _needsDoubleUpdateConstraintsPass]) {
		_UIViewLayoutState *state = layoutState(view);
		[view _prepareForFirstIntrinsicContentSizeCalculation];
		if (state->secondPassWidth != 0) {
			state->secondPassWidth = 0;
			_UIViewLayoutListsDidChange(view);
			state->intrinsicInvalidatedAt = DarlingLayoutIntrinsicSizeInvalidated();
		}
		wanted = YES;
	}
	/* The passes around this one may have given it other margins. */
	if ([view isKindOfClass:[UIStackView class]] && [(UIStackView *)view _checkArrangementMargins])
		layoutState(areaBeingSolved)->areaInputsChangedAt = DarlingLayoutFrameChanged();
	for (UIView *subview in [view subviews])
		if (!leftOut(subview))
			wanted |= prepareFirstPass(subview);
	return wanted;
}

static void prepareSecondPass(UIView *view, UIView *root)
{
	if ([view _needsDoubleUpdateConstraintsPass]) {
		_UIViewLayoutState *state = layoutState(view);
		CGRect bounds = [view bounds];
		CGSize solved;
		if (DarlingLayoutSolvedSize(view, root, &solved))
			bounds = CGRectMake(0, 0, solved.width, solved.height);
		if (bounds.size.width > 0 && bounds.size.width != state->secondPassWidth) {
			state->secondPassWidth = bounds.size.width;
			[view _prepareForSecondIntrinsicContentSizeCalculationWithLayoutEngineBounds:bounds];
			_UIViewLayoutListsDidChange(view);
			state->intrinsicInvalidatedAt = DarlingLayoutIntrinsicSizeInvalidated();
		}
	}
	for (UIView *subview in [view subviews])
		if (!leftOut(subview))
			prepareSecondPass(subview, root);
}

static void solveArea(UIView *root)
{
	[pendingAreas removeObject:root];
	_UIViewLayoutState *state = layoutState(root);
	uint64_t last = DarlingLayoutLastGeneration(root, DarlingLayoutKindLayout);
	if (last != 0 && state->areaChangedAt <= last)
		return;
	state->solvedSize = [root bounds].size;
	/* Most views have nothing inside. */
	if ([[root subviews] count] == 0 && [state->constraints count] == 0 && [state->guides count] == 0 &&
	    [root superview] != nil)
		return;
	UIView *outer = areaBeingSolved;
	areaBeingSolved = root;
	@try {
		preparingSecondPass = preparingArea = YES;
		if (prepareFirstPass(root)) {
			if (twoPassAreas == nil)
				twoPassAreas = [NSHashTable weakObjectsHashTable];
			[twoPassAreas addObject:root];
			DarlingLayoutSolveSubtree(root);
			prepareSecondPass(root, root);
		} else if ([twoPassAreas containsObject:root]) {
			[twoPassAreas removeObject:root];
			state->areaInputsChangedAt = DarlingLayoutGeneration();
		}
		preparingArea = NO;
		uint64_t generation = DarlingLayoutGeneration();
		/* The sizes that were invalidated may be the same as before. */
		if (last == 0 || state->areaInputsChangedAt > last || !DarlingLayoutSizesUnchanged(root, last))
			DarlingLayoutSubtree(root);
		DarlingLayoutSetLastGeneration(root, DarlingLayoutKindLayout, generation);
	} @finally {
		preparingSecondPass = preparingArea = NO;
		areaBeingSolved = outer;
	}
}

static NSUInteger depthOf(UIView *view)
{
	NSUInteger depth = 0;
	while ((view = [view superview]) != nil)
		depth++;
	return depth;
}

/* The areas of a pass that are to be solved, outer ones first: they give the inner ones their size. */
static NSArray<UIView *> *pendingAreasOf(UIView *root)
{
	NSMutableArray<UIView *> *areas = [NSMutableArray array];
	for (UIView *area in [pendingAreas allObjects]) {
		if (rootOf(area) != root)
			continue;
		if (areaOf(area) == area)
			[areas addObject:area];
		else
			[pendingAreas removeObject:area];
	}
	[areas sortUsingComparator:^NSComparisonResult(UIView *a, UIView *b) {
		NSUInteger first = depthOf(a), second = depthOf(b);
		return first < second ? NSOrderedAscending : first > second ? NSOrderedDescending : NSOrderedSame;
	}];
	return areas;
}

static void solveAreas(UIView *root)
{
	/* One that is marked again by its own pass waits for the next, as the changes a pass makes do. */
	NSHashTable<UIView *> *solved = [NSHashTable hashTableWithOptions:NSPointerFunctionsObjectPointerPersonality];
	do {
		areaMarked = NO;
		for (UIView *area in pendingAreasOf(root)) {
			if ([solved containsObject:area])
				continue;
			[solved addObject:area];
			solveArea(area);
			if (areaMarked)
				break;
		}
	} while (areaMarked);
}

static void applyLayoutPass(UIView *root)
{
	[pendingAlone removeObject:root];
	_UIViewLayoutState *state = layoutState(root);
	if (state->laidOutAt != 0 && state->changedAt <= state->laidOutAt)
		return;
	solving = YES;
	@try {
		/* -updateConstraints of one view may invalidate another's. */
		[root updateConstraintsIfNeeded];
		updateSystemGuides(root);
		if (DarlingLayoutLastGeneration(root, DarlingLayoutKindLayout) == 0)
			markArea(root);
		NSArray<UIView *> *again = [twoPassAreas allObjects];
		if ([again count] > 0)
			DarlingLayoutFrameChanged();
		for (UIView *area in again)
			if (areaOf(area) == area && rootOf(area) == root)
				markArea(area);
		uint64_t generation = DarlingLayoutGeneration();
		solveAreas(root);
		state->laidOutAt = generation;
	} @finally {
		solving = NO;
	}
}

void _UIViewApplyConstraintLayout(UIView *view)
{
	if (!usesConstraints || solving)
		return;
	UIView *root = rootOf(view);
	applyLayoutPass(root);
	/* Those that are to be laid out have their pass then. */
	for (UIView *alone in [pendingAlone allObjects])
		if (alone != root && [alone isDescendantOfView:root] && ![[alone layer] needsLayout]) {
			if (laidOutAlone(alone))
				applyLayoutPass(alone);
			else
				[pendingAlone removeObject:alone];
		}
}

#pragma mark -

@implementation UIView (UIViewConstraintBasedLayout)

+ (BOOL)requiresConstraintBasedLayout
{
	return NO;
}

- (BOOL)translatesAutoresizingMaskIntoConstraints
{
	_UIViewLayoutState *state = existingState(self);
	return state == nil || !state->noTranslation;
}

- (void)setTranslatesAutoresizingMaskIntoConstraints:(BOOL)translates
{
	if (translates == [self translatesAutoresizingMaskIntoConstraints])
		return;
	layoutState(self)->noTranslation = !translates;
	constraintsChanged(self);
	listsBelowChanged(self);
	/* What is around the view is solved without its contents now, or with them. */
	if (translates && [self superview] != nil)
		markArea(areaOf([self superview]));
	if ([[self subviews] count] > 0)
		markAreasBelow(self, frameIsGiven(self));
}

- (NSArray<NSLayoutConstraint *> *)constraints
{
	_UIViewLayoutState *state = existingState(self);
	return state != nil ? [state->constraints copy] : @[];
}

- (void)addConstraint:(NSLayoutConstraint *)constraint
{
	if (constraint == nil)
		return;
	_UIViewLayoutState *state = layoutState(self);
	if ([state->constraints indexOfObjectIdenticalTo:constraint] != NSNotFound)
		return;
	[constraint _attachToOwner:self];
	[state->constraints addObject:constraint];
	state->ownSizes += isOwnSize(constraint, self);
	noteOutsideConstraint(constraint, self, YES);
	constraintsChanged(self);
}

- (void)addConstraints:(NSArray<NSLayoutConstraint *> *)constraints
{
	for (NSLayoutConstraint *constraint in constraints)
		[self addConstraint:constraint];
}

- (void)removeConstraint:(NSLayoutConstraint *)constraint
{
	_UIViewLayoutState *state = existingState(self);
	if (state == nil || [state->constraints indexOfObjectIdenticalTo:constraint] == NSNotFound)
		return;
	noteOutsideConstraint(constraint, self, NO);
	state->ownSizes -= isOwnSize(constraint, self);
	[constraint _detachFromOwner:self];
	[state->constraints removeObjectIdenticalTo:constraint];
	constraintsChanged(self);
}

- (void)removeConstraints:(NSArray<NSLayoutConstraint *> *)constraints
{
	for (NSLayoutConstraint *constraint in [constraints copy])
		[self removeConstraint:constraint];
}

/* Sent by CoreAutoLayout when an installed constraint's constant or priority changes. */
- (void)_layoutConstraintDidChange:(NSLayoutConstraint *)constraint
{
	changed(self, ChangedInput);
}

- (void)updateConstraints
{
	layoutState(self)->updated = YES;
}

- (BOOL)needsUpdateConstraints
{
	_UIViewLayoutState *state = existingState(self);
	return state == nil || !state->updated;
}

- (void)setNeedsUpdateConstraints
{
	layoutState(self)->updated = NO;
	/* Nothing is solved for this alone, only if -updateConstraints changes something: as on macOS 27.3 (Mac Catalyst). */
	changed(self, ChangedCalls);
}

/* Subviews first, so that a view can rely on its subviews' constraints.  A view
 * controller's root view updates through -updateViewConstraints. */
- (void)updateConstraintsIfNeeded
{
	for (UIView *subview in [self subviews])
		[subview updateConstraintsIfNeeded];
	if (![self needsUpdateConstraints])
		return;
	layoutState(self)->updated = YES;
	UIViewController *controller = [self _viewController];
	if (controller != nil)
		[controller updateViewConstraints];
	else
		[self updateConstraints];
}

#pragma mark Anchors

- (NSLayoutXAxisAnchor *)leadingAnchor { return [[NSLayoutXAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeLeading]; }
- (NSLayoutXAxisAnchor *)trailingAnchor { return [[NSLayoutXAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeTrailing]; }
- (NSLayoutXAxisAnchor *)leftAnchor { return [[NSLayoutXAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeLeft]; }
- (NSLayoutXAxisAnchor *)rightAnchor { return [[NSLayoutXAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeRight]; }
- (NSLayoutXAxisAnchor *)centerXAnchor { return [[NSLayoutXAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeCenterX]; }
- (NSLayoutYAxisAnchor *)topAnchor { return [[NSLayoutYAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeTop]; }
- (NSLayoutYAxisAnchor *)bottomAnchor { return [[NSLayoutYAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeBottom]; }
- (NSLayoutYAxisAnchor *)centerYAnchor { return [[NSLayoutYAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeCenterY]; }
- (NSLayoutYAxisAnchor *)firstBaselineAnchor { return [[NSLayoutYAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeFirstBaseline]; }
- (NSLayoutYAxisAnchor *)lastBaselineAnchor { return [[NSLayoutYAxisAnchor alloc] initWithItem:self attribute:NSLayoutAttributeLastBaseline]; }
- (NSLayoutDimension *)widthAnchor { return [[NSLayoutDimension alloc] initWithItem:self attribute:NSLayoutAttributeWidth]; }
- (NSLayoutDimension *)heightAnchor { return [[NSLayoutDimension alloc] initWithItem:self attribute:NSLayoutAttributeHeight]; }

#pragma mark Layout guides

- (NSArray<UILayoutGuide *> *)layoutGuides
{
	_UIViewLayoutState *state = existingState(self);
	return state != nil ? [state->guides copy] : @[];
}

- (void)addLayoutGuide:(UILayoutGuide *)guide
{
	if (guide == nil || [guide owningView] == self)
		return;
	[[guide owningView] removeLayoutGuide:guide];
	[guide setOwningView:self];
	[layoutState(self)->guides addObject:guide];
	constraintsChanged(self);
}

- (void)removeLayoutGuide:(UILayoutGuide *)guide
{
	_UIViewLayoutState *state = existingState(self);
	if (state == nil || [state->guides indexOfObjectIdenticalTo:guide] == NSNotFound)
		return;
	for (UIView *view = self; view != nil; view = [view superview])
		for (NSLayoutConstraint *constraint in [view constraints])
			if ([constraint firstItem] == guide || [constraint secondItem] == guide)
				[constraint setActive:NO];
	[state->guides removeObjectIdenticalTo:guide];
	[guide setOwningView:nil];
	constraintsChanged(self);
}

- (UILayoutGuide *)safeAreaLayoutGuide { return systemGuide(self, SystemGuideSafeArea, @"UIViewSafeAreaLayoutGuide"); }
- (UILayoutGuide *)layoutMarginsGuide { return systemGuide(self, SystemGuideMargins, @"UIViewLayoutMarginsGuide"); }
- (UILayoutGuide *)readableContentGuide { return systemGuide(self, SystemGuideReadable, @"UIViewReadableContentGuide"); }

- (void)safeAreaInsetsDidChange {}
- (void)layoutMarginsDidChange {}

static char additionalSafeAreaKey;
static char containerSafeAreaKey;

/* A subview's safe area is the part of its superview's that it covers, and a view
 * controller adds its own to its view.
 *
 * QUIRK: negative additional insets make the safe area of a root view controller, or of one in a column of a split
 * view controller, smaller, below zero too. Those of another child view controller take back only what the bars of
 * containers added: its view has no less than its superview gives it. The documentation doesn't mention negative
 * values. Evidence: black-box observation of Mac Catalyst on macOS 26.7.3 x86_64 (tier 2), with programs built with
 * the SDKs of iOS 18 and 26. Test: tests/src/uikit_toolbar_safe_area.m */
static BOOL controllerReducesInheritedSafeArea(UIViewController *controller)
{
	UIViewController *parent = [controller parentViewController];
	return parent == nil || [parent isKindOfClass:[UISplitViewController class]];
}

- (UIEdgeInsets)safeAreaInsets
{
	/* Each view asks those above it.  A change of any of them advances the generation. */
	_UIViewLayoutState *state = updatingGuides ? existingState(self) : nil;
	uint64_t generation = DarlingLayoutGeneration();
	if (state != nil && state->foundSafeAreaAt == generation)
		return state->foundSafeArea;
	UIEdgeInsets insets = UIEdgeInsetsZero;
	UIView *superview = [self superview];
	if (superview != nil) {
		insets = [superview safeAreaInsets];
		insets = insetsForSubview(superview, insets, insets, [self frame]);
	}
	UIViewController *controller = [self _viewController];
	if (controller != nil) {
		UIEdgeInsets inherited = insets;
		UIEdgeInsets more = [controller additionalSafeAreaInsets];
		UIEdgeInsets bars = UIEdgeInsetsZero;
		[objc_getAssociatedObject(controller, &containerSafeAreaKey) getValue:&bars];
		insets = UIEdgeInsetsMake(insets.top + more.top + bars.top, insets.left + more.left + bars.left,
		                          insets.bottom + more.bottom + bars.bottom, insets.right + more.right + bars.right);
		if (!controllerReducesInheritedSafeArea(controller))
			insets = UIEdgeInsetsMake(MAX(insets.top, inherited.top), MAX(insets.left, inherited.left),
			                          MAX(insets.bottom, inherited.bottom), MAX(insets.right, inherited.right));
		else if (insets.top < 0 && [superview isKindOfClass:[UIWindow class]])
			insets.top = MIN(insets.top + [(UIWindow *)superview _outsideTitlebarHeight], 0);
	}
	if (state != nil && DarlingLayoutGeneration() == generation) {
		state->foundSafeArea = insets;
		state->foundSafeAreaAt = generation;
	}
	return insets;
}

- (NSDirectionalEdgeInsets)directionalLayoutMargins
{
	UIEdgeInsets margins = [self layoutMargins];
	BOOL rtl = [self _layoutIsRightToLeft];
	return NSDirectionalEdgeInsetsMake(margins.top, rtl ? margins.right : margins.left,
	                                   margins.bottom, rtl ? margins.left : margins.right);
}

- (void)setDirectionalLayoutMargins:(NSDirectionalEdgeInsets)margins
{
	BOOL rtl = [self _layoutIsRightToLeft];
	[self setLayoutMargins:UIEdgeInsetsMake(margins.top, rtl ? margins.trailing : margins.leading,
	                                        margins.bottom, rtl ? margins.leading : margins.trailing)];
}

- (BOOL)preservesSuperviewLayoutMargins
{
	_UIViewLayoutState *state = existingState(self);
	return state != nil && state->preservesSuperviewMargins;
}

- (void)setPreservesSuperviewLayoutMargins:(BOOL)preserves
{
	if (layoutState(self)->preservesSuperviewMargins == preserves)
		return;
	layoutState(self)->preservesSuperviewMargins = preserves;
	_UIViewLayoutInsetsDidChange(self);
	[self setNeedsLayout];
}

- (BOOL)insetsLayoutMarginsFromSafeArea
{
	_UIViewLayoutState *state = existingState(self);
	return state == nil || !state->marginsIgnoreSafeArea;
}

- (void)setInsetsLayoutMarginsFromSafeArea:(BOOL)value
{
	if (layoutState(self)->marginsIgnoreSafeArea == !value)
		return;
	layoutState(self)->marginsIgnoreSafeArea = !value;
	_UIViewLayoutInsetsDidChange(self);
	[self setNeedsLayout];
}

#pragma mark Priorities and sizes

- (UILayoutPriority)contentHuggingPriorityForAxis:(UILayoutConstraintAxis)axis
{
	_UIViewLayoutState *state = existingState(self);
	return state != nil ? state->hugging[axis == UILayoutConstraintAxisVertical] : UILayoutPriorityDefaultLow;
}

- (void)setContentHuggingPriority:(UILayoutPriority)priority forAxis:(UILayoutConstraintAxis)axis
{
	if (layoutState(self)->hugging[axis == UILayoutConstraintAxisVertical] == priority)
		return;
	layoutState(self)->hugging[axis == UILayoutConstraintAxisVertical] = priority;
	_UIViewLayoutInputsDidChange(self);
	[self setNeedsLayout];
}

- (UILayoutPriority)contentCompressionResistancePriorityForAxis:(UILayoutConstraintAxis)axis
{
	_UIViewLayoutState *state = existingState(self);
	return state != nil ? state->compression[axis == UILayoutConstraintAxisVertical] : UILayoutPriorityDefaultHigh;
}

- (void)setContentCompressionResistancePriority:(UILayoutPriority)priority forAxis:(UILayoutConstraintAxis)axis
{
	if (layoutState(self)->compression[axis == UILayoutConstraintAxisVertical] == priority)
		return;
	layoutState(self)->compression[axis == UILayoutConstraintAxisVertical] = priority;
	_UIViewLayoutInputsDidChange(self);
	[self setNeedsLayout];
}

- (UIEdgeInsets)alignmentRectInsets
{
	return UIEdgeInsetsZero;
}

- (CGRect)alignmentRectForFrame:(CGRect)frame
{
	return UIEdgeInsetsInsetRect(frame, [self alignmentRectInsets]);
}

- (CGRect)frameForAlignmentRect:(CGRect)rect
{
	UIEdgeInsets insets = [self alignmentRectInsets];
	return CGRectMake(rect.origin.x - insets.left, rect.origin.y - insets.top,
	                  rect.size.width + insets.left + insets.right, rect.size.height + insets.top + insets.bottom);
}

/* Whether a constraint of this view or of its subviews may size it. */
- (BOOL)_holdsConstraints
{
	if ([[self constraints] count] > 0)
		return YES;
	for (UIView *subview in [self subviews])
		if ([subview _holdsConstraints])
			return YES;
	return NO;
}

- (CGSize)systemLayoutSizeFittingSize:(CGSize)targetSize
{
	return [self systemLayoutSizeFittingSize:targetSize withHorizontalFittingPriority:UILayoutPriorityFittingSizeLevel
	                 verticalFittingPriority:UILayoutPriorityFittingSizeLevel];
}

- (CGSize)systemLayoutSizeFittingSize:(CGSize)targetSize
          withHorizontalFittingPriority:(UILayoutPriority)horizontal
                verticalFittingPriority:(UILayoutPriority)vertical
{
	_UIViewNoteConstraintClass(self);
	[self updateConstraintsIfNeeded];
	updateSystemGuides(self);
	/* A view that no constraint sizes, and that has no size of its own, keeps
	 * the one it has: observed on macOS 26.7.3, Mac Catalyst. */
	CGSize intrinsic = [self intrinsicContentSize];
	if (intrinsic.width == UIViewNoIntrinsicMetric && intrinsic.height == UIViewNoIntrinsicMetric && ![self _holdsConstraints])
		return [self bounds].size;
	/* The contents of every view inside may give it its size here. */
	UIView *area = areaBeingSolved;
	areaBeingSolved = nil;
	CGSize size = DarlingLayoutSizeFitting(self, targetSize, horizontal, vertical);
	areaBeingSolved = area;
	return size;
}

#pragma mark - The engine's view of a view (CoreAutoLayout/DarlingLayoutItem.h)

- (BOOL)_mayBeLaidOutAlone { return NO; }
- (BOOL)_layoutIsAlone { return leftOut(self); }
- (BOOL)_needsDoubleUpdateConstraintsPass { return NO; }
- (void)_prepareForFirstIntrinsicContentSizeCalculation {}
- (void)_prepareForSecondIntrinsicContentSizeCalculationWithLayoutEngineBounds:(CGRect)bounds {}

- (BOOL)_layoutIsFlipped { return YES; }

- (NSEdgeInsets)_layoutMargins
{
	UIEdgeInsets margins = [self layoutMargins];
	return NSEdgeInsetsMake(margins.top, margins.left, margins.bottom, margins.right);
}

- (BOOL)_layoutIsRightToLeft
{
	static BOOL rtl;
	static dispatch_once_t once;
	dispatch_once(&once, ^{
		NSString *language = [[NSLocale preferredLanguages] firstObject];
		rtl = language != nil && [NSLocale characterDirectionForLanguage:language] == NSLocaleLanguageDirectionRightToLeft;
	});
	return rtl;
}

- (BOOL)_layoutIsDescendantOf:(UIView *)view { return [self isDescendantOfView:view]; }
- (float)_layoutHuggingPriorityForAxis:(NSInteger)axis { return [self contentHuggingPriorityForAxis:axis]; }
- (float)_layoutCompressionPriorityForAxis:(NSInteger)axis { return [self contentCompressionResistancePriorityForAxis:axis]; }
- (BOOL)_layoutIgnoresBoundsOrigin { return NO; }

/* For the system spacing between baselines. */
- (BOOL)_layoutLineHeight:(CGFloat *)height depth:(CGFloat *)depth lastLine:(BOOL)last
{
	UIView *text = last ? [self viewForLastBaselineLayout] : [self viewForFirstBaselineLayout];
	if (text != nil && text != self)
		return [text _layoutLineHeight:height depth:depth lastLine:last];
	if (![self isKindOfClass:[UILabel class]] && ![self isKindOfClass:[UITextField class]] && ![self isKindOfClass:[UITextView class]])
		return NO;
	UIFont *font = [(UILabel *)self font];
	if (font == nil)
		return NO;
	*height = [font lineHeight];
	*depth = -[font descender];
	return YES;
}

/* QUIRK: a baseline lies on a whole point, for the first line from the top and for
 * the last from the bottom of a line's rounded height.  Text fields have one in the
 * middle, text views that scroll and views that only have a font none.  A view that
 * names another one for its baseline has that one's.  Only the last is documented.
 * Evidence: black-box observation on macOS 26.7.3 (Mac Catalyst, tier 2).
 * Test: tests/src/uikit_baselines.m */
static CGFloat depthOfLine(UIFont *font)
{
	static char key;
	NSNumber *depth = objc_getAssociatedObject(font, &key);
	if (depth == nil) {
		UILabel *line = [[UILabel alloc] init];
		[line setFont:font];
		[line setText:@"x"];
		depth = @([line intrinsicContentSize].height - round([font ascender]));
		objc_setAssociatedObject(font, &key, depth, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	}
	return [depth doubleValue];
}

- (CGFloat)_layoutFirstBaselineOffsetFromTop
{
	UIView *view = [self viewForFirstBaselineLayout];
	if (view != nil && view != self) {
		CGFloat offset = [view _layoutFirstBaselineOffsetFromTop];
		if ([self isKindOfClass:[UIStackView class]])
			return offset + ([(UIStackView *)self isLayoutMarginsRelativeArrangement] ? [self layoutMargins].top : 0);
		return [view isDescendantOfView:self] ? [view convertPoint:CGPointMake(0, offset) toView:self].y : offset;
	}
	if ([self isKindOfClass:[UILabel class]])
		return round([[(UILabel *)self _fontOfBaseline:NO] ascender]);
	if ([self isKindOfClass:[UITextView class]] && ![(UITextView *)self isScrollEnabled])
		return [(UITextView *)self textContainerInset].top + round([[(UITextView *)self font] ascender]);
	if (![self isKindOfClass:[UITextField class]] && ![self isKindOfClass:[UIButton class]])
		return 0;
	UIFont *font = (UIFont *)[(id)self font];
	return round(MAX(0, ([self bounds].size.height - [font lineHeight]) / 2) + [font ascender]);
}

- (CGFloat)_layoutLastBaselineOffsetFromBottom
{
	UIView *view = [self viewForLastBaselineLayout];
	if (view != nil && view != self) {
		CGFloat offset = [view _layoutLastBaselineOffsetFromBottom];
		if ([self isKindOfClass:[UIStackView class]])
			return offset + ([(UIStackView *)self isLayoutMarginsRelativeArrangement] ? [self layoutMargins].bottom : 0);
		if (![view isDescendantOfView:self])
			return offset;
		CGRect bounds = [view bounds];
		return CGRectGetMaxY([self bounds]) - [view convertPoint:CGPointMake(0, CGRectGetMaxY(bounds) - offset) toView:self].y;
	}
	if ([self isKindOfClass:[UILabel class]]) {
		UIFont *font = [(UILabel *)self _fontOfBaseline:YES];
		return font != nil ? depthOfLine(font) : 0;
	}
	if ([self isKindOfClass:[UITextView class]] && ![(UITextView *)self isScrollEnabled])
		return [(UITextView *)self textContainerInset].bottom + depthOfLine([(UITextView *)self font]);
	if (![self isKindOfClass:[UITextField class]] && ![self isKindOfClass:[UIButton class]])
		return 0;
	CGFloat height = [self bounds].size.height;
	return height > 0 ? height - [self _layoutFirstBaselineOffsetFromTop] : depthOfLine((UIFont *)[(id)self font]);
}

- (CGSize)_intrinsicContentSizeForLayout { return [self intrinsicContentSize]; }

- (uint64_t)_intrinsicInvalidatedAt
{
	_UIViewLayoutState *state = existingState(self);
	return state != nil ? state->intrinsicInvalidatedAt : 0;
}

- (NSArray *)_layoutEngineGuides
{
	_UIViewLayoutState *state = existingState(self);
	NSMutableArray *guides = [NSMutableArray array];
	for (int i = 0; state != nil && i < SystemGuideCount; i++)
		if (state->system[i] != nil)
			[guides addObject:state->system[i]->guide];
	return guides;
}

- (NSArray *)_layoutEngineConstraints
{
	_UIViewLayoutState *state = existingState(self);
	NSMutableArray *constraints = [NSMutableArray array];
	for (int i = 0; state != nil && i < SystemGuideCount; i++)
		if (state->system[i] != nil)
			[constraints addObjectsFromArray:state->system[i]->constraints];
	return constraints;
}

- (void)_solverMovedSubview
{
	[self setNeedsLayout];
}

/* QUIRK: layout does not see the transform of a view, which moves and scales
 * only what is drawn. A view with constraints gets its size, and its center at
 * the middle of the solved rectangle, wherever its layer's anchor point is.
 * Constraints to a view placed by its frame use the place it would have without
 * the transform. Only partly documented. Evidence: black-box observation on
 * macOS 26.7.3 (Mac Catalyst, tier 2). Test: tests/src/uikit_layout_transform.m */
- (CGRect)_layoutPlacedFrame
{
	CGSize size = [self bounds].size;
	CGPoint center = [self center];
	CGPoint anchor = [self translatesAutoresizingMaskIntoConstraints] ? [[self layer] anchorPoint] : CGPointMake(0.5, 0.5);
	return CGRectMake(center.x - anchor.x * size.width, center.y - anchor.y * size.height, size.width, size.height);
}

- (void)_layoutPlaceAt:(CGRect)frame
{
	CGRect bounds = [self bounds];
	bounds.size = frame.size;
	[self setBounds:bounds];
	[self setCenter:CGPointMake(CGRectGetMidX(frame), CGRectGetMidY(frame))];
}

@end

#pragma mark - View controllers

@implementation UIViewController (UIViewControllerConstraintBasedLayout)

- (void)updateViewConstraints
{
	[[self viewIfLoaded] updateConstraints];
}

- (UIEdgeInsets)additionalSafeAreaInsets
{
	NSValue *value = objc_getAssociatedObject(self, &additionalSafeAreaKey);
	UIEdgeInsets insets = UIEdgeInsetsZero;
	[value getValue:&insets];
	return insets;
}

/* The safe areas of a view and those under it, to tell those that change; outer views come first. */
static void collectSafeAreas(UIView *view, NSMutableArray<UIView *> *views, NSMutableArray<NSValue *> *areas)
{
	UIEdgeInsets safe = [view safeAreaInsets];
	[views addObject:view];
	[areas addObject:[NSValue valueWithBytes:&safe objCType:@encode(UIEdgeInsets)]];
	for (UIView *subview in [view subviews])
		collectSafeAreas(subview, views, areas);
}

/* Makes a change to the safe area of a view and tells it and the views under it, each once and only if its own is another
 * one afterwards. */
void _UIKitChangeSafeArea(UIView *view, void (^change)(void))
{
	NSMutableArray<UIView *> *views = [NSMutableArray array];
	NSMutableArray<NSValue *> *areas = [NSMutableArray array];
	if (view != nil)
		collectSafeAreas(view, views, areas);
	change();
	if (view == nil)
		return;
	constraintsChanged(view);
	markAloneBelow(view);
	for (NSUInteger i = 0; i < [views count]; i++) {
		UIView *each = views[i];
		UIEdgeInsets old = UIEdgeInsetsZero, safe = [each safeAreaInsets];
		[areas[i] getValue:&old];
		if (UIEdgeInsetsEqualToEdgeInsets(old, safe))
			continue;
		_UIViewLayoutState *state = wantsSafeAreaChanges(each) ? layoutState(each) : existingState(each);
		/* A change inside one of these calls has told it. */
		if (state != nil && UIEdgeInsetsEqualToEdgeInsets(state->reportedSafeArea, safe))
			continue;
		if (state != nil)
			state->reportedSafeArea = safe;
		tellSafeAreaChanged(each);
		if ([each _viewController] != nil)
			[each setNeedsLayout];
	}
}

static void setControllerInsets(UIViewController *controller, const void *key, UIEdgeInsets insets)
{
	UIEdgeInsets old = UIEdgeInsetsZero;
	[objc_getAssociatedObject(controller, key) getValue:&old];
	if (UIEdgeInsetsEqualToEdgeInsets(old, insets))
		return;
	_UIKitChangeSafeArea([controller viewIfLoaded], ^{
		objc_setAssociatedObject(controller, key,
		                         [NSValue valueWithBytes:&insets objCType:@encode(UIEdgeInsets)],
		                         OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	});
}

- (void)setAdditionalSafeAreaInsets:(UIEdgeInsets)insets
{
	setControllerInsets(self, &additionalSafeAreaKey, insets);
}

/* What the bars of a container cover of this controller's view. */
- (void)_setContainerSafeAreaInsets:(UIEdgeInsets)insets
{
	setControllerInsets(self, &containerSafeAreaKey, insets);
}

@end

#pragma mark - Layout regions

@interface UIViewLayoutRegion ()
- (instancetype)_initWithKind:(int)kind;
@property (nonatomic, readonly) int _kind;
@end

@implementation UIViewLayoutRegion {
	int _kind;
}

- (instancetype)_initWithKind:(int)kind
{
	if ((self = [super init]))
		_kind = kind;
	return self;
}

- (int)_kind { return _kind; }

+ (UIViewLayoutRegion *)safeAreaLayoutRegionWithCornerAdaptation:(UIViewLayoutRegionAdaptivityAxis)axis
{
	return [[self alloc] _initWithKind:SystemGuideSafeArea];
}

+ (UIViewLayoutRegion *)marginsLayoutRegionWithCornerAdaptation:(UIViewLayoutRegionAdaptivityAxis)axis
{
	return [[self alloc] _initWithKind:SystemGuideMargins];
}

+ (UIViewLayoutRegion *)readableContentLayoutRegionWithCornerAdaptation:(UIViewLayoutRegionAdaptivityAxis)axis
{
	return [[self alloc] _initWithKind:SystemGuideReadable];
}

@end

@implementation UIView (LayoutRegions)

- (UILayoutGuide *)layoutGuideForLayoutRegion:(UIViewLayoutRegion *)region
{
	switch ([region _kind]) {
	case SystemGuideSafeArea: return [self safeAreaLayoutGuide];
	case SystemGuideReadable: return [self readableContentGuide];
	default: return [self layoutMarginsGuide];
	}
}

- (UIEdgeInsets)edgeInsetsForLayoutRegion:(UIViewLayoutRegion *)region
{
	return systemGuideInsets(self, [region _kind]);
}

- (NSDirectionalEdgeInsets)directionalEdgeInsetsForLayoutRegion:(UIViewLayoutRegion *)region
{
	UIEdgeInsets insets = [self edgeInsetsForLayoutRegion:region];
	BOOL rtl = [self _layoutIsRightToLeft];
	return NSDirectionalEdgeInsetsMake(insets.top, rtl ? insets.right : insets.left,
	                                   insets.bottom, rtl ? insets.left : insets.right);
}

@end
