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

// GUI test of Darling.prefPane (src/prefpanes/Darling): the test loads the installed pane like
// System Preferences does (NSBundle, principal class, loadMainView, willSelect, didSelect), puts
// its main view in a window of its own and operates the controls the way a user does (a popup
// item is chosen and its action sent, a text field is edited and ends editing, a button is
// clicked). What the pane wrote is read back through the defaults tool in other processes, so
// the test sees the files the way every application does. It changes keys of the test domain
// (org.darlinghq.test.app), org.darlinghq.AppKit, org.darlinghq.classic and the system-wide
// platform and security domains, and puts every one of them back to unset (the classic launcher's
// list of programs is put back as it was). Needs a display (X11, or Wayland with
// DARLING_APPKIT_BACKEND=wayland).
// usage: darling_prefpane [seconds]: with an argument the Classic section stays on show that many
// seconds, with a depth and a size chosen for one program, for a photograph of the window
#import <Cocoa/Cocoa.h>
#import <PreferencePanes/PreferencePanes.h>

static int gFailures;
#define CHECK(cond, ...) do { \
	if (cond) printf("PASS: %s\n", #cond); \
	else { gFailures++; printf("FAIL: %s: ", #cond); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

static NSString * const kPanePath = @"/System/Library/PreferencePanes/Darling.prefPane";
static NSString * const kAppKit = @"org.darlinghq.AppKit";
static NSString * const kPlatformFile = @"/Library/Preferences/org.darlinghq.platform";
static NSString * const kSecurityFile = @"/Library/Preferences/org.darlinghq.security";
static NSString * const kTestApplication = @"org.darlinghq.test.app";
static NSString * const kClassic = @"org.darlinghq.classic";

static void Spin(double seconds)
{
	[[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}

// Runs a tool and returns what it wrote to standard output (and its status).
static NSString *Run(NSString *tool, NSArray *args, int *status)
{
	NSTask *t = [[NSTask alloc] init];
	NSPipe *out = [NSPipe pipe];
	[t setLaunchPath:tool];
	[t setArguments:args];
	[t setStandardOutput:out];
	[t setStandardError:[NSFileHandle fileHandleWithNullDevice]];
	[t launch];
	NSData *data = [[out fileHandleForReading] readDataToEndOfFile];
	[t waitUntilExit];
	if (status) *status = [t terminationStatus];
	NSString *s = [[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding];
	return [s stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
}

// `defaults read <domain> <key>`; nil when the key is not set
static NSString *DefaultsRead(NSString *domain, NSString *key)
{
	int status;
	NSString *value = Run(@"/usr/bin/defaults", @[ @"read", domain, key ], &status);
	return status == 0 ? value : nil;
}

// `defaults write <domain> <key> -dict k1 v1 k2 v2 ...` for a dictionary of strings
static void WriteDictionary(NSString *domain, NSString *key, NSDictionary *dict)
{
	// not through the defaults tool, which reads a value with parentheses as a list: the names of programs have any character
	CFPreferencesSetAppValue((__bridge CFStringRef)key, (__bridge CFDictionaryRef)dict, (__bridge CFStringRef)domain);
	CFPreferencesAppSynchronize((__bridge CFStringRef)domain);
}

static NSString *DefaultsType(NSString *domain, NSString *key)
{
	int status;
	NSString *value = Run(@"/usr/bin/defaults", @[ @"read-type", domain, key ], &status);
	return status == 0 ? value : nil;
}

// hw.model as a newly started process sees it, once it is `expected` (waits up to ten seconds)
static NSString *WaitForModel(NSString *expected)
{
	NSString *model = nil;
	for (int i = 0; i < 40; i++) {
		model = Run(@"/usr/sbin/sysctl", @[ @"-n", @"hw.model" ], NULL);
		if ([model isEqualToString:expected]) break;
		Spin(0.25);
	}
	return model;
}

static NSView *FindByToolTip(NSView *root, NSString *tip, Class kind)
{
	if ([[root toolTip] isEqualToString:tip] && (kind == Nil || [root isKindOfClass:kind]))
		return root;
	for (NSView *sub in [root subviews]) {
		NSView *found = FindByToolTip(sub, tip, kind);
		if (found) return found;
	}
	return nil;
}

// The n-th (from 0) control carrying the tool tip
static void CollectByToolTip(NSView *root, NSString *tip, NSMutableArray *found)
{
	if ([[root toolTip] isEqualToString:tip])
		[found addObject:root];
	for (NSView *sub in [root subviews])
		CollectByToolTip(sub, tip, found);
}

// the host's convention for the anchor of an x-apple.systempreferences URL
@protocol AnchorPane <NSObject>
- (void)handleSystemPreferencesAnchor:(NSString *)anchor;
@end

static NSWindow *gWindow;
static NSPreferencePane *gPane;

static NSView *Control(NSString *key, NSUInteger index)
{
	NSMutableArray *found = [NSMutableArray array];
	CollectByToolTip([gPane mainView], key, found);
	return index < [found count] ? found[index] : nil;
}

// the list of sections on the left
static NSTableView *Sidebar(void)
{
	NSMutableArray *queue = [NSMutableArray arrayWithObject:[gPane mainView]];
	while ([queue count]) {
		NSView *v = queue[0];
		[queue removeObjectAtIndex:0];
		if ([v isKindOfClass:[NSTableView class]])
			return (NSTableView *)v;
		[queue addObjectsFromArray:[v subviews]];
	}
	return nil;
}

static NSString *SectionTitleAtRow(NSInteger row)
{
	NSTableView *list = Sidebar();
	return [[list dataSource] tableView:list objectValueForTableColumn:[[list tableColumns] objectAtIndex:0] row:row];
}

// the identifier (the lower-case title) of the section the list has selected
static NSString *SelectedSection(void)
{
	return [SectionTitleAtRow([Sidebar() selectedRow]) lowercaseString];
}

// Every one-line label of the section must show its whole text: the cell wraps, so the last word of a text that is too wide
// for the label is below it, out of sight.
static void CheckLabels(NSView *root)
{
	for (NSView *view in [root subviews]) {
		CheckLabels(view);
		NSTextField *label = (NSTextField *)view;
		if (![view isKindOfClass:[NSTextField class]] || [label isEditable] || [view frame].size.height > 20 || [view isHiddenOrHasHiddenAncestor])
			continue;
		CGFloat needed = [[label cell] cellSizeForBounds:NSMakeRect(0, 0, 10000, 10000)].width;
		CHECK(needed <= [label frame].size.width, "\"%s\" needs %g points and has %g", [[label stringValue] UTF8String], needed, [label frame].size.width);
	}
}

static void Anchor(NSString *anchor)
{
	[(id<AnchorPane>)gPane handleSystemPreferencesAnchor:anchor];
	Spin(0.3);
}

// What a user does with a popup: choose an item, and the control sends its action
static void ChooseItem(NSPopUpButton *popup, NSInteger index)
{
	[popup selectItemAtIndex:index];
	[NSApp sendAction:[popup action] to:[popup target] from:popup];
	Spin(0.3);
}

static void TypeInto(NSTextField *field, NSString *text)
{
	[gWindow makeFirstResponder:field];
	NSText *editor = [field currentEditor];
	if (editor == nil) {
		[field selectText:nil];
		editor = [field currentEditor];
	}
	[editor setString:text];
	[gWindow makeFirstResponder:gWindow];
	Spin(0.4);
}

// Chooses a classic program in the Classic section's popup, by the creator code in its title
static BOOL ChooseProgram(NSString *creator)
{
	NSPopUpButton *popup = (NSPopUpButton *)Control(@"ClassicProgram", 0);
	NSString *wanted = [NSString stringWithFormat:@"(%@)", creator];
	for (NSInteger i = 0; i < [popup numberOfItems]; i++)
		if ([[popup itemTitleAtIndex:i] rangeOfString:wanted].location != NSNotFound) {
			ChooseItem(popup, i);
			return YES;
		}
	return NO;
}

static void Click(NSButton *button)
{
	[NSApp sendAction:[button action] to:[button target] from:button];
	Spin(1);
}

static NSButton *ButtonTitled(NSString *title)
{
	NSMutableArray *queue = [NSMutableArray arrayWithObject:[gPane mainView]];
	while ([queue count]) {
		NSView *v = queue[0];
		[queue removeObjectAtIndex:0];
		if ([v isKindOfClass:[NSButton class]] && ![v isKindOfClass:[NSPopUpButton class]] && [[(NSButton *)v title] isEqualToString:title])
			return (NSButton *)v;
		[queue addObjectsFromArray:[v subviews]];
	}
	return nil;
}

int main(int argc, char **argv)
{
	@autoreleasepool {
		[NSApplication sharedApplication];
		[NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

		NSBundle *bundle = [NSBundle bundleWithPath:kPanePath];
		CHECK(bundle != nil, "the pane is installed at %s", [kPanePath UTF8String]);
		if (!bundle) return 1;
		CHECK([[bundle bundleIdentifier] isEqualToString:@"org.darlinghq.preference.darling"], "identifier %s", [[bundle bundleIdentifier] UTF8String]);
		CHECK([[bundle objectForInfoDictionaryKey:@"NSPrefPaneIconLabel"] isEqualToString:@"Darling"], "label");
		// System Preferences shows the bundle name as the window title and the icon label in the grid
		CHECK([[bundle objectForInfoDictionaryKey:@"CFBundleName"] isEqualToString:@"Darling System Preferences"], "the bundle name is the window title: %s", [[bundle objectForInfoDictionaryKey:@"CFBundleName"] UTF8String]);
		NSString *icon = [bundle objectForInfoDictionaryKey:@"NSPrefPaneIconFile"];
		NSImage *iconImage = icon ? [[NSImage alloc] initWithContentsOfFile:[bundle pathForResource:icon ofType:@"icns"]] : nil;
		CHECK(iconImage != nil && [iconImage size].width > 0, "NSPrefPaneIconFile names an icon that loads");
		CHECK([[bundle objectForInfoDictionaryKey:@"NSPrefPaneSearchParameters"] length] > 0, "search parameters");
		CHECK([bundle load] && [[bundle principalClass] isSubclassOfClass:[NSPreferencePane class]], "the principal class is an NSPreferencePane");

		// a clean start: none of the keys the test changes is set
		for (NSString *key in @[ @"ControlKeyActsAsCommand", @"DisplayBackend", @"X11BackingScale", @"DarlingMenuBarStyle", @"DarlingInWindowMenuBar", @"DarlingControlLook", @"TerminateAfterLastWindowClosed" ])
			Run(@"/usr/bin/defaults", @[ @"delete", kAppKit, key ], NULL);
		Run(@"/usr/bin/defaults", @[ @"delete", kTestApplication ], NULL);
		// the classic launcher's list of the programs it started: the test adds two programs of its own
		CFPreferencesAppSynchronize((__bridge CFStringRef)kClassic);
		id knownBefore = CFBridgingRelease(CFPreferencesCopyAppValue(CFSTR("ClassicKnownPrograms"), (__bridge CFStringRef)kClassic));
		for (NSString *key in @[ @"ClassicScreenDepth", @"ClassicScreenDepth.TSTa", @"ClassicScreenDepth.TSTb", @"ClassicScreenSize", @"ClassicScreenSize.TSTa",
		                          @"ClassicRememberedDepth.TSTa", @"ClassicRememberedDepth.TSTb",
		                          @"ClassicControlLook", @"ClassicControlLook.TSTa", @"ClassicControlLook.TSTb",
		                          @"ClassicFonts", @"ClassicFonts.TSTa", @"ClassicFonts.TSTb", @"ClassicFontNames" ])
			Run(@"/usr/bin/defaults", @[ @"delete", kClassic, key ], NULL);
		NSMutableDictionary *known = [NSMutableDictionary dictionaryWithDictionary:[knownBefore isKindOfClass:[NSDictionary class]] ? knownBefore : @{}];
		known[@"TSTb"] = @"Second Test Program";
		known[@"TSTa"] = @"A Test Program";
		WriteDictionary(kClassic, @"ClassicKnownPrograms", known);

		gPane = [[[bundle principalClass] alloc] initWithBundle:bundle];
		NSView *view = [gPane loadMainView];
		CHECK(view != nil && view == [gPane mainView], "loadMainView builds the main view without a nib");
		gWindow = [[NSWindow alloc] initWithContentRect:NSMakeRect(100, 100, [view frame].size.width, [view frame].size.height)
		                                      styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
		[gWindow setContentView:view];
		[gWindow makeKeyAndOrderFront:nil];
		[gPane willSelect];
		[gPane didSelect];
		Spin(1);
		CHECK([gPane isSelected], "didSelect");

		// the controls of the section on show are in the window's key view loop, so Tab reaches them; popups
		// only with full keyboard access, as on macOS
		{
			Anchor(@"identity");
			NSTextField *model = (NSTextField *)Control(@"Model", 0);
			NSTextField *product = (NSTextField *)Control(@"ProductName", 0);
			CHECK([model nextValidKeyView] == product, "the next key view after Model is Product name");
			[gWindow makeFirstResponder:model];
			[[model currentEditor] doCommandBySelector:@selector(insertTab:)];
			Spin(0.3);
			CHECK([product currentEditor] != nil, "Tab in the Model field moves to Product name");
			[gWindow makeFirstResponder:gWindow];
			Anchor(@"keyboard");
		}

		// sections and anchors
		CHECK(Sidebar() != nil && [Sidebar() numberOfRows] == 10, "the list has ten sections");
		NSMutableArray *ids = [NSMutableArray array];
		for (NSInteger row = 0; row < [Sidebar() numberOfRows]; row++) [ids addObject:SectionTitleAtRow(row)];
		CHECK([ids isEqualToArray:(@[ @"Keyboard", @"Display", @"Files", @"Graphics", @"Sound", @"Identity", @"Security", @"Metal", @"Classic", @"Applications" ])], "section order %s", [[ids description] UTF8String]);
		CHECK([SelectedSection() isEqualToString:@"keyboard"] && Control(@"ControlKeyActsAsCommand", 0) != nil, "the first section is shown at the start");
		// every row of the list has its own icon of the size of a source list's
		NSMutableSet *icons = [NSMutableSet set];
		BOOL iconsOK = YES;
		for (NSInteger row = 0; row < [Sidebar() numberOfRows]; row++) {
			NSTableColumn *column = [[Sidebar() tableColumns] objectAtIndex:0];
			NSCell *cell = [column dataCellForRow:row];
			[(id<NSTableViewDelegate>)[Sidebar() delegate] tableView:Sidebar() willDisplayCell:cell forTableColumn:column row:row];
			NSImage *icon = [cell image];
			NSData *tiff = [icon TIFFRepresentation];
			if (icon == nil || [icon size].width < 16 || [icon size].width > 18 || [icon size].height < 16 || [icon size].height > 18 || [tiff length] == 0) iconsOK = NO;
			else [icons addObject:tiff];
		}
		for (NSInteger i = 0; i < 10; i++) {
			[Sidebar() selectRowIndexes:[NSIndexSet indexSetWithIndex:i] byExtendingSelection:NO];
			Spin(0.1);
			CheckLabels([gPane mainView]);
		}
		[Sidebar() selectRowIndexes:[NSIndexSet indexSetWithIndex:0] byExtendingSelection:NO];
		Spin(0.1);
		CHECK(iconsOK && [icons count] == 10, "each of the ten rows has an icon of 16 to 18 points, and they differ (%lu distinct)", (unsigned long)[icons count]);
		// the user picks rows in the list
		[Sidebar() selectRowIndexes:[NSIndexSet indexSetWithIndex:7] byExtendingSelection:NO];
		Spin(0.3);
		CHECK([SelectedSection() isEqualToString:@"metal"] && Control(@"LogStatistics", 0) != nil && Control(@"ControlKeyActsAsCommand", 0) == nil, "selecting a row shows that section only");
		[Sidebar() selectRowIndexes:[NSIndexSet indexSetWithIndex:0] byExtendingSelection:NO];
		Spin(0.3);
		Anchor(@"Security");
		CHECK([SelectedSection() isEqualToString:@"security"], "anchor Security selects the security section: %s", [SelectedSection() UTF8String]);
		Anchor(@"DesktopFileChooser");
		CHECK([SelectedSection() isEqualToString:@"files"], "the key of a setting selects its section: %s", [SelectedSection() UTF8String]);
		Anchor(@"sound");
		CHECK([SelectedSection() isEqualToString:@"sound"] && Control(@"SoundOutputList", 0) != nil, "the sound anchor shows the Sound section");
		Anchor(@"Application lifecycle");
		CHECK([SelectedSection() isEqualToString:@"applications"], "the issue's group name works: %s", [SelectedSection() UTF8String]);
		Anchor(@"no-such-anchor");
		CHECK([SelectedSection() isEqualToString:@"applications"], "an unknown anchor leaves the section as it is");

		// the pane's height follows the section (the host resizes its window to it)
		Anchor(@"keyboard");
		double keyboardHeight = [view frame].size.height;
		Anchor(@"identity");
		double identityHeight = [view frame].size.height;
		CHECK(identityHeight > keyboardHeight + 100, "the main view is taller for the identity section (%g) than for the keyboard section (%g)", identityHeight, keyboardHeight);

		// a boolean user setting: shows the documented default, writes, and removes the key for Default
		Anchor(@"keyboard");
		NSPopUpButton *control = (NSPopUpButton *)Control(@"ControlKeyActsAsCommand", 0);
		CHECK([control isKindOfClass:[NSPopUpButton class]], "ControlKeyActsAsCommand is a popup");
		CHECK([[[control itemAtIndex:0] title] isEqualToString:@"Default (Off)"] && [control indexOfSelectedItem] == 0, "unset shows Default (Off): %s", [[control titleOfSelectedItem] UTF8String]);
		ChooseItem(control, 1);
		CHECK([DefaultsRead(kAppKit, @"ControlKeyActsAsCommand") isEqualToString:@"1"] && [DefaultsType(kAppKit, @"ControlKeyActsAsCommand") isEqualToString:@"Type is boolean"], "On writes a boolean YES: %s / %s", [DefaultsRead(kAppKit, @"ControlKeyActsAsCommand") UTF8String], [DefaultsType(kAppKit, @"ControlKeyActsAsCommand") UTF8String]);
		ChooseItem(control, 2);
		CHECK([DefaultsRead(kAppKit, @"ControlKeyActsAsCommand") isEqualToString:@"0"], "Off writes NO (different from unset)");
		ChooseItem(control, 0);
		CHECK(DefaultsRead(kAppKit, @"ControlKeyActsAsCommand") == nil, "Default removes the key");

		// a value written elsewhere shows up when the pane is selected again
		Run(@"/usr/bin/defaults", @[ @"write", kAppKit, @"ControlKeyActsAsCommand", @"-bool", @"YES" ], NULL);
		[gPane willSelect];
		CHECK([control indexOfSelectedItem] == 1, "a key written with the defaults tool is shown");
		ChooseItem(control, 0);

		// a choice
		Anchor(@"display");
		NSPopUpButton *backend = (NSPopUpButton *)Control(@"DisplayBackend", 0);
		ChooseItem(backend, 2);
		CHECK([DefaultsRead(kAppKit, @"DisplayBackend") isEqualToString:@"wayland"], "DisplayBackend wayland: %s", [DefaultsRead(kAppKit, @"DisplayBackend") UTF8String]);
		ChooseItem(backend, 0);
		CHECK(DefaultsRead(kAppKit, @"DisplayBackend") == nil, "DisplayBackend back to Default removes the key");

		// a number: validated, written as a real, empty removes the key
		NSTextField *scale = (NSTextField *)Control(@"X11BackingScale", 0);
		TypeInto(scale, @"2");
		CHECK([DefaultsRead(kAppKit, @"X11BackingScale") doubleValue] == 2 && [DefaultsType(kAppKit, @"X11BackingScale") isEqualToString:@"Type is float"], "X11BackingScale 2 written as a real: %s / %s", [DefaultsRead(kAppKit, @"X11BackingScale") UTF8String], [DefaultsType(kAppKit, @"X11BackingScale") UTF8String]);
		TypeInto(scale, @"0.5");
		CHECK([DefaultsRead(kAppKit, @"X11BackingScale") doubleValue] == 2 && [[scale stringValue] isEqualToString:@"2"], "a scale below 1 is refused and the field shows the stored value (%s)", [[scale stringValue] UTF8String]);
		TypeInto(scale, @"abc");
		CHECK([DefaultsRead(kAppKit, @"X11BackingScale") doubleValue] == 2, "text that is no number is refused");
		TypeInto(scale, @"");
		CHECK(DefaultsRead(kAppKit, @"X11BackingScale") == nil, "an empty field removes the key");

		// the menu style replaces the older boolean
		Run(@"/usr/bin/defaults", @[ @"write", kAppKit, @"DarlingInWindowMenuBar", @"-bool", @"YES" ], NULL);
		[gPane willSelect];
		NSPopUpButton *style = (NSPopUpButton *)Control(@"DarlingMenuBarStyle", 0);
		CHECK([[style titleOfSelectedItem] isEqualToString:@"Inside each window"], "the older boolean shows as Inside each window: %s", [[style titleOfSelectedItem] UTF8String]);
		ChooseItem(style, 4);
		CHECK([DefaultsRead(kAppKit, @"DarlingMenuBarStyle") isEqualToString:@"auto"] && DefaultsRead(kAppKit, @"DarlingInWindowMenuBar") == nil, "choosing a style removes the older boolean");
		ChooseItem(style, 1);
		CHECK([DefaultsRead(kAppKit, @"DarlingMenuBarStyle") isEqualToString:@"main"] && [[style titleOfSelectedItem] isEqualToString:@"Inside the main window"], "the main window style: %s", [DefaultsRead(kAppKit, @"DarlingMenuBarStyle") UTF8String]);
		ChooseItem(style, 2);
		CHECK([DefaultsRead(kAppKit, @"DarlingMenuBarStyle") isEqualToString:@"window"], "the style of each window: %s", [DefaultsRead(kAppKit, @"DarlingMenuBarStyle") UTF8String]);
		ChooseItem(style, 0);
		CHECK(DefaultsRead(kAppKit, @"DarlingMenuBarStyle") == nil, "Default removes the style");

		// the look of the controls, for every application
		NSPopUpButton *controlLook = (NSPopUpButton *)Control(@"DarlingControlLook", 0);
		CHECK([controlLook numberOfItems] == 2 && [controlLook indexOfSelectedItem] == 0 && [[controlLook titleOfSelectedItem] isEqualToString:@"Standard (macOS Mojave)"], "the look is the standard one by default: %s", [[controlLook titleOfSelectedItem] UTF8String]);
		ChooseItem(controlLook, 1);
		CHECK([DefaultsRead(kAppKit, @"DarlingControlLook") isEqualToString:@"rounded"], "the rounded look: %s", [DefaultsRead(kAppKit, @"DarlingControlLook") UTF8String]);

		// per-application overrides
		Anchor(@"applications");
		NSPopUpButton *terminate = (NSPopUpButton *)Control(@"TerminateAfterLastWindowClosed", 1);
		CHECK(![terminate isEnabled], "the application's popups wait for an application");
		NSTextField *bundleField = (NSTextField *)Control(@"ApplicationIdentifier", 0);
		TypeInto(bundleField, @"bad id!");
		CHECK(![terminate isEnabled], "an invalid bundle identifier selects nothing");
		TypeInto(bundleField, kTestApplication);
		CHECK([terminate isEnabled] && [[[terminate itemAtIndex:0] title] isEqualToString:@"Same as for all applications"], "a bundle identifier enables the application's popups");
		ChooseItem(terminate, 1);
		CHECK([DefaultsRead(kTestApplication, @"TerminateAfterLastWindowClosed") isEqualToString:@"1"] && DefaultsRead(kAppKit, @"TerminateAfterLastWindowClosed") == nil, "the application's own domain gets the value, the global one stays unset");
		NSPopUpButton *applicationLook = (NSPopUpButton *)Control(@"DarlingControlLook", 0);
		CHECK([applicationLook numberOfItems] == 3 && [applicationLook indexOfSelectedItem] == 0, "the look of one application: that of all, standard or rounded");
		ChooseItem(applicationLook, 1);
		CHECK([DefaultsRead(kTestApplication, @"DarlingControlLook") isEqualToString:@"standard"] && [DefaultsRead(kAppKit, @"DarlingControlLook") isEqualToString:@"rounded"], "an application keeps the standard look while the others have the rounded one");
		ChooseItem(applicationLook, 0);
		CHECK(DefaultsRead(kTestApplication, @"DarlingControlLook") == nil, "Same as for all applications removes the application's look");
		ChooseItem(controlLook, 0);
		CHECK(DefaultsRead(kAppKit, @"DarlingControlLook") == nil, "Standard removes the look for all applications");
		NSPopUpButton *global = (NSPopUpButton *)Control(@"TerminateAfterLastWindowClosed", 0);
		ChooseItem(global, 1);
		CHECK([DefaultsRead(kAppKit, @"TerminateAfterLastWindowClosed") isEqualToString:@"1"] && [DefaultsRead(kTestApplication, @"TerminateAfterLastWindowClosed") isEqualToString:@"1"], "the global value is separate");
		ChooseItem(terminate, 2);
		CHECK([DefaultsRead(kTestApplication, @"TerminateAfterLastWindowClosed") isEqualToString:@"0"], "an application can opt out with NO");
		ChooseItem(terminate, 0);
		CHECK(DefaultsRead(kTestApplication, @"TerminateAfterLastWindowClosed") == nil, "Same as for all applications removes the application's key");
		ChooseItem(global, 0);
		CHECK(DefaultsRead(kAppKit, @"TerminateAfterLastWindowClosed") == nil, "and the global one");

		// the classic programs: the depth for every program, and one row for each program the launcher recorded
		Anchor(@"classic");
		CHECK([SelectedSection() isEqualToString:@"classic"], "anchor classic selects the Classic section: %s", [SelectedSection() UTF8String]);
		NSPopUpButton *depth = (NSPopUpButton *)Control(@"ClassicScreenDepth", 0);
		CHECK([depth isKindOfClass:[NSPopUpButton class]] && [depth numberOfItems] == 7 && [[[depth itemAtIndex:0] title] isEqualToString:@"Automatic"]
		      && [[[depth itemAtIndex:1] title] isEqualToString:@"Black & white"] && [[[depth itemAtIndex:6] title] isEqualToString:@"Millions of colours"]
		      && [depth indexOfSelectedItem] == 0, "the depth for every program: Automatic, Black & white, ..., Millions of colours; unset is Automatic");
		ChooseItem(depth, 4);
		CHECK([DefaultsRead(kClassic, @"ClassicScreenDepth") isEqualToString:@"8"], "256 colours writes ClassicScreenDepth 8: %s", [DefaultsRead(kClassic, @"ClassicScreenDepth") UTF8String]);
		ChooseItem(depth, 1);
		CHECK([DefaultsRead(kClassic, @"ClassicScreenDepth") isEqualToString:@"1"], "Black & white writes ClassicScreenDepth 1");
		ChooseItem(depth, 0);
		CHECK(DefaultsRead(kClassic, @"ClassicScreenDepth") == nil, "Automatic removes ClassicScreenDepth");
		Run(@"/usr/bin/defaults", @[ @"write", kClassic, @"ClassicScreenDepth", @"-int", @"16" ], NULL);
		[gPane willSelect];
		CHECK([depth indexOfSelectedItem] == 5, "a depth written as a number with the defaults tool shows as Thousands of colours: %s", [[depth titleOfSelectedItem] UTF8String]);
		ChooseItem(depth, 0);
		NSPopUpButton *programs = (NSPopUpButton *)Control(@"ClassicProgram", 0);
		CHECK([programs isEnabled] && [programs indexOfSelectedItem] == 0, "the program popup, the first program chosen at the start");
		CHECK([[programs itemTitles] indexOfObject:@"A Test Program (TSTa)"] < [[programs itemTitles] indexOfObject:@"Second Test Program (TSTb)"]
		      && [[programs itemTitles] containsObject:@"A Test Program (TSTa)"], "the programs by name, with their creator codes: %s", [[[programs itemTitles] description] UTF8String]);
		CHECK(ChooseProgram(@"TSTb"), "choose the second program");
		NSPopUpButton *second = (NSPopUpButton *)Control(@"ClassicScreenDepth.TSTb", 0);
		CHECK(second != nil && Control(@"ClassicScreenDepth.TSTa", 0) == nil, "only the chosen program has rows");
		ChooseItem(second, 1);
		CHECK([DefaultsRead(kClassic, @"ClassicScreenDepth.TSTb") isEqualToString:@"auto"], "Automatic for one program writes auto: %s", [DefaultsRead(kClassic, @"ClassicScreenDepth.TSTb") UTF8String]);
		CHECK([[programs titleOfSelectedItem] isEqualToString:@"Second Test Program (TSTb) (own settings)"], "a program with settings of its own is marked: %s", [[programs titleOfSelectedItem] UTF8String]);
		CHECK(ChooseProgram(@"TSTa"), "choose the first program");
		NSPopUpButton *first = (NSPopUpButton *)Control(@"ClassicScreenDepth.TSTa", 0);
		CHECK([[[first itemAtIndex:0] title] isEqualToString:@"Same as for all programs"] && [[[first itemAtIndex:1] title] isEqualToString:@"Automatic"]
		      && [first numberOfItems] == 8 && [first indexOfSelectedItem] == 0, "a program's popup: Same as for all programs, Automatic, then the depths; unset for this one");
		ChooseItem(first, 5);
		CHECK([DefaultsRead(kClassic, @"ClassicScreenDepth.TSTa") isEqualToString:@"8"] && DefaultsRead(kClassic, @"ClassicScreenDepth") == nil,
		      "256 colours for one program writes ClassicScreenDepth.TSTa 8 only: %s", [DefaultsRead(kClassic, @"ClassicScreenDepth.TSTa") UTF8String]);
		ChooseProgram(@"TSTb");
		CHECK([second indexOfSelectedItem] == 1 && [DefaultsRead(kClassic, @"ClassicScreenDepth.TSTa") isEqualToString:@"8"], "switching programs shows the other one's value and keeps what was set");
		// the choice stays while the pane is open
		Anchor(@"keyboard");
		[gPane willSelect];
		Anchor(@"classic");
		CHECK([[programs titleOfSelectedItem] hasPrefix:@"Second Test Program (TSTb)"], "the chosen program is kept: %s", [[programs titleOfSelectedItem] UTF8String]);
		ChooseItem(second, 0);
		CHECK([[programs titleOfSelectedItem] isEqualToString:@"Second Test Program (TSTb)"] && DefaultsRead(kClassic, @"ClassicScreenDepth.TSTb") == nil,
		      "Same as for all programs removes the program's key, and the mark");
		ChooseProgram(@"TSTa");
		CHECK([first indexOfSelectedItem] == 5, "a stored value shows when its program is chosen");
		ChooseItem(first, 0);
		CHECK(DefaultsRead(kClassic, @"ClassicScreenDepth.TSTa") == nil, "and is removed again");
		NSPopUpButton *size = (NSPopUpButton *)Control(@"ClassicScreenSize", 0);
		CHECK([size isKindOfClass:[NSPopUpButton class]] && [size numberOfItems] == 6 && [[[size itemAtIndex:0] title] isEqualToString:@"Automatic"]
		      && [[[size itemAtIndex:2] title] isEqualToString:@"640 x 480"] && [size indexOfSelectedItem] == 0 && [size frame].origin.y > [depth frame].origin.y,
		      "the size for every program, below the depth: Automatic, 512 x 342, 640 x 480, ...; unset is Automatic");
		ChooseItem(size, 2);
		CHECK([DefaultsRead(kClassic, @"ClassicScreenSize") isEqualToString:@"640x480"], "640 x 480 writes ClassicScreenSize 640x480: %s", [DefaultsRead(kClassic, @"ClassicScreenSize") UTF8String]);
		ChooseItem(size, 0);
		CHECK(DefaultsRead(kClassic, @"ClassicScreenSize") == nil, "Automatic removes ClassicScreenSize");
		NSPopUpButton *firstSize = (NSPopUpButton *)Control(@"ClassicScreenSize.TSTa", 0);
		CHECK(firstSize != nil && [firstSize numberOfItems] == 7, "a program's size popup: Same as for all programs, Automatic, then the sizes");
		ChooseItem(firstSize, 3);
		CHECK([DefaultsRead(kClassic, @"ClassicScreenSize.TSTa") isEqualToString:@"640x480"] && DefaultsRead(kClassic, @"ClassicScreenSize") == nil,
		      "640 x 480 for one program writes ClassicScreenSize.TSTa only: %s", [DefaultsRead(kClassic, @"ClassicScreenSize.TSTa") UTF8String]);
		ChooseItem(firstSize, 0);
		CHECK(DefaultsRead(kClassic, @"ClassicScreenSize.TSTa") == nil, "Same as for all programs removes the program's size key");
		// the section starts at the top of the pane, also when the pane is taller than the section needs
		{
			NSView *main = [gPane mainView];
			NSView *section = [Control(@"ClassicScreenDepth", 0) superview];
			NSSize size = [main frame].size;
			CHECK(section != nil && NSMaxY([section frame]) == NSMaxY([[section superview] bounds]), "the section starts at the top");
			[main setFrameSize:NSMakeSize(size.width, size.height + 200)];
			CHECK(NSMaxY([section frame]) == NSMaxY([[section superview] bounds]), "and stays there in a taller pane: %f %f",
			      NSMaxY([section frame]), NSMaxY([[section superview] bounds]));
			[main setFrameSize:size];
		}
		// the look of the controls, for every program and for one
		NSPopUpButton *look = (NSPopUpButton *)Control(@"ClassicControlLook", 0);
		CHECK(look != nil && [[look itemTitles] isEqualToArray:(@[ @"Automatic", @"Classic", @"Modern" ])] && [look indexOfSelectedItem] == 0,
		      "the controls of every program: Automatic, Classic, Modern; unset is Automatic: %s", [[[look itemTitles] description] UTF8String]);
		ChooseItem(look, 1);
		CHECK([DefaultsRead(kClassic, @"ClassicControlLook") isEqualToString:@"classic"], "Classic writes ClassicControlLook classic: %s", [DefaultsRead(kClassic, @"ClassicControlLook") UTF8String]);
		ChooseItem(look, 2);
		CHECK([DefaultsRead(kClassic, @"ClassicControlLook") isEqualToString:@"modern"], "Modern writes ClassicControlLook modern");
		ChooseItem(look, 0);
		CHECK(DefaultsRead(kClassic, @"ClassicControlLook") == nil, "Automatic removes ClassicControlLook");
		NSPopUpButton *firstLook = (NSPopUpButton *)Control(@"ClassicControlLook.TSTa", 0);
		CHECK(firstLook != nil && [firstLook numberOfItems] == 4, "a program's controls popup: Same as for all programs, Automatic, Classic, Modern");
		ChooseItem(firstLook, 2);
		CHECK([DefaultsRead(kClassic, @"ClassicControlLook.TSTa") isEqualToString:@"classic"] && DefaultsRead(kClassic, @"ClassicControlLook") == nil,
		      "Classic for one program writes ClassicControlLook.TSTa only: %s", [DefaultsRead(kClassic, @"ClassicControlLook.TSTa") UTF8String]);
		CHECK([[programs titleOfSelectedItem] hasSuffix:@"(own settings)"], "a program with its own controls is marked: %s", [[programs titleOfSelectedItem] UTF8String]);
		ChooseItem(firstLook, 1);
		CHECK([DefaultsRead(kClassic, @"ClassicControlLook.TSTa") isEqualToString:@"auto"], "Automatic for one program writes auto");
		ChooseItem(firstLook, 0);
		CHECK(DefaultsRead(kClassic, @"ClassicControlLook.TSTa") == nil, "Same as for all programs removes the program's controls key");
		// the fonts in the programs' lists, for every program and for one, and the names of the classic ones
		NSPopUpButton *fonts = (NSPopUpButton *)Control(@"ClassicFonts", 0);
		CHECK(fonts != nil && [[fonts itemTitles] isEqualToArray:(@[ @"All fonts", @"Only classic fonts" ])] && [fonts indexOfSelectedItem] == 0,
		      "the fonts of every program: all or only classic ones; unset is all: %s", [[[fonts itemTitles] description] UTF8String]);
		ChooseItem(fonts, 1);
		CHECK([DefaultsRead(kClassic, @"ClassicFonts") isEqualToString:@"classic"], "Only classic fonts writes ClassicFonts classic: %s", [DefaultsRead(kClassic, @"ClassicFonts") UTF8String]);
		NSPopUpButton *firstFonts = (NSPopUpButton *)Control(@"ClassicFonts.TSTa", 0);
		CHECK(firstFonts != nil && [[firstFonts itemTitles] isEqualToArray:(@[ @"Same as for all programs", @"All fonts", @"Only classic fonts" ])],
		      "a program's fonts popup: %s", [[[firstFonts itemTitles] description] UTF8String]);
		ChooseItem(firstFonts, 1);
		CHECK([DefaultsRead(kClassic, @"ClassicFonts.TSTa") isEqualToString:@"all"] && [DefaultsRead(kClassic, @"ClassicFonts") isEqualToString:@"classic"],
		      "a program can have all fonts while the others have the classic ones: %s", [DefaultsRead(kClassic, @"ClassicFonts.TSTa") UTF8String]);
		CHECK([[programs titleOfSelectedItem] hasSuffix:@"(own settings)"], "a program with its own fonts is marked: %s", [[programs titleOfSelectedItem] UTF8String]);
		ChooseItem(firstFonts, 0);
		CHECK(DefaultsRead(kClassic, @"ClassicFonts.TSTa") == nil, "Same as for all programs removes the program's fonts key");
		ChooseItem(fonts, 0);
		CHECK(DefaultsRead(kClassic, @"ClassicFonts") == nil, "All fonts removes ClassicFonts");
		NSTextField *fontNames = (NSTextField *)Control(@"ClassicFontNames", 0);
		CHECK([fontNames isKindOfClass:[NSTextField class]] && [fontNames isEditable] && [[fontNames stringValue] length] == 0, "the names of the classic fonts: a field, empty when unset");
		TypeInto(fontNames, @"Times, Geneva");
		CHECK([DefaultsRead(kClassic, @"ClassicFontNames") isEqualToString:@"Times, Geneva"], "typed names are written: %s", [DefaultsRead(kClassic, @"ClassicFontNames") UTF8String]);
		TypeInto(fontNames, @"");
		CHECK(DefaultsRead(kClassic, @"ClassicFontNames") == nil, "an empty field removes the names");
		// the depth that a program switched to itself: shown, and forgotten with the button
		ChooseProgram(@"TSTa");
		NSTextField *remembered = (NSTextField *)Control(@"ClassicRememberedDepth.TSTa", 0);
		NSButton *forget = (NSButton *)Control(@"ClassicRememberedDepth.TSTa forget", 0);
		CHECK([[remembered stringValue] isEqualToString:@"None"] && forget != nil && ![forget isEnabled], "no remembered depth: None, nothing to forget");
		Run(@"/usr/bin/defaults", @[ @"write", kClassic, @"ClassicRememberedDepth.TSTa", @"-string", @"8" ], NULL);
		Run(@"/usr/bin/defaults", @[ @"write", kClassic, @"ClassicRememberedDepth.TSTb", @"-string", @"16" ], NULL);
		[gPane willSelect];
		CHECK([[remembered stringValue] isEqualToString:@"256 colours"] && [forget isEnabled] && [first indexOfSelectedItem] == 0,
		      "a remembered depth of 8 shows as 256 colours, and the program's own setting stays unset: %s", [[remembered stringValue] UTF8String]);
		Click(forget);
		CHECK(DefaultsRead(kClassic, @"ClassicRememberedDepth.TSTa") == nil && [DefaultsRead(kClassic, @"ClassicRememberedDepth.TSTb") isEqualToString:@"16"]
		      && [[remembered stringValue] isEqualToString:@"None"] && ![forget isEnabled], "Forget removes the remembered depth of that program only");
		{
			NSDictionary *twice = @{ @"TSTc": @"Same Name", @"TSTd": @"Same Name" };
			WriteDictionary(kClassic, @"ClassicKnownPrograms", twice);
			Run(@"/usr/bin/defaults", @[ @"write", kClassic, @"ClassicScreenSize.TSTd", @"-string", @"800x600" ], NULL);
			[gPane willSelect];
			CHECK([[programs itemTitles] isEqualToArray:(@[ @"Same Name (TSTc)", @"Same Name (TSTd) (own settings)" ])],
			      "two programs of one name stay apart, and old settings are marked: %s", [[[programs itemTitles] description] UTF8String]);
			ChooseProgram(@"TSTd");
			CHECK([(NSPopUpButton *)Control(@"ClassicScreenSize.TSTd", 0) indexOfSelectedItem] == 4, "an old size setting shows");
			Run(@"/usr/bin/defaults", @[ @"delete", kClassic, @"ClassicScreenSize.TSTd" ], NULL);
			double withRows = [view frame].size.height;
			Run(@"/usr/bin/defaults", @[ @"delete", kClassic, @"ClassicKnownPrograms" ], NULL);
			[gPane willSelect];
			CHECK(![programs isEnabled] && [programs numberOfItems] == 1 && [[programs titleOfSelectedItem] isEqualToString:@"No classic programs started yet"],
			      "without a program the popup is disabled and says so: %s", [[programs titleOfSelectedItem] UTF8String]);
			CHECK([Control(@"ClassicScreenSize.TSTd", 0) isHidden] && [view frame].size.height < withRows, "and there are no empty rows");
			WriteDictionary(kClassic, @"ClassicKnownPrograms", known);
			[gPane willSelect];
			CHECK([programs isEnabled] && [programs indexOfSelectedItem] == 0, "the programs are back");
		}
		if (argc > 1) {
			ChooseProgram(@"TSTa");
			ChooseItem(first, 5);
			ChooseItem(firstSize, 3);
			Spin(atof(argv[1]));
			ChooseItem(first, 0);
			ChooseItem(firstSize, 0);
		}
		Run(@"/usr/bin/defaults", @[ @"delete", kClassic, @"ClassicRememberedDepth.TSTb" ], NULL);
		if ([knownBefore isKindOfClass:[NSDictionary class]]) {
			WriteDictionary(kClassic, @"ClassicKnownPrograms", knownBefore);
		} else {
			Run(@"/usr/bin/defaults", @[ @"delete", kClassic, @"ClassicKnownPrograms" ], NULL);
		}

		// system-wide settings: edited first, written by Apply with administrator rights
		Anchor(@"identity");
		NSTextField *model = (NSTextField *)Control(@"Model", 0);
		NSButton *apply = ButtonTitled(@"Apply");
		CHECK(apply != nil && ![apply isEnabled], "Apply is disabled while nothing is edited");
		CHECK(DefaultsRead(kPlatformFile, @"Model") == nil, "no Model is set to begin with");
		TypeInto(model, @"TestBook9,9");
		CHECK([apply isEnabled] && DefaultsRead(kPlatformFile, @"Model") == nil, "an edited identity is not written before Apply");
		TypeInto(model, @"bad\x01model");
		CHECK(DefaultsRead(kPlatformFile, @"Model") == nil, "a value darling-prefsd would refuse is not accepted");
		NSString *defaultModel = Run(@"/usr/sbin/sysctl", @[ @"-n", @"hw.model" ], NULL);
		TypeInto(model, @"TestBook9,9");
		Click(apply);
		CHECK([DefaultsRead(kPlatformFile, @"Model") isEqualToString:@"TestBook9,9"], "Apply writes the Model: %s", [DefaultsRead(kPlatformFile, @"Model") UTF8String]);
		NSDictionary *attributes = [[NSFileManager defaultManager] attributesOfItemAtPath:[kPlatformFile stringByAppendingString:@".plist"] error:nil];
		CHECK(attributes != nil && ([attributes[NSFilePosixPermissions] intValue] & 022) == 0, "the file in /Library/Preferences is not writable by group or others, which darling-prefsd requires (mode %o)", [attributes[NSFilePosixPermissions] intValue]);
		CHECK([WaitForModel(@"TestBook9,9") isEqualToString:@"TestBook9,9"], "darling-prefsd pushes the Model to the running system: hw.model is now %s", [WaitForModel(@"TestBook9,9") UTF8String]);
		CHECK(![apply isEnabled], "nothing is pending afterwards");

		// the memory is typed in GiB and stored in bytes; the UUIDs must agree
		NSTextField *memory = (NSTextField *)Control(@"MemorySize", 0);
		NSTextField *platformUUID = (NSTextField *)Control(@"PlatformUUID", 0);
		NSTextField *udid = (NSTextField *)Control(@"ProvisioningUDID", 0);
		TypeInto(memory, @"6");
		TypeInto(platformUUID, @"0F8F1A52-6B77-4E58-9A0B-2D3C4E5F6071");
		TypeInto(udid, @"1F8F1A52-6B77-4E58-9A0B-2D3C4E5F6071");
		Click(apply);
		CHECK(DefaultsRead(kPlatformFile, @"MemorySize") == nil && DefaultsRead(kPlatformFile, @"PlatformUUID") == nil, "different UUIDs: nothing is written");
		TypeInto(udid, @"0f8f1a52-6b77-4e58-9a0b-2d3c4e5f6071");
		Click(apply);
		CHECK([DefaultsRead(kPlatformFile, @"MemorySize") isEqualToString:@"6442450944"], "6 GiB is written in bytes: %s", [DefaultsRead(kPlatformFile, @"MemorySize") UTF8String]);
		CHECK([DefaultsRead(kPlatformFile, @"PlatformUUID") isEqualToString:@"0F8F1A52-6B77-4E58-9A0B-2D3C4E5F6071"] && [DefaultsRead(kPlatformFile, @"ProvisioningUDID") length] == 36, "both UUIDs are written");

		// data and a bad hex value
		NSTextField *rom = (NSTextField *)Control(@"ROM", 0);
		TypeInto(rom, @"00:11:22:33");
		CHECK([apply isEnabled] == NO, "a ROM of the wrong length is refused");
		TypeInto(rom, @"00:11:22:33:44:55");
		Click(apply);
		CHECK([DefaultsType(kPlatformFile, @"ROM") isEqualToString:@"Type is data"], "the ROM is written as data: %s", [DefaultsType(kPlatformFile, @"ROM") UTF8String]);

		// back to the defaults: clearing a field removes the key
		for (NSString *key in @[ @"Model", @"MemorySize", @"PlatformUUID", @"ProvisioningUDID", @"ROM" ])
			TypeInto((NSTextField *)Control(key, 0), @"");
		CHECK([apply isEnabled], "clearing fields is pending");
		Click(apply);
		for (NSString *key in @[ @"Model", @"MemorySize", @"PlatformUUID", @"ProvisioningUDID", @"ROM" ])
			CHECK(DefaultsRead(kPlatformFile, key) == nil, "%s is removed", [key UTF8String]);

		CHECK([WaitForModel(defaultModel) isEqualToString:defaultModel], "removing the Model puts hw.model back to %s", [defaultModel UTF8String]);

		// Revert drops what was edited
		TypeInto(model, @"Edited1,1");
		NSButton *revert = ButtonTitled(@"Revert");
		Click(revert);
		CHECK([[model stringValue] length] == 0 && ![apply isEnabled], "Revert restores the stored values");

		// the security domain: a choice and a boolean, nothing is set by default
		Anchor(@"security");
		NSPopUpButton *policy = (NSPopUpButton *)Control(@"CodeSigningPolicy", 0);
		CHECK([[[policy itemAtIndex:0] title] isEqualToString:@"Default (off)"] && [policy indexOfSelectedItem] == 0, "unset code signing policy shows Default (off)");
		NSPopUpButton *import = (NSPopUpButton *)Control(@"ImportHostCertificates", 0);
		CHECK([[[import itemAtIndex:0] title] isEqualToString:@"Default (On)"], "the host certificate import shows its default On");
		ChooseItem(policy, 2);
		apply = ButtonTitled(@"Apply");
		CHECK([apply isEnabled] && DefaultsRead(kSecurityFile, @"CodeSigningPolicy") == nil, "a security change waits for Apply");
		Click(apply);
		CHECK([DefaultsRead(kSecurityFile, @"CodeSigningPolicy") isEqualToString:@"warn"], "warn is written: %s", [DefaultsRead(kSecurityFile, @"CodeSigningPolicy") UTF8String]);
		ChooseItem(policy, 0);
		Click(apply);
		CHECK(DefaultsRead(kSecurityFile, @"CodeSigningPolicy") == nil, "Default removes the policy again");

		[gPane willUnselect];
		[gPane didUnselect];
		CHECK(![gPane isSelected], "didUnselect");
	}
	printf(gFailures ? "FAILED: %d\n" : "ALL PASSED\n", gFailures);
	return gFailures != 0;
}
