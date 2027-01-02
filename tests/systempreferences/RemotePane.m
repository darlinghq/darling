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

#import <AppKit/AppKit.h>
#import <PreferencePanes/PreferencePanes.h>
#include <stdlib.h>
#include <unistd.h>

@interface RemoteTestView : NSView {
    id _pane;
    NSTextField *_field;
    unsigned _presses;
}
- (id)initWithPane:(id)pane frame:(NSRect)frame;
- (void)press:(id)sender;
@end

@interface RemoteTestPane : NSPreferencePane <NSWindowDelegate> {
    NSWindow *_sheet;
    NSPanel *_panel;
    NSAlert *_alert;
    NSPopUpButton *_popup;
}
- (void)report:(NSString *)message;
- (void)handleSystemPreferencesAnchor:(NSString *)anchor;
- (void)didPress:(NSTextField *)field;
- (void)picked:(id)sender;
@end

static NSButton *Button(NSView *view, NSRect frame, NSString *title, id target, SEL action)
{
    NSButton *button = [[[NSButton alloc] initWithFrame:frame] autorelease];
    [button setTitle:title];
    [button setBezelStyle:NSRoundedBezelStyle];
    [button setTarget:target];
    [button setAction:action];
    [view addSubview:button];
    return button;
}

@implementation RemoteTestView

- (id)initWithPane:(id)pane frame:(NSRect)frame
{
    self = [super initWithFrame:frame];
    if (self != nil)
        _pane = pane;
    return self;
}

- (void)drawRect:(NSRect)dirty
{
    [[NSColor whiteColor] set];
    NSRectFill(dirty);
    [[NSColor redColor] set];
    NSRectFill(NSMakeRect(4, 4, 26, 22));
    [[NSColor blueColor] set];
    NSRectFill(NSMakeRect(NSWidth([self bounds]) - 30, NSHeight([self bounds]) - 26, 26, 22));
}
- (void)press:(id)sender
{
    ++_presses;
    [_pane report:@"button"];
}
- (void)scrollWheel:(NSEvent *)event
{
    if ([event deltaY] != 0)
        [_pane report:@"scroll"];
}
- (NSMenu *)menuForEvent:(NSEvent *)event
{
    NSMenu *menu = [[[NSMenu alloc] initWithTitle:@"Context"] autorelease];
    NSMenuItem *item = [menu addItemWithTitle:@"Context choice" action:@selector(picked:) keyEquivalent:@""];
    [item setTarget:_pane];
    return menu;
}
@end

@implementation RemoteTestPane

- (NSView *)loadMainView
{
    if ([[[self bundle] objectForInfoDictionaryKey:@"FixtureMode"] isEqualToString:@"refuse"])
        return [self mainView];

    RemoteTestView *view = [[RemoteTestView alloc] initWithPane:self frame:NSMakeRect(0, 0, 400, 240)];
    Button(view, NSMakeRect(40, 35, 100, 26), @"Press", view, @selector(press:));
    NSTextField *field = [[[NSTextField alloc] initWithFrame:NSMakeRect(40, 185, 180, 24)] autorelease];
    [field setTarget:self];
    [field setAction:@selector(didPress:)];
    [view addSubview:field];
    _popup = [[NSPopUpButton alloc] initWithFrame:NSMakeRect(40, 135, 160, 26) pullsDown:NO];
    [_popup addItemsWithTitles:[NSArray arrayWithObjects:@"One", @"Two", @"Branch", nil]];
    [_popup setTarget:self];
    [_popup setAction:@selector(picked:)];
    NSMenu *sub = [[[NSMenu alloc] initWithTitle:@"Branch"] autorelease];
    NSMenuItem *leaf = [sub addItemWithTitle:@"Leaf" action:@selector(picked:) keyEquivalent:@""];
    [leaf setTarget:self];
    [[_popup itemAtIndex:2] setSubmenu:sub];
    [view addSubview:_popup];

    NSSlider *slider = [[[NSSlider alloc] initWithFrame:NSMakeRect(40, 85, 180, 22)] autorelease];
    [slider setMinValue:0];
    [slider setMaxValue:100];
    [slider setTarget:self];
    [slider setAction:@selector(slid:)];
    [view addSubview:slider];
    [field setNextKeyView:_popup];
    [_popup setNextKeyView:slider];
    [slider setNextKeyView:field];
    [self setInitialKeyView:field];
    [self setFirstKeyView:field];
    [self setLastKeyView:slider];
    [self setMainView:view];
    [view release];
    return [self mainView];
}

