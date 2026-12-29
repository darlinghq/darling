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

/*
 * UIMenuSystem and the menu builder.  The main system's menu is the standard
 * set of menus, edited by the application delegate's (and the responder
 * chain's) buildMenuWithBuilder: and shown in the native menu bar.
 */

#import "UIInputPrivate.h"

@interface _UIKitMenuBuilder : NSObject <UIMenuBuilder> {
@public
	UIMenu *root;
	UIMenuSystem *system;
}
@end

/* Rebuilds the tree, replacing each menu with what the block returns for it:
 * an array of elements to put in its place, or nil to keep (and recurse). */
static UIMenu *rewrite(UIMenu *menu, NSArray<UIMenuElement *> *(^block)(UIMenu *child))
{
	NSMutableArray *children = [NSMutableArray array];
	for (UIMenuElement *each in [menu children]) {
		if (![each isKindOfClass:[UIMenu class]]) {
			[children addObject:each];
			continue;
		}
		NSArray *replacement = block((UIMenu *)each);
		if (replacement != nil)
			[children addObjectsFromArray:replacement];
		else
			[children addObject:rewrite((UIMenu *)each, block)];
	}
	return [menu menuByReplacingChildren:children];
}

static UIMenuElement *findElement(UIMenu *menu, BOOL (^test)(UIMenuElement *each))
{
	if (test(menu))
		return menu;
	for (UIMenuElement *each in [menu children]) {
		UIMenuElement *found = [each isKindOfClass:[UIMenu class]] ? findElement((UIMenu *)each, test)
		                       : test(each) ? each : nil;
		if (found != nil)
			return found;
	}
	return nil;
}

@implementation _UIKitMenuBuilder

- (UIMenuSystem *)system { return system; }

- (UIMenu *)menuForIdentifier:(UIMenuIdentifier)identifier
{
	return (UIMenu *)findElement(root, ^BOOL(UIMenuElement *each) {
		return [each isKindOfClass:[UIMenu class]] && [[(UIMenu *)each identifier] isEqualToString:identifier];
	});
}

- (UIAction *)actionForIdentifier:(UIActionIdentifier)identifier
{
	return (UIAction *)findElement(root, ^BOOL(UIMenuElement *each) {
		return [each isKindOfClass:[UIAction class]] && [[(UIAction *)each identifier] isEqualToString:identifier];
	});
}

- (UICommand *)commandForAction:(SEL)action propertyList:(id)propertyList
{
	return (UICommand *)findElement(root, ^BOOL(UIMenuElement *each) {
		if (![each isKindOfClass:[UICommand class]] || !sel_isEqual([(UICommand *)each action], action))
			return NO;
		id list = [(UICommand *)each propertyList];
		return list == propertyList || [list isEqual:propertyList];
	});
}

- (void)_edit:(UIMenuIdentifier)identifier with:(NSArray<UIMenuElement *> *(^)(UIMenu *menu))block
{
	if ([[root identifier] isEqualToString:identifier]) {
		root = (UIMenu *)[block(root) firstObject] ?: [root menuByReplacingChildren:@[]];
		return;
	}
	root = rewrite(root, ^NSArray *(UIMenu *child) {
		return [[child identifier] isEqualToString:identifier] ? block(child) : nil;
	});
}

- (void)replaceMenuForIdentifier:(UIMenuIdentifier)identifier withMenu:(UIMenu *)menu
{
	[self _edit:identifier with:^(UIMenu *old) { return @[ menu ]; }];
}

- (void)replaceChildrenOfMenuForIdentifier:(UIMenuIdentifier)identifier
                         fromChildrenBlock:(NSArray<UIMenuElement *> *(NS_NOESCAPE ^)(NSArray<UIMenuElement *> *))block
{
	UIMenu *old = [self menuForIdentifier:identifier];
	if (old != nil)
		[self replaceMenuForIdentifier:identifier withMenu:[old menuByReplacingChildren:block([old children])]];
}

- (void)insertSiblingMenu:(UIMenu *)menu beforeMenuForIdentifier:(UIMenuIdentifier)identifier
{
	[self _edit:identifier with:^(UIMenu *old) { return @[ menu, old ]; }];
}

- (void)insertSiblingMenu:(UIMenu *)menu afterMenuForIdentifier:(UIMenuIdentifier)identifier
{
	[self _edit:identifier with:^(UIMenu *old) { return @[ old, menu ]; }];
}

- (void)insertChildMenu:(UIMenu *)menu atStartOfMenuForIdentifier:(UIMenuIdentifier)identifier
{
	[self replaceChildrenOfMenuForIdentifier:identifier fromChildrenBlock:^(NSArray *children) {
		return [@[ menu ] arrayByAddingObjectsFromArray:children];
	}];
}

