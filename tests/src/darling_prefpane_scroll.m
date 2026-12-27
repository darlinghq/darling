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

// GUI test of panes that are taller than the screen: the window of System Preferences (its window
// controller, compiled into the test) shows the installed Darling pane with 0, 3 and 30 classic
// programs recorded, and a tall pane of the test's own. The window has to stay on the screen and
// every control has to be reachable by scrolling. It writes ClassicKnownPrograms of
// org.darlinghq.classic and puts the previous list back. Needs a display.
// Build with SPWindowController.m, SPGridView.m, SPPane.m and SPPaneCatalog.m of
// src/SystemPreferences (-fobjc-arc, -I src/SystemPreferences, Cocoa and PreferencePanes).
#import <Cocoa/Cocoa.h>
#import <PreferencePanes/PreferencePanes.h>
#import "SPWindowController.h"

static int gFailures;
#define CHECK(cond, ...) do { \
	if (cond) printf("PASS: "); \
	else { gFailures++; printf("FAIL: "); } \
	printf(__VA_ARGS__); printf("\n"); \
} while (0)

static NSString * const kClassic = @"org.darlinghq.classic";
static NSString * const kDarlingPane = @"org.darlinghq.preference.darling";

static void Spin(double seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

static void CollectByToolTip(NSView *root, NSString *tip, NSMutableArray *found)
{
	if ([[root toolTip] isEqualToString:tip])
		[found addObject:root];
	for (NSView *sub in [root subviews])
		CollectByToolTip(sub, tip, found);
}

static NSControl *Control(SPWindowController *host, NSString *tip)
{
	NSMutableArray *found = [NSMutableArray array];
	CollectByToolTip([[host window] contentView], tip, found);
	return [found firstObject];
}

// Chooses the program in the Classic section's popup, as a user does
static void ChooseProgram(SPWindowController *host, int index)
{
	NSPopUpButton *popup = (NSPopUpButton *)Control(host, @"ClassicProgram");
	[popup selectItemAtIndex:index];
	[NSApp sendAction:[popup action] to:[popup target] from:popup];
	Spin(0.3);
}

static NSView *TitledButton(NSView *root, NSString *title)
{
	if ([root isKindOfClass:[NSButton class]] && [[(NSButton *)root title] isEqualToString:title])
		return root;
	for (NSView *sub in [root subviews]) {
		NSView *found = TitledButton(sub, title);
		if (found != nil)
			return found;
	}
	return nil;
}

static BOOL WindowOnScreen(NSWindow *window)
{
	NSRect frame = [window frame], visible = [[window screen] ?: [NSScreen mainScreen] visibleFrame];
	BOOL on = NSContainsRect(visible, frame);
	if (!on)
		printf("window %s, visible frame %s\n", [NSStringFromRect(frame) UTF8String], [NSStringFromRect(visible) UTF8String]);
	return on;
}

// The whole view can be seen: nothing clips it, and it is on the screen.
static BOOL Seen(NSView *view)
{
	if (view == nil || [view window] == nil)
		return NO;
	if (!NSContainsRect(NSInsetRect([view visibleRect], -1, -1), [view bounds]))
		return NO;
	NSRect inWindow = [view convertRect:[view bounds] toView:nil];
	NSRect onScreen = [[view window] convertRectToScreen:inWindow];
	return NSContainsRect([[[view window] screen] ?: [NSScreen mainScreen] visibleFrame], onScreen);
}

static BOOL Reach(NSView *view)
{
	[view scrollRectToVisible:[view bounds]];
	Spin(0.3);
	return Seen(view);
}

static NSString *DefaultsRead(NSString *key)
{
	CFPreferencesAppSynchronize((__bridge CFStringRef)kClassic);
	return CFBridgingRelease(CFPreferencesCopyAppValue((__bridge CFStringRef)key, (__bridge CFStringRef)kClassic));
}

static void SetKey(NSString *key, id value)
{
	CFPreferencesSetAppValue((__bridge CFStringRef)key, (__bridge CFPropertyListRef)value, (__bridge CFStringRef)kClassic);
	CFPreferencesAppSynchronize((__bridge CFStringRef)kClassic);
}

@interface TallPane : NSPreferencePane
@end
@implementation TallPane
- (NSView *)loadMainView
{
	NSView *main = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 500, 2000)];
	NSButton *bottom = [[NSButton alloc] initWithFrame:NSMakeRect(20, 10, 120, 26)];
	[bottom setTitle:@"Bottom"];
	[main addSubview:bottom];
	NSButton *top = [[NSButton alloc] initWithFrame:NSMakeRect(20, 1960, 120, 26)];
	[top setTitle:@"Top"];
	[top setAutoresizingMask:NSViewMinYMargin];
	[main addSubview:top];
	[self setMainView:main];
	return main;
}
@end

