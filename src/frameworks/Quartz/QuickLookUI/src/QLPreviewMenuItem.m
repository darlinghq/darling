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

#import <AppKit/NSMenuItem.h>

// The menu item that shows a Quick Look preview of what a view offers (immediate actions). Not in the public
// headers; WebKit's views look the class up and talk to it. Observed on macOS 10.14.4: an NSMenuItem subclass of
// QuickLookUI with a delegate, a preview style (0 when made) and -close. This one never shows a preview, so there is
// nothing to close. Test: tests/quicklookui-preview-menu-item.m
@interface QLPreviewMenuItem : NSMenuItem
{
	id _delegate;
	NSInteger _previewStyle;
}
@property (assign) id delegate;
@property NSInteger previewStyle;
- (void)close;
@end

@implementation QLPreviewMenuItem

@synthesize delegate = _delegate;
@synthesize previewStyle = _previewStyle;

- (void)close
{
}

@end
