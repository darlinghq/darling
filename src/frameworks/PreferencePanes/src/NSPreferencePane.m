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

#import <PreferencePanes/NSPreferencePane.h>

// This file is compiled with ARC where the compiler is clang (see CMakeLists.txt). The ppc slice is built by GCC, which has
// no ARC: it takes the references with explicit retain and release, with the same ownership.
#if defined(__clang__)
#if __has_feature(objc_arc)
#define PREFPANE_ARC 1
#endif
#endif

#ifdef PREFPANE_ARC
#define PREFPANE_SET(variable, value) variable = (value)
#define PREFPANE_NEW(expression) (expression)
#else
#define PREFPANE_SET(variable, value) do { id prefpane_new = [(value) retain]; [variable release]; variable = prefpane_new; } while (0)
#define PREFPANE_NEW(expression) [(expression) autorelease]
#endif

NSString * const NSPreferencePaneDoUnselectNotification = @"NSPreferencePaneDoUnselectNotification";
NSString * const NSPreferencePaneCancelUnselectNotification = @"NSPreferencePaneCancelUnselectNotification";
NSString * const NSPreferencePaneSwitchToPaneNotification = @"NSPreferencePaneSwitchToPaneNotification";
NSString * const NSPreferencePrefPaneIsAvailableNotification = @"NSPreferencePrefPaneIsAvailableNotification";
NSString * const NSPreferencePaneUpdateHelpMenuNotification = @"NSPreferencePaneUpdateHelpMenuNotification";

NSString * const NSPrefPaneHelpMenuInfoPListKey = @"NSPrefPaneHelpAnchors";
NSString * const NSPrefPaneHelpMenuTitleKey = @"title";
NSString * const NSPrefPaneHelpMenuAnchorKey = @"anchor";

// The nib name used when the bundle's Info.plist has no NSMainNibFile.
static NSString * const kDefaultMainNibName = @"Main";

// This file is compiled with ARC (see CMakeLists.txt), so the instance variables of the
// pane are strong in its ivar layout.
//
// QUIRK: the instance variables of a pane are strong references. A value stored with
// object_setIvar() is retained by the pane, and the old value released; for a class
// with manually managed instance variables object_setIvar() does not retain, and a nib
// connects an outlet that has no setter with the same ownership. So after a nib connects
// _window, _initialKeyView, _firstKeyView and _lastKeyView, the pane owns a reference
// to each, which it gives up when it is freed.
// Evidence: black-box observation (tier 2) on macOS 10.14.4 (x86_64 and i386) and
// 26.7.3: object_setIvar() on a pane raises the retain count of the value and storing
// nil lowers it again, unlike on a plain NSObject subclass; with the pane as the nib
// owner all four outlet objects have one reference more than with a plain owner of the
// same layout, while an owner class compiled with ARC gets the same extra reference.
// The pane responds to none of set_window:, set_initialKeyView:, set_firstKeyView:
// and set_lastKeyView:, and nib loading calls no setValue:forKey: on it.
// Test: test_quirk_nib_outlets_are_retained_by_the_pane (tests/src/preferencepanes.m),
// tests/src/nib_outlet_ownership.m

@implementation NSPreferencePane

#ifndef PREFPANE_ARC
- (void)dealloc
{
	[_window release];
	[_initialKeyView release];
	[_firstKeyView release];
	[_lastKeyView release];
	[_mainView release];
	[_bundle release];
	[_reserved1 release];
	[_reserved2 release];
	[_reserved3 release];
	[super dealloc];
}
#endif

- (instancetype)initWithBundle:(NSBundle *)bundle
{
	if ((self = [super init])) {
		PREFPANE_SET(_bundle, bundle);
	}
	return self;
}

- (NSBundle *)bundle
{
	return _bundle;
}

- (NSString *)mainNibName
{
	id name = [_bundle objectForInfoDictionaryKey:@"NSMainNibFile"];

	// QUIRK: a bundle without an NSMainNibFile entry gets the nib name "Main"
	// instead of nil, and an empty entry is passed on as the empty name.
	// Evidence: black-box observation (tier 2) on macOS 10.14.4 and 26.7.3,
	// with a probe that instantiates a test pane in a bundle without the key.
	// Test: test_quirk_main_nib_name_defaults_to_main (tests/src/preferencepanes.m)
	if (![name isKindOfClass:[NSString class]])
		return kDefaultMainNibName;
	return name;
}

- (NSView *)loadMainView
{
	NSString *path = [_bundle pathForResource:[self mainNibName] ofType:@"nib"];

	if (!path || ![NSBundle loadNibFile:path externalNameTable:[NSDictionary dictionaryWithObject:self forKey:NSNibOwner] withZone:nil]) {
		NSLog(@"[NSPreferencePane loadMainView]: Could not load nib at \"%@\"", path);
		// the declared result is nonnull: an empty view stands in for the missing one,
		// while the main view stays unset and nothing is assigned
		return PREFPANE_NEW([[NSView alloc] init]);
	}

	[self assignMainView];
	[self mainViewDidLoad];
	return [self mainView];
}

- (void)mainViewDidLoad
{
}

- (void)assignMainView
{
	if (!_window) {
		NSLog(@"The _window outlet is not connected");
		return;
	}

	// take the content view out of the window; the window then has no use
	NSView *content = [_window contentView];
	[content removeFromSuperview];
	[self setMainView:content];

	PREFPANE_SET(_window, nil);
}

- (void)willSelect
{
}

- (void)didSelect
{
	PREFPANE_SET(_reserved1, [NSNumber numberWithBool:YES]);
}

- (NSPreferencePaneUnselectReply)shouldUnselect
{
	return NSUnselectNow;
}

- (void)replyToShouldUnselect:(BOOL)shouldUnselect
{
	[[NSNotificationCenter defaultCenter] postNotificationName:(shouldUnselect ? NSPreferencePaneDoUnselectNotification : NSPreferencePaneCancelUnselectNotification) object:self];
}

- (void)willUnselect
{
}

- (void)didUnselect
{
	PREFPANE_SET(_reserved1, nil);
}

- (NSView *)mainView
{
	return _mainView;
}

- (void)setMainView:(NSView *)view
{
	PREFPANE_SET(_mainView, view);
}

- (NSView *)initialKeyView
{
	return _initialKeyView;
}

- (void)setInitialKeyView:(NSView *)view
{
	PREFPANE_SET(_initialKeyView, view);
}

- (NSView *)firstKeyView
{
	return _firstKeyView;
}

- (void)setFirstKeyView:(NSView *)view
{
	PREFPANE_SET(_firstKeyView, view);
}

- (NSView *)lastKeyView
{
	return _lastKeyView;
}

- (void)setLastKeyView:(NSView *)view
{
	PREFPANE_SET(_lastKeyView, view);
}

- (BOOL)autoSaveTextFields
{
	return YES;
}

- (BOOL)isSelected
{
	return [_reserved1 boolValue];
}

- (void)updateHelpMenuWithArray:(NSArray *)items
{
	// QUIRK: the notification's object is the array of help items itself
	// (nil for a nil array), not the pane, and it has no user info.
	// Evidence: black-box observation (tier 2) on macOS 10.14.4 and 26.7.3,
	// with a probe that observes the default notification center.
	// Test: test_quirk_update_help_menu_notification_object (tests/src/preferencepanes.m)
	[[NSNotificationCenter defaultCenter] postNotificationName:NSPreferencePaneUpdateHelpMenuNotification object:items];
}

@end
