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

#import "AUAppDelegate.h"
#import "AUCompressor.h"
#import "AUExpander.h"
#import "AUProgressWindowController.h"
#import <stdatomic.h>

// A progress window appears only for an expansion that takes longer than this
static const NSTimeInterval AUProgressWindowDelay = 0.5;

@interface AUAppDelegate () <AUExpanderDelegate>
@end

@implementation AUAppDelegate {
    NSMutableArray<NSURL *> *_pending;
    AUExpander *_current;
    AUCompressor *_compressor;
    BOOL _compressing;
    AUProgressWindowController *_progress;
    dispatch_queue_t _worker;
    BOOL _launchFinished;
    BOOL _startedForArchives;
    BOOL _askedForArchives;
    atomic_bool _stopRequested;
}

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _pending = [NSMutableArray array];
        _worker = dispatch_queue_create("org.darlinghq.ArchiveUtility.expand", DISPATCH_QUEUE_SERIAL);
    }
    return self;
}

#pragma mark Compressing

- (void)compressItemsAtLaunch:(NSArray<NSURL *> *)items
{
    _compressor = [[AUCompressor alloc] initWithItems:items];
}

- (void)compress
{
    AUCompressor *compressor = _compressor;
    NSString *what = [compressor.items count] == 1
                         ? [NSString stringWithFormat:@"“%@”", [compressor.items[0] lastPathComponent]]
                         : [NSString stringWithFormat:@"%lu items", (unsigned long) [compressor.items count]];
    _compressing = YES;
    __weak AUAppDelegate *weakSelf = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t) (AUProgressWindowDelay * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        AUAppDelegate *delegate = weakSelf;
        if (delegate != nil && delegate->_compressing && delegate->_progress == nil) {
            delegate->_progress = [[AUProgressWindowController alloc]
                initWithMessage:[NSString stringWithFormat:@"Compressing %@…", what]];
            delegate->_progress.stopHandler = ^{
                [compressor stop];
            };
            [delegate->_progress showWindow:nil];
        }
    });
    dispatch_async(_worker, ^{
        NSError *error = nil;
        NSURL *created = [compressor compress:&error];
        dispatch_async(dispatch_get_main_queue(), ^{
            [weakSelf finishedCompressing:what created:created error:error];
        });
    });
}

- (void)finishedCompressing:(NSString *)what created:(NSURL *)created error:(NSError *)error
{
    _compressing = NO;
    [_progress close];
    _progress = nil;
    if (created == nil && !([error.domain isEqual:NSCocoaErrorDomain] && error.code == NSUserCancelledError)) {
        NSAlert *alert = [[NSAlert alloc] init];
        alert.alertStyle = NSAlertStyleWarning;
        alert.messageText = [NSString stringWithFormat:@"Unable to compress %@.", what];
        alert.informativeText = [error localizedDescription] ?: @"";
        [alert addButtonWithTitle:@"OK"];
        [NSApp activateIgnoringOtherApps:YES];
        [alert runModal];
    }
    [NSApp terminate:nil];
}

#pragma mark Opening

- (void)application:(NSApplication *)application openURLs:(NSArray<NSURL *> *)urls
{
    if (!_launchFinished)
        _startedForArchives = YES;
    for (NSURL *url in urls) {
        if (![url isFileURL])
            continue;
        NSURL *archive = [url URLByStandardizingPath];
        if (![_pending containsObject:archive] && ![_current.archiveURL isEqual:archive])
            [_pending addObject:archive];
    }
    [self expandNext];
}

- (void)applicationWillFinishLaunching:(NSNotification *)notification
{
    [NSApp setMainMenu:[self mainMenu]];
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification
{
    // The documents of the launch arrive around now
    dispatch_async(dispatch_get_main_queue(), ^{
        self->_launchFinished = YES;
        if (self->_compressor != nil)
            [self compress];
        else
            [self expandNext];
    });
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender
{
    return NO;
}

- (void)expandNext
{
    if (_current != nil)
        return;
    if ([_pending count] == 0) {
        if (_launchFinished && _startedForArchives && !_askedForArchives)
            [NSApp terminate:nil];
        return;
    }
    NSURL *archive = _pending[0];
    [_pending removeObjectAtIndex:0];
    AUExpander *expander = [[AUExpander alloc] initWithArchiveURL:archive];
    expander.delegate = self;
    _current = expander;
    atomic_store(&_stopRequested, false);

    // The window shows up for what takes a while
    NSString *name = [archive lastPathComponent];
    __weak AUAppDelegate *weakSelf = self;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t) (AUProgressWindowDelay * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        AUAppDelegate *delegate = weakSelf;
        if (delegate != nil && delegate->_current == expander && delegate->_progress == nil) {
            delegate->_progress = [[AUProgressWindowController alloc] initWithMessage:[NSString stringWithFormat:@"Expanding “%@”…", name]];
            delegate->_progress.stopHandler = ^{
                AUAppDelegate *strongSelf = weakSelf;
                if (strongSelf != nil)
                    atomic_store(&strongSelf->_stopRequested, true);
            };
            [delegate->_progress showWindow:nil];
        }
    });

    dispatch_async(_worker, ^{
        NSError *error = nil;
        NSURL *created = [expander expand:&error];
        dispatch_async(dispatch_get_main_queue(), ^{
            [weakSelf finishedExpander:expander created:created error:error];
        });
    });
}

