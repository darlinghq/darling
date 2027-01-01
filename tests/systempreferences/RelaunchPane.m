/*
 This file is part of Darling.

 Copyright (C) 2027 Lubos Dolezel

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

// The same pane code is built as a thin executable for each architecture.
#import <AppKit/AppKit.h>
#import <PreferencePanes/PreferencePanes.h>
#include <fcntl.h>
#include <unistd.h>

@interface RelaunchPane : NSPreferencePane
@end

@implementation RelaunchPane

- (id)setting:(NSString *)key
{
    return [[self bundle] objectForInfoDictionaryKey:key];
}

- (void)note:(NSString *)event
{
#if defined(__x86_64__)
    const char *architecture = "x86_64";
#elif defined(__i386__)
    const char *architecture = "i386";
#elif defined(__ppc__)
    const char *architecture = "ppc";
#elif defined(__arm64__)
    const char *architecture = "arm64";
#endif
    NSString *line = [NSString stringWithFormat:@"%d %s %@ %@\n",
        getpid(), architecture, [self setting:@"TestRole"], event];
    int fd = open([[self setting:@"TestLog"] fileSystemRepresentation], O_WRONLY | O_APPEND | O_CREAT, 0600);
    if (fd >= 0) {
        NSData *bytes = [line dataUsingEncoding:NSUTF8StringEncoding];
        write(fd, [bytes bytes], [bytes length]);
        close(fd);
    }
}

- (NSView *)loadMainView
{
    NSView *view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 460, 110)];
    [self setMainView:view];
    [view release];
    return [self mainView];
}

static void ReadAlertText(NSView *view, NSMutableArray *strings)
{
    if ([view isKindOfClass:[NSTextField class]])
        [strings addObject:[(NSTextField *)view stringValue]];
    else if ([view isKindOfClass:[NSTextView class]])
        [strings addObject:[(NSTextView *)view string]];
    for (NSView *child in [view subviews])
        ReadAlertText(child, strings);
}

- (void)checkAlertClosed:(NSTimer *)timer
{
    if ([NSApp modalWindow] == nil) {
        [self note:@"dismissed"];
        [timer invalidate];
    }
}

- (void)answerAlert:(NSTimer *)timer
{
    NSWindow *window = [NSApp modalWindow];
    if (window == nil)
        return;

    NSMutableArray *strings = [NSMutableArray array];
    ReadAlertText([window contentView], strings);
    NSString *text = [strings componentsJoinedByString:@" "];
    [self note:[@"alert " stringByAppendingString:text]];
    // An invalidated timer no longer has its userInfo.
    NSString *key = [[timer userInfo] isEqualToString:@"cancel"] ? @"\x1b" : @"\r";
    [timer invalidate];

    // Send the public key event that activates the alert's default or Cancel button.
    NSEvent *event = [NSEvent keyEventWithType:NSKeyDown location:NSZeroPoint modifierFlags:0
        timestamp:[NSDate timeIntervalSinceReferenceDate] windowNumber:[window windowNumber]
        context:nil characters:key charactersIgnoringModifiers:key isARepeat:NO keyCode:0];
    [NSApp postEvent:event atStart:YES];
    [NSTimer scheduledTimerWithTimeInterval:0.1 target:self selector:@selector(checkAlertClosed:) userInfo:nil repeats:YES];
}

- (void)showGrid
{
    [[NSNotificationCenter defaultCenter] postNotificationName:NSPreferencePaneSwitchToPaneNotification object:nil];
}

- (void)didSelect
{
    [super didSelect];
    if ([[self mainView] window] != nil && [self isSelected])
        [self note:@"selected"];

    if ([[self setting:@"TestShowGrid"] boolValue])
        [self performSelector:@selector(showGrid) withObject:nil afterDelay:0];
    NSString *answer = [self setting:@"TestAnswer"];
    if (answer != nil) {
        NSTimer *timer = [NSTimer timerWithTimeInterval:0.1 target:self selector:@selector(answerAlert:)
            userInfo:answer repeats:YES];
        [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSDefaultRunLoopMode];
        [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSModalPanelRunLoopMode];
    }
}

- (void)handleSystemPreferencesAnchor:(NSString *)anchor
{
    if ([self isSelected])
        [self note:[@"anchor " stringByAppendingString:anchor]];
}

- (NSPreferencePaneUnselectReply)shouldUnselect
{
    NSString *mode = [self setting:@"TestLeave"];
    [self note:@"shouldUnselect"];
    if ([mode isEqualToString:@"refuse"])
        return NSUnselectCancel;
    if ([mode isEqualToString:@"later"]) {
        [self performSelector:@selector(allowLeave) withObject:nil afterDelay:0.1];
        return NSUnselectLater;
    }
    return NSUnselectNow;
}

- (void)allowLeave
{
    [self note:@"replyToShouldUnselect"];
    [self replyToShouldUnselect:YES];
}

- (void)didUnselect
{
    [super didUnselect];
    [self note:@"didUnselect"];
}

@end
