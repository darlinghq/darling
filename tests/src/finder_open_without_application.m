// CFLAGS: -framework Foundation -framework AppKit -framework ImageIO -framework CoreServices -fobjc-arc -Isrc/Finder src/Finder/FinderAppDelegate.m src/Finder/FinderDirectory.m src/Finder/FinderDSStore.m src/Finder/FinderFolderStyle.m src/Finder/FinderFreeformLayout.m src/Finder/FinderDrop.m src/Finder/FinderIconViewController.m src/Finder/FinderListViewController.m src/Finder/FinderTypeSelect.m src/Finder/FinderSidebarController.m src/Finder/FinderWindowController.m src/Finder/FinderInfoPanelController.m src/Finder/FinderFileOperation.m src/Finder/FinderItemActions.m src/Finder/FinderOperationQueue.m src/Finder/FinderContextMenu.m src/Finder/FinderInfoResourceDecoder.c src/Finder/FinderPathBar.m src/Finder/FinderPathname.m
// ARGS: "$(mktemp -d)/o"
// Copyright (C) 2026 Lubos Dolezel
//
// Opening an item that no application is set to open (src/Finder/FinderAppDelegate), in process: Finder shows the
// alert macOS shows (as observed on macOS 10.14.4: the message "There is no application set to open the document
// “<name>”.", the explanation, and the buttons Search App Store, Cancel and Choose Application…). Darling has no App
// Store, so Search App Store is disabled and Choose Application… is the default: Return chooses an application, and
// Cancel opens nothing. See tests/finder.md. Needs a display.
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
        expect(![(NSButton *) [[alert buttons] objectAtIndex:0] isEnabled], @"alert: Search App Store is disabled");
        expect([[(NSButton *) [[alert buttons] objectAtIndex:2] keyEquivalent] isEqualToString:@"\r"] &&
                       ![[(NSButton *) [[alert buttons] objectAtIndex:0] keyEquivalent] isEqualToString:@"\r"],
               @"alert: Choose Application… has the Return key equivalent");

        // Opening the item shows it: a timer looks at the modal window and acts on it, once with Return and once by
        // clicking Cancel. Return must choose an application, which opens a panel (cancelled by a second timer).
        FinderAppDelegate *delegate = [[FinderAppDelegate alloc] init];
        for (int pass = 0; pass < 2; pass++) {
            BOOL withReturn = pass == 0;
            NSString *how = withReturn ? @"Return" : @"Cancel";
            __block BOOL shown = NO, searchEnabled = YES, defaultIsChoose = NO, panelShown = NO;
            __block NSArray<NSString *> *texts = nil, *buttons = nil;
            __block int ticks = 0;
            NSTimer *timer = [NSTimer timerWithTimeInterval:0.5 repeats:YES block:^(NSTimer *t) {
                NSWindow *modal = [NSApp modalWindow];
                if (modal == nil)
                    return;
                if ([modal isKindOfClass:[NSOpenPanel class]]) {
                    panelShown = YES;
                    [NSApp stopModalWithCode:NSModalResponseCancel];
                    [t invalidate];
                    return;
                }
                if (shown) {
                    // Return did not open a panel within a few ticks
                    if (++ticks > 4) {
                        [NSApp stopModalWithCode:NSAlertSecondButtonReturn];
                        [t invalidate];
                    }
                    return;
                }
                NSMutableArray<NSString *> *t2 = [NSMutableArray array], *b2 = [NSMutableArray array];
                collect([modal contentView], t2, b2);
                texts = t2;
                buttons = b2;
                shown = YES;
                for (NSView *v in [[modal contentView] subviews]) {
                    if (![v isKindOfClass:[NSButton class]])
                        continue;
                    NSButton *b = (NSButton *) v;
                    if ([[b title] isEqualToString:@"Search App Store"])
                        searchEnabled = [b isEnabled];
                }
                defaultIsChoose = [[[modal defaultButtonCell] title] isEqualToString:@"Choose Application…"];
                if (withReturn) {
                    NSEvent *down = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                                     location:NSZeroPoint
                                                modifierFlags:0
                                                    timestamp:0
                                                 windowNumber:[modal windowNumber]
                                                      context:nil
                                                   characters:@"\r"
                                  charactersIgnoringModifiers:@"\r"
                                                    isARepeat:NO
                                                      keyCode:36];
                    [modal sendEvent:down];
                } else {
                    for (NSView *v in [[modal contentView] subviews])
                        if ([v isKindOfClass:[NSButton class]] && [[(NSButton *) v title] isEqualToString:@"Cancel"])
                            [(NSButton *) v performClick:nil];
                }
            }];
            [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSRunLoopCommonModes];
            [[NSRunLoop currentRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
            [delegate openItem:item inWindow:nil];
            [timer invalidate];

            expect(shown, @"opening an item with no application shows a modal alert");
            expect([texts containsObject:@"There is no application set to open the document “sample.zzqq”."],
                   @"the alert shows the message");
            expect([buttons containsObject:@"Search App Store"] && [buttons containsObject:@"Cancel"] &&
                           [buttons containsObject:@"Choose Application…"],
                   [NSString stringWithFormat:@"the alert shows the buttons (%@)", [buttons componentsJoinedByString:@", "]]);
            expect(!searchEnabled, @"Search App Store is disabled (Darling has no App Store)");
            expect(defaultIsChoose, @"Choose Application… is the default button");
            if (withReturn)
                expect(panelShown, @"Return chooses an application (the open panel appears)");
            else
                expect(!panelShown, @"Cancel opens no panel");
            expect([[NSWorkspace sharedWorkspace] URLForApplicationToOpenURL:item] == nil,
                   [NSString stringWithFormat:@"nothing was set to open the item (%@)", how]);
        }
    }
    return failures != 0;
}
