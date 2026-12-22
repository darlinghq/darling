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

#import "AUProgressWindowController.h"
@implementation AUProgressWindowController {
    NSProgressIndicator *_bar;
}

- (instancetype)initWithArchiveName:(NSString *)name
{
    const CGFloat width = 380, height = 104, margin = 20;
    NSWindow *window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, width, height)
                                                   styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                     backing:NSBackingStoreBuffered
                                                       defer:NO];
    window.releasedWhenClosed = NO;
    window.title = @"Archive Utility";
    self = [super initWithWindow:window];
    if (self == nil)
        return nil;

    NSTextField *label = [[NSTextField alloc] initWithFrame:NSMakeRect(margin, height - margin - 18, width - 2 * margin, 18)];
    label.stringValue = [NSString stringWithFormat:@"Expanding “%@”…", name];
    label.editable = NO;
    label.selectable = NO;
    label.bordered = NO;
    label.drawsBackground = NO;
    label.lineBreakMode = NSLineBreakByTruncatingMiddle;
    [window.contentView addSubview:label];

    _bar = [[NSProgressIndicator alloc] initWithFrame:NSMakeRect(margin, height - margin - 18 - 10 - 16, width - 2 * margin - 90, 16)];
    _bar.style = NSProgressIndicatorStyleBar;
    _bar.indeterminate = YES;
    _bar.minValue = 0;
    _bar.maxValue = 1;
    [window.contentView addSubview:_bar];
    [_bar startAnimation:nil];

    NSButton *stop = [[NSButton alloc] initWithFrame:NSMakeRect(width - margin - 80, height - margin - 18 - 10 - 20, 80, 24)];
    stop.title = @"Stop";
    stop.bezelStyle = NSBezelStyleRounded;
    stop.keyEquivalent = @"\033";
    stop.target = self;
    stop.action = @selector(stop:);
    [window.contentView addSubview:stop];
    [window center];
    return self;
}

- (void)setFraction:(double)fraction
{
    if (fraction < 0) {
        if (!_bar.indeterminate) {
            _bar.indeterminate = YES;
            [_bar startAnimation:nil];
        }
        return;
    }
    if (_bar.indeterminate) {
        [_bar stopAnimation:nil];
        _bar.indeterminate = NO;
    }
    _bar.doubleValue = MIN(fraction, 1);
}

- (void)stop:(id)sender
{
    if (_stopHandler != nil)
        _stopHandler();
}

- (BOOL)windowShouldClose:(id)sender
{
    if (_stopHandler != nil)
        _stopHandler();
    return YES;
}

@end
