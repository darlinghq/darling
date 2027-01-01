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
#import <UIKitMacHelper/UIMHPanels.h>
#import <AppKit/AppKit.h>

/* Runs a file panel as a sheet of the key window, or on its own. */
static void runPanel(NSSavePanel *panel, void (^completion)(NSModalResponse))
{
	NSWindow *window = [NSApp keyWindow];
	if (window != nil)
		[panel beginSheetModalForWindow:window completionHandler:completion];
	else
		[panel beginWithCompletionHandler:completion];
}

/* The target of the colour panel, the font panel and the menus. */
@interface _UIMHPanelTarget : NSObject
@property (nonatomic, copy) void (^colorChanged)(CGColorRef);
@property (nonatomic, copy) void (^fontChanged)(NSString *, CGFloat);
@property (nonatomic, copy) void (^closed)(void);
@property (nonatomic, strong) NSFont *font;
@property (nonatomic) NSUInteger chosen;
@property (nonatomic, weak) NSWindow *panel;
@end

@implementation _UIMHPanelTarget

- (void)colorDidChange:(NSColorPanel *)sender
{
	NSColor *color = [[sender color] colorUsingColorSpaceName:NSDeviceRGBColorSpace];
	if (color == nil || _colorChanged == nil)
		return;
	CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
	CGFloat components[4] = { [color redComponent], [color greenComponent],
	                          [color blueComponent], [color alphaComponent] };
	CGColorRef result = CGColorCreate(space, components);
	CGColorSpaceRelease(space);
	_colorChanged(result);
	CGColorRelease(result);
}

- (void)changeFont:(id)sender
{
	_font = [sender convertFont:_font];
	if (_fontChanged != nil)
		_fontChanged([_font fontName], [_font pointSize]);
}

- (void)panelWillClose:(NSNotification *)notification
{
	void (^closed)(void) = _closed;
	[[NSNotificationCenter defaultCenter] removeObserver:self];
	_closed = nil;
	_colorChanged = nil;
	_fontChanged = nil;
	if (closed != nil)
		closed();
}

