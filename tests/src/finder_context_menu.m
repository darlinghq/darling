// CFLAGS: -framework Foundation -framework AppKit -framework ImageIO -framework CoreServices -fobjc-arc -Isrc/Finder src/Finder/FinderDirectory.m src/Finder/FinderDSStore.m src/Finder/FinderFolderStyle.m src/Finder/FinderFreeformLayout.m src/Finder/FinderDrop.m src/Finder/FinderIconViewController.m src/Finder/FinderListViewController.m src/Finder/FinderTypeSelect.m src/Finder/FinderSidebarController.m src/Finder/FinderWindowController.m src/Finder/FinderInfoPanelController.m src/Finder/FinderFileOperation.m src/Finder/FinderItemActions.m src/Finder/FinderOperationQueue.m src/Finder/FinderContextMenu.m src/Finder/FinderInfoResourceDecoder.c src/Finder/FinderPathBar.m src/Finder/FinderPathname.m
// ARGS: "$(mktemp -d)/c"
// Copyright (C) 2026 Lubos Dolezel
//
// The context menus of a Finder window (src/Finder/FinderContextMenu, FinderWindowController), in process: the menu a
// right-click on an item, on a selection and on the background gives, in the icon view and in the list view (the
// events go to the views' menuForEvent:, which is what a right-click or Control-click reaches), the selection a click
// makes, and what the menu items do. Needs a display. See tests/finder.md. Usage: finder_context_menu <new directory>.
// Prints PASS/FAIL lines; exits 1 on a failure.
#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>
#import "FinderWindowController.h"
#import "FinderIconViewController.h"
#import "FinderListViewController.h"
#import "FinderInfoPanelController.h"
#include <stdio.h>

static int failures;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static void spin(NSTimeInterval seconds)
{
    [[NSRunLoop currentRunLoop] runUntilDate: [NSDate dateWithTimeIntervalSinceNow: seconds]];
}

static BOOL spinUntil(BOOL (^done)(void), NSTimeInterval seconds)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: seconds];
    while (!done() && [limit timeIntervalSinceNow] > 0)
        spin(0.05);
    return done();
}

static NSArray<NSString *> *titles(NSMenu *menu)
{
    NSMutableArray *titles = [NSMutableArray array];
    for (NSMenuItem *item in menu.itemArray)
        [titles addObject: item.isSeparatorItem ? @"-" : item.title];
    return titles;
}

static NSArray<NSString *> *names(NSArray<NSURL *> *urls)
{
    NSMutableArray *names = [NSMutableArray array];
    for (NSURL *url in urls)
        [names addObject: [url lastPathComponent]];
    return names;
}

static NSEvent *rightClick(NSView *view, NSPoint pointInView)
{
    NSPoint inWindow = [view convertPoint: pointInView toView: nil];
    return [NSEvent mouseEventWithType: NSEventTypeRightMouseDown location: inWindow modifierFlags: 0 timestamp: 0
                          windowNumber: [view.window windowNumber] context: nil eventNumber: 0 clickCount: 1 pressure: 1];
}

static NSMenuItem *itemTitled(NSMenu *menu, NSString *title)
{
    for (NSMenuItem *item in menu.itemArray)
        if ([item.title isEqual: title])
            return item;
    return nil;
}

