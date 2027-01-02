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

#import "FinderContextMenu.h"
#import "FinderDirectory.h"
#import "FinderPathname.h"
#import <CoreServices/CoreServices.h>

static BOOL FinderMenuIsFolder(NSURL *url)
{
    BOOL directory = NO;
    return [[NSFileManager defaultManager] fileExistsAtPath:[url path] isDirectory:&directory] && directory
           && ![[NSWorkspace sharedWorkspace] isFilePackageAtPath:[url path]];
}

static NSMenuItem *FinderMenuAdd(NSMenu *menu, NSString *title, SEL action, id target)
{
    NSMenuItem *item = [menu addItemWithTitle:title action:action keyEquivalent:@""];
    item.target = target;
    return item;
}

@implementation FinderContextMenu

+ (void)addCopyPathnameToMenu:(NSMenu *)menu forItems:(NSArray<NSURL *> *)items
{
    // Keep this visible: holding Option is hard to discover and some desktops intercept it.
    NSMenuItem *entry = FinderMenuAdd(menu, FinderCopyPathnameTitle(items), @selector(copyRepresentedPathnames:), self);
    entry.representedObject = items;
}

+ (void)copyRepresentedPathnames:(NSMenuItem *)sender
{
    [self copyPathnamesForItems:sender.representedObject];
}

+ (void)copyPathnamesForItems:(NSArray<NSURL *> *)items
{
    if (items.count == 0)
        return;

    NSPasteboardItem *entry = [[NSPasteboardItem alloc] init];
    if (![entry setString:FinderPathnamesForURLs(items) forType:NSPasteboardTypeString])
        return;
    NSPasteboard *pasteboard = [NSPasteboard generalPasteboard];
    [pasteboard clearContents];
    [pasteboard writeObjects:@[ entry ]];
}

+ (NSString *)nameForApplication:(NSURL *)application
{
    NSString *name = [[NSFileManager defaultManager] displayNameAtPath:[application path]];
    return [[name pathExtension] caseInsensitiveCompare:@"app"] == NSOrderedSame ? [name stringByDeletingPathExtension] : name;
}

+ (NSArray<NSURL *> *)applicationsForItem:(NSURL *)item defaultApplication:(NSURL **)defaultApplication
{
    NSArray<NSURL *> *offered = CFBridgingRelease(LSCopyApplicationURLsForURL((__bridge CFURLRef) item, kLSRolesAll));
    NSURL *preferred = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) item, kLSRolesAll, NULL));
    NSMutableArray<NSURL *> *applications = [NSMutableArray array];
    NSMutableSet<NSString *> *seen = [NSMutableSet set];
    for (NSURL *application in offered) {
        NSString *path = [[application URLByStandardizingPath] path];
        if (![seen containsObject:path]) {
            [seen addObject:path];
            [applications addObject:application];
        }
    }
    [applications sortUsingComparator:^NSComparisonResult(NSURL *a, NSURL *b) {
        return [[self nameForApplication:a] localizedStandardCompare:[self nameForApplication:b]];
    }];
    NSURL *found = nil;
    for (NSURL *application in applications) {
        if (preferred != nil && [[[application URLByStandardizingPath] path] isEqual:[[preferred URLByStandardizingPath] path]])
            found = application;
    }
    if (defaultApplication != NULL)
        *defaultApplication = found;
    return applications;
}

// Open With: the default application first, with "(default)", then the others, then Other…
+ (NSMenuItem *)openWithItemForItem:(NSURL *)item target:(id)target
{
    NSMenu *submenu = [[NSMenu alloc] initWithTitle:@"Open With"];
    NSURL *preferred = nil;
    NSArray<NSURL *> *applications = [self applicationsForItem:item defaultApplication:&preferred];
    void (^add)(NSURL *, NSString *) = ^(NSURL *application, NSString *title) {
        NSMenuItem *entry = FinderMenuAdd(submenu, title, @selector(openWithApplication:), target);
        entry.representedObject = application;
        NSImage *icon = [[[NSWorkspace sharedWorkspace] iconForFile:[application path]] copy];
        [icon setSize:NSMakeSize(16, 16)];
        entry.image = icon;
    };
    if (preferred != nil) {
        add(preferred, [NSString stringWithFormat:@"%@ (default)", [self nameForApplication:preferred]]);
        if (applications.count > 1)
            [submenu addItem:[NSMenuItem separatorItem]];
    }
    for (NSURL *application in applications) {
        if (application != preferred)
            add(application, [self nameForApplication:application]);
    }
    if ([submenu numberOfItems] > 0)
        [submenu addItem:[NSMenuItem separatorItem]];
    FinderMenuAdd(submenu, @"Other…", @selector(openWithOtherApplication:), target);

    // The action only makes the item validate: a menu that enables its items by their targets leaves one without an
    // action disabled, also when it holds a submenu
    NSMenuItem *openWith = [[NSMenuItem alloc] initWithTitle:@"Open With" action:@selector(showOpenWithMenu:) keyEquivalent:@""];
    openWith.target = target;
    openWith.submenu = submenu;
    return openWith;
}