- (void)insertChildMenu:(UIMenu *)menu atEndOfMenuForIdentifier:(UIMenuIdentifier)identifier
{
	[self replaceChildrenOfMenuForIdentifier:identifier fromChildrenBlock:^(NSArray *children) {
		return [children arrayByAddingObject:menu];
	}];
}

- (void)removeMenuForIdentifier:(UIMenuIdentifier)identifier
{
	[self _edit:identifier with:^(UIMenu *old) { return @[]; }];
}

@end

/* Commands with a "_uikitNative_" action are carried out by AppKit. */
static UICommand *command(NSString *title, NSString *action, NSString *input, UIKeyModifierFlags flags)
{
	SEL sel = NSSelectorFromString(action);
	return input == nil ? [UICommand commandWithTitle:title image:nil action:sel propertyList:nil]
	                    : [UIKeyCommand commandWithTitle:title image:nil action:sel input:input modifierFlags:flags
	                                        propertyList:nil];
}

static UIMenu *section(UIMenuIdentifier identifier, NSArray *children)
{
	return [UIMenu menuWithTitle:@"" image:nil identifier:identifier options:UIMenuOptionsDisplayInline
	                    children:children];
}

static UIMenu *titled(NSString *title, UIMenuIdentifier identifier, NSArray *children)
{
	return [UIMenu menuWithTitle:title image:nil identifier:identifier options:0 children:children];
}

static UIMenu *standardMenu(void)
{
	NSString *name = [[NSBundle mainBundle] objectForInfoDictionaryKey:@"CFBundleName"]
	                 ?: [[NSProcessInfo processInfo] processName];
	const UIKeyModifierFlags cmd = UIKeyModifierCommand;
	UIMenu *application = titled(name, UIMenuApplication, @[
		section(UIMenuAbout, @[ command([@"About " stringByAppendingString:name],
		                                @"_uikitNative_orderFrontStandardAboutPanel:", nil, 0) ]),
		section(UIMenuPreferences, @[]),
		section(UIMenuServices, @[]),
		section(UIMenuHide, @[
			command([@"Hide " stringByAppendingString:name], @"_uikitNative_hide:", @"h", cmd),
			command(@"Hide Others", @"_uikitNative_hideOtherApplications:", @"h", cmd | UIKeyModifierAlternate),
			command(@"Show All", @"_uikitNative_unhideAllApplications:", nil, 0),
		]),
		section(UIMenuQuit, @[ command([@"Quit " stringByAppendingString:name], @"_uikitNative_terminate:", @"q",
		                               cmd) ]),
	]);
	UIMenu *file = titled(@"File", UIMenuFile, @[
		section(UIMenuNewScene, [[UIApplication sharedApplication] supportsMultipleScenes]
			? @[ command(@"New Window", @"_uikitRequestNewScene:", @"n", cmd) ] : @[]),
		section(UIMenuOpenRecent, @[]),
		section(UIMenuClose, @[ command(@"Close", @"_uikitNative_performClose:", @"w", cmd) ]),
		section(UIMenuPrint, @[]),
	]);
	UIMenu *edit = titled(@"Edit", UIMenuEdit, @[
		section(UIMenuUndoRedo, @[
			command(@"Undo", @"undo:", @"z", cmd),
			command(@"Redo", @"redo:", @"z", cmd | UIKeyModifierShift),
		]),
		section(UIMenuStandardEdit, @[
			command(@"Cut", @"cut:", @"x", cmd),
			command(@"Copy", @"copy:", @"c", cmd),
			command(@"Paste", @"paste:", @"v", cmd),
			command(@"Paste and Match Style", @"pasteAndMatchStyle:", @"v",
			        cmd | UIKeyModifierShift | UIKeyModifierAlternate),
			command(@"Delete", @"delete:", nil, 0),
			command(@"Select All", @"selectAll:", @"a", cmd),
		]),
		titled(@"Find", UIMenuFind, @[
			command(@"Find\u2026", @"find:", @"f", cmd),
			command(@"Find & Replace", @"findAndReplace:", @"f", cmd | UIKeyModifierAlternate),
			command(@"Find Next", @"findNext:", @"g", cmd),
			command(@"Find Previous", @"findPrevious:", @"g", cmd | UIKeyModifierShift),
			command(@"Use Selection for Find", @"useSelectionForFind:", @"e", cmd),
		]),
		/* Empty menus are not shown; they are there for applications that add
		 * to them or place their own beside them. */
		titled(@"Spelling and Grammar", UIMenuSpelling, @[]),
		titled(@"Substitutions", UIMenuSubstitutions, @[]),
		titled(@"Transformations", UIMenuTransformations, @[]),
		titled(@"Speech", UIMenuSpeech, @[]),
	]);
	UIMenu *format = titled(@"Format", UIMenuFormat, @[
		titled(@"Font", UIMenuFont, @[
			command(@"Bold", @"toggleBoldface:", @"b", cmd),
			command(@"Italic", @"toggleItalics:", @"i", cmd),
			command(@"Underline", @"toggleUnderline:", @"u", cmd),
		]),
		titled(@"Text", UIMenuText, @[
			section(UIMenuAlignment, @[
				command(@"Align Left", @"alignLeft:", nil, 0),
				command(@"Center", @"alignCenter:", nil, 0),
				command(@"Justify", @"alignJustified:", nil, 0),
				command(@"Align Right", @"alignRight:", nil, 0),
			]),
		]),
	]);
	UIMenu *view = titled(@"View", UIMenuView, @[
		section(UIMenuToolbar, @[]),
		section(UIMenuSidebar, @[]),
		section(UIMenuFullscreen, @[ command(@"Enter Full Screen", @"_uikitNative_toggleFullScreen:", @"f",
		                                     cmd | UIKeyModifierControl) ]),
	]);
	UIMenu *window = titled(@"Window", UIMenuWindow, @[
		section(UIMenuMinimizeAndZoom, @[
			command(@"Minimize", @"_uikitNative_performMiniaturize:", @"m", cmd),
			command(@"Zoom", @"_uikitNative_performZoom:", nil, 0),
		]),
		section(UIMenuBringAllToFront, @[ command(@"Bring All to Front", @"_uikitNative_arrangeInFront:", nil, 0) ]),
	]);
	UIMenu *help = titled(@"Help", UIMenuHelp, @[]);
	return titled(@"", UIMenuRoot, @[ application, file, edit, format, view, window, help ]);
}

