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
/* The NSToolbar additions, on the AppKit classes. */
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>
#import <UIKitMacHelper/UIKitMacHelper.h>
#import <objc/runtime.h>
#import "UINSBridge.h"

NSString *const NSToolbarPrimarySidebarTrackingSeparatorItemIdentifier =
	@"NSToolbarPrimarySidebarTrackingSeparatorItem";
NSString *const NSToolbarSupplementarySidebarTrackingSeparatorItemIdentifier =
	@"NSToolbarSupplementarySidebarTrackingSeparatorItem";

@interface UIKitToolbarTarget : NSObject
@property (nonatomic, strong) id barItem;
@end

@implementation UIKitToolbarTarget
- (void)perform:(id)sender { _UIKitBarItemPerform(_barItem); }
@end

static const void *const targetKey = &targetKey;
static const void *const elementKey = &elementKey;
static const void *const menuKey = &menuKey;

static NSImage *nativeImage(CGImageRef image)
{
	if (image == NULL)
		return nil;
	return [[NSImage alloc] initWithCGImage:image size:NSZeroSize];
}

@implementation NSToolbarItem (NSToolbarAdditions)

+ (instancetype)itemWithItemIdentifier:(NSToolbarItemIdentifier)identifier barButtonItem:(id)barButtonItem
{
	NSToolbarItem *item = [[self alloc] initWithItemIdentifier:identifier];
	UIKitToolbarTarget *target = [[UIKitToolbarTarget alloc] init];
	target.barItem = barButtonItem;
	objc_setAssociatedObject(item, targetKey, target, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
	NSString *title = _UIKitBarItemTitle(barButtonItem) ?: @"";
	[item setLabel:title];
	[item setPaletteLabel:title];
	NSImage *image = nativeImage(_UIKitBarItemImage(barButtonItem));
	if (image != nil)
		[item setImage:image];
	else if ([item respondsToSelector:@selector(setTitle:)])
		[item setTitle:title];
	[item setTarget:target];
	[item setAction:@selector(perform:)];
	[item setAutovalidates:NO];
	[item setEnabled:_UIKitBarItemEnabled(barButtonItem)];
	return item;
}

- (id)itemMenuFormRepresentation { return objc_getAssociatedObject(self, elementKey); }

- (void)setItemMenuFormRepresentation:(id)element
{
	objc_setAssociatedObject(self, elementKey, element, OBJC_ASSOCIATION_COPY_NONATOMIC);
	if (element == nil)
		return;
	NSMenu *menu = [UIMHMenu nativeMenuWithTitle:@"" items:_UIKitMenuElementItems(@[element])];
	if ([menu numberOfItems] > 0) {
		NSMenuItem *native = [menu itemAtIndex:0];
		[menu removeItem:native];
		/* The first menu owns the target of its items. */
		objc_setAssociatedObject(native, menuKey, menu, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
		[self setMenuFormRepresentation:native];
	}
}

@end

@implementation NSMenuToolbarItem (NSToolbarAdditions)

- (id)itemMenu { return objc_getAssociatedObject(self, menuKey); }

- (void)setItemMenu:(id)menu
{
	objc_setAssociatedObject(self, menuKey, menu, OBJC_ASSOCIATION_COPY_NONATOMIC);
	NSString *title = [menu valueForKey:@"title"];
	[self setMenu:[UIMHMenu nativeMenuWithTitle:title items:_UIKitMenuElementItems([menu valueForKey:@"children"])]];
}

@end

/* Hosts a view's layer tree, which has its origin at the top left. */
@interface UIKitToolbarHostView : NSView
@property (nonatomic, strong) id uiView;
@end

@implementation UIKitToolbarHostView

- (void)setUiView:(id)view
{
	_uiView = view;
	CALayer *container = [CALayer layer];
	container.geometryFlipped = YES;
	[self setLayer:container];
	[self setWantsLayer:YES];
	[container addSublayer:_UIKitViewLayer(view)];
	CGSize size = _UIKitViewSize(view);
	[self setFrameSize:NSMakeSize(size.width, size.height)];
}

- (void)mouseDown:(NSEvent *)event { }

- (void)mouseUp:(NSEvent *)event
{
	if (NSPointInRect([self convertPoint:[event locationInWindow] fromView:nil], [self bounds]))
		_UIKitViewClicked(_uiView);
}

@end

@interface NSUIViewToolbarItem : NSToolbarItem
@end

@implementation NSUIViewToolbarItem {
	id _uiView;
}

- (instancetype)initWithItemIdentifier:(NSToolbarItemIdentifier)identifier uiView:(id)uiView
{
	if ((self = [super initWithItemIdentifier:identifier]))
		[self setUIView:uiView];
	return self;
}

- (id)uiView { return _uiView; }

- (void)setUIView:(id)view
{
	_uiView = view;
	UIKitToolbarHostView *host = [[UIKitToolbarHostView alloc] initWithFrame:NSZeroRect];
	host.uiView = view;
	[self setView:host];
	[self setMinSize:host.frame.size];
	[self setMaxSize:host.frame.size];
}

@end
