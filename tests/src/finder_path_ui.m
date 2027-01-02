/*
 * This file is part of Darling.
 *
 * Copyright (C) 2027 Lubos Dolezel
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
#import "FinderAppDelegate.h"
#import "FinderIconViewController.h"
#import "FinderInfoPanelController.h"
#import "FinderPathBar.h"
#import "FinderWindowController.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

@interface FinderAppDelegate (TestMenu)
- (NSMenu *)mainMenu;
@end

@interface FinderWindowController (TestMenu)
- (BOOL)validateMenuItem:(NSMenuItem *)item;
@end

static void check(BOOL condition, NSString *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", [message UTF8String]);
        exit(1);
    }
}

static NSString *clipboard(BOOL pathname)
{
    NSPasteboard *board = [NSPasteboard generalPasteboard];
    if (!pathname)
        return [board stringForType:NSPasteboardTypeString];
    NSArray<NSPasteboardItem *> *items = board.pasteboardItems;
    if (items.count != 1 || ![items[0].types isEqualToArray:@[ NSPasteboardTypeString ]])
        return nil;
    return [items[0] stringForType:NSPasteboardTypeString];
}

static void clearClipboard(void)
{
    [[NSPasteboard generalPasteboard] clearContents];
}

static void choose(NSMenuItem *item)
{
    check(item != nil && [NSApp sendAction:item.action to:item.target from:item], @"menu action is available");
}

static FinderPathBar *pathBar(FinderWindowController *controller)
{
    for (NSView *view in [controller.window.contentView subviews]) {
        if ([view isKindOfClass:[FinderPathBar class]])
            return (FinderPathBar *) view;
    }
    return nil;
}

static NSView *partForPath(FinderPathBar *bar, NSString *path)
{
    for (NSView *part in bar.subviews) {
        if (!part.hidden && [part.toolTip isEqualToString:path])
            return part;
    }
    return nil;
}

static NSEvent *clickAt(NSView *view, NSPoint point, NSEventType type, NSInteger count)
{
    return [NSEvent mouseEventWithType:type location:[view convertPoint:point toView:nil] modifierFlags:0
                            timestamp:0 windowNumber:view.window.windowNumber context:nil eventNumber:0 clickCount:count pressure:1];
}

static NSEvent *click(NSView *view, NSEventType type, NSInteger count)
{
    return clickAt(view, NSMakePoint(NSMidX(view.bounds), NSMidY(view.bounds)), type, count);
}

static void focusWindow(NSWindow *window)
{
    [NSApp activateIgnoringOtherApps:YES];
    [window makeKeyAndOrderFront:nil];
    NSDate *deadline = [NSDate dateWithTimeIntervalSinceNow:3];
    while (NSApp.keyWindow != window && [deadline timeIntervalSinceNow] > 0) {
        NSEvent *event = [NSApp nextEventMatchingMask:NSEventMaskAny untilDate:deadline inMode:NSDefaultRunLoopMode dequeue:YES];
        if (event != nil)
            [NSApp sendEvent:event];
    }
    check(NSApp.keyWindow == window, @"the test window became key");
}

static NSTextField *valueField(FinderInfoPanelController *info, NSString *row)
{
    NSDictionary<NSString *, NSTextField *> *values = [info valueForKey:@"values"];
    return values[row];
}

static NSView *nextEditableField(NSView *start)
{
    for (NSView *view = [start nextValidKeyView]; view != nil && view != start; view = [view nextValidKeyView]) {
        if ([view isKindOfClass:[NSTextField class]] && [(NSTextField *) view isEditable])
            return view;
    }
    return nil;
}

static void copyWithShortcut(NSWindow *window, NSEventModifierFlags modifiers)
{
    NSEvent *event = [NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:modifiers
                                    timestamp:0 windowNumber:window.windowNumber context:nil
                                   characters:@"c" charactersIgnoringModifiers:@"c" isARepeat:NO keyCode:8];
    clearClipboard();
    check([NSApp.mainMenu performKeyEquivalent:event], @"Copy key equivalent is handled");
}

static void testInfo(NSURL *item, NSURL *deepItem)
{
    FinderInfoPanelController *info = [FinderInfoPanelController showInfoForItem:item];
    focusWindow(info.window);
    check(info.nameField.currentEditor == nil, @"Get Info opens without selecting the name");
    for (NSString *row in @[ @"kind", @"size", @"where", @"created", @"modified", @"opened" ]) {
        NSTextField *field = valueField(info, row);
        check(field.isSelectable && !field.isEditable && ![field canBecomeKeyView], [NSString stringWithFormat:@"%@ can be selected and skipped by Tab", row]);
        [info.window makeFirstResponder:field];
        NSText *editor = [field currentEditor];
        check(editor != nil && editor.selectedRange.length > 0, @"read-only value gets a field editor");
        copyWithShortcut(info.window, NSEventModifierFlagCommand);
        check([clipboard(NO) isEqualToString:[info valueForRow:row]], @"read-only value copies as text");
        [info.window makeFirstResponder:nil];
    }
    check(nextEditableField(info.nameField) == info.commentsField &&
          nextEditableField(info.commentsField) == info.ownerField &&
          nextEditableField(info.ownerField) == info.groupField, @"Get Info retains the editable fields' Tab order");
    info.commentsField.stringValue = @"selected comment";
    [info.window makeFirstResponder:info.commentsField];
    copyWithShortcut(info.window, NSEventModifierFlagCommand | NSEventModifierFlagOption);
    check([clipboard(NO) isEqualToString:@"selected comment"], @"the alternate acts on the Comments editor");
    CGFloat shortHeight = NSHeight(info.window.frame);
    [info close];

    info = [FinderInfoPanelController showInfoForItem:deepItem];
    NSTextField *where = valueField(info, @"where");
    NSTextField *created = valueField(info, @"created");
    NSString *parent = [[deepItem URLByDeletingLastPathComponent] path];
    NSString *display = [[where valueForKey:@"displayPath"] string];
    check([where.stringValue isEqualToString:parent] && [where.toolTip isEqualToString:parent], @"Where retains the full parent path");
    check([display containsString:@"…"] && [display hasPrefix:@"/"] &&
          [display hasSuffix:[parent substringFromIndex:parent.length - 12]], @"Where elides the middle");
    NSDictionary *font = @{ NSFontAttributeName: where.font };
    NSRect fourLines = [@"X\nX\nX\nX" boundingRectWithSize:NSMakeSize(NSWidth(where.frame), CGFLOAT_MAX)
                                                   options:NSStringDrawingUsesLineFragmentOrigin attributes:font];
    check(NSHeight(where.frame) <= ceil(NSHeight(fourLines)) + 2 && NSHeight(info.window.frame) > shortHeight &&
          NSMinY(where.frame) > NSMaxY(created.frame), @"long Where grows to four lines without covering Created");
    choose([[where menuForEvent:click(where, NSEventTypeRightMouseDown, 1)] itemWithTitle:@"Copy"]);
    check([clipboard(NO) isEqualToString:parent], @"Where context menu copies the parent path");
    for (NSView *view in [info.window.contentView subviews]) {
        if ([view isKindOfClass:[NSImageView class]]) {
            NSMenu *menu = [view menuForEvent:click(view, NSEventTypeRightMouseDown, 1)];
            if (menu.numberOfItems == 0)
                continue;
            choose(menu.itemArray[0]);
            break;
        }
    }
    check([clipboard(YES) isEqualToString:[deepItem path]], @"Get Info icon copies the item path");
    [info close];
}

static void testPathBar(FinderWindowController *window, FinderWindowController *other, NSURL *item, NSURL *deep)
{
    FinderPathBar *bar = pathBar(window), *second = pathBar(other);
    check(bar != nil && second != nil && bar.hidden && second.hidden, @"path bars start hidden");
    NSRect frame = window.window.frame;
    NSSize minimum = window.window.contentMinSize;
    [window togglePathBar:nil];
    check(!bar.hidden && !second.hidden && NSEqualRects(frame, window.window.frame) &&
          NSEqualSizes(minimum, window.window.contentMinSize), @"both bars show without resizing windows or raising the minimum");
    [window selectItems:@[ item ]];
    NSView *leaf = partForPath(bar, [item path]);
    check(leaf != nil, @"the selection is a part with its full pathname as tooltip");
    NSMenu *menu = [leaf menuForEvent:click(leaf, NSEventTypeRightMouseDown, 1)];
    check(menu.numberOfItems == 2 && [menu.itemArray[0].title isEqualToString:@"Open"], @"a part offers Open and Copy as Pathname");
    choose(menu.itemArray[1]);
    check([clipboard(YES) isEqualToString:[item path]], @"a part copies its own pathname");
    NSURL *volume = nil;
    [window.folderURL getResourceValue:&volume forKey:NSURLVolumeURLKey error:NULL];
    check([bar.subviews.firstObject.toolTip isEqualToString:[volume path] ?: @"/"], @"the first component is the volume root");

    [window showAsList:nil];
    [window toggleSidebar:nil];
    [window toggleToolbar:nil];
    check(partForPath(bar, [item path]) != nil, @"list view with sidebar and toolbar hidden still shows the selection");
    NSURL *renamed = [window.folderURL URLByAppendingPathComponent:@"Renamed" isDirectory:YES];
    NSFileManager *files = [NSFileManager defaultManager];
    check([files moveItemAtURL:item toURL:renamed error:NULL], @"rename the selected folder");
    [window reloadFolder];
    check(partForPath(bar, [renamed path]) != nil, @"the selection and bar follow an external rename");
    check([files moveItemAtURL:renamed toURL:item error:NULL], @"restore the test folder name");
    [window reloadFolder];
    [window showFolder:deep];
    [window.window setContentSize:minimum];
    NSView *last = partForPath(bar, [deep path]);
    BOOL hasEllipsis = NO;
    for (NSView *part in bar.subviews)
        hasEllipsis |= !part.hidden && part.toolTip == nil;
    check(last != nil && NSWidth(last.frame) > 46 && hasEllipsis, @"a narrow deep path keeps its leaf and shows an ellipsis");

    __block NSURL *opened = nil;
    window.openItem = ^(NSURL *url) { opened = url; };
    [last mouseDown:click(last, NSEventTypeLeftMouseDown, 2)];
    check([[opened path] isEqualToString:[deep path]], @"double-click opens the clicked component");
    opened = nil;
    choose([[last menuForEvent:click(last, NSEventTypeRightMouseDown, 1)] itemWithTitle:@"Open"]);
    check([[opened path] isEqualToString:[deep path]], @"the component menu opens the clicked component");

    FinderWindowController *fresh = [[FinderWindowController alloc] initWithFolderURL:deep];
    check(!pathBar(fresh).hidden, @"a new window uses the saved path bar preference");
    [window togglePathBar:nil];
    check(bar.hidden && second.hidden && pathBar(fresh).hidden, @"hiding the bar applies to all windows");
    [fresh close];
}

static void testMenus(FinderWindowController *window, NSURL *a, NSURL *b, NSMenu *main)
{
    NSMenu *edit = [main itemWithTitle:@"Edit"].submenu;
    [edit update];
    NSMenuItem *copy = [edit itemWithTitle:@"Copy"];
    NSInteger copyIndex = [edit indexOfItem:copy];
    check(copyIndex >= 0 && copyIndex + 1 < edit.numberOfItems, @"Edit has Copy and an adjacent alternate");
    NSMenuItem *alternate = edit.itemArray[copyIndex + 1];
    check(alternate.isAlternate && [alternate.keyEquivalent isEqualToString:copy.keyEquivalent] &&
          alternate.keyEquivalentModifierMask == (NSEventModifierFlagOption | NSEventModifierFlagCommand),
          @"Edit offers the Option-Command-C alternate directly after Copy");
    check([alternate.title isEqualToString:@"Copy “Pathnames” as Pathname"], @"empty Edit selection names the folder");
    [window selectItems:@[ a ]];
    [edit update];
    check([alternate.title isEqualToString:@"Copy “A” as Pathname"], @"the Edit alternate names one item");
    [window selectItems:@[ b, a ]];
    [edit update];
    check([alternate.title isEqualToString:@"Copy 2 Items as Pathnames"], @"the Edit alternate counts several items");
    choose(alternate);
    check([clipboard(YES) isEqualToString:[NSString stringWithFormat:@"%@\n%@", [a path], [b path]]],
          @"Edit copies in view order");

    NSCollectionView *icons = window.iconViewController.collectionView;
    NSUInteger indexOfA = [window.iconViewController.items indexOfObject:a];
    check(indexOfA != NSNotFound, @"the icon view displays A");
    NSRect first = [icons layoutAttributesForItemAtIndexPath:[NSIndexPath indexPathForItem:indexOfA inSection:0]].frame;
    NSPoint onA = NSMakePoint(NSMidX(first), NSMidY(first));
    NSPoint background = NSMakePoint(NSMaxX(icons.bounds) - 10, NSMaxY(icons.bounds) - 10);
    for (NSURL *clicked in @[ a, window.folderURL ]) {
        NSMenu *menu = [icons menuForEvent:clickAt(icons, clicked == a ? onA : background, NSEventTypeRightMouseDown, 1)];
        NSString *title = clicked == a ? @"Copy 2 Items" : @"Copy";
        NSInteger index = [menu indexOfItemWithTitle:title];
        check(index >= 0 && index + 1 < menu.numberOfItems, @"context menu has Copy and the next entry");
        NSMenuItem *entry = menu.itemArray[index + 1];
        check(!entry.isAlternate, @"pathname context entry is visible after Copy");
        choose(entry);
        NSString *expected = clicked == a ? [NSString stringWithFormat:@"%@\n%@", [a path], [b path]] : [window.folderURL path];
        check([clipboard(YES) isEqualToString:expected], @"context menu copies its items or the background folder");
    }

    NSMenu *menu = [icons menuForEvent:clickAt(icons, onA, NSEventTypeRightMouseDown, 1)];
    choose([menu itemWithTitle:@"Copy “A” as Pathname"]);
    check([clipboard(YES) isEqualToString:[a path]], @"one item's context menu copies its pathname");

    NSMenuItem *barItem = [[main itemWithTitle:@"View"].submenu itemWithTitle:@"Show Path Bar"];
    [window validateMenuItem:barItem];
    check(barItem != nil && barItem.keyEquivalentModifierMask == (NSEventModifierFlagOption | NSEventModifierFlagCommand) &&
          [barItem.keyEquivalent isEqualToString:@"p"], @"View offers Show Path Bar on Option-Command-P");
    choose(barItem);
    [window validateMenuItem:barItem];
    check([barItem.title isEqualToString:@"Hide Path Bar"], @"View offers Hide Path Bar while shown");
    choose(barItem);
}

int main(int argc, const char *argv[])
{
    @autoreleasepool {
        if (argc == 2) {
            if (strcmp(argv[1], "clear") == 0) {
                clearClipboard();
                return 0;
            }
            NSString *text = clipboard(strcmp(argv[1], "pathname") == 0);
            if (text == nil)
                return 1;
            NSData *bytes = [text dataUsingEncoding:NSUTF8StringEncoding];
            return fwrite(bytes.bytes, 1, bytes.length, stdout) == bytes.length ? 0 : 1;
        }
        if (argc != 3)
            return 2;

        [NSApplication sharedApplication];
        FinderAppDelegate *delegate = [[FinderAppDelegate alloc] init];
        NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
        [defaults removeObjectForKey:@"ShowPathBar"];
        NSMenu *menu = [delegate mainMenu];
        NSApp.mainMenu = menu;
        NSURL *folder = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]] isDirectory:YES];
        NSURL *deep = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[2]] isDirectory:YES];
        NSURL *a = [folder URLByAppendingPathComponent:@"A" isDirectory:YES];
        NSURL *b = [folder URLByAppendingPathComponent:@"B" isDirectory:YES];
        NSURL *deepItem = [deep URLByAppendingPathComponent:@"sample.txt"];
        NSURL *item = [folder URLByAppendingPathComponent:@"sample.txt"];
        FinderWindowController *main = [[FinderWindowController alloc] initWithFolderURL:folder];
        FinderWindowController *other = [[FinderWindowController alloc] initWithFolderURL:deep];
        [other showWindow:nil];
        focusWindow(main.window);
        testMenus(main, a, b, menu);
        testPathBar(main, other, a, deep);
        testInfo(item, deepItem);
        [other close];
        [main close];
        puts("PASS: Finder pathname menus, path bar and Get Info");
    }
    return 0;
}
