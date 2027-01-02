// CFLAGS: -framework Foundation -framework AppKit -framework ImageIO -framework CoreServices -fobjc-arc -Isrc/Finder src/Finder/FinderAppDelegate.m src/Finder/FinderDirectory.m src/Finder/FinderDSStore.m src/Finder/FinderFolderStyle.m src/Finder/FinderFreeformLayout.m src/Finder/FinderDrop.m src/Finder/FinderIconViewController.m src/Finder/FinderListViewController.m src/Finder/FinderTypeSelect.m src/Finder/FinderSidebarController.m src/Finder/FinderWindowController.m src/Finder/FinderInfoPanelController.m src/Finder/FinderFileOperation.m src/Finder/FinderItemActions.m src/Finder/FinderOperationQueue.m src/Finder/FinderContextMenu.m src/Finder/FinderInfoResourceDecoder.c src/Finder/FinderPathBar.m src/Finder/FinderPathname.m
// ARGS: "$(mktemp -d)/a"
// Copyright (C) 2026 Lubos Dolezel
//
// Make Alias and opening an alias (src/Finder), in process: File > Make Alias makes "<name> alias" (then "<name> alias
// 2") next to the selected item and selects it; the alias is a bookmark file that CFURLCreateByResolvingBookmarkData and
// FSResolveAliasFile resolve; opening a folder's alias shows the folder; an alias whose original is gone is refused with
// an alert. See tests/finder.md. Needs a display. Usage: finder_alias <new directory>. Prints PASS/FAIL lines.
#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>
#import "FinderAppDelegate.h"
#import "FinderWindowController.h"
#include <stdio.h>

@interface FinderAppDelegate (Opening)
- (void)openItem:(NSURL *)item inWindow:(id)controller;
- (NSArray *)windowControllers;
- (void)openURLs:(NSArray<NSURL *> *)urls;
@end

static int failures;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static void spin(void)
{
    NSDate *limit = [NSDate dateWithTimeIntervalSinceNow: 0.3];
    while ([limit timeIntervalSinceNow] > 0)
        [[NSRunLoop currentRunLoop] runMode: NSDefaultRunLoopMode beforeDate: limit];
}

// The URL the bookmark data of the alias file resolves to, or nil
static NSString *target(NSURL *alias)
{
    CFDataRef data = CFURLCreateBookmarkDataFromFile(NULL, (__bridge CFURLRef) alias, NULL);
    if (data == NULL)
        return nil;
    NSURL *url = CFBridgingRelease(CFURLCreateByResolvingBookmarkData(NULL, data, 0, NULL, NULL, NULL, NULL));
    CFRelease(data);
    return [[url URLByStandardizingPath] path];
}

