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
/* The Auto Layout hooks UIKitCore's classes call, implemented in UIView+AutoLayout.m. */

#ifndef UIKITCORE_UIKITLAYOUTPRIVATE_H
#define UIKITCORE_UIKITLAYOUTPRIVATE_H

#import "UIKitPrivate.h"

NS_ASSUME_NONNULL_BEGIN

#define UIKIT_HIDDEN __attribute__((visibility("hidden")))

/* Something that the layout reads from the view changed; also its subviews. */
FOUNDATION_EXPORT void _UIViewLayoutInputsDidChange(UIView *view) UIKIT_HIDDEN;
/* The same for its frame or bounds, which each pass asks for. */
FOUNDATION_EXPORT void _UIViewGeometryDidChange(UIView *view) UIKIT_HIDDEN;
/* The bounds origin of a view whose contents are laid out without it changed. */
FOUNDATION_EXPORT void _UIViewDidScrollLayout(UIView *view) UIKIT_HIDDEN;
/* Has the next pass read the view again, without asking for one. */
FOUNDATION_EXPORT void _UIViewLayoutListsDidChange(UIView *view) UIKIT_HIDDEN;
FOUNDATION_EXPORT void _UIViewLayoutInsetsDidChange(UIView *view) UIKIT_HIDDEN;
FOUNDATION_EXPORT CGRect _UIKitBoundsBelowToolbar(UIView *container) UIKIT_HIDDEN;
FOUNDATION_EXPORT void _UIKitChangeSafeArea(UIView *view, void (^change)(void)) UIKIT_HIDDEN;
FOUNDATION_EXPORT void _UIViewLayoutSubviewAdded(UIView *superview, UIView *view) UIKIT_HIDDEN;
/* The view is about to leave superview: deactivate the constraints that tie its subtree
 * to views outside it. */
FOUNDATION_EXPORT void _UIViewWillLeaveSuperview(UIView *view, UIView *superview) UIKIT_HIDDEN;
/* Looks at what the view (or its controller) overrides, so that a hierarchy whose only
 * constraints come from -updateConstraints is laid out with the engine. */
FOUNDATION_EXPORT void _UIViewNoteConstraintClass(UIView *view) UIKIT_HIDDEN;
/* Brings constraints up to date and solves them for the hierarchy view is in. */
FOUNDATION_EXPORT void _UIViewApplyConstraintLayout(UIView *view) UIKIT_HIDDEN;
FOUNDATION_EXPORT BOOL _UIViewSetLayingOut(UIView *view, BOOL layingOut) UIKIT_HIDDEN;
FOUNDATION_EXPORT void _UIViewIntrinsicSizeDidInvalidate(UIView *view) UIKIT_HIDDEN;
/* The layout margins of a view whose own margins are these. */
FOUNDATION_EXPORT UIEdgeInsets _UIViewEffectiveLayoutMargins(UIView *view, UIEdgeInsets own) UIKIT_HIDDEN;
/* Marks that the hierarchy uses constraints. */
FOUNDATION_EXPORT void _UIViewSetUsesConstraints(void) UIKIT_HIDDEN;

@interface UIView (UIKitCoreLayoutPrivate)
/* Constraints and guides solved with the view's own but not listed by -constraints and
 * -layoutGuides. */
- (NSArray *)_layoutEngineGuides;
- (NSArray *)_layoutEngineConstraints;
/* UIKit's private two-pass hooks; applications' own views override them. */
- (BOOL)_needsDoubleUpdateConstraintsPass;
/* Whether the contents of a view of this kind have a layout pass of their own (cells, header and footer views). */
- (BOOL)_mayBeLaidOutAlone;
- (BOOL)_layoutIgnoresBoundsOrigin;
- (void)_prepareForFirstIntrinsicContentSizeCalculation;
- (void)_prepareForSecondIntrinsicContentSizeCalculationWithLayoutEngineBounds:(CGRect)bounds;
@end

@interface UILabel (UIKitCoreLayoutPrivate)
/* The font of the line that gives the first or last baseline, nil if there is none. */
- (nullable UIFont *)_fontOfBaseline:(BOOL)last;
@end

@interface UIStackView (UIKitCoreLayoutPrivate)
/* Whether the margins that the arrangement was made for are others now; it is made again then. */
- (BOOL)_checkArrangementMargins;
@end

@interface UILayoutGuide (UIKitCorePrivate)
- (void)_layoutSetFrame:(CGRect)frame;
@end

NS_ASSUME_NONNULL_END

/* Sets the height of a view controller's top or bottom layout guide view to
 * the inset at its edge (UILayoutSupport.m); does nothing for other views. */
void _UIKitUpdateLayoutSupport(UIView *view);

#endif /* UIKITCORE_UIKITLAYOUTPRIVATE_H */
