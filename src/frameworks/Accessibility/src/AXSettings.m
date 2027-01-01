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

#import <Accessibility/AXRequest.h>
#import <Accessibility/AXSettings.h>

// Observed on macOS 26.7.3: animated images are enabled by default; this is the notification's value there.
NSNotificationName const AXAnimatedImagesEnabledDidChangeNotification =
    @"com.apple.accessibility.reduce.motion.autoplay.animated.images.status";

// String values from a black-box probe on macOS 26.1 (public symbols, dlsym/NSLog).
// Test: tests/src/accessibility_settings_notifications.m
NSNotificationName const AXPrefersHorizontalTextLayoutDidChangeNotification =
    @"com.apple.accessibility.prefers.horizontal.text";
NSNotificationName const AXPrefersNonBlinkingTextInsertionIndicatorDidChangeNotification =
    @"com.apple.accessibility.non.blinking.cursor.status";
NSNotificationName const AXPrefersActionSliderAlternativeDidChangeNotification =
    @"com.apple.accessibility.prefer.action.slider.alternative.status";
NSNotificationName const AXShowBordersEnabledStatusDidChangeNotification =
    @"NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification";

// Values read via dlsym on macOS 26 (arm64e).
// Test: tests/src/accessibility-technology-constants.m
NSString * const AXTechnologyAutomation = @"Automation";
NSString * const AXTechnologyFullKeyboardAccess = @"FullKeyboardAccess";
NSString * const AXTechnologyHoverText = @"HoverText";
NSString * const AXTechnologySpeakScreen = @"SpeakScreen";
NSString * const AXTechnologySwitchControl = @"SwitchControl";
NSString * const AXTechnologyVoiceControl = @"VoiceControl";
NSString * const AXTechnologyVoiceOver = @"VoiceOver";
NSString * const AXTechnologyZoom = @"Zoom";

BOOL AXAnimatedImagesEnabled(void)
{
    return YES;
}

// Darling has no accessibility settings store; each getter returns the default observed on
// a fresh user account with no accessibility settings changed:
// - AXPrefersNonBlinkingTextInsertionIndicator: NO on macOS 26.1 (probe P4, 4 runs).
// - AXPrefersHorizontalTextLayout, AXPrefersActionSliderAlternative, AXShowBordersEnabled:
//   NO (0) on macOS 26.7.3 (25G342), printed twice by a public-API program
//   (https://github.com/cristim/darling/actions/runs/51436361588). Behaviour after a settings
//   change was not measured.
BOOL AXPrefersHorizontalTextLayout(void)
{
    return NO;
}

BOOL AXPrefersNonBlinkingTextInsertionIndicator(void)
{
    return NO;
}

BOOL AXPrefersActionSliderAlternative(void)
{
    return NO;
}

BOOL AXShowBordersEnabled(void)
{
    return NO;
}