static void collectText(NSView *view, NSMutableString *text)
{
    if ([view isKindOfClass: [NSTextField class]])
        [text appendString: [(NSTextField *) view stringValue]];
    for (NSView *sub in [view subviews])
        collectText(sub, text);
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        setvbuf(stdout, NULL, _IONBF, 0);
        [NSApplication sharedApplication];
        NSFileManager *fm = [NSFileManager defaultManager];
        NSURL *root = [NSURL fileURLWithPath: [NSString stringWithUTF8String: argv[1]] isDirectory: YES];
        NSURL *folder = [root URLByAppendingPathComponent: @"window" isDirectory: YES];
        NSURL *sub = [folder URLByAppendingPathComponent: @"sub" isDirectory: YES];
        [fm createDirectoryAtURL: sub withIntermediateDirectories: YES attributes: nil error: NULL];
        NSURL *a = [folder URLByAppendingPathComponent: @"a.txt"];
        [[NSData dataWithBytes: "x" length: 1] writeToURL: a atomically: NO];

        FinderAppDelegate *delegate = [[FinderAppDelegate alloc] init];
        [delegate openURLs: @[ folder ]];
        spin();
        FinderWindowController *controller = [delegate windowControllers].firstObject;

        [controller selectItems: @[ a ]];
        [controller makeAlias: nil];
        spin();
        NSURL *alias = [folder URLByAppendingPathComponent: @"a.txt alias"];
        expect([fm fileExistsAtPath: [alias path]], @"Make Alias makes \"a.txt alias\"");
        expect([[[controller.selectedItems.firstObject lastPathComponent] description] isEqual: @"a.txt alias"],
               [NSString stringWithFormat: @"the alias is selected (%@)", controller.selectedItems]);
        expect([target(alias) isEqual: [[a URLByStandardizingPath] path]], @"the bookmark data resolves to a.txt");
        NSNumber *isAlias = nil;
        NSString *type = nil;
        [alias getResourceValue: &isAlias forKey: NSURLIsAliasFileKey error: NULL];
        [alias getResourceValue: &type forKey: NSURLTypeIdentifierKey error: NULL];
        expect([isAlias boolValue] && [type isEqual: @"com.apple.alias-file"], [NSString stringWithFormat: @"it is an alias file (%@ %@)", isAlias, type]);

        [controller selectItems: @[ a ]];
        [controller makeAlias: nil];
        spin();
        expect([fm fileExistsAtPath: [[folder URLByAppendingPathComponent: @"a.txt alias 2"] path]], @"again: \"a.txt alias 2\"");

        FSRef ref;
        Boolean isFolder = true, wasAliased = false;
        OSStatus status = FSPathMakeRef((const UInt8 *) [alias fileSystemRepresentation], &ref, NULL);
        if (status == noErr)
            status = FSResolveAliasFile(&ref, true, &isFolder, &wasAliased);
        UInt8 path[PATH_MAX] = { 0 };
        if (status == noErr)
            status = FSRefMakePath(&ref, path, sizeof path);
        expect(status == noErr && wasAliased && !isFolder && [[NSString stringWithUTF8String: (char *) path] hasSuffix: @"/window/a.txt"],
               [NSString stringWithFormat: @"FSResolveAliasFile resolves it (%d %s)", (int) status, path]);

        [controller selectItems: @[ sub ]];
        [controller makeAlias: nil];
        spin();
        NSURL *folderAlias = [folder URLByAppendingPathComponent: @"sub alias"];
        expect([target(folderAlias) isEqual: [[sub URLByStandardizingPath] path]], @"a folder's alias resolves to the folder");
        [delegate openItem: folderAlias inWindow: controller];
        spin();
        expect([[[controller.folderURL URLByStandardizingPath] path] isEqual: [[sub URLByStandardizingPath] path]],
               [NSString stringWithFormat: @"opening the folder's alias shows the folder (%@)", controller.folderURL.path]);

        // The original is gone: an alert, nothing opened
        [fm removeItemAtURL: a error: NULL];
        __block NSString *message = nil;
        NSTimer *timer = [NSTimer timerWithTimeInterval: 0.5 repeats: YES block: ^(NSTimer *t) {
            NSWindow *modal = [NSApp modalWindow];
            if (modal == nil)
                return;
            NSMutableString *text = [NSMutableString string];
            collectText(modal.contentView, text);
            message = text;
            [NSApp stopModalWithCode: NSAlertFirstButtonReturn];
            [t invalidate];
        }];
        [[NSRunLoop currentRunLoop] addTimer: timer forMode: NSRunLoopCommonModes];
        [[NSRunLoop currentRunLoop] addTimer: timer forMode: NSModalPanelRunLoopMode];
        [delegate openItem: alias inWindow: controller];
        [timer invalidate];
        expect([message containsString: @"the original item for “a.txt alias” can’t be found"],
               [NSString stringWithFormat: @"an alias without its original: an alert (%@)", message]);

        [controller close];
        printf(failures ? "FAILED %d\n" : "ALL PASSED\n", failures);
    }
    return failures != 0;
}