+ (NSMenu *)menuForItems:(NSArray<NSURL *> *)items inFolder:(NSURL *)folder target:(FinderWindowController *)target
{
    NSMenu *menu = [[NSMenu alloc] initWithTitle:@"Item"];
    menu.autoenablesItems = YES;
    if ([items count] == 0)
        return menu;
    NSURL *first = items[0];
    BOOL one = [items count] == 1;

    FinderMenuAdd(menu, @"Open", @selector(openSelection:), target);
    if (!FinderMenuIsFolder(first))
        [menu addItem:[self openWithItemForItem:first target:target]];
    [menu addItem:[NSMenuItem separatorItem]];

    FinderMenuAdd(menu, @"Move to Trash", @selector(moveToTrash:), target);
    [menu addItem:[NSMenuItem separatorItem]];

    FinderMenuAdd(menu, @"Get Info", @selector(getInfo:), target);
    if (one)
        FinderMenuAdd(menu, @"Rename", @selector(rename:), target);
    FinderMenuAdd(menu, one ? [NSString stringWithFormat:@"Compress “%@”", [FinderDirectory displayNameForURL:first]]
                            : [NSString stringWithFormat:@"Compress %lu Items", (unsigned long) [items count]],
                  @selector(compress:), target);
    FinderMenuAdd(menu, @"Duplicate", @selector(duplicate:), target);
    FinderMenuAdd(menu, @"Make Alias", @selector(makeAlias:), target);
    [menu addItem:[NSMenuItem separatorItem]];

    FinderMenuAdd(menu, one ? [NSString stringWithFormat:@"Copy “%@”", [FinderDirectory displayNameForURL:first]]
                            : [NSString stringWithFormat:@"Copy %lu Items", (unsigned long) [items count]],
                  @selector(copy:), target);
    [self addCopyPathnameToMenu:menu forItems:items];

    NSString *here = [[folder URLByStandardizingPath] path];
    BOOL elsewhere = NO;
    for (NSURL *item in items)
        elsewhere |= ![[[[item URLByDeletingLastPathComponent] URLByStandardizingPath] path] isEqual:here];
    if (elsewhere) {
        [menu addItem:[NSMenuItem separatorItem]];
        FinderMenuAdd(menu, @"Show in Enclosing Folder", @selector(showInEnclosingFolder:), target);
    }
    return menu;
}

+ (NSMenu *)backgroundMenuForFolder:(NSURL *)folder target:(FinderWindowController *)target
{
    NSMenu *menu = [[NSMenu alloc] initWithTitle:@"Folder"];
    menu.autoenablesItems = YES;
    FinderMenuAdd(menu, @"New Folder", @selector(newFolder:), target);
    [menu addItem:[NSMenuItem separatorItem]];
    FinderMenuAdd(menu, @"Get Info", @selector(getInfoForFolder:), target);
    [menu addItem:[NSMenuItem separatorItem]];
    NSMenuItem *copy = FinderMenuAdd(menu, @"Copy", @selector(copy:), target);
    copy.representedObject = @[ folder ];
    [self addCopyPathnameToMenu:menu forItems:@[ folder ]];
    FinderMenuAdd(menu, @"Paste Item", @selector(paste:), target);
    [menu addItem:[NSMenuItem separatorItem]];
    FinderMenuAdd(menu, @"as Icons", @selector(showAsIcons:), target);
    FinderMenuAdd(menu, @"as List", @selector(showAsList:), target);
    return menu;
}

@end