/* The menu without the submenus that have nothing in them. */
static UIMenu *pruned(UIMenu *menu)
{
	NSMutableArray<UIMenuElement *> *children = [NSMutableArray array];
	for (UIMenuElement *each in [menu children]) {
		if (![each isKindOfClass:[UIMenu class]]) {
			[children addObject:each];
			continue;
		}
		UIMenu *child = pruned((UIMenu *)each);
		if ([[child children] count] > 0)
			[children addObject:child];
	}
	return [menu menuByReplacingChildren:children];
}

@implementation UIMenuSystem {
	BOOL _main;
	BOOL _scheduled;
}

+ (UIMenuSystem *)mainSystem
{
	static UIMenuSystem *system;
	if (system == nil) {
		system = [[UIMenuSystem alloc] init];
		system->_main = YES;
	}
	return system;
}

+ (UIMenuSystem *)contextSystem
{
	static UIMenuSystem *system;
	if (system == nil)
		system = [[UIMenuSystem alloc] init];
	return system;
}

+ (void)load
{
	[[NSNotificationCenter defaultCenter]
		addObserverForName:UIApplicationDidFinishLaunchingNotification object:nil queue:nil
		        usingBlock:^(NSNotification *note) { [[UIMenuSystem mainSystem] setNeedsRebuild]; }];
}

- (void)_rebuild
{
	_scheduled = NO;
	_UIKitMenuBuilder *builder = [[_UIKitMenuBuilder alloc] init];
	builder->system = self;
	builder->root = standardMenu();
	/* The application delegate is the last responder to build the menu. */
	id delegate = [[UIApplication sharedApplication] delegate];
	if ([delegate respondsToSelector:@selector(buildMenuWithBuilder:)])
		[delegate buildMenuWithBuilder:builder];
	NSMutableArray<UIMenuElement *> *top = [NSMutableArray array];
	for (UIMenuElement *each in [pruned(builder->root) children])
		if ([each isKindOfClass:[UIMenu class]])
			[top addObject:each];
	NSArray<UIMHMenuItem *> *items = _UIKitMenuItems(top, nil);
	[UIMHMenu setMainMenuItems:items];
}

/* Rebuilds once, after the current event. */
- (void)setNeedsRebuild
{
	if (!_main || _scheduled)
		return;
	_scheduled = YES;
	dispatch_async(dispatch_get_main_queue(), ^{ [self _rebuild]; });
}

/* Native items are validated each time their menu opens. */
- (void)setNeedsRevalidate
{
}

@end

@implementation UIResponder (UIResponderMenuBuilding)
- (void)buildMenuWithBuilder:(id<UIMenuBuilder>)builder {}
@end
