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

#import "UIMHMenuPrivate.h"

@implementation UIMHMenuItem

- (void)dealloc
{
	CGImageRelease(_image);
}

- (void)setImage:(CGImageRef)image
{
	CGImageRetain(image);
	CGImageRelease(_image);
	_image = image;
}

@end

/* A menu that is its own delegate and target, so that it owns the items it
 * shows. */
@interface UIMHNativeMenu : NSMenu <NSMenuDelegate>
@property (nonatomic, copy) NSArray<UIMHMenuItem *> *bridgeItems;
@end

static void updateNativeItem(NSMenuItem *native, UIMHMenuItem *item)
{
	[native setTitle:item.title ?: @""];
	[native setHidden:item.hidden];
	[native setState:item.state == 1 ? NSControlStateValueOn
	                 : item.state == 2 ? NSControlStateValueMixed : NSControlStateValueOff];
	if (item.nativeAction == nil)
		[native setEnabled:!item.disabled && (item.handler != nil || item.submenu != nil)];
}

@implementation UIMHNativeMenu

- (void)menuNeedsUpdate:(NSMenu *)menu
{
	for (NSMenuItem *native in [self itemArray]) {
		UIMHMenuItem *item = [native representedObject];
		if (item == nil)
			continue;
		if (item.validator != nil)
			item.validator(item);
		updateNativeItem(native, item);
	}
}

- (void)performBridgeItem:(NSMenuItem *)sender
{
	UIMHMenuItem *item = [sender representedObject];
	if (item.handler != nil)
		item.handler();
}

@end

NSMenu *UIMHCreateMenu(NSString *title, NSArray<UIMHMenuItem *> *items)
{
	UIMHNativeMenu *menu = [[UIMHNativeMenu alloc] initWithTitle:title ?: @""];
	menu.bridgeItems = items;
	[menu setAutoenablesItems:NO];
	[menu setDelegate:menu];
	for (UIMHMenuItem *item in items) {
		if (item.separator) {
			[menu addItem:[NSMenuItem separatorItem]];
			continue;
		}
		SEL action = item.nativeAction != nil ? NSSelectorFromString(item.nativeAction)
		             : item.submenu == nil ? @selector(performBridgeItem:) : NULL;
		NSMenuItem *native = [[NSMenuItem alloc] initWithTitle:item.title ?: @"" action:action
		                                        keyEquivalent:item.keyEquivalent ?: @""];
		/* The bridge's modifier bits are AppKit's. */
		[native setKeyEquivalentModifierMask:(NSEventModifierFlags)item.keyModifiers];
		if (item.nativeAction == nil && item.submenu == nil)
			[native setTarget:menu];
		[native setRepresentedObject:item];
		if (item.image != NULL)
			[native setImage:[[NSImage alloc] initWithCGImage:item.image size:NSMakeSize(16, 16)]];
		if (item.submenu != nil)
			[native setSubmenu:UIMHCreateMenu(item.title, item.submenu)];
		updateNativeItem(native, item);
		[menu addItem:native];
	}
	return menu;
}

@implementation UIMHMenu

+ (id)nativeMenuWithTitle:(NSString *)title items:(NSArray<UIMHMenuItem *> *)items
{
	return UIMHCreateMenu(title, items);
}

+ (void)setMainMenuItems:(NSArray<UIMHMenuItem *> *)items
{
	[NSApp setMainMenu:UIMHCreateMenu(@"", items)];
}

@end
