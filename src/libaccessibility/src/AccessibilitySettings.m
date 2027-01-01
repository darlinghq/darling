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

#import <Accessibility/Accessibility.h>
#include <dispatch/dispatch.h>

extern const CFStringRef kAXSAccessibilityPreferenceDomain;

// Settings in the accessibility preferences of the user. The keys are those of macOS (Tier 2, black-box, macOS 26.7.3,
// libaccessibility_settings), but for the one of the subtitles.
// macOS also announces a change of this one by itself, under a name that is not known here.
static const CFStringRef kAccessibility = CFSTR("AccessibilityEnabled");
static const CFStringRef kApplicationAccessibility = CFSTR("ApplicationAccessibilityEnabled");
static const CFStringRef kAutomation = CFSTR("AutomationEnabled");
static const CFStringRef kCommandAndControl = CFSTR("CommandAndControlEnabled");
static const CFStringRef kSubtitles = CFSTR("AutomaticSubtitlesShowWhenLanguageMismatch"); // GUESS: macOS has another key.

static Boolean setting(CFStringRef key, Boolean byDefault)
{
	Boolean exists = false;
	Boolean value = CFPreferencesGetAppBooleanValue(key, kAXSAccessibilityPreferenceDomain, &exists);
	return exists ? value : byDefault;
}

static void set(CFStringRef key, Boolean value)
{
	CFPreferencesSetAppValue(key, value ? kCFBooleanTrue : kCFBooleanFalse, kAXSAccessibilityPreferenceDomain);
}

// Tells this process and the others.
// QUIRK: an observer in this process is told only after the setter has returned. Tier 2 (black-box), macOS 26.7.3,
// libaccessibility_settings. GUESS: on the main queue.
static void post(CFStringRef notification)
{
	dispatch_async(dispatch_get_main_queue(), ^{
		CFNotificationCenterPostNotification(CFNotificationCenterGetLocalCenter(), notification, NULL, NULL, true);
	});
	CFNotificationCenterPostNotification(CFNotificationCenterGetDarwinNotifyCenter(), notification, NULL, NULL, true);
}

Boolean _AXSAccessibilityEnabled(void)
{
	return setting(kAccessibility, false);
}

Boolean _AXSApplicationAccessibilityEnabled(void)
{
	return setting(kApplicationAccessibility, false);
}

Boolean _AXSCommandAndControlEnabled(void)
{
	return setting(kCommandAndControl, false);
}

Boolean _AXSAutomationEnabled(void)
{
	return setting(kAutomation, false);
}

// QUIRK: accessibility goes on and off together with automation, and the notification comes even if nothing changes.
// Tier 2 (black-box), macOS 26.7.3, libaccessibility_settings.
void _AXSSetAutomationEnabled(Boolean enabled)
{
	set(kAutomation, enabled);
	set(kApplicationAccessibility, enabled);
	set(kAccessibility, enabled);
	CFPreferencesAppSynchronize(kAXSAccessibilityPreferenceDomain);
	post(kAXSApplicationAccessibilityEnabledNotification);
}

// QUIRK: on unless the user turned it off. Tier 2 (black-box), macOS 26.7.3, libaccessibility_settings.
Boolean _AXSAutomaticSubtitlesShowWhenLanguageMismatch(void)
{
	return setting(kSubtitles, true);
}

void _AXSSetAutomaticSubtitlesShowWhenLanguageMismatch(Boolean enabled)
{
	enabled = enabled != 0;
	if (enabled == _AXSAutomaticSubtitlesShowWhenLanguageMismatch())
		return;
	set(kSubtitles, enabled);
	CFPreferencesAppSynchronize(kAXSAccessibilityPreferenceDomain);
	post(kAXSAutomaticSubtitlesShowWhenLanguageMismatchEnabledNotification);
}
