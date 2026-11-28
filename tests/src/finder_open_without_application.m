// CFLAGS: -framework Foundation -framework AppKit -framework ImageIO -fobjc-arc -Isrc/Finder src/Finder/FinderAppDelegate.m src/Finder/FinderDirectory.m src/Finder/FinderDSStore.m src/Finder/FinderFolderStyle.m src/Finder/FinderFreeformLayout.m src/Finder/FinderDrop.m src/Finder/FinderIconViewController.m src/Finder/FinderListViewController.m src/Finder/FinderSidebarController.m src/Finder/FinderWindowController.m src/Finder/FinderInfoPanelController.m src/Finder/FinderFileOperation.m src/Finder/FinderItemActions.m src/Finder/FinderOperationQueue.m
// ARGS: "$(mktemp -d)/o"
// Copyright (C) 2026 Lubos Dolezel
//
// Opening an item that no application is set to open (src/Finder/FinderAppDelegate), in process: Finder shows the
// alert macOS shows (as observed on macOS 10.14.4: the message "There is no application set to open the document
// “<name>”.", the explanation, and the buttons Search App Store (the default), Cancel and Choose Application…),
// and nothing is opened when it is cancelled. See tests/finder.md. Needs a display.
// Usage: finder_open_without_application <new directory>. Prints PASS/FAIL lines; exits 1 on a failure.
#import <AppKit/AppKit.h>
#import "FinderAppDelegate.h"
#import "FinderItemActions.h"
#include <stdio.h>

@interface FinderAppDelegate (Opening)
- (void)openItem:(NSURL *)item inWindow:(id)controller;
@end

static int failures;

static void expect(BOOL ok, NSString *what)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", [what UTF8String]);
    if (!ok)
        failures++;
}

static void collect(NSView *view, NSMutableArray<NSString *> *texts, NSMutableArray<NSString *> *buttons)
{
    if ([view isKindOfClass:[NSButton class]])
        [buttons addObject:[(NSButton *) view title]];
    else if ([view isKindOfClass:[NSTextField class]])
        [texts addObject:[(NSTextField *) view stringValue]];
    for (NSView *sub in [view subviews])
        collect(sub, texts, buttons);
}

int main(int argc, char **argv)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        NSURL *root = [NSURL fileURLWithPath:[NSString stringWithUTF8String:argv[1]] isDirectory:YES];
        [[NSFileManager defaultManager] createDirectoryAtURL:root withIntermediateDirectories:YES attributes:nil error:NULL];
        NSURL *item = [root URLByAppendingPathComponent:@"sample.zzqq"];
        [[NSData dataWithBytes:"x" length:1] writeToURL:item atomically:NO];

        // The alert itself
        NSAlert *alert = [FinderItemActions alertForItemWithoutApplication:item];
        expect([[alert messageText] isEqualToString:@"There is no application set to open the document “sample.zzqq”."],
               [NSString stringWithFormat:@"alert message (%@)", [alert messageText]]);
        expect([[alert informativeText] isEqualToString:@"Search the App Store for an application that can open this "
                                                         @"document, or choose an existing application on your computer."],
               @"alert explanation");
        NSArray<NSString *> *titles = [[alert buttons] valueForKey:@"title"];
        expect([titles isEqualToArray:@[ @"Search App Store", @"Cancel", @"Choose Application…" ]],
               [NSString stringWithFormat:@"alert buttons (%@)", [titles componentsJoinedByString:@", "]]);

        // Opening the item shows it: a timer looks at the modal window and cancels it
        FinderAppDelegate *delegate = [[FinderAppDelegate alloc] init];
        __block BOOL shown = NO;
        __block NSArray<NSString *> *texts = nil, *buttons = nil;
        NSTimer *timer = [NSTimer timerWithTimeInterval:1.0 repeats:NO block:^(NSTimer *t) {
            NSWindow *modal = [NSApp modalWindow];
            if (modal == nil) {
                return;
            }
            NSMutableArray<NSString *> *t2 = [NSMutableArray array], *b2 = [NSMutableArray array];
            collect([modal contentView], t2, b2);
            texts = t2;
            buttons = b2;
            shown = YES;
            [NSApp stopModalWithCode:NSAlertSecondButtonReturn];
        }];
        [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSRunLoopCommonModes];
        [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
        [delegate openItem:item inWindow:nil];
        [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];

        expect(shown, @"opening an item with no application shows a modal alert");
        expect([texts containsObject:@"There is no application set to open the document “sample.zzqq”."],
               @"the alert shows the message");
        expect([buttons containsObject:@"Search App Store"] && [buttons containsObject:@"Cancel"] &&
                       [buttons containsObject:@"Choose Application…"],
               [NSString stringWithFormat:@"the alert shows the buttons (%@)", [buttons componentsJoinedByString:@", "]]);
        expect([[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:item] == nil,
               @"nothing was set to open the item by cancelling");
    }
    return failures != 0;
}
