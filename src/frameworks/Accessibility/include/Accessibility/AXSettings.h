/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _ACCESSIBILITY_AXSETTINGS_H_
#define _ACCESSIBILITY_AXSETTINGS_H_

#import <Accessibility/AXFoundation.h>

NS_ASSUME_NONNULL_BEGIN

// Posted when the matching accessibility preference changes. The names are exported data of the
// public Accessibility API.
// The user's "prefers non-blinking text insertion indicator" setting.
AX_EXTERN BOOL AXPrefersNonBlinkingTextInsertionIndicator(void);

AX_EXTERN NSNotificationName const AXAnimatedImagesEnabledDidChangeNotification;
AX_EXTERN NSNotificationName const AXPrefersHorizontalTextLayoutDidChangeNotification;
AX_EXTERN NSNotificationName const AXPrefersNonBlinkingTextInsertionIndicatorDidChangeNotification;
AX_EXTERN NSNotificationName const AXPrefersActionSliderAlternativeDidChangeNotification;
AX_EXTERN NSNotificationName const AXShowBordersEnabledStatusDidChangeNotification;

NS_ASSUME_NONNULL_END

#endif /* _ACCESSIBILITY_AXSETTINGS_H_ */
