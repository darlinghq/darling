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

#import <Accessibility/AXSettings.h>

// String values from a black-box probe on macOS 26.1 (public symbols, dlsym/NSLog).
// Test: tests/src/accessibility_settings_notifications.m
NSNotificationName const AXAnimatedImagesEnabledDidChangeNotification = @"com.apple.accessibility.reduce.motion.autoplay.animated.images.status";
NSNotificationName const AXPrefersHorizontalTextLayoutDidChangeNotification = @"com.apple.accessibility.prefers.horizontal.text";
NSNotificationName const AXPrefersNonBlinkingTextInsertionIndicatorDidChangeNotification = @"com.apple.accessibility.non.blinking.cursor.status";
NSNotificationName const AXPrefersActionSliderAlternativeDidChangeNotification = @"com.apple.accessibility.prefer.action.slider.alternative.status";
NSNotificationName const AXShowBordersEnabledStatusDidChangeNotification = @"NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification";

// Darling has no accessibility settings store; macOS 26.1 returns NO by default (probe P4, 4 runs).
BOOL AXPrefersNonBlinkingTextInsertionIndicator(void)
{
    return NO;
}