static SPPaneCatalog *gCatalog;

static SPWindowController *Show(NSString *anchor)
{
	SPWindowController *host = [[SPWindowController alloc] initWithCatalog:gCatalog];
	[host showWindow];
	Spin(0.5);
	[host showPane:[gCatalog paneWithIdentifier:kDarlingPane] anchor:anchor];
	Spin(1);
	return host;
}

int main(void)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
		[NSApp finishLaunching];
		NSMenu *menu = [[NSMenu alloc] init];
		NSMenuItem *item = [menu addItemWithTitle:@"Test" action:NULL keyEquivalent:@""];
		[item setSubmenu:[[NSMenu alloc] initWithTitle:@"Test"]];
		[NSApp setMainMenu:menu];
		[NSApp activateIgnoringOtherApps:YES];
		gCatalog = [[SPPaneCatalog alloc] initWithSearchDirectories:@[ @"/System/Library/PreferencePanes" ]
		                                                 groupsPath:@"/Applications/System Preferences.app/Contents/Resources/NSPrefPaneGroups.plist"];
		CHECK([gCatalog paneWithIdentifier:kDarlingPane] != nil, "the Darling pane is installed");
		printf("screen %s\n", [NSStringFromRect([[NSScreen mainScreen] visibleFrame]) UTF8String]);

		id before = DefaultsRead(@"ClassicKnownPrograms");
		for (NSNumber *number in @[ @0, @3, @30 ]) {
			int count = [number intValue];
			NSMutableDictionary *known = [NSMutableDictionary dictionary];
			for (int i = 0; i < count; i++)
				known[[NSString stringWithFormat:@"T%03d", i]] = [NSString stringWithFormat:@"Made-up Program %02d", i];
			SetKey(@"ClassicKnownPrograms", known);
			NSString *lastKey = count ? [NSString stringWithFormat:@"ClassicScreenDepth.T%03d", count - 1] : @"ClassicScreenSize";
			SetKey(lastKey, nil);

			SPWindowController *host = Show(@"classic");
			CHECK(WindowOnScreen([host window]), "%d programs: the window is on the screen", count);
			NSPopUpButton *first = (NSPopUpButton *)Control(host, @"ClassicScreenDepth");
			CHECK(Seen(first), "%d programs: the section starts at its top", count);
			NSPopUpButton *programs = (NSPopUpButton *)Control(host, @"ClassicProgram");
			CHECK(count ? [programs numberOfItems] == count && [programs isEnabled] : [programs numberOfItems] == 1 && ![programs isEnabled],
			      "%d programs: the program popup", count);
			if (count)
				ChooseProgram(host, count - 1);
			if ([[NSScreen mainScreen] visibleFrame].size.height >= 768)
				CHECK([first enclosingScrollView] == nil, "%d programs: the section fits a 768 point screen without scrolling", count);
			NSPopUpButton *last = (NSPopUpButton *)Control(host, count ? [NSString stringWithFormat:@"ClassicScreenSize.T%03d", count - 1] : lastKey);
			CHECK(count == 0 ? [last isEnabled] : Reach(last), "%d programs: the last row can be scrolled into view", count);
			CHECK(WindowOnScreen([host window]), "%d programs: the window is still on the screen", count);
			NSPopUpButton *depth = (NSPopUpButton *)Control(host, lastKey);
			Reach(depth);
			if (count) {
				[depth selectItemAtIndex:2];    // Same as for all programs, Automatic, Black & white
				[NSApp sendAction:[depth action] to:[depth target] from:depth];
				Spin(0.3);
				CHECK([[DefaultsRead(lastKey) description] isEqualToString:@"1"], "%d programs: the last program is set to black and white", count);
				CHECK([depth enclosingScrollView] != nil || Seen(depth), "%d programs: the row stays in view", count);
				SetKey(lastKey, nil);
			}

			if (count) {
				// the focus moving to a control below (as with Tab) scrolls it into view
				[[host window] makeFirstResponder:first];
				[first scrollRectToVisible:[first bounds]];
				Spin(0.3);
				[[host window] makeFirstResponder:last];
				Spin(0.3);
				CHECK(Seen(last), "%d programs: the focused control is scrolled into view", count);
			}

			[host showPane:[gCatalog paneWithIdentifier:kDarlingPane] anchor:@"keyboard"];
			Spin(0.5);
			NSView *keyboard = Control(host, @"ControlKeyActsAsCommand");
			CHECK(Seen(keyboard) && [keyboard enclosingScrollView] == nil, "%d programs: the short keyboard section has no scroll view", count);
			[host showPane:[gCatalog paneWithIdentifier:kDarlingPane] anchor:@"classic"];
			Spin(0.5);
			CHECK(Seen(Control(host, @"ClassicScreenDepth")), "%d programs: back in the section, it starts at its top", count);
			[host showPane:[gCatalog paneWithIdentifier:kDarlingPane] anchor:@"identity"];
			Spin(0.5);
			CHECK(Seen(TitledButton([[host window] contentView], @"Apply")) && Seen(TitledButton([[host window] contentView], @"Revert")),
			      "%d programs: Apply and Revert of the identity section are in view without scrolling", count);
			CHECK(WindowOnScreen([host window]), "%d programs: identity section, the window is on the screen", count);
			[[host window] orderOut:nil];
		}
		SetKey(@"ClassicKnownPrograms", before);

		// a pane of someone else that is taller than the screen
		SPWindowController *host = [[SPWindowController alloc] initWithCatalog:gCatalog];
		TallPane *tall = [[TallPane alloc] initWithBundle:[NSBundle mainBundle]];
		SPPane *entry = [gCatalog paneWithIdentifier:kDarlingPane];
		[[host valueForKey:@"controllers"] setObject:tall forKey:kDarlingPane];
		[host showWindow];
		Spin(0.5);
		[host showPane:entry];
		Spin(1);
		NSView *main = [tall mainView];
		CHECK(WindowOnScreen([host window]), "tall pane: the window is on the screen");
		CHECK([main enclosingScrollView] != nil && [main frame].size.height == 2000, "tall pane: it is in a scroll view at its full height");
		CHECK(Seen(TitledButton(main, @"Top")), "tall pane: it starts at its top");
		CHECK(Reach(TitledButton(main, @"Bottom")), "tall pane: the bottom can be scrolled into view");
		[main setFrameSize:NSMakeSize(500, 200)];
		Spin(0.5);
		CHECK([main enclosingScrollView] == nil && WindowOnScreen([host window]) && Seen(main), "tall pane made short: no scroll view");
		[main setFrameSize:NSMakeSize(500, 1500)];
		Spin(0.5);
		CHECK([main enclosingScrollView] != nil && [main frame].size.height == 1500 && WindowOnScreen([host window]), "and tall again: a scroll view again");
		[host leaveCurrentPane];
		CHECK([main superview] == nil || [main window] == nil, "leaving the pane takes its view out");

		printf("%s (%d failures)\n", gFailures ? "FAILED" : "OK", gFailures);
	}
	return gFailures != 0;
}
