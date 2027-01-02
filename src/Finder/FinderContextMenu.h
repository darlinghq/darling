/*
 * This file is part of Darling.
 *
 * Copyright (C) 2026 Lubos Dolezel
 *
 * Darling is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Darling is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Darling.  If not, see <http://www.gnu.org/licenses/>.
 */

#import <AppKit/AppKit.h>
#import "FinderWindowController.h"

// The menus a right-click (or Control-click) shows in a Finder window. Their items send the window controller's
// actions; each is there only if the window controller can carry it out for what was clicked.
@interface FinderContextMenu : NSObject

// The menu for a click on items (the selection, which a click on an unselected item has made the item itself): Open,
// Open With (files), Move to Trash, Get Info, Rename, Duplicate, Copy, and Show in Enclosing Folder for an
// item that is not in folder (an item of an expanded folder in a list).
+ (NSMenu *)menuForItems:(NSArray<NSURL *> *)items inFolder:(NSURL *)folder target:(FinderWindowController *)target;

// The menu for a click on the window's background: New Folder, Get Info of the folder, Paste, and the view styles.
+ (NSMenu *)backgroundMenuForFolder:(NSURL *)folder target:(FinderWindowController *)target;

// All pathname menus share the same title and plain-text pasteboard format.
+ (void)addCopyPathnameToMenu:(NSMenu *)menu forItems:(NSArray<NSURL *> *)items;
+ (void)copyPathnamesForItems:(NSArray<NSURL *> *)items;

// The applications LaunchServices offers for opening the item, by name, and the one it opens it with (a member of the
// result, or nil)
+ (NSArray<NSURL *> *)applicationsForItem:(NSURL *)item defaultApplication:(NSURL **)defaultApplication;

// The name an application is listed under: its display name, without ".app"
+ (NSString *)nameForApplication:(NSURL *)application;

@end
