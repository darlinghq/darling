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
/* UIKitCore's internal accessibility interfaces: the defaults a class supplies
 * for properties nothing has set, and the hooks the AppKit bridge uses. */
#ifndef UIKITCORE_UIACCESSIBILITYPRIVATE_H
#define UIKITCORE_UIACCESSIBILITYPRIVATE_H

#import "UIKitPrivate.h"

NS_ASSUME_NONNULL_BEGIN

@interface NSObject (UIKitAccessibilityDefaults)
- (BOOL)_uiAXDefaultIsElement;
- (nullable NSString *)_uiAXDefaultLabel;
- (nullable NSString *)_uiAXDefaultValue;
- (UIAccessibilityTraits)_uiAXDefaultTraits;
- (CGRect)_uiAXDefaultFrame;
- (nullable NSArray *)_uiAXDefaultElements;
/* The elements of a container that is not itself an element: the elements
 * property, else the count/atIndex methods, else what the class supplies. */
- (nullable NSArray *)_uiAXContainedElements;
/* The value stored by a setter, ignoring blocks and defaults. */
- (nullable id)_uiAXStoredValueForKey:(NSString *)key;
- (void)_uiAXStoreValue:(nullable id)value forKey:(NSString *)key;
@end

FOUNDATION_EXPORT void _UIKitAccessibilitySetFocusedElement(id _Nullable element, NSString *technology) __attribute__((visibility("hidden")));
/* Performs what an assistive technology's "press" does on an element. */
FOUNDATION_EXPORT BOOL _UIKitAccessibilityPerformPress(id element) __attribute__((visibility("hidden")));

@interface UIAccessibilityCustomAction (UIKitCorePrivate)
- (BOOL)_perform;
@end

@interface UISlider (UIKitAccessibilityStep)
- (void)_stepValue:(float)direction;
@end

NS_ASSUME_NONNULL_END

#endif
