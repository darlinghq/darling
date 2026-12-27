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
/* Internal interfaces of the traits, appearance and control classes. */
#ifndef UIKITCORE_APPEARANCEPRIVATE_H
#define UIKITCORE_APPEARANCEPRIVATE_H

#import <UIKit/UIKit.h>
#import <UIKitMacHelper/UIMHAppearance.h>

NS_ASSUME_NONNULL_BEGIN

@interface UIView (UIKitCoreTraits)
- (void)_traitsMayHaveChanged;
@end

@interface UIWindowScene (DarlingTraits)
/* Tells those who registered for the scene's traits, then its windows. */
- (void)_traitsMayHaveChanged;
@end

/* Applies the recorded UIAppearance customisations to a view that entered a window. */
FOUNDATION_EXPORT void _UIKitApplyAppearance(UIView *view) __attribute__((visibility("hidden")));
/* A bar calls this for each item before it makes the item's view. */
FOUNDATION_EXPORT void _UIKitApplyBarItemAppearance(UIBarItem *item, UIView *bar) __attribute__((visibility("hidden")));
/* The traits of the system, without any override. */
FOUNDATION_EXPORT UITraitCollection *_UIKitSystemTraits(void) __attribute__((visibility("hidden")));
FOUNDATION_EXPORT void _UIKitSystemTraitsDidChange(void) __attribute__((visibility("hidden")));

NS_ASSUME_NONNULL_END

#endif