- (void)watchPanel:(NSWindow *)panel
{
	[[NSNotificationCenter defaultCenter] removeObserver:self];
	_panel = panel;
	[[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(panelWillClose:)
	                                             name:NSWindowWillCloseNotification object:panel];
}

- (void)menuItemChosen:(NSMenuItem *)item
{
	_chosen = (NSUInteger)[item tag];
}

@end

static _UIMHPanelTarget *colorTarget;
static _UIMHPanelTarget *fontTarget;

@implementation UIMHPanels

+ (void)chooseFilesWithExtensions:(NSArray<NSString *> *)extensions directories:(BOOL)directories
                         multiple:(BOOL)multiple directory:(NSURL *)directory showHidden:(BOOL)showHidden
                       completion:(void (^)(NSArray<NSURL *> *))completion
{
	NSOpenPanel *panel = [NSOpenPanel openPanel];
	[panel setCanChooseDirectories:directories];
	[panel setCanChooseFiles:!directories];
	[panel setAllowsMultipleSelection:multiple];
	[panel setShowsHiddenFiles:showHidden];
	[panel setAllowedFileTypes:[extensions count] > 0 ? extensions : nil];
	if (directory != nil)
		[panel setDirectoryURL:directory];
	runPanel(panel, ^(NSModalResponse response) {
		completion(response == NSModalResponseOK ? [panel URLs] : nil);
	});
}

+ (void)chooseDestinationForName:(NSString *)name directory:(NSURL *)directory
                      completion:(void (^)(NSURL *))completion
{
	NSSavePanel *panel = [NSSavePanel savePanel];
	[panel setNameFieldStringValue:name];
	[panel setCanCreateDirectories:YES];
	if (directory != nil)
		[panel setDirectoryURL:directory];
	runPanel(panel, ^(NSModalResponse response) {
		completion(response == NSModalResponseOK ? [panel URL] : nil);
	});
}

+ (void)showColorPanelWithColor:(CGColorRef)color showsAlpha:(BOOL)showsAlpha
                        changed:(void (^)(CGColorRef))changed closed:(void (^)(void))closed
{
	NSColorPanel *panel = [NSColorPanel sharedColorPanel];
	/* A panel another client is using is reported closed to it. */
	[colorTarget panelWillClose:nil];
	if (colorTarget == nil)
		colorTarget = [[_UIMHPanelTarget alloc] init];
	[panel setTarget:nil];
	[panel setShowsAlpha:showsAlpha];
	if (color != NULL && CGColorGetNumberOfComponents(color) == 4) {
		const CGFloat *c = CGColorGetComponents(color);
		[panel setColor:[NSColor colorWithDeviceRed:c[0] green:c[1] blue:c[2] alpha:c[3]]];
	}
	colorTarget.colorChanged = changed;
	colorTarget.closed = closed;
	[panel setTarget:colorTarget];
	[panel setAction:@selector(colorDidChange:)];
	[colorTarget watchPanel:panel];
	[panel makeKeyAndOrderFront:nil];
}

+ (void)closeColorPanel
{
	if ([NSColorPanel sharedColorPanelExists])
		[[NSColorPanel sharedColorPanel] close];
}

+ (void)showFontPanelWithName:(NSString *)name size:(CGFloat)size
                      changed:(void (^)(NSString *, CGFloat))changed closed:(void (^)(void))closed
{
	[fontTarget panelWillClose:nil];
	if (fontTarget == nil)
		fontTarget = [[_UIMHPanelTarget alloc] init];
	CGFloat points = size > 0 ? size : [NSFont systemFontSize];
	NSFont *font = name != nil ? [NSFont fontWithName:name size:points] : nil;
	fontTarget.font = font ?: [NSFont userFontOfSize:points];
	fontTarget.fontChanged = changed;
	fontTarget.closed = closed;
	NSFontManager *manager = [NSFontManager sharedFontManager];
	[manager setTarget:fontTarget];
	[manager setAction:@selector(changeFont:)];
	[manager setSelectedFont:fontTarget.font isMultiple:NO];
	NSFontPanel *panel = [manager fontPanel:YES];
	[fontTarget watchPanel:panel];
	[panel makeKeyAndOrderFront:nil];
}

+ (void)closeFontPanel
{
	if ([NSFontPanel sharedFontPanelExists])
		[[NSFontPanel sharedFontPanel] close];
}

+ (void)showMenuWithTitles:(NSArray<NSString *> *)titles atRect:(CGRect)rect
                completion:(void (^)(NSUInteger))completion
{
	/* The menu tracks events in a nested loop: show it from the run loop, not
	 * from inside the event that asked for it. */
	CFRunLoopPerformBlock(CFRunLoopGetMain(), kCFRunLoopCommonModes, ^{
		_UIMHPanelTarget *target = [[_UIMHPanelTarget alloc] init];
		target.chosen = NSNotFound;
		NSMenu *menu = [[NSMenu alloc] initWithTitle:@""];
		[menu setAutoenablesItems:NO];
		for (NSUInteger i = 0; i < [titles count]; i++) {
			NSString *title = [titles objectAtIndex:i];
			if ([title isEqualToString:@"-"]) {
				[menu addItem:[NSMenuItem separatorItem]];
				continue;
			}
			NSMenuItem *item = [menu addItemWithTitle:title action:@selector(menuItemChosen:) keyEquivalent:@""];
			[item setTarget:target];
			[item setTag:(NSInteger)i];
		}
		NSView *view = [[NSApp keyWindow] contentView];
		NSPoint location = [NSEvent mouseLocation];
		if (view != nil && !CGRectIsNull(rect)) {
			location = NSMakePoint(CGRectGetMinX(rect), CGRectGetMaxY(rect));
			if (![view isFlipped])
				location.y = NSMaxY([view bounds]) - location.y;
		} else {
			view = nil;
		}
		[menu popUpMenuPositioningItem:nil atLocation:location inView:view];
		completion(target.chosen);
	});
	CFRunLoopWakeUp(CFRunLoopGetMain());
}

+ (BOOL)openURL:(NSURL *)url
{
	return [[NSWorkspace sharedWorkspace] openURL:url];
}

+ (void)revealURL:(NSURL *)url
{
	[[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:[NSArray arrayWithObject:url]];
}

@end