- (void)report:(NSString *)message
{
    NSDictionary *entry = [NSDictionary dictionaryWithObjectsAndKeys:message,
        NSPrefPaneHelpMenuTitleKey, @"fixture", NSPrefPaneHelpMenuAnchorKey, nil];
    [self updateHelpMenuWithArray:[NSArray arrayWithObject:entry]];
}

- (void)didSelect
{
    [self report:[NSString stringWithFormat:@"pid %d", getpid()]];
}
- (void)didPress:(NSTextField *)field
{
    [self report:[NSString stringWithFormat:@"text %@", [field stringValue]]];
}
- (void)picked:(id)sender
{
    id item = [sender isKindOfClass:[NSPopUpButton class]] ? [sender selectedItem] : sender;
    [self report:[NSString stringWithFormat:@"menu %@", [item title]]];
}
- (void)slid:(NSSlider *)slider
{
    if ([slider doubleValue] > 30)
        [self report:@"slider"];
}
- (void)endSheet:(id)sender
{
    [NSApp endSheet:_sheet];
    [self report:@"sheet dismissed"];
}
- (void)alertEnded:(NSWindow *)window answer:(NSInteger)answer context:(void *)context
{
    [self report:@"alert dismissed"];
}
- (BOOL)windowShouldClose:(id)window
{
    [self report:@"panel allowed close"];
    return YES;
}

- (void)handleSystemPreferencesAnchor:(NSString *)anchor
{
    NSWindow *window = [[self mainView] window];
    if ([anchor isEqualToString:@"sheet"]) {
        _sheet = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 300, 180)
            styleMask:NSTitledWindowMask backing:NSBackingStoreBuffered defer:YES];
        [_sheet setReleasedWhenClosed:NO];
        NSView *body = [_sheet contentView];
        NSTextField *field = [[[NSTextField alloc] initWithFrame:NSMakeRect(20, 125, 220, 22)] autorelease];
        [field setTarget:self];
        [field setAction:@selector(didPress:)];
        [body addSubview:field];
        [_sheet setInitialFirstResponder:field];
        NSPopUpButton *menu = [[[NSPopUpButton alloc] initWithFrame:NSMakeRect(20, 75, 120, 26) pullsDown:NO] autorelease];
        [menu addItemsWithTitles:[NSArray arrayWithObjects:@"Sheet one", @"Sheet two", nil]];
        [menu setTarget:self];
        [menu setAction:@selector(picked:)];
        [body addSubview:menu];
        Button(body, NSMakeRect(20, 20, 100, 26), @"Dismiss", self, @selector(endSheet:));
        [NSApp beginSheet:_sheet modalForWindow:window modalDelegate:nil didEndSelector:NULL contextInfo:NULL];
    } else if ([anchor isEqualToString:@"alert"]) {
        _alert = [[NSAlert alloc] init];
        [_alert setMessageText:@"Fixture alert"];
        [_alert beginSheetModalForWindow:window modalDelegate:self
            didEndSelector:@selector(alertEnded:answer:context:) contextInfo:NULL];
    } else if ([anchor isEqualToString:@"panel"]) {
        _panel = [[NSPanel alloc] initWithContentRect:NSMakeRect(300, 260, 250, 100)
            styleMask:NSTitledWindowMask | NSClosableWindowMask backing:NSBackingStoreBuffered defer:YES];
        [_panel setTitle:@"Fixture panel"];
        [_panel setDelegate:self];
        [_panel setReleasedWhenClosed:NO];
        [_panel orderFront:nil];
    } else if ([anchor isEqualToString:@"panel key"]) {
        [_panel makeKeyWindow];
    } else if ([anchor isEqualToString:@"panel change"]) {
        [_panel setTitle:@"Changed panel"];
        [_panel setContentSize:NSMakeSize(280, 120)];
    } else if ([anchor isEqualToString:@"resize"]) {
        [[self mainView] setFrameSize:NSMakeSize(510, 280)];
    } else if ([anchor isEqualToString:@"crash"]) {
        abort();
    } else if ([anchor isEqualToString:@"hang"]) {
        for (;;)
            pause();
    } else {
        [self report:anchor];
    }
}

- (void)replyLater:(id)sender
{
    [self report:@"late reply"];
    [self replyToShouldUnselect:YES];
}
- (NSPreferencePaneUnselectReply)shouldUnselect
{
    [self performSelector:@selector(replyLater:) withObject:nil afterDelay:0.15];
    return NSUnselectLater;
}
@end