static void perform(NSMenu *menu, NSString *title)
{
    NSMenuItem *item = itemTitled(menu, title);
    [menu performActionForItemAtIndex: [menu indexOfItem: item]];
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        if (argc != 2) {
            fprintf(stderr, "usage: %s <new directory>\n", argv[0]);
            return 2;
        }
        setvbuf(stdout, NULL, _IONBF, 0);
        [NSApplication sharedApplication];
        NSFileManager *fm = [NSFileManager defaultManager];
        NSString *dir = [NSString stringWithUTF8String: argv[1]];
        NSString *folder = [dir stringByAppendingPathComponent: @"Folder"];
        [fm createDirectoryAtPath: [folder stringByAppendingPathComponent: @"sub"] withIntermediateDirectories: YES attributes: nil error: NULL];
        [fm createFileAtPath: [folder stringByAppendingPathComponent: @"a.txt"] contents: [@"a" dataUsingEncoding: NSUTF8StringEncoding] attributes: nil];
        [fm createFileAtPath: [folder stringByAppendingPathComponent: @"b.txt"] contents: [@"b" dataUsingEncoding: NSUTF8StringEncoding] attributes: nil];
        [fm createFileAtPath: [[folder stringByAppendingPathComponent: @"sub"] stringByAppendingPathComponent: @"inner.txt"]
                    contents: [NSData data] attributes: nil];
        NSURL *folderURL = [NSURL fileURLWithPath: folder isDirectory: YES];
        NSURL *a = [folderURL URLByAppendingPathComponent: @"a.txt"];
        NSURL *b = [folderURL URLByAppendingPathComponent: @"b.txt"];
        NSURL *sub = [folderURL URLByAppendingPathComponent: @"sub" isDirectory: YES];

        FinderWindowController *controller = [[FinderWindowController alloc] initWithFolderURL: folderURL];
        [controller showWindow: nil];
        spin(0.3);
        NSCollectionView *icons = controller.iconViewController.collectionView;
        [controller.window.contentView layoutSubtreeIfNeeded];
        // The items are a.txt, b.txt, sub (files and folders as the folder's order has them)
        NSArray<NSURL *> *shown = controller.iconViewController.items;
        NSUInteger aIndex = [shown indexOfObject: a], subIndex = [shown indexOfObject: sub];
        expect(aIndex != NSNotFound && subIndex != NSNotFound, @"the window shows the items");
        NSRect aFrame = [icons frameForItemAtIndex: aIndex];
        NSRect subFrame = [icons frameForItemAtIndex: subIndex];
        NSPoint aCentre = NSMakePoint(NSMidX(aFrame), NSMidY(aFrame));
        NSPoint subCentre = NSMakePoint(NSMidX(subFrame), NSMidY(subFrame));
        NSPoint empty = NSMakePoint(NSWidth(icons.bounds) - 10, NSHeight(icons.bounds) - 10);

        // A right-click on an unselected item selects it and gives the item menu
        NSMenu *menu = [icons menuForEvent: rightClick(icons, aCentre)];
        expect([names(controller.selectedItems) isEqual: @[ @"a.txt" ]],
               [NSString stringWithFormat: @"icons: the click selects the item (%@)", names(controller.selectedItems)]);
        NSArray *expected = @[ @"Open", @"Open With", @"-", @"Move to Trash", @"-", @"Get Info", @"Rename", @"Compress “a.txt”",
                               @"Duplicate", @"Make Alias", @"-",
                               @"Copy “a.txt”", @"Copy “a.txt” as Pathname" ];
        expect(menu != nil && [titles(menu) isEqual: expected], [NSString stringWithFormat: @"icons: the item menu (%@)", titles(menu)]);

        // Open With lists what Launch Services offers for the file, the default first, and Other…
        NSMenu *openWith = itemTitled(menu, @"Open With").submenu;
        NSArray *offered = CFBridgingRelease(LSCopyApplicationURLsForURL((__bridge CFURLRef) a, kLSRolesAll));
        NSUInteger applicationItems = 0;
        for (NSMenuItem *item in openWith.itemArray)
            if ([item.representedObject isKindOfClass: [NSURL class]])
                applicationItems++;
        NSMutableSet *distinct = [NSMutableSet set];
        for (NSURL *application in offered)
            [distinct addObject: [[application URLByStandardizingPath] path]];
        expect(applicationItems == [distinct count], [NSString stringWithFormat: @"Open With: %lu applications as LaunchServices offers (%lu)",
                                                       (unsigned long) applicationItems, (unsigned long) [distinct count]]);
        expect([[openWith.itemArray lastObject].title isEqual: @"Other…"], @"Open With ends with Other…");
        NSURL *preferred = CFBridgingRelease(LSCopyDefaultApplicationURLForURL((__bridge CFURLRef) a, kLSRolesAll, NULL));
        if (preferred != nil) {
            NSString *first = [openWith.itemArray firstObject].title;
            expect([first hasSuffix: @" (default)"], [NSString stringWithFormat: @"Open With: the default application is first (%@)", first]);
        }

        // Every item is enabled
        [menu update];
        NSMutableArray *disabled = [NSMutableArray array];
        for (NSMenuItem *item in menu.itemArray)
            if (!item.isSeparatorItem && !item.isEnabled)
                [disabled addObject: item.title];
        expect([disabled count] == 0, [NSString stringWithFormat: @"icons: the items of the item menu are enabled (disabled: %@)", disabled]);

        // A folder has no Open With
        menu = [icons menuForEvent: rightClick(icons, subCentre)];
        expect([names(controller.selectedItems) isEqual: @[ @"sub" ]], @"icons: the click on the folder selects it");
        expect(itemTitled(menu, @"Open With") == nil && itemTitled(menu, @"Open") != nil, @"icons: a folder's menu has Open and no Open With");

        // A click inside a selection keeps it; the menu is for all of it
        [controller selectItems: @[ a, b ]];
        menu = [icons menuForEvent: rightClick(icons, aCentre)];
        expect([names(controller.selectedItems) isEqual: (@[ @"a.txt", @"b.txt" ])], @"icons: a click on a selected item keeps the selection");
        expect(itemTitled(menu, @"Copy 2 Items") != nil && itemTitled(menu, @"Compress 2 Items") != nil && itemTitled(menu, @"Rename") == nil,
               [NSString stringWithFormat: @"icons: the menu for two items (%@)", titles(menu)]);

        // Duplicate: a copy beside the item, named "<name> copy"
        [controller selectItems: @[ a ]];
        menu = [icons menuForEvent: rightClick(icons, aCentre)];
        perform(menu, @"Duplicate");
        NSURL *copy = [folderURL URLByAppendingPathComponent: @"a copy.txt"];
        expect(spinUntil(^BOOL { return [fm fileExistsAtPath: [copy path]]; }, 10), @"Duplicate makes \"a copy.txt\"");

        // Copy puts the item on the pasteboard
        [[NSPasteboard generalPasteboard] clearContents];
        menu = [icons menuForEvent: rightClick(icons, aCentre)];
        perform(menu, @"Copy “a.txt”");
        NSArray *onPasteboard = [[NSPasteboard generalPasteboard] readObjectsForClasses: @[ [NSURL class] ] options: nil];
        expect([onPasteboard count] == 1 && [[(NSURL *) onPasteboard[0] path] isEqual: [a path]], @"Copy puts the item on the pasteboard");

        // Get Info opens the item's panel
        perform(menu, @"Get Info");
        expect([FinderInfoPanelController showInfoForItem: a].window.isVisible, @"Get Info shows the item's panel");
        [[FinderInfoPanelController showInfoForItem: a] close];

        // The background menu, with the selection cleared
        menu = [icons menuForEvent: rightClick(icons, empty)];
        expect([controller.selectedItems count] == 0, @"icons: a click on the background clears the selection");
        NSString *copyFolder = [NSString stringWithFormat: @"Copy “%@” as Pathname", [fm displayNameAtPath: folder]];
        expected = @[ @"New Folder", @"-", @"Get Info", @"-", @"Copy", copyFolder, @"Paste Item", @"-", @"as Icons", @"as List" ];
        expect([titles(menu) isEqual: expected], [NSString stringWithFormat: @"icons: the background menu (%@)", titles(menu)]);
        [menu update];
        expect(itemTitled(menu, @"Paste Item").isEnabled, @"Paste is enabled with a file on the pasteboard");
        expect(itemTitled(menu, @"as Icons").state == NSControlStateValueOn && itemTitled(menu, @"as List").state == NSControlStateValueOff,
               @"the view style is checked");
        [[NSPasteboard generalPasteboard] clearContents];
        [menu update];
        expect(!itemTitled(menu, @"Paste Item").isEnabled, @"Paste is disabled with nothing to paste");

        // The background's Get Info is the folder's
        perform(menu, @"Get Info");
        FinderInfoPanelController *folderInfo = [FinderInfoPanelController showInfoForItem: folderURL];
        expect([[folderInfo valueForRow: @"name"] isEqual: @"Folder"] && folderInfo.window.isVisible, @"the background's Get Info shows the folder");
        [folderInfo close];

        // New Folder makes "untitled folder" in the window's folder
        perform(menu, @"New Folder");
        NSString *created = [folder stringByAppendingPathComponent: @"untitled folder"];
        expect(spinUntil(^BOOL { return [fm fileExistsAtPath: created]; }, 5), @"New Folder makes an \"untitled folder\"");
        [controller.iconViewController cancelEditing];

        // as List switches the view
        menu = [icons menuForEvent: rightClick(icons, empty)];
        perform(menu, @"as List");
        expect(controller.viewStyle == FinderViewStyleList, @"as List switches to the list");

        // The list view: the same menus
        NSOutlineView *outline = controller.listViewController.outlineView;
        [controller.window.contentView layoutSubtreeIfNeeded];
        NSInteger row = -1;
        for (NSInteger r = 0; r < [outline numberOfRows]; r++)
            if ([[outline itemAtRow: r] isEqual: a])
                row = r;
        expect(row >= 0, @"the list shows a.txt");
        NSRect rowRect = [outline rectOfRow: row];
        menu = [outline menuForEvent: rightClick(outline, NSMakePoint(NSMidX(rowRect), NSMidY(rowRect)))];
        expect([names(controller.selectedItems) isEqual: @[ @"a.txt" ]], @"list: the click selects the row's item");
        expect(itemTitled(menu, @"Open With") != nil && itemTitled(menu, @"Duplicate") != nil, @"list: the item menu");
        menu = [outline menuForEvent: rightClick(outline, NSMakePoint(10, NSMaxY(outline.bounds) + 40))];
        expect([controller.selectedItems count] == 0 && itemTitled(menu, @"New Folder") != nil, @"list: the background menu, selection cleared");

        // An item of an expanded folder is not in the window's folder: Show in Enclosing Folder
        for (NSInteger r = 0; r < [outline numberOfRows]; r++)
            if ([[outline itemAtRow: r] isEqual: sub])
                [outline expandItem: [outline itemAtRow: r]];
        NSURL *inner = [sub URLByAppendingPathComponent: @"inner.txt"];
        NSInteger innerRow = -1;
        for (NSInteger r = 0; r < [outline numberOfRows]; r++)
            if ([[[outline itemAtRow: r] URLByStandardizingPath] isEqual: [inner URLByStandardizingPath]])
                innerRow = r;
        expect(innerRow >= 0, @"the expanded folder's item is a row");
        rowRect = [outline rectOfRow: innerRow];
        menu = [outline menuForEvent: rightClick(outline, NSMakePoint(NSMidX(rowRect), NSMidY(rowRect)))];
        expect(itemTitled(menu, @"Show in Enclosing Folder") != nil, @"list: an item inside a folder offers Show in Enclosing Folder");
        perform(menu, @"Show in Enclosing Folder");
        expect([[controller.folderURL path] isEqual: [[sub URLByStandardizingPath] path]] && [names(controller.selectedItems) isEqual: @[ @"inner.txt" ]],
               [NSString stringWithFormat: @"Show in Enclosing Folder shows %@ with the item selected", [controller.folderURL path]]);

        // Items of the window's folder don't offer it
        [controller showFolder: folderURL];
        [controller selectItems: @[ b ]];
        expect(itemTitled([controller contextMenuForClickedItem: b], @"Show in Enclosing Folder") == nil,
               @"an item of the window's folder doesn't offer Show in Enclosing Folder");

        [controller close];
        printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    }
    return failures != 0;
}