- (void)finishedExpander:(AUExpander *)expander created:(NSURL *)created error:(NSError *)error
{
    [_progress close];
    _progress = nil;
    _current = nil;
    BOOL cancelled = [error.domain isEqual:NSCocoaErrorDomain] && error.code == NSUserCancelledError;
    if (created == nil && !cancelled) {
        NSAlert *alert = [[NSAlert alloc] init];
        alert.alertStyle = NSAlertStyleWarning;
        alert.messageText = [NSString stringWithFormat:@"Unable to expand “%@”.", [expander.archiveURL lastPathComponent]];
        alert.informativeText = [error localizedDescription] ?: @"";
        [alert addButtonWithTitle:@"OK"];
        [NSApp activateIgnoringOtherApps:YES];
        [alert runModal];
    }
    if (cancelled)
        [_pending removeAllObjects];
    [self expandNext];
}

#pragma mark AUExpanderDelegate (on the worker thread)

- (void)expander:(AUExpander *)expander didProgress:(double)fraction
{
    dispatch_async(dispatch_get_main_queue(), ^{
        [self->_progress setFraction:fraction];
    });
}

- (BOOL)expanderShouldStop:(AUExpander *)expander
{
    return atomic_load(&_stopRequested);
}

- (NSString *)expanderNeedsPassword:(AUExpander *)expander
{
    __block NSString *password = nil;
    dispatch_sync(dispatch_get_main_queue(), ^{
        NSAlert *alert = [[NSAlert alloc] init];
        alert.messageText = [NSString stringWithFormat:@"“%@” needs a password.", [expander.archiveURL lastPathComponent]];
        alert.informativeText = @"Enter the password to expand it.";
        NSSecureTextField *field = [[NSSecureTextField alloc] initWithFrame:NSMakeRect(0, 0, 240, 22)];
        alert.accessoryView = field;
        [alert addButtonWithTitle:@"OK"];
        [alert addButtonWithTitle:@"Cancel"];
        alert.window.initialFirstResponder = field;
        [NSApp activateIgnoringOtherApps:YES];
        if ([alert runModal] == NSAlertFirstButtonReturn)
            password = [field stringValue];
    });
    return password;
}

#pragma mark Menus

- (NSMenu *)mainMenu
{
    NSMenu *main = [[NSMenu alloc] initWithTitle:@"Main"];

    NSMenu *app = [[NSMenu alloc] initWithTitle:@"Archive Utility"];
    [app addItemWithTitle:@"About Archive Utility" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""];
    [app addItem:[NSMenuItem separatorItem]];
    [app addItemWithTitle:@"Hide Archive Utility" action:@selector(hide:) keyEquivalent:@"h"];
    [app addItemWithTitle:@"Quit Archive Utility" action:@selector(terminate:) keyEquivalent:@"q"];
    [[main addItemWithTitle:@"Archive Utility" action:NULL keyEquivalent:@""] setSubmenu:app];

    NSMenu *file = [[NSMenu alloc] initWithTitle:@"File"];
    [file addItemWithTitle:@"Expand Archive…" action:@selector(openArchives:) keyEquivalent:@"o"];
    [[main addItemWithTitle:@"File" action:NULL keyEquivalent:@""] setSubmenu:file];
    return main;
}

- (IBAction)openArchives:(id)sender
{
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.allowsMultipleSelection = YES;
    panel.canChooseDirectories = NO;
    panel.message = @"Choose the archives to expand.";
    if ([panel runModal] != NSModalResponseOK)
        return;
    _askedForArchives = YES;
    [self application:NSApp openURLs:panel.URLs];
}

@end
