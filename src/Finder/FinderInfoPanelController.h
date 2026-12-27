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

// Finder's Get Info panel for one item: its name (editable), kind, size (on disk and in bytes), where it is, when it
// was created, modified and last opened; a bundle's version and copyright; a classic file's version, product, file
// type and creator code, and, for an application, its memory sizes; whether a classic file is a stationery pad; the
// application that opens it (with Change All… for every file of its type), the Finder comment, whether it is locked,
// and its owner, group and permissions. What can be changed is changed with the calls that do it (rename, chflags,
// chmod, chown, the comment's extended attribute); what such a call refuses stays as it was, without further messages.
// Classic resource and stationery values are read-only. A folder's size is counted off the main thread; the panel
// says "Calculating…" until then.
@interface FinderInfoPanelController : NSWindowController

// Shows the item's panel; one per item, so asking again brings the open one forward. It is released when closed.
+ (FinderInfoPanelController *)showInfoForItem:(NSURL *)item;

// The item shown; after a rename in the panel, at its new name
@property (readonly) NSURL *item;

// The row's value as shown: name, kind, size, where, created, modified, opened, and, when the item has them, version,
// product, copyright, memorySuggested, memoryMinimum, memoryPreferred, stationery, type (the file type), creator,
// owner, group and comments
- (NSString *)valueForRow:(NSString *)row;

// A folder's size is still being counted
@property (readonly, getter=isCounting) BOOL counting;

// The controls that change the item, for whoever drives the panel. Each applies its change when its action is sent.
@property (readonly) NSTextField *nameField;        // action: renames the item
@property (readonly) NSTextField *commentsField;    // action: sets the Finder comment
@property (readonly) NSTextField *ownerField;       // action: chown (an owner given by name or number)
@property (readonly) NSTextField *groupField;       // action: chgrp
@property (readonly) NSButton *lockedButton;        // nil where the file system has no immutable flag
@property (readonly) NSArray<NSButton *> *permissionButtons; // owner, group, others, each read, write, execute
@property (readonly) NSPopUpButton *openWithPopUp;  // nil for a folder
@property (readonly) NSButton *changeAllButton;     // nil for a folder

// The item's mode and whether it is locked, read again
- (void)refreshAttributes;

@end
